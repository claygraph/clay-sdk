/**
 * @file clay_ext/assets.hpp
 * @brief C++20 RAII wrapper for project/asset path resolution, typed USD
 *        substage I/O, and mesh-cache streaming over clay_abi/clay_assets.h
 *        ("clay.assets", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_assets.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct UsdSubstageImportOptions {
    std::string parentPath;
    std::string rootName;
    std::string sourceSubtreePath;
    bool autoMatchStageSpace = true;
    std::optional<bool> hoistSingleSourceRoot;
    bool stripRigAndSkin = false;
};

struct UsdSubstageExportOptions {
    std::string sourceRootPath;
    bool flatten = false;
    bool exportBinaryUsdc = false;
    bool includeMaterials = true;
};

struct MeshCacheBindingInfo {
    ClayPrimvarDomain normalDomain = CLAY_PRIMVAR_DOMAIN_UNKNOWN;
    bool hasBounds = false;
    BBox3 bounds{};
    uint64_t sourceIdentity = 0u;
    uint64_t sourceRevision = 0u;
    uint64_t vertexCount = 0u;
    uint64_t triangleCornerCount = 0u;
    uint64_t sampleCount = 0u;

    static MeshCacheBindingInfo FromRaw(const ClayMeshCacheBindingInfo& raw) noexcept {
        MeshCacheBindingInfo out;
        out.normalDomain = static_cast<ClayPrimvarDomain>(raw.normal_domain);
        out.hasBounds = raw.has_bounds != CLAY_FALSE;
        out.bounds = BBox3(raw.bounds);
        out.sourceIdentity = raw.source_identity;
        out.sourceRevision = raw.source_revision;
        out.vertexCount = raw.vertex_count;
        out.triangleCornerCount = raw.triangle_corner_count;
        out.sampleCount = raw.sample_count;
        return out;
    }
};

struct MeshCacheSampleSelection {
    uint64_t firstSampleIndex = 0u;
    uint64_t secondSampleIndex = 0u;
    float blendAlpha = 0.0f;
    uint64_t timeRevision = 0u;
};

/** Movable RAII handle owning an acquired ClayMeshCacheBindingHandle. */
class MeshCacheBinding {
public:
    MeshCacheBinding() noexcept = default;
    MeshCacheBinding(const ClayAssetsApi* api,
                     ClayOwnerToken owner,
                     ClayMeshCacheBindingHandle handle,
                     MeshCacheBindingInfo info = {}) noexcept
        : api_(api), owner_(owner), handle_(handle), info_(info) {}

    ~MeshCacheBinding() { Release(); }

    MeshCacheBinding(const MeshCacheBinding&) = delete;
    MeshCacheBinding& operator=(const MeshCacheBinding&) = delete;

    MeshCacheBinding(MeshCacheBinding&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)),
          info_(other.info_) {}

    MeshCacheBinding& operator=(MeshCacheBinding&& other) noexcept {
        if (this != &other) {
            Release();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
            info_ = other.info_;
        }
        return *this;
    }

    bool Valid() const noexcept { return handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayMeshCacheBindingHandle Raw() const noexcept { return handle_; }
    const MeshCacheBindingInfo& Info() const noexcept { return info_; }

    void Release() noexcept {
        if (api_ && api_->release_mesh_cache_binding && handle_ != CLAY_INVALID_HANDLE) {
            api_->release_mesh_cache_binding(owner_, handle_);
        }
        handle_ = CLAY_INVALID_HANDLE;
        api_ = nullptr;
        owner_ = nullptr;
    }

    Result<MeshCacheSampleSelection> SelectSamples(double speed = 1.0,
                                                   double offset = 0.0,
                                                   bool loop = false,
                                                   bool held = false) const {
        if (!api_ || !api_->select_mesh_cache_samples || handle_ == CLAY_INVALID_HANDLE) {
            return Result<MeshCacheSampleSelection>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshCacheBinding.");
        }
        ClayMeshCacheSampleSelection raw{};
        raw.struct_size = sizeof(ClayMeshCacheSampleSelection);
        const ClayStatus st = api_->select_mesh_cache_samples(
            handle_, speed, offset, loop ? CLAY_TRUE : CLAY_FALSE,
            held ? CLAY_TRUE : CLAY_FALSE, &raw);
        if (st != CLAY_OK) {
            return Result<MeshCacheSampleSelection>::Fail(
                st, "Failed to select mesh cache samples.");
        }
        return Result<MeshCacheSampleSelection>::Success(MeshCacheSampleSelection{
            raw.first_sample_index,
            raw.second_sample_index,
            raw.blend_alpha,
            raw.time_revision
        });
    }

    Result<std::vector<uint8_t>> ReadSample(uint64_t sampleIndex,
                                            ClayMeshCacheSampleChannel channel,
                                            uint64_t expectedBytes = 0u) const {
        if (!api_ || !api_->read_mesh_cache_sample || handle_ == CLAY_INVALID_HANDLE) {
            return Result<std::vector<uint8_t>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshCacheBinding.");
        }
        BytesByteWriter writer;
        ErrorScope err;
        const ClayStatus st = api_->read_mesh_cache_sample(
            handle_, sampleIndex, static_cast<uint32_t>(channel),
            expectedBytes, writer.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::vector<uint8_t>>(
                st, "Failed to read mesh cache sample.");
        }
        return Result<std::vector<uint8_t>>::Success(writer.Take());
    }

    Result<std::optional<BBox3>> GetBounds() const {
        if (!api_ || !api_->get_mesh_cache_bounds || handle_ == CLAY_INVALID_HANDLE) {
            return Result<std::optional<BBox3>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshCacheBinding.");
        }
        ClayBBox3 rawBounds{};
        ClayBool hasBounds = CLAY_FALSE;
        const ClayStatus st = api_->get_mesh_cache_bounds(handle_, &rawBounds, &hasBounds);
        if (st != CLAY_OK) {
            return Result<std::optional<BBox3>>::Fail(
                st, "Failed to query mesh cache bounds.");
        }
        if (hasBounds == CLAY_FALSE) {
            return Result<std::optional<BBox3>>::Success(std::nullopt);
        }
        return Result<std::optional<BBox3>>::Success(BBox3(rawBounds));
    }

    Result<uint64_t> GetSourceRevision() const {
        if (!api_ || !api_->get_mesh_cache_source_revision ||
            handle_ == CLAY_INVALID_HANDLE) {
            return Result<uint64_t>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshCacheBinding.");
        }
        uint64_t rev = 0u;
        const ClayStatus st = api_->get_mesh_cache_source_revision(handle_, &rev);
        if (st != CLAY_OK) {
            return Result<uint64_t>::Fail(
                st, "Failed to query mesh cache source revision.");
        }
        return Result<uint64_t>::Success(rev);
    }

private:
    const ClayAssetsApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClayMeshCacheBindingHandle handle_ = CLAY_INVALID_HANDLE;
    MeshCacheBindingInfo info_{};
};

/** Client wrapping ClayAssetsApi ("clay.assets"). */
class Assets {
public:
    Assets() noexcept = default;
    explicit Assets(const HostContext& host) noexcept
        : owner_(host.Owner()),
          api_(host.QueryInterface<ClayAssetsApi>(CLAY_IFACE_ASSETS)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayAssetsApi* Raw() const noexcept { return api_; }

    Result<std::string> ResolveAssetPath(ClayCommandContext* ctx,
                                         const char* inputPathUtf8,
                                         bool makeProjectRelative = false) const {
        if (!api_ || !api_->resolve_asset_path) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.assets.");
        }
        StringByteWriter writer;
        ErrorScope err;
        const ClayStatus st = api_->resolve_asset_path(
            ctx, inputPathUtf8, makeProjectRelative ? CLAY_TRUE : CLAY_FALSE,
            writer.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Failed to resolve asset path.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<std::string> GetProjectRoot(ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->get_project_root) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.assets.");
        }
        StringByteWriter writer;
        const ClayStatus st = api_->get_project_root(ctx, writer.Raw());
        if (st != CLAY_OK) {
            return Result<std::string>::Fail(st, "Failed to query project root.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<std::string> GetStageDirectory(ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->get_stage_directory) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.assets.");
        }
        StringByteWriter writer;
        const ClayStatus st = api_->get_stage_directory(ctx, writer.Raw());
        if (st != CLAY_OK) {
            return Result<std::string>::Fail(st, "Failed to query stage directory.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<std::string> ImportUsdSubstage(
        ClayCommandContext* ctx,
        const char* usdFilePath,
        const UsdSubstageImportOptions& options = {}) const {
        if (!api_ || !api_->import_usd_substage) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.assets.");
        }
        ClayUsdSubstageImportOptions raw{};
        raw.struct_size = sizeof(ClayUsdSubstageImportOptions);
        raw.auto_match_stage_space = options.autoMatchStageSpace ? CLAY_TRUE : CLAY_FALSE;
        raw.has_hoist_single_source_root =
            options.hoistSingleSourceRoot.has_value() ? CLAY_TRUE : CLAY_FALSE;
        raw.hoist_single_source_root =
            options.hoistSingleSourceRoot.value_or(false) ? CLAY_TRUE : CLAY_FALSE;
        raw.strip_rig_and_skin = options.stripRigAndSkin ? CLAY_TRUE : CLAY_FALSE;
        raw.parent_path = options.parentPath.empty() ? nullptr : options.parentPath.c_str();
        raw.root_name = options.rootName.empty() ? nullptr : options.rootName.c_str();
        raw.source_subtree_path =
            options.sourceSubtreePath.empty() ? nullptr : options.sourceSubtreePath.c_str();

        StringByteWriter rootWriter;
        ErrorScope err;
        const ClayStatus st = api_->import_usd_substage(
            ctx, usdFilePath, &raw, rootWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Failed to import USD substage.");
        }
        return Result<std::string>::Success(rootWriter.Take());
    }

    Result<void> ExportUsdSubstage(
        ClayCommandContext* ctx,
        const char* usdFilePath,
        const UsdSubstageExportOptions& options = {}) const {
        if (!api_ || !api_->export_usd_substage) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.assets.");
        }
        ClayUsdSubstageExportOptions raw{};
        raw.struct_size = sizeof(ClayUsdSubstageExportOptions);
        raw.flatten = options.flatten ? CLAY_TRUE : CLAY_FALSE;
        raw.export_binary_usdc = options.exportBinaryUsdc ? CLAY_TRUE : CLAY_FALSE;
        raw.include_materials = options.includeMaterials ? CLAY_TRUE : CLAY_FALSE;
        raw.source_root_path =
            options.sourceRootPath.empty() ? nullptr : options.sourceRootPath.c_str();

        ErrorScope err;
        const ClayStatus st = api_->export_usd_substage(ctx, usdFilePath, &raw, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to export USD substage.");
        }
        return Result<void>::Success();
    }

    Result<void> RegisterMeshCacheManager() const {
        if (!api_ || !api_->register_mesh_cache_manager || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.assets.");
        }
        ErrorScope err;
        const ClayStatus st = api_->register_mesh_cache_manager(owner_, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register mesh cache manager.");
        }
        return Result<void>::Success();
    }

    Result<MeshCacheBinding> AcquireMeshCacheBinding(const char* meshPrimPath) const {
        if (!api_ || !api_->acquire_mesh_cache_binding || !owner_) {
            return Result<MeshCacheBinding>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.assets.");
        }
        ClayMeshCacheBindingHandle handle = CLAY_INVALID_HANDLE;
        ClayMeshCacheBindingInfo rawInfo{};
        rawInfo.struct_size = sizeof(ClayMeshCacheBindingInfo);
        ErrorScope err;
        const ClayStatus st = api_->acquire_mesh_cache_binding(
            owner_, meshPrimPath, &handle, &rawInfo, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<MeshCacheBinding>(
                st, "Failed to acquire mesh cache binding.");
        }
        return Result<MeshCacheBinding>::Success(MeshCacheBinding(
            api_, owner_, handle, MeshCacheBindingInfo::FromRaw(rawInfo)));
    }

private:
    ClayOwnerToken owner_ = nullptr;
    const ClayAssetsApi* api_ = nullptr;
};

} // namespace clay::ext
