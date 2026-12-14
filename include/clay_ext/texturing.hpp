/**
 * @file texturing.hpp
 * @brief Header-only C++20 RAII wrapper for clay.texturing.v1 (ABI 1.9).
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_texturing.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace clay::ext {

inline double ReadTextureNumberParam(const ClayTextureParamKV* params,
                                     uint64_t count,
                                     std::string_view key,
                                     double fallback) noexcept {
    if (!params)
        return fallback;
    for (uint64_t i = 0; i < count; ++i) {
        if (params[i].key_utf8 && key == params[i].key_utf8)
            return params[i].number_value;
    }
    return fallback;
}

inline std::string_view ReadTextureStringParam(const ClayTextureParamKV* params,
                                               uint64_t count,
                                               std::string_view key,
                                               std::string_view fallback = {}) noexcept {
    if (!params)
        return fallback;
    for (uint64_t i = 0; i < count; ++i) {
        if (params[i].key_utf8 && key == params[i].key_utf8 && params[i].string_value_utf8)
            return params[i].string_value_utf8;
    }
    return fallback;
}

struct TextureGeneratorSpec {
    std::string generatorId;
    std::string displayName;
    std::string category = "Procedural";
    std::string defaultRole = "albedo";
    bool requiresMesh = false;
    ClayTexturePixelFormat outputFormat = CLAY_TEX_FMT_RGBA8;
    std::function<bool(const ClayTextureGenRequest&, ClayTextureImageBuffer&, std::string&)> generate;
};

struct TextureFilterSpec {
    std::string filterId;
    std::string displayName;
    std::string category = "Filter";
    std::function<bool(const ClayTextureImageBuffer&,
                       const ClayTextureParamKV*,
                       uint64_t,
                       ClayTextureImageBuffer&,
                       std::string&)> apply;
};

class TexturingRegistryHandle {
public:
    TexturingRegistryHandle() = default;
    ~TexturingRegistryHandle() { Clear(); }

    TexturingRegistryHandle(const TexturingRegistryHandle&) = delete;
    TexturingRegistryHandle& operator=(const TexturingRegistryHandle&) = delete;

    bool RegisterGenerator(const HostContext& host,
                           TextureGeneratorSpec spec,
                           std::string& error) {
        const auto* api = host.QueryInterface<ClayTexturingApiV1>(
            CLAY_IFACE_TEXTURING_V1, CLAY_IFACE_TEXTURING_V1_VERSION);
        if (!api || !api->register_generator) {
            error = "Host does not support clay.texturing.v1 (requires ABI 1.9+).";
            return false;
        }
        auto holder = std::make_shared<TextureGeneratorSpec>(std::move(spec));
        ClayTextureGeneratorDesc desc{};
        desc.struct_size = sizeof(ClayTextureGeneratorDesc);
        desc.generator_id_utf8 = holder->generatorId.c_str();
        desc.display_name_utf8 = holder->displayName.c_str();
        desc.category_utf8 = holder->category.c_str();
        desc.default_role_utf8 = holder->defaultRole.c_str();
        desc.requires_mesh = holder->requiresMesh ? 1u : 0u;
        desc.output_format = static_cast<int32_t>(holder->outputFormat);
        desc.user_data = holder.get();
        desc.generate = [](void* ud, const ClayTextureGenRequest* req,
                           ClayTextureImageBuffer* out, ClayErrorBuffer* err) -> int32_t {
            auto* h = static_cast<TextureGeneratorSpec*>(ud);
            if (!h || !req || !out || !h->generate)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                std::string msg;
                if (!h->generate(*req, *out, msg)) {
                    clay_abi_write_error(err, msg.empty() ? "Texture generation failed." : msg.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(err, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(err, "Unknown exception in texture generator.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errText[512]{};
        ClayErrorBuffer errBuf{errText, sizeof(errText)};
        if (api->register_generator(host.Owner(), &desc, &errBuf) != CLAY_STATUS_OK) {
            error = errText[0] ? errText : "register_generator failed.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();
        generators_.push_back(holder->generatorId);
        keepAlive_.push_back(std::move(holder));
        return true;
    }

    bool RegisterFilter(const HostContext& host,
                        TextureFilterSpec spec,
                        std::string& error) {
        const auto* api = host.QueryInterface<ClayTexturingApiV1>(
            CLAY_IFACE_TEXTURING_V1, CLAY_IFACE_TEXTURING_V1_VERSION);
        if (!api || !api->register_filter) {
            error = "Host does not support clay.texturing.v1 (requires ABI 1.9+).";
            return false;
        }
        auto holder = std::make_shared<TextureFilterSpec>(std::move(spec));
        ClayTextureFilterDesc desc{};
        desc.struct_size = sizeof(ClayTextureFilterDesc);
        desc.filter_id_utf8 = holder->filterId.c_str();
        desc.display_name_utf8 = holder->displayName.c_str();
        desc.category_utf8 = holder->category.c_str();
        desc.user_data = holder.get();
        desc.apply = [](void* ud, const ClayTextureImageBuffer* in,
                        const ClayTextureParamKV* params, uint64_t paramCount,
                        ClayTextureImageBuffer* out, ClayErrorBuffer* err) -> int32_t {
            auto* h = static_cast<TextureFilterSpec*>(ud);
            if (!h || !in || !out || !h->apply)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                std::string msg;
                if (!h->apply(*in, params, paramCount, *out, msg)) {
                    clay_abi_write_error(err, msg.empty() ? "Texture filter failed." : msg.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(err, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(err, "Unknown exception in texture filter.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errText[512]{};
        ClayErrorBuffer errBuf{errText, sizeof(errText)};
        if (api->register_filter(host.Owner(), &desc, &errBuf) != CLAY_STATUS_OK) {
            error = errText[0] ? errText : "register_filter failed.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();
        filters_.push_back(holder->filterId);
        keepAlive_.push_back(std::move(holder));
        return true;
    }

    void Clear() {
        if (api_ && owner_) {
            if (api_->unregister_generator) {
                for (const auto& id : generators_)
                    api_->unregister_generator(owner_, id.c_str());
            }
            if (api_->unregister_filter) {
                for (const auto& id : filters_)
                    api_->unregister_filter(owner_, id.c_str());
            }
        }
        generators_.clear();
        filters_.clear();
        keepAlive_.clear();
    }

private:
    const ClayTexturingApiV1* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> generators_;
    std::vector<std::string> filters_;
    std::vector<std::shared_ptr<void>> keepAlive_;
};

} // namespace clay::ext
