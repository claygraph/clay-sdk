/**
 * @file clay_ext/render_post.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.render_post" (Host ABI 1.0).
 *
 * Supports both GPU interactive viewport / GPU batch multi-AOV post-process
 * passes and CPU batch multi-AOV passes with automatic RAII unregistration.
 */
#pragma once

#include "clay_abi/clay_render_post.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct RenderPostPassSpec {
    std::string passId;
    std::string displayName;
    std::string targetAov = "beauty";
    uint32_t targetMask = CLAY_RENDER_POST_TARGET_ALL;
    int32_t priority = 100;
    std::vector<std::string> requiredAovs;
    std::vector<std::string> optionalAovs;
    std::vector<std::string> writtenAovs;
    std::function<bool(const ClayRenderPostGpuView&, std::string&)> processGpu;
    std::function<bool(ClayRenderPostCpuView&, std::string&)> processCpu;

    RenderPostPassSpec& RequireAov(std::string_view aovId) {
        if (!aovId.empty() &&
            std::find(requiredAovs.begin(), requiredAovs.end(), aovId) == requiredAovs.end()) {
            requiredAovs.emplace_back(aovId);
        }
        return *this;
    }

    RenderPostPassSpec& OptionalAov(std::string_view aovId) {
        if (!aovId.empty() &&
            std::find(optionalAovs.begin(), optionalAovs.end(), aovId) == optionalAovs.end()) {
            optionalAovs.emplace_back(aovId);
        }
        return *this;
    }

    RenderPostPassSpec& WriteAov(std::string_view aovId) {
        if (!aovId.empty() &&
            std::find(writtenAovs.begin(), writtenAovs.end(), aovId) == writtenAovs.end()) {
            writtenAovs.emplace_back(aovId);
        }
        return *this;
    }
};

/** Movable RAII registry for priority-ordered GPU and CPU post-process passes. */
class RenderPostRegistry {
public:
    RenderPostRegistry() = default;

    RenderPostRegistry(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit RenderPostRegistry(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~RenderPostRegistry() { Clear(); }

    RenderPostRegistry(const RenderPostRegistry&) = delete;
    RenderPostRegistry& operator=(const RenderPostRegistry&) = delete;

    RenderPostRegistry(RenderPostRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          passes_(std::move(other.passes_)) {}

    RenderPostRegistry& operator=(RenderPostRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            passes_ = std::move(other.passes_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayRenderPostApi) &&
               api_->register_post_pass != nullptr &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayRenderPostApi* RawApi() const noexcept { return api_; }

    /** Helper to locate an AOV plane by name in a CPU multi-AOV view. */
    static ClayRenderAovPlaneView* FindCpuAov(ClayRenderPostCpuView& view,
                                              std::string_view aovId) noexcept {
        if (!view.aovs || view.aov_count == 0u) {
            return nullptr;
        }
        for (uint32_t i = 0u; i < view.aov_count; ++i) {
            if (view.aovs[i].aov_id_utf8 && aovId == view.aovs[i].aov_id_utf8) {
                return &view.aovs[i];
            }
        }
        return nullptr;
    }

    /** Helper to locate a custom GPU AOV by name in a GPU post view. */
    static const ClayRenderPostGpuAov* FindCustomGpuAov(const ClayRenderPostGpuView& view,
                                                        std::string_view aovId) noexcept {
        if (!view.custom_aovs || view.custom_aov_count == 0u) {
            return nullptr;
        }
        for (uint32_t i = 0u; i < view.custom_aov_count; ++i) {
            if (view.custom_aovs[i].aov_id_utf8 && aovId == view.custom_aovs[i].aov_id_utf8) {
                return &view.custom_aovs[i];
            }
        }
        return nullptr;
    }

    bool RegisterPostPass(RenderPostPassSpec spec, std::string& outError) {
        if (!Valid()) {
            outError = "Host does not provide clay.render_post.";
            return false;
        }
        if (spec.passId.empty() || (!spec.processGpu && !spec.processCpu)) {
            outError = "RenderPostPassSpec requires passId and at least one GPU or CPU callback.";
            return false;
        }

        auto state = std::make_shared<RenderPostPassSpec>(std::move(spec));
        ClayRenderPostPassDesc desc{};
        desc.struct_size = sizeof(ClayRenderPostPassDesc);
        desc.pass_id_utf8 = state->passId.c_str();
        desc.display_name_utf8 = state->displayName.empty()
                                     ? state->passId.c_str()
                                     : state->displayName.c_str();
        desc.target_aov_utf8 = state->targetAov.empty() ? "beauty" : state->targetAov.c_str();
        desc.target_mask = state->targetMask;
        desc.priority = state->priority;
        desc.user_data = state.get();

        std::vector<const char*> reqAovPtrs;
        reqAovPtrs.reserve(state->requiredAovs.size());
        for (const std::string& aov : state->requiredAovs) {
            if (!aov.empty()) {
                reqAovPtrs.push_back(aov.c_str());
            }
        }
        std::vector<const char*> optAovPtrs;
        optAovPtrs.reserve(state->optionalAovs.size());
        for (const std::string& aov : state->optionalAovs) {
            if (!aov.empty()) {
                optAovPtrs.push_back(aov.c_str());
            }
        }
        std::vector<const char*> writeAovPtrs;
        writeAovPtrs.reserve(state->writtenAovs.size());
        for (const std::string& aov : state->writtenAovs) {
            if (!aov.empty()) {
                writeAovPtrs.push_back(aov.c_str());
            }
        }
        desc.required_aovs = reqAovPtrs.empty() ? nullptr : reqAovPtrs.data();
        desc.required_aov_count = static_cast<uint32_t>(reqAovPtrs.size());
        desc.optional_aovs = optAovPtrs.empty() ? nullptr : optAovPtrs.data();
        desc.optional_aov_count = static_cast<uint32_t>(optAovPtrs.size());
        desc.written_aovs = writeAovPtrs.empty() ? nullptr : writeAovPtrs.data();
        desc.written_aov_count = static_cast<uint32_t>(writeAovPtrs.size());

        if (state->processGpu) {
            desc.process_gpu = [](void* ud,
                                  const ClayRenderPostGpuView* view,
                                  ClayErrorBuffer* err) -> ClayStatus {
                auto* s = static_cast<RenderPostPassSpec*>(ud);
                if (!s || !s->processGpu || !view) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::string errMsg;
                    if (!s->processGpu(*view, errMsg)) {
                        clay_write_error(err, errMsg.empty() ? "GPU post-pass failed." : errMsg.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(err, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(err, "Unknown exception in GPU post-pass.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        if (state->processCpu) {
            desc.process_cpu = [](void* ud,
                                  ClayRenderPostCpuView* view,
                                  ClayErrorBuffer* err) -> ClayStatus {
                auto* s = static_cast<RenderPostPassSpec*>(ud);
                if (!s || !s->processCpu || !view) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::string errMsg;
                    if (!s->processCpu(*view, errMsg)) {
                        clay_write_error(err, errMsg.empty() ? "CPU post-pass failed." : errMsg.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(err, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(err, "Unknown exception in CPU post-pass.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        ErrorScope err;
        if (api_->register_post_pass(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "Failed to register render post-pass.");
            return false;
        }
        passes_.push_back(std::move(state));
        return true;
    }

    bool RegisterPostPass(const HostContext& host,
                          RenderPostPassSpec spec,
                          std::string& outError) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterPostPass(std::move(spec), outError);
    }

    bool UnregisterPostPass(std::string_view passId) noexcept {
        if (!Valid() || !api_->unregister_post_pass || passId.empty()) {
            return false;
        }
        const std::string idStr(passId);
        const ClayStatus status = api_->unregister_post_pass(owner_, idStr.c_str());
        passes_.erase(
            std::remove_if(passes_.begin(), passes_.end(),
                           [&](const std::shared_ptr<RenderPostPassSpec>& p) {
                               return p && p->passId == idStr;
                           }),
            passes_.end());
        return status == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && api_->unregister_post_pass && owner_) {
            for (auto it = passes_.rbegin(); it != passes_.rend(); ++it) {
                if (*it && !(*it)->passId.empty()) {
                    (void)api_->unregister_post_pass(owner_, (*it)->passId.c_str());
                }
            }
        }
        passes_.clear();
    }

private:
    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayRenderPostApi*>(
                host->query_interface(host, CLAY_IFACE_RENDER_POST, CLAY_ABI_VERSION));
        }
    }

    const ClayRenderPostApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::shared_ptr<RenderPostPassSpec>> passes_;
};

} // namespace clay::ext
