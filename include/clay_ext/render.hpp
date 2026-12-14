/**
 * @file render.hpp
 * @brief Header-only C++20 RAII wrapper for clay.render.v1 (ABI 1.10).
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_render.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace clay::ext {

struct RenderPostPassSpec {
    std::string passId;
    std::string displayName;
    std::string targetAov = "beauty";
    int32_t priority = 100;
    std::function<bool(const ClayRenderPostContext&, ClayRenderAovPlaneView&, std::string&)> process;
};

struct BatchRenderEngineSpec {
    std::string engineId;
    std::string label;
    std::string hydraPluginId;
    int32_t order = 100;
    std::vector<std::string> aovIds = {"beauty"};
    std::function<bool(const ClayBatchRenderFrameRequestView&,
                       const std::function<bool(const ClayRenderAovPlaneView&)>& emitPlane,
                       std::string& error)> renderFrame;
};

struct ViewportRendererSpec {
    std::string rendererId;
    std::string label;
    std::string shortLabel;
    std::string hydraPluginId;
    int32_t order = 100;
};

class RenderRegistryHandle {
public:
    RenderRegistryHandle() = default;
    ~RenderRegistryHandle() { Clear(); }

    RenderRegistryHandle(const RenderRegistryHandle&) = delete;
    RenderRegistryHandle& operator=(const RenderRegistryHandle&) = delete;

    bool RegisterPostPass(const HostContext& host,
                          RenderPostPassSpec spec,
                          std::string& error) {
        const auto* api = host.QueryInterface<ClayRenderApiV1>(
            CLAY_IFACE_RENDER_V1, CLAY_IFACE_RENDER_V1_VERSION);
        if (!api || !api->register_post_pass) {
            error = "Host does not support clay.render.v1 (requires ABI 1.10+).";
            return false;
        }
        auto holder = std::make_shared<RenderPostPassSpec>(std::move(spec));
        ClayRenderPostPassDesc desc{};
        desc.struct_size = sizeof(ClayRenderPostPassDesc);
        desc.pass_id_utf8 = holder->passId.c_str();
        desc.display_name_utf8 = holder->displayName.c_str();
        desc.target_aov_utf8 = holder->targetAov.c_str();
        desc.priority = holder->priority;
        desc.user_data = holder.get();
        desc.process = [](void* ud, const ClayRenderPostContext* ctx,
                          ClayRenderAovPlaneView* plane, ClayErrorBuffer* err) -> int32_t {
            auto* h = static_cast<RenderPostPassSpec*>(ud);
            if (!h || !ctx || !plane || !h->process)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                std::string msg;
                if (!h->process(*ctx, *plane, msg)) {
                    clay_abi_write_error(err, msg.empty() ? "Render post pass failed." : msg.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(err, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(err, "Unknown exception in render post pass.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errText[512]{};
        ClayErrorBuffer errBuf{errText, sizeof(errText)};
        if (api->register_post_pass(host.Owner(), &desc, &errBuf) != CLAY_STATUS_OK) {
            error = errText[0] ? errText : "register_post_pass failed.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();
        postPasses_.push_back(holder->passId);
        keepAlive_.push_back(std::move(holder));
        return true;
    }

    bool RegisterBatchEngine(const HostContext& host,
                             BatchRenderEngineSpec spec,
                             std::string& error) {
        const auto* api = host.QueryInterface<ClayRenderApiV1>(
            CLAY_IFACE_RENDER_V1, CLAY_IFACE_RENDER_V1_VERSION);
        if (!api || !api->register_batch_engine) {
            error = "Host does not support clay.render.v1 (requires ABI 1.10+).";
            return false;
        }
        struct Holder {
            BatchRenderEngineSpec spec;
            std::vector<const char*> aovPtrs;
        };
        auto holder = std::make_shared<Holder>();
        holder->spec = std::move(spec);
        for (const auto& a : holder->spec.aovIds)
            holder->aovPtrs.push_back(a.c_str());

        ClayBatchRenderEngineDesc desc{};
        desc.struct_size = sizeof(ClayBatchRenderEngineDesc);
        desc.engine_id_utf8 = holder->spec.engineId.c_str();
        desc.label_utf8 = holder->spec.label.c_str();
        desc.hydra_plugin_id_utf8 = holder->spec.hydraPluginId.c_str();
        desc.order = holder->spec.order;
        desc.aov_ids_utf8 = holder->aovPtrs.empty() ? nullptr : holder->aovPtrs.data();
        desc.aov_count = static_cast<uint64_t>(holder->aovPtrs.size());
        desc.user_data = holder.get();
        desc.render_frame = [](void* ud, const ClayBatchRenderFrameRequestView* req,
                               ClayBatchPlaneEmitFn emitFn, void* hostEmitCtx,
                               ClayErrorBuffer* err) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !req || !emitFn || !h->spec.renderFrame)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                std::string msg;
                auto emitter = [&](const ClayRenderAovPlaneView& plane) -> bool {
                    return emitFn(hostEmitCtx, &plane) == CLAY_STATUS_OK;
                };
                if (!h->spec.renderFrame(*req, emitter, msg)) {
                    clay_abi_write_error(err, msg.empty() ? "Batch engine render failed." : msg.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(err, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(err, "Unknown exception in custom batch render engine.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errText[512]{};
        ClayErrorBuffer errBuf{errText, sizeof(errText)};
        if (api->register_batch_engine(host.Owner(), &desc, &errBuf) != CLAY_STATUS_OK) {
            error = errText[0] ? errText : "register_batch_engine failed.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();
        batchEngines_.push_back(holder->spec.engineId);
        keepAlive_.push_back(std::move(holder));
        return true;
    }

    bool RegisterViewportRenderer(const HostContext& host,
                                  ViewportRendererSpec spec,
                                  std::string& error) {
        const auto* api = host.QueryInterface<ClayRenderApiV1>(
            CLAY_IFACE_RENDER_V1, CLAY_IFACE_RENDER_V1_VERSION);
        if (!api || !api->register_viewport_renderer) {
            error = "Host does not support clay.render.v1 (requires ABI 1.10+).";
            return false;
        }
        ClayViewportRendererDesc desc{};
        desc.struct_size = sizeof(ClayViewportRendererDesc);
        desc.renderer_id_utf8 = spec.rendererId.c_str();
        desc.label_utf8 = spec.label.c_str();
        desc.short_label_utf8 = spec.shortLabel.empty() ? spec.label.c_str() : spec.shortLabel.c_str();
        desc.hydra_plugin_id_utf8 = spec.hydraPluginId.c_str();
        desc.order = spec.order;

        char errText[512]{};
        ClayErrorBuffer errBuf{errText, sizeof(errText)};
        if (api->register_viewport_renderer(host.Owner(), &desc, &errBuf) != CLAY_STATUS_OK) {
            error = errText[0] ? errText : "register_viewport_renderer failed.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();
        viewportRenderers_.push_back(spec.rendererId);
        return true;
    }

    void Clear() {
        if (api_ && owner_) {
            if (api_->unregister_post_pass) {
                for (const auto& id : postPasses_)
                    api_->unregister_post_pass(owner_, id.c_str());
            }
            if (api_->unregister_batch_engine) {
                for (const auto& id : batchEngines_)
                    api_->unregister_batch_engine(owner_, id.c_str());
            }
            if (api_->unregister_viewport_renderer) {
                for (const auto& id : viewportRenderers_)
                    api_->unregister_viewport_renderer(owner_, id.c_str());
            }
        }
        postPasses_.clear();
        batchEngines_.clear();
        viewportRenderers_.clear();
        keepAlive_.clear();
    }

private:
    const ClayRenderApiV1* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> postPasses_;
    std::vector<std::string> batchEngines_;
    std::vector<std::string> viewportRenderers_;
    std::vector<std::shared_ptr<void>> keepAlive_;
};

} // namespace clay::ext
