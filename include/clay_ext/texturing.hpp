/**
 * @file clay_ext/texturing.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.texturing" (Host ABI 1.0).
 *
 * Wraps 100% of ClayTexturingApi: GPU/CPU texture generators and filters,
 * material texture target queries, texture asset decoding, and image file writing.
 */
#pragma once

#include "clay_abi/clay_texturing.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

inline double ReadTextureNumberParam(const ClayTextureParamKV* params,
                                     uint64_t count,
                                     std::string_view key,
                                     double fallback) noexcept {
    if (!params) {
        return fallback;
    }
    for (uint64_t i = 0u; i < count; ++i) {
        if (params[i].key_utf8 && key == params[i].key_utf8) {
            return params[i].number_value;
        }
    }
    return fallback;
}

inline std::string_view ReadTextureStringParam(const ClayTextureParamKV* params,
                                               uint64_t count,
                                               std::string_view key,
                                               std::string_view fallback = {}) noexcept {
    if (!params) {
        return fallback;
    }
    for (uint64_t i = 0u; i < count; ++i) {
        if (params[i].key_utf8 && key == params[i].key_utf8 && params[i].string_value_utf8) {
            return params[i].string_value_utf8;
        }
    }
    return fallback;
}

struct TextureGeneratorSpec {
    std::string generatorId;
    std::string displayName;
    std::string category = "Procedural";
    std::string defaultRole = "albedo";
    bool requiresMesh = false;
    ClayPixelFormat outputFormat = CLAY_PIXEL_FMT_RGBA8_UNORM;
    std::function<bool(const ClayTextureGenRequest&, ClayTextureImageBuffer&, std::string&)> generateCpu;
    std::function<bool(const ClayTextureGenRequest&, ClayGpuImageHandle, std::string&)> generateGpu;
};

struct TextureFilterSpec {
    std::string filterId;
    std::string displayName;
    std::string category = "Filter";
    std::function<bool(const ClayTextureImageBuffer&,
                       const ClayTextureParamKV*,
                       uint64_t,
                       ClayTextureImageBuffer&,
                       std::string&)> applyCpu;
    std::function<bool(ClayGpuImageHandle,
                       uint32_t,
                       uint32_t,
                       ClayPixelFormat,
                       const ClayTextureParamKV*,
                       uint64_t,
                       ClayGpuImageHandle,
                       std::string&)> applyGpu;
};

struct MaterialTextureTargetInfo {
    std::string materialPrimPath;
    std::string channelName;
    std::string key;
    std::string filePropertyPath;
    std::string authoredAssetPath;
    std::string resolvedFilePath;
    std::string uvPrimvarName;
    int32_t uvSetIndex = 0;
    bool isSrgb = false;
    ClayTextureComponentKind componentKind = CLAY_TEX_COMPONENT_RGB;
    bool hasExistingTexture = false;
};

struct DecodedTextureData {
    uint32_t width = 0u;
    uint32_t height = 0u;
    ClayPixelFormat format = CLAY_PIXEL_FMT_RGBA8_UNORM;
    bool isSrgb = false;
    int32_t bitsPerComponent = 8;
    bool isFloatingPoint = false;
    std::vector<uint8_t> rgba8;
    std::vector<float> rgba32f;
};

/** Movable, destructor-safe RAII registry for GPU/CPU texture generators and filters. */
class TexturingRegistry {
public:
    TexturingRegistry() = default;

    TexturingRegistry(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit TexturingRegistry(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~TexturingRegistry() { Clear(); }

    TexturingRegistry(const TexturingRegistry&) = delete;
    TexturingRegistry& operator=(const TexturingRegistry&) = delete;

    TexturingRegistry(TexturingRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          generators_(std::move(other.generators_)),
          filters_(std::move(other.filters_)),
          keepAlive_(std::move(other.keepAlive_)) {}

    TexturingRegistry& operator=(TexturingRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            generators_ = std::move(other.generators_);
            filters_ = std::move(other.filters_);
            keepAlive_ = std::move(other.keepAlive_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayTexturingApi) &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayTexturingApi* RawApi() const noexcept { return api_; }

    bool RegisterGenerator(TextureGeneratorSpec spec, std::string& error) {
        if (!Valid() || !api_->register_generator) {
            error = "Host does not provide clay.texturing.";
            return false;
        }
        if (spec.generatorId.empty() || (!spec.generateCpu && !spec.generateGpu)) {
            error = "TextureGeneratorSpec requires generatorId and CPU or GPU generator callback.";
            return false;
        }

        auto holder = std::make_shared<TextureGeneratorSpec>(std::move(spec));
        ClayTextureGeneratorDesc desc{};
        desc.struct_size = sizeof(ClayTextureGeneratorDesc);
        desc.generator_id_utf8 = holder->generatorId.c_str();
        desc.display_name_utf8 = holder->displayName.empty()
                                     ? holder->generatorId.c_str()
                                     : holder->displayName.c_str();
        desc.category_utf8 = holder->category.c_str();
        desc.default_role_utf8 = holder->defaultRole.c_str();
        desc.output_format = static_cast<uint32_t>(holder->outputFormat);
        desc.requires_mesh = holder->requiresMesh ? CLAY_TRUE : CLAY_FALSE;
        desc.supports_gpu = holder->generateGpu ? CLAY_TRUE : CLAY_FALSE;
        desc.user_data = holder.get();

        if (holder->generateCpu) {
            desc.generate_cpu = [](void* ud,
                                   const ClayTextureGenRequest* req,
                                   ClayTextureImageBuffer* out,
                                   ClayErrorBuffer* err) -> ClayStatus {
                auto* h = static_cast<TextureGeneratorSpec*>(ud);
                if (!h || !req || !out || !h->generateCpu) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::string msg;
                    if (!h->generateCpu(*req, *out, msg)) {
                        clay_write_error(
                            err, msg.empty() ? "Texture generation failed." : msg.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(err, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(err, "Unknown exception in CPU texture generator.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        if (holder->generateGpu) {
            desc.generate_gpu = [](void* ud,
                                   const ClayTextureGenRequest* req,
                                   ClayGpuImageHandle outGpu,
                                   ClayErrorBuffer* err) -> ClayStatus {
                auto* h = static_cast<TextureGeneratorSpec*>(ud);
                if (!h || !req || outGpu == CLAY_INVALID_HANDLE || !h->generateGpu) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::string msg;
                    if (!h->generateGpu(*req, outGpu, msg)) {
                        clay_write_error(
                            err, msg.empty() ? "GPU texture generation failed." : msg.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(err, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(err, "Unknown exception in GPU texture generator.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        ErrorScope err;
        if (api_->register_generator(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_generator failed.");
            return false;
        }
        generators_.push_back(holder->generatorId);
        keepAlive_.push_back(std::move(holder));
        return true;
    }

    bool RegisterGenerator(const HostContext& host,
                           TextureGeneratorSpec spec,
                           std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterGenerator(std::move(spec), error);
    }

    bool UnregisterGenerator(std::string_view generatorId) noexcept {
        if (!Valid() || !api_->unregister_generator || generatorId.empty()) {
            return false;
        }
        const std::string idStr(generatorId);
        const ClayStatus status = api_->unregister_generator(owner_, idStr.c_str());
        generators_.erase(std::remove(generators_.begin(), generators_.end(), idStr),
                          generators_.end());
        return status == CLAY_OK;
    }

    bool RegisterFilter(TextureFilterSpec spec, std::string& error) {
        if (!Valid() || !api_->register_filter) {
            error = "Host does not provide clay.texturing.";
            return false;
        }
        if (spec.filterId.empty() || (!spec.applyCpu && !spec.applyGpu)) {
            error = "TextureFilterSpec requires filterId and CPU or GPU filter callback.";
            return false;
        }

        auto holder = std::make_shared<TextureFilterSpec>(std::move(spec));
        ClayTextureFilterDesc desc{};
        desc.struct_size = sizeof(ClayTextureFilterDesc);
        desc.filter_id_utf8 = holder->filterId.c_str();
        desc.display_name_utf8 = holder->displayName.empty()
                                     ? holder->filterId.c_str()
                                     : holder->displayName.c_str();
        desc.category_utf8 = holder->category.c_str();
        desc.supports_gpu = holder->applyGpu ? CLAY_TRUE : CLAY_FALSE;
        desc.user_data = holder.get();

        if (holder->applyCpu) {
            desc.apply_cpu = [](void* ud,
                                const ClayTextureImageBuffer* in,
                                const ClayTextureParamKV* params,
                                uint64_t paramCount,
                                ClayTextureImageBuffer* out,
                                ClayErrorBuffer* err) -> ClayStatus {
                auto* h = static_cast<TextureFilterSpec*>(ud);
                if (!h || !in || !out || !h->applyCpu) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::string msg;
                    if (!h->applyCpu(*in, params, paramCount, *out, msg)) {
                        clay_write_error(
                            err, msg.empty() ? "Texture filter failed." : msg.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(err, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(err, "Unknown exception in CPU texture filter.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        if (holder->applyGpu) {
            desc.apply_gpu = [](void* ud,
                                ClayGpuImageHandle inGpu,
                                uint32_t width,
                                uint32_t height,
                                uint32_t format,
                                const ClayTextureParamKV* params,
                                uint64_t paramCount,
                                ClayGpuImageHandle outGpu,
                                ClayErrorBuffer* err) -> ClayStatus {
                auto* h = static_cast<TextureFilterSpec*>(ud);
                if (!h || inGpu == CLAY_INVALID_HANDLE || outGpu == CLAY_INVALID_HANDLE || !h->applyGpu) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::string msg;
                    if (!h->applyGpu(inGpu, width, height,
                                     static_cast<ClayPixelFormat>(format),
                                     params, paramCount, outGpu, msg)) {
                        clay_write_error(
                            err, msg.empty() ? "GPU texture filter failed." : msg.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(err, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(err, "Unknown exception in GPU texture filter.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        ErrorScope err;
        if (api_->register_filter(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_filter failed.");
            return false;
        }
        filters_.push_back(holder->filterId);
        keepAlive_.push_back(std::move(holder));
        return true;
    }

    bool RegisterFilter(const HostContext& host,
                        TextureFilterSpec spec,
                        std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterFilter(std::move(spec), error);
    }

    bool UnregisterFilter(std::string_view filterId) noexcept {
        if (!Valid() || !api_->unregister_filter || filterId.empty()) {
            return false;
        }
        const std::string idStr(filterId);
        const ClayStatus status = api_->unregister_filter(owner_, idStr.c_str());
        filters_.erase(std::remove(filters_.begin(), filters_.end(), idStr), filters_.end());
        return status == CLAY_OK;
    }

    bool EvaluateGeneratorGpu(const char* generatorId,
                              const ClayTextureGenRequest& request,
                              ClayGpuImageHandle outGpuImage,
                              std::string& error) const {
        if (!Valid() || !api_->evaluate_generator_gpu) {
            error = "Host does not provide clay.texturing.";
            return false;
        }
        ClayTextureGenRequest copy = request;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayTextureGenRequest);
        }
        ErrorScope err;
        if (api_->evaluate_generator_gpu(owner_, generatorId, &copy, outGpuImage, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "evaluate_generator_gpu failed.");
            return false;
        }
        return true;
    }

    bool EvaluateGeneratorGpu(const HostContext& host,
                              const char* generatorId,
                              const ClayTextureGenRequest& request,
                              ClayGpuImageHandle outGpuImage,
                              std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return EvaluateGeneratorGpu(generatorId, request, outGpuImage, error);
    }

    bool ApplyFilterGpu(const char* filterId,
                        ClayGpuImageHandle inGpuImage,
                        const ClayTextureParamKV* params,
                        uint64_t paramCount,
                        ClayGpuImageHandle outGpuImage,
                        std::string& error) const {
        if (!Valid() || !api_->apply_filter_gpu) {
            error = "Host does not provide clay.texturing.";
            return false;
        }
        ErrorScope err;
        if (api_->apply_filter_gpu(
                owner_, filterId, inGpuImage, params, paramCount, outGpuImage, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "apply_filter_gpu failed.");
            return false;
        }
        return true;
    }

    bool ApplyFilterGpu(const HostContext& host,
                        const char* filterId,
                        ClayGpuImageHandle inGpuImage,
                        const ClayTextureParamKV* params,
                        uint64_t paramCount,
                        ClayGpuImageHandle outGpuImage,
                        std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return ApplyFilterGpu(filterId, inGpuImage, params, paramCount, outGpuImage, error);
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_generator) {
                for (auto it = generators_.rbegin(); it != generators_.rend(); ++it) {
                    (void)api_->unregister_generator(owner_, it->c_str());
                }
            }
            if (api_->unregister_filter) {
                for (auto it = filters_.rbegin(); it != filters_.rend(); ++it) {
                    (void)api_->unregister_filter(owner_, it->c_str());
                }
            }
        }
        generators_.clear();
        filters_.clear();
        keepAlive_.clear();
    }

private:
    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayTexturingApi*>(
                host->query_interface(host, CLAY_IFACE_TEXTURING, CLAY_ABI_VERSION));
        }
    }

    const ClayTexturingApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> generators_;
    std::vector<std::string> filters_;
    std::vector<std::shared_ptr<void>> keepAlive_;
};

/** Client for material texture targets, texture decoding, and image file output. */
class TexturingClient {
public:
    TexturingClient() = default;

    explicit TexturingClient(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayTexturingApi>(CLAY_IFACE_TEXTURING, CLAY_ABI_VERSION)) {}

    explicit TexturingClient(const ClayTexturingApi* api) noexcept : api_(api) {}

    bool Valid() const noexcept {
        return api_ != nullptr && api_->struct_size >= sizeof(ClayTexturingApi);
    }
    bool Available() const noexcept { return Valid(); }

    explicit operator bool() const noexcept { return Available(); }
    const ClayTexturingApi* Raw() const noexcept { return api_; }

    bool ListMaterialTextureTargets(ClayCommandContext* ctx,
                                    const char* meshPrimPath,
                                    std::vector<MaterialTextureTargetInfo>& outTargets,
                                    std::string* outError = nullptr) const {
        outTargets.clear();
        if (!Available() || !api_->list_material_texture_targets) {
            if (outError) {
                *outError = "Host does not provide clay.texturing list_material_texture_targets.";
            }
            return false;
        }
        ErrorScope err;
        if (api_->list_material_texture_targets(
                ctx, meshPrimPath, &outTargets, &CopyMaterialTextureTargets, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "list_material_texture_targets failed.");
            return false;
        }
        return true;
    }

    bool DecodeTextureAsset(ClayCommandContext* ctx,
                            const char* assetOrFilePath,
                            DecodedTextureData& outTexture,
                            uint32_t maxDimensionOrZero = 0u,
                            std::string* outError = nullptr) const {
        outTexture = {};
        if (!Available() || !api_->decode_texture_asset) {
            if (outError) {
                *outError = "Host does not provide clay.texturing decode_texture_asset.";
            }
            return false;
        }
        ErrorScope err;
        if (api_->decode_texture_asset(
                ctx, assetOrFilePath, maxDimensionOrZero,
                &outTexture, &CopyDecodedTexture, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "decode_texture_asset failed.");
            return false;
        }
        return true;
    }

    bool WriteTextureFile(ClayCommandContext* ctx,
                          const char* filePath,
                          uint32_t width,
                          uint32_t height,
                          ClayPixelFormat format,
                          const void* pixels,
                          uint64_t byteSize,
                          std::string* outError = nullptr) const {
        if (!Available() || !api_->write_texture_file) {
            if (outError) {
                *outError = "Host does not provide clay.texturing write_texture_file.";
            }
            return false;
        }
        ErrorScope err;
        if (api_->write_texture_file(
                ctx, filePath, width, height, static_cast<uint32_t>(format),
                static_cast<const uint8_t*>(pixels), byteSize, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "write_texture_file failed.");
            return false;
        }
        return true;
    }

private:
    static ClayStatus CLAY_EXT_CALL CopyMaterialTextureTargets(
        void* ud,
        const ClayMaterialTextureTargetInfo* targets,
        uint32_t count) {
        auto* out = static_cast<std::vector<MaterialTextureTargetInfo>*>(ud);
        if (!out) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            out->reserve(out->size() + count);
            for (uint32_t i = 0u; i < count; ++i) {
                const ClayMaterialTextureTargetInfo& src = targets[i];
                MaterialTextureTargetInfo item;
                item.materialPrimPath = src.material_prim_path ? src.material_prim_path : "";
                item.channelName = src.channel_name ? src.channel_name : "";
                item.key = src.key ? src.key : "";
                item.filePropertyPath = src.file_property_path ? src.file_property_path : "";
                item.authoredAssetPath = src.authored_asset_path ? src.authored_asset_path : "";
                item.resolvedFilePath = src.resolved_file_path ? src.resolved_file_path : "";
                item.uvPrimvarName = src.uv_primvar_name ? src.uv_primvar_name : "";
                item.uvSetIndex = src.uv_set_index;
                item.isSrgb = src.is_srgb != CLAY_FALSE;
                item.componentKind = static_cast<ClayTextureComponentKind>(src.component_kind);
                item.hasExistingTexture = src.has_existing_texture != CLAY_FALSE;
                out->push_back(std::move(item));
            }
            return CLAY_OK;
        } catch (...) {
            return CLAY_ERR_OUT_OF_MEMORY;
        }
    }

    static ClayStatus CLAY_EXT_CALL CopyDecodedTexture(
        void* ud,
        const ClayDecodedTextureView* texture) {
        auto* out = static_cast<DecodedTextureData*>(ud);
        if (!out || !texture) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            out->width = texture->width;
            out->height = texture->height;
            out->format = static_cast<ClayPixelFormat>(texture->format);
            out->isSrgb = texture->is_srgb != CLAY_FALSE;
            out->bitsPerComponent = texture->bits_per_component;
            out->isFloatingPoint = texture->is_floating_point != CLAY_FALSE;
            if (texture->rgba8 && texture->rgba8_byte_size > 0u) {
                out->rgba8.assign(
                    texture->rgba8,
                    texture->rgba8 + static_cast<size_t>(texture->rgba8_byte_size));
            }
            if (texture->rgba32f && texture->rgba32f_float_count > 0u) {
                out->rgba32f.assign(
                    texture->rgba32f,
                    texture->rgba32f + static_cast<size_t>(texture->rgba32f_float_count));
            }
            return CLAY_OK;
        } catch (...) {
            return CLAY_ERR_OUT_OF_MEMORY;
        }
    }

    const ClayTexturingApi* api_ = nullptr;
};

} // namespace clay::ext
