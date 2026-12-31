/**
 * @file clay_ext/render_primitives.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.render_primitives" (Host ABI 1.0).
 *
 * Pure C++20 over clay_abi/clay_render_primitives.h with zero OpenUSD or Vulkan
 * headers. Verifies exact binary 'VOL8' sparse volume layouts at compile time,
 * tracks all upserted primitive handles, and removes them automatically on
 * destruction or Clear().
 */
#pragma once

#include "clay_abi/clay_render_primitives.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/gpu_compute.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

static_assert(sizeof(ClaySparseBrickDesc) == 32,
              "ClaySparseBrickDesc must match ClayRay GPUSparseBrickDesc (32 bytes).");
static_assert(sizeof(ClaySparseVolumeHeader) == 80,
              "ClaySparseVolumeHeader must match ClayRay GPUSparseVolumeHeader (80 bytes).");

/** Movable RAII client/registry for procedural render primitives. */
class RenderPrimitives {
public:
    RenderPrimitives() = default;

    RenderPrimitives(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit RenderPrimitives(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~RenderPrimitives() { Clear(); }

    RenderPrimitives(const RenderPrimitives&) = delete;
    RenderPrimitives& operator=(const RenderPrimitives&) = delete;

    RenderPrimitives(RenderPrimitives&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          strands_(std::move(other.strands_)),
          particles_(std::move(other.particles_)),
          instanceBatches_(std::move(other.instanceBatches_)),
          volumes_(std::move(other.volumes_)) {}

    RenderPrimitives& operator=(RenderPrimitives&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            strands_ = std::move(other.strands_);
            particles_ = std::move(other.particles_);
            instanceBatches_ = std::move(other.instanceBatches_);
            volumes_ = std::move(other.volumes_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayRenderPrimitivesApi) &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayRenderPrimitivesApi* RawApi() const noexcept { return api_; }

    static constexpr ClayMat4 IdentityMat4() noexcept {
        return Mat4::Identity();
    }

    static constexpr ClaySparseVolumeHeader MakeSparseVolumeHeader() noexcept {
        ClaySparseVolumeHeader hdr{};
        hdr.magic = CLAY_SPARSE_VOLUME_MAGIC;
        hdr.version = CLAY_SPARSE_VOLUME_VERSION;
        return hdr;
    }

    bool UpsertStrands(ClayRenderPrimitiveHandle& handle,
                       const ClayRenderStrandDesc& desc,
                       std::string& error) {
        if (!Valid() || !api_->upsert_strands) {
            error = "Host does not provide clay.render_primitives.";
            return false;
        }
        ClayRenderStrandDesc copy = desc;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayRenderStrandDesc);
        }
        ErrorScope err;
        const ClayStatus status = api_->upsert_strands(owner_, &handle, &copy, err.Raw());
        if (status != CLAY_OK) {
            err.AssignTo(error, "upsert_strands failed.");
            return false;
        }
        TrackHandle(strands_, handle);
        return true;
    }

    bool UpsertStrands(const HostContext& host,
                       ClayRenderPrimitiveHandle& handle,
                       const ClayRenderStrandDesc& desc,
                       std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return UpsertStrands(handle, desc, error);
    }

    bool RemoveStrands(ClayRenderPrimitiveHandle handle) noexcept {
        if (!Valid() || !api_->remove_strands || handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        UntrackHandle(strands_, handle);
        return api_->remove_strands(owner_, handle) == CLAY_OK;
    }

    bool UpsertParticles(ClayRenderPrimitiveHandle& handle,
                         const ClayRenderParticleDesc& desc,
                         std::string& error) {
        if (!Valid() || !api_->upsert_particles) {
            error = "Host does not provide clay.render_primitives.";
            return false;
        }
        ClayRenderParticleDesc copy = desc;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayRenderParticleDesc);
        }
        ErrorScope err;
        const ClayStatus status = api_->upsert_particles(owner_, &handle, &copy, err.Raw());
        if (status != CLAY_OK) {
            err.AssignTo(error, "upsert_particles failed.");
            return false;
        }
        TrackHandle(particles_, handle);
        return true;
    }

    bool UpsertParticles(const HostContext& host,
                         ClayRenderPrimitiveHandle& handle,
                         const ClayRenderParticleDesc& desc,
                         std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return UpsertParticles(handle, desc, error);
    }

    bool RemoveParticles(ClayRenderPrimitiveHandle handle) noexcept {
        if (!Valid() || !api_->remove_particles || handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        UntrackHandle(particles_, handle);
        return api_->remove_particles(owner_, handle) == CLAY_OK;
    }

    bool UpsertInstanceBatch(ClayRenderPrimitiveHandle& handle,
                             const ClayRenderInstanceBatchDesc& desc,
                             std::string& error) {
        if (!Valid() || !api_->upsert_instance_batch) {
            error = "Host does not provide clay.render_primitives.";
            return false;
        }
        ClayRenderInstanceBatchDesc copy = desc;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayRenderInstanceBatchDesc);
        }
        ErrorScope err;
        const ClayStatus status = api_->upsert_instance_batch(owner_, &handle, &copy, err.Raw());
        if (status != CLAY_OK) {
            err.AssignTo(error, "upsert_instance_batch failed.");
            return false;
        }
        TrackHandle(instanceBatches_, handle);
        return true;
    }

    bool UpsertInstanceBatch(const HostContext& host,
                             ClayRenderPrimitiveHandle& handle,
                             const ClayRenderInstanceBatchDesc& desc,
                             std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return UpsertInstanceBatch(handle, desc, error);
    }

    bool RemoveInstanceBatch(ClayRenderPrimitiveHandle handle) noexcept {
        if (!Valid() || !api_->remove_instance_batch || handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        UntrackHandle(instanceBatches_, handle);
        return api_->remove_instance_batch(owner_, handle) == CLAY_OK;
    }

    bool UpsertVolume(ClayRenderPrimitiveHandle& handle,
                      const ClayRenderVolumeDesc& desc,
                      std::string& error) {
        if (!Valid() || !api_->upsert_volume) {
            error = "Host does not provide clay.render_primitives.";
            return false;
        }
        ClayRenderVolumeDesc copy = desc;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayRenderVolumeDesc);
        }
        ErrorScope err;
        const ClayStatus status = api_->upsert_volume(owner_, &handle, &copy, err.Raw());
        if (status != CLAY_OK) {
            err.AssignTo(error, "upsert_volume failed.");
            return false;
        }
        TrackHandle(volumes_, handle);
        return true;
    }

    bool UpsertVolume(const HostContext& host,
                      ClayRenderPrimitiveHandle& handle,
                      const ClayRenderVolumeDesc& desc,
                      std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return UpsertVolume(handle, desc, error);
    }

    bool RemoveVolume(ClayRenderPrimitiveHandle handle) noexcept {
        if (!Valid() || !api_->remove_volume || handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        UntrackHandle(volumes_, handle);
        return api_->remove_volume(owner_, handle) == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->remove_volume) {
                for (auto it = volumes_.rbegin(); it != volumes_.rend(); ++it) {
                    (void)api_->remove_volume(owner_, *it);
                }
            }
            if (api_->remove_instance_batch) {
                for (auto it = instanceBatches_.rbegin(); it != instanceBatches_.rend(); ++it) {
                    (void)api_->remove_instance_batch(owner_, *it);
                }
            }
            if (api_->remove_particles) {
                for (auto it = particles_.rbegin(); it != particles_.rend(); ++it) {
                    (void)api_->remove_particles(owner_, *it);
                }
            }
            if (api_->remove_strands) {
                for (auto it = strands_.rbegin(); it != strands_.rend(); ++it) {
                    (void)api_->remove_strands(owner_, *it);
                }
            }
        }
        volumes_.clear();
        instanceBatches_.clear();
        particles_.clear();
        strands_.clear();
    }

private:
    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayRenderPrimitivesApi*>(
                host->query_interface(
                    host,
                    CLAY_IFACE_RENDER_PRIMITIVES,
                    CLAY_ABI_VERSION));
        }
    }

    static void TrackHandle(std::vector<ClayRenderPrimitiveHandle>& list,
                            ClayRenderPrimitiveHandle handle) {
        if (handle == CLAY_INVALID_HANDLE) {
            return;
        }
        if (std::find(list.begin(), list.end(), handle) == list.end()) {
            list.push_back(handle);
        }
    }

    static void UntrackHandle(std::vector<ClayRenderPrimitiveHandle>& list,
                              ClayRenderPrimitiveHandle handle) noexcept {
        list.erase(std::remove(list.begin(), list.end(), handle), list.end());
    }

    const ClayRenderPrimitivesApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<ClayRenderPrimitiveHandle> strands_;
    std::vector<ClayRenderPrimitiveHandle> particles_;
    std::vector<ClayRenderPrimitiveHandle> instanceBatches_;
    std::vector<ClayRenderPrimitiveHandle> volumes_;
};

using RenderPrimitivesRegistry = RenderPrimitives;

/** Split 'VOL8' sparse 8x8x8 brick volume payload matching ClayRenderVolumeDesc. */
struct SparseVolumeData {
    std::vector<uint8_t> headerAndTables;
    std::vector<float> brickPool;
    uint32_t activeBrickCount = 0u;
    float globalMinDensity = 0.0f;
    float globalMaxDensity = 0.0f;
    Mat4 indexToWorld = Mat4::Identity();
    Mat4 worldToIndex = Mat4::Identity();
    BBox3 localBounds{};

    /** Packs [headerAndTables][brickPool bytes] into a single contiguous 'VOL8' buffer. */
    std::vector<uint8_t> PackVol8Bytes() const {
        const size_t poolBytes = brickPool.size() * sizeof(float);
        std::vector<uint8_t> packed(headerAndTables.size() + poolBytes, 0u);
        if (!headerAndTables.empty()) {
            std::memcpy(packed.data(), headerAndTables.data(), headerAndTables.size());
        }
        if (poolBytes > 0u) {
            std::memcpy(packed.data() + headerAndTables.size(), brickPool.data(), poolBytes);
        }
        return packed;
    }
};

/** Optional reusable GPU buffer pair avoiding per-frame allocations during animated volume updates. */
struct SparseVolumeGpuCache {
    GpuBuffer headerBuf;
    GpuBuffer poolBuf;
    uint64_t headerCapacity = 0u;
    uint64_t poolCapacity = 0u;

    void Reset() noexcept {
        headerBuf.Reset();
        poolBuf.Reset();
        headerCapacity = 0u;
        poolCapacity = 0u;
    }
};

/**
 * Header-only 2-level 'VOL8' 8x8x8 sparse brick volume builder.
 *
 * Lazily allocates 8^3 voxel bricks on non-zero SetVoxel() writes, builds the
 * spec-compliant 80-byte ClaySparseVolumeHeader + 4^3 super-grid + brick index
 * table + 32-byte ClaySparseBrickDesc[] + packed FP32 voxel pool, and uploads
 * via zero-copy GPU buffers when Vulkan compute is available (with automatic
 * deterministic CPU host fallback in headless environments).
 */
class SparseVolumeBuilder {
public:
    static constexpr uint32_t kBrickDim = CLAY_SPARSE_VOLUME_BRICK_DIM;
    static constexpr uint32_t kBrickVoxels = CLAY_SPARSE_VOLUME_BRICK_VOXELS;
    static constexpr uint32_t kSuperDim = 4u;
    static constexpr uint32_t kSuperSlabSize = kSuperDim * kSuperDim * kSuperDim;

    SparseVolumeBuilder& Init(uint32_t dimX,
                              uint32_t dimY,
                              uint32_t dimZ,
                              float voxelSize,
                              Vec3 origin = Vec3::Zero()) {
        dimX_ = dimX;
        dimY_ = dimY;
        dimZ_ = dimZ;
        voxelSize_ = (voxelSize > 0.0f && std::isfinite(voxelSize)) ? voxelSize : 1.0f;
        origin_ = origin;

        brickDimX_ = (dimX_ + kBrickDim - 1u) / kBrickDim;
        brickDimY_ = (dimY_ + kBrickDim - 1u) / kBrickDim;
        brickDimZ_ = (dimZ_ + kBrickDim - 1u) / kBrickDim;

        const size_t totalBricks =
            static_cast<size_t>(brickDimX_) * brickDimY_ * brickDimZ_;
        brickLookup_.assign(totalBricks, CLAY_INVALID_INDEX);
        brickCoords_.clear();
        voxelPool_.clear();

        indexToWorld_ = Mat4::Translation(origin_) * Mat4::Scale(Vec3(voxelSize_));
        worldToIndex_ = indexToWorld_.Inverse();
        localBounds_ = BBox3(
            Vec3::Zero(),
            Vec3(static_cast<float>(dimX_),
                 static_cast<float>(dimY_),
                 static_cast<float>(dimZ_)));
        return *this;
    }

    SparseVolumeBuilder& SetThreshold(float threshold) noexcept {
        threshold_ = (threshold >= 0.0f && std::isfinite(threshold)) ? threshold : 0.0f;
        return *this;
    }

    /** Writes a single voxel, lazily allocating its 8x8x8 brick only when |value| > threshold. */
    SparseVolumeBuilder& SetVoxel(uint32_t x, uint32_t y, uint32_t z, float value) {
        if (x >= dimX_ || y >= dimY_ || z >= dimZ_ || !std::isfinite(value)) {
            return *this;
        }
        const uint32_t bx = x >> 3u;
        const uint32_t by = y >> 3u;
        const uint32_t bz = z >> 3u;
        const size_t flatBrick =
            (static_cast<size_t>(bz) * brickDimY_ + by) * brickDimX_ + bx;
        if (flatBrick >= brickLookup_.size()) {
            return *this;
        }

        uint32_t slot = brickLookup_[flatBrick];
        if (slot == CLAY_INVALID_INDEX) {
            if (std::fabs(value) <= threshold_) {
                return *this;
            }
            if (brickCoords_.size() >= CLAY_SPARSE_VOLUME_MAX_BRICKS) {
                return *this;
            }
            slot = static_cast<uint32_t>(brickCoords_.size());
            brickLookup_[flatBrick] = slot;
            brickCoords_.push_back({bx, by, bz});
            voxelPool_.resize(voxelPool_.size() + kBrickVoxels, 0.0f);
        }

        const uint32_t lx = x & 7u;
        const uint32_t ly = y & 7u;
        const uint32_t lz = z & 7u;
        const size_t localIdx =
            static_cast<size_t>(lz) * 64u + static_cast<size_t>(ly) * 8u + lx;
        voxelPool_[static_cast<size_t>(slot) * kBrickVoxels + localIdx] = value;
        return *this;
    }

    /**
     * Populates the sparse volume from a dense X-fastest float grid
     * indexed as `values[(z * dimY + y) * dimX + x]`.
     */
    SparseVolumeBuilder& FromDenseGrid(const float* values,
                                       uint32_t dimX,
                                       uint32_t dimY,
                                       uint32_t dimZ,
                                       float voxelSize,
                                       Vec3 origin = Vec3::Zero(),
                                       float threshold = 1e-5f) {
        SetThreshold(threshold);
        Init(dimX, dimY, dimZ, voxelSize, origin);
        if (!values) {
            return *this;
        }
        for (uint32_t z = 0u; z < dimZ; ++z) {
            const size_t zOff = static_cast<size_t>(z) * dimY * dimX;
            for (uint32_t y = 0u; y < dimY; ++y) {
                const size_t zyOff = zOff + static_cast<size_t>(y) * dimX;
                for (uint32_t x = 0u; x < dimX; ++x) {
                    const float v = values[zyOff + x];
                    if (std::isfinite(v) && std::fabs(v) > threshold_) {
                        SetVoxel(x, y, z, v);
                    }
                }
            }
        }
        return *this;
    }

    SparseVolumeBuilder& SetWorldBounds(const BBox3& worldBounds) {
        return SetWorldBounds(worldBounds.min, worldBounds.max);
    }

    SparseVolumeBuilder& SetWorldBounds(Vec3 worldMin, Vec3 worldMax) {
        const Vec3 span = worldMax - worldMin;
        const Vec3 scale{
            (dimX_ > 0u && std::fabs(span.x) > 1e-8f) ? (span.x / static_cast<float>(dimX_)) : voxelSize_,
            (dimY_ > 0u && std::fabs(span.y) > 1e-8f) ? (span.y / static_cast<float>(dimY_)) : voxelSize_,
            (dimZ_ > 0u && std::fabs(span.z) > 1e-8f) ? (span.z / static_cast<float>(dimZ_)) : voxelSize_
        };
        origin_ = worldMin;
        indexToWorld_ = Mat4::Translation(worldMin) * Mat4::Scale(scale);
        worldToIndex_ = indexToWorld_.Inverse();
        return *this;
    }

    SparseVolumeBuilder& SetDensityScale(float densityScale) noexcept {
        densityScale_ = (std::isfinite(densityScale) && densityScale >= 0.0f) ? densityScale : 1.0f;
        return *this;
    }

    SparseVolumeBuilder& SetScatterAlbedo(Vec3 albedo) noexcept {
        scatterAlbedo_ = albedo;
        return *this;
    }

    SparseVolumeBuilder& SetAnisotropy(float anisotropyG) noexcept {
        anisotropyG_ = Clamp(anisotropyG, -0.999f, 0.999f);
        return *this;
    }

    SparseVolumeBuilder& SetEmissionScale(float emissionScale) noexcept {
        emissionScale_ = (std::isfinite(emissionScale) && emissionScale >= 0.0f) ? emissionScale : 0.0f;
        return *this;
    }

    SparseVolumeBuilder& SetCastShadows(bool castShadows) noexcept {
        castShadows_ = castShadows;
        return *this;
    }

    SparseVolumeBuilder& SetOwnerPrimPath(std::string ownerPrimPath) {
        ownerPrimPath_ = std::move(ownerPrimPath);
        return *this;
    }

    SparseVolumeBuilder& SetMaterialPrimPath(std::string materialPrimPath) {
        materialPrimPath_ = std::move(materialPrimPath);
        return *this;
    }

    SparseVolumeBuilder& SetCustomVolumeShaderId(std::string shaderId) {
        customVolumeShaderId_ = std::move(shaderId);
        return *this;
    }

    uint32_t DimX() const noexcept { return dimX_; }
    uint32_t DimY() const noexcept { return dimY_; }
    uint32_t DimZ() const noexcept { return dimZ_; }
    uint32_t AllocatedBrickCount() const noexcept {
        return static_cast<uint32_t>(brickCoords_.size());
    }

    /** Builds the split 'VOL8' header/table byte buffer and packed FP32 brick pool. */
    SparseVolumeData Build() const {
        SparseVolumeData out;
        out.indexToWorld = indexToWorld_;
        out.worldToIndex = worldToIndex_;
        out.localBounds = localBounds_;

        const uint32_t superDimX = (brickDimX_ + kSuperDim - 1u) / kSuperDim;
        const uint32_t superDimY = (brickDimY_ + kSuperDim - 1u) / kSuperDim;
        const uint32_t superDimZ = (brickDimZ_ + kSuperDim - 1u) / kSuperDim;
        const size_t superCount =
            static_cast<size_t>(superDimX) * superDimY * superDimZ;

        std::vector<uint32_t> superTable(superCount, CLAY_INVALID_INDEX);
        std::vector<uint32_t> brickTable;
        std::vector<ClaySparseBrickDesc> brickDescs;
        brickDescs.reserve(brickCoords_.size());
        out.brickPool.reserve(brickCoords_.size() * kBrickVoxels);

        float globalMin = (std::numeric_limits<float>::max)();
        float globalMax = 0.0f;

        for (uint32_t bz = 0u; bz < brickDimZ_; ++bz) {
            for (uint32_t by = 0u; by < brickDimY_; ++by) {
                for (uint32_t bx = 0u; bx < brickDimX_; ++bx) {
                    const size_t flatBrick =
                        (static_cast<size_t>(bz) * brickDimY_ + by) * brickDimX_ + bx;
                    if (flatBrick >= brickLookup_.size()) {
                        continue;
                    }
                    const uint32_t slot = brickLookup_[flatBrick];
                    if (slot == CLAY_INVALID_INDEX) {
                        continue;
                    }

                    const float* srcVoxels =
                        voxelPool_.data() + static_cast<size_t>(slot) * kBrickVoxels;
                    float brickMin = (std::numeric_limits<float>::max)();
                    float brickMax = 0.0f;
                    float brickAbsMax = 0.0f;
                    for (uint32_t i = 0u; i < kBrickVoxels; ++i) {
                        const float v = srcVoxels[i];
                        brickMin = (std::min)(brickMin, v);
                        brickMax = (std::max)(brickMax, v);
                        brickAbsMax = (std::max)(brickAbsMax, std::fabs(v));
                    }
                    if (brickAbsMax <= threshold_) {
                        continue;
                    }

                    const uint32_t activeIdx = static_cast<uint32_t>(brickDescs.size());
                    const uint32_t voxelOffset = activeIdx * kBrickVoxels;
                    out.brickPool.insert(out.brickPool.end(), srcVoxels, srcVoxels + kBrickVoxels);

                    const uint32_t sx = bx >> 2u;
                    const uint32_t sy = by >> 2u;
                    const uint32_t sz = bz >> 2u;
                    const size_t superLinear =
                        (static_cast<size_t>(sz) * superDimY + sy) * superDimX + sx;
                    uint32_t superBase = superTable[superLinear];
                    if (superBase == CLAY_INVALID_INDEX) {
                        superBase = static_cast<uint32_t>(brickTable.size());
                        superTable[superLinear] = superBase;
                        brickTable.insert(brickTable.end(), kSuperSlabSize, CLAY_INVALID_INDEX);
                    }
                    const uint32_t localSlot =
                        ((bz & 3u) * kSuperDim + (by & 3u)) * kSuperDim + (bx & 3u);
                    brickTable[static_cast<size_t>(superBase) + localSlot] = activeIdx;

                    ClaySparseBrickDesc bdesc{};
                    bdesc.brick_coord[0] = static_cast<int32_t>(bx);
                    bdesc.brick_coord[1] = static_cast<int32_t>(by);
                    bdesc.brick_coord[2] = static_cast<int32_t>(bz);
                    bdesc.voxel_offset = voxelOffset;
                    bdesc.min_density = brickMin;
                    bdesc.max_density = brickMax;
                    bdesc.max_emission = 0.0f;
                    bdesc.flags = CLAY_SPARSE_BRICK_FLAG_ACTIVE;
                    brickDescs.push_back(bdesc);

                    globalMin = (std::min)(globalMin, brickMin);
                    globalMax = (std::max)(globalMax, brickMax);
                }
            }
        }

        if (brickDescs.empty()) {
            globalMin = 0.0f;
            globalMax = 0.0f;
        }

        const uint32_t superTableOffset = static_cast<uint32_t>(sizeof(ClaySparseVolumeHeader));
        const uint32_t brickTableOffset =
            superTableOffset + static_cast<uint32_t>(superTable.size() * sizeof(uint32_t));
        const uint32_t brickDescsOffset =
            brickTableOffset + static_cast<uint32_t>(brickTable.size() * sizeof(uint32_t));
        const size_t totalHeaderBytes =
            static_cast<size_t>(brickDescsOffset) + brickDescs.size() * sizeof(ClaySparseBrickDesc);

        ClaySparseVolumeHeader hdr = RenderPrimitives::MakeSparseVolumeHeader();
        hdr.flags = 0u;
        hdr.active_brick_count = static_cast<uint32_t>(brickDescs.size());
        hdr.brick_grid_dims[0] = brickDimX_;
        hdr.brick_grid_dims[1] = brickDimY_;
        hdr.brick_grid_dims[2] = brickDimZ_;
        hdr.super_grid_dims[0] = superDimX;
        hdr.super_grid_dims[1] = superDimY;
        hdr.super_grid_dims[2] = superDimZ;
        hdr.super_table_offset = superTable.empty() ? 0u : superTableOffset;
        hdr.brick_table_offset = brickTableOffset;
        hdr.brick_descs_offset = brickDescsOffset;
        hdr.min_brick_coord[0] = 0;
        hdr.min_brick_coord[1] = 0;
        hdr.min_brick_coord[2] = 0;
        hdr.global_min_density = globalMin;
        hdr.global_max_density = globalMax;

        out.headerAndTables.assign(totalHeaderBytes, 0u);
        std::memcpy(out.headerAndTables.data(), &hdr, sizeof(hdr));
        if (!superTable.empty()) {
            std::memcpy(out.headerAndTables.data() + superTableOffset,
                        superTable.data(),
                        superTable.size() * sizeof(uint32_t));
        }
        if (!brickTable.empty()) {
            std::memcpy(out.headerAndTables.data() + brickTableOffset,
                        brickTable.data(),
                        brickTable.size() * sizeof(uint32_t));
        }
        if (!brickDescs.empty()) {
            std::memcpy(out.headerAndTables.data() + brickDescsOffset,
                        brickDescs.data(),
                        brickDescs.size() * sizeof(ClaySparseBrickDesc));
        }

        out.activeBrickCount = hdr.active_brick_count;
        out.globalMinDensity = hdr.global_min_density;
        out.globalMaxDensity = hdr.global_max_density;
        return out;
    }

    /** Returns a single packed 'VOL8' byte buffer: 80B header + super-grid + brick table + brick descs + brick floats. */
    std::vector<uint8_t> BuildVol8Bytes() const {
        return Build().PackVol8Bytes();
    }

    /** Populates a ClayRenderVolumeDesc referencing either GPU buffers or CPU host fallback buffers. */
    ClayRenderVolumeDesc BuildDesc(const SparseVolumeData& data,
                                   ClayGpuBufferHandle gpuHeader = CLAY_INVALID_HANDLE,
                                   ClayGpuBufferHandle gpuPool = CLAY_INVALID_HANDLE,
                                   const char* ownerPrimPathOverride = nullptr) const noexcept {
        ClayRenderVolumeDesc desc{};
        desc.struct_size = sizeof(ClayRenderVolumeDesc);
        desc.owner_prim_path = ownerPrimPathOverride
                                   ? ownerPrimPathOverride
                                   : (ownerPrimPath_.empty() ? nullptr : ownerPrimPath_.c_str());
        desc.index_to_world = data.indexToWorld;
        desc.world_to_index = data.worldToIndex;
        desc.layout = CLAY_RENDER_VOLUME_LAYOUT_SPARSE_BRICK_8X8X8;
        desc.cast_shadows = castShadows_ ? CLAY_TRUE : CLAY_FALSE;
        desc.material_prim_path =
            materialPrimPath_.empty() ? nullptr : materialPrimPath_.c_str();
        desc.custom_volume_shader_id =
            customVolumeShaderId_.empty() ? nullptr : customVolumeShaderId_.c_str();
        desc.scatter_albedo = scatterAlbedo_;
        desc.density_scale = densityScale_;
        desc.anisotropy_g = anisotropyG_;
        desc.emission_scale = emissionScale_;
        desc.majorant_density =
            (std::max)(0.01f, data.globalMaxDensity * densityScale_);
        desc.local_bounds = data.localBounds;

        if (gpuHeader != CLAY_INVALID_HANDLE && gpuPool != CLAY_INVALID_HANDLE) {
            desc.sparse_header_buf = gpuHeader;
            desc.sparse_brick_pool = gpuPool;
        } else {
            desc.host_sparse_header_bytes =
                data.headerAndTables.empty() ? nullptr : data.headerAndTables.data();
            desc.host_sparse_header_size_bytes =
                static_cast<uint64_t>(data.headerAndTables.size());
            desc.host_sparse_brick_pool_bytes =
                data.brickPool.empty() ? nullptr : data.brickPool.data();
            desc.host_sparse_brick_pool_size_bytes =
                static_cast<uint64_t>(data.brickPool.size() * sizeof(float));
        }
        return desc;
    }

    /**
     * Builds the 'VOL8' sparse volume and uploads it to `prims` using zero-copy GPU
     * buffers when Vulkan compute is ready, or falls back cleanly to CPU host bytes.
     *
     * Pass an existing `handleInOut` to update in place, or `CLAY_INVALID_HANDLE` to create.
     * Pass an optional `gpuCache` to reuse GPU buffers across timeline updates.
     */
    bool UploadToScene(const HostContext& host,
                       RenderPrimitives& prims,
                       ClayRenderPrimitiveHandle& handleInOut,
                       std::string_view fieldName = "density",
                       std::string* outError = nullptr,
                       SparseVolumeGpuCache* gpuCache = nullptr,
                       bool* outUsedGpu = nullptr,
                       uint32_t* outActiveBricks = nullptr) const {
        if (outUsedGpu) {
            *outUsedGpu = false;
        }
        if (outActiveBricks) {
            *outActiveBricks = 0u;
        }

        const SparseVolumeData data = Build();
        if (outActiveBricks) {
            *outActiveBricks = data.activeBrickCount;
        }
        if (data.activeBrickCount == 0u || data.brickPool.empty()) {
            if (outError) {
                *outError = "SparseVolumeBuilder has zero active bricks to upload.";
            }
            return false;
        }

        SparseVolumeGpuCache localCache;
        SparseVolumeGpuCache& cache = gpuCache ? *gpuCache : localCache;

        bool usedGpu = false;
        GpuCompute gpu(host);
        ClayGpuDeviceInfo devInfo{};
        if (gpu && gpu.GetDeviceInfo(devInfo)) {
            constexpr uint32_t kUsage =
                CLAY_GPU_BUFFER_USAGE_STORAGE | CLAY_GPU_BUFFER_USAGE_TRANSFER_DST;
            auto uploadBuf = [&](GpuBuffer& buf,
                                 uint64_t& capacity,
                                 const void* srcData,
                                 uint64_t byteSize) -> bool {
                std::string gpuErr;
                if (!buf || capacity < byteSize) {
                    buf = gpu.CreateBuffer(byteSize, kUsage, gpuErr);
                    if (!buf) {
                        capacity = 0u;
                        return false;
                    }
                    capacity = byteSize;
                }
                return buf.Upload(0u, srcData, byteSize, gpuErr);
            };

            const uint64_t hdrBytes = static_cast<uint64_t>(data.headerAndTables.size());
            const uint64_t poolBytes = static_cast<uint64_t>(data.brickPool.size() * sizeof(float));
            if (uploadBuf(cache.headerBuf, cache.headerCapacity, data.headerAndTables.data(), hdrBytes) &&
                uploadBuf(cache.poolBuf, cache.poolCapacity, data.brickPool.data(), poolBytes)) {
                usedGpu = true;
            } else {
                cache.Reset();
            }
        }

        ClayRenderVolumeDesc desc = BuildDesc(
            data,
            usedGpu ? cache.headerBuf.Handle() : CLAY_INVALID_HANDLE,
            usedGpu ? cache.poolBuf.Handle() : CLAY_INVALID_HANDLE);

        const std::string fieldNameStr(fieldName);
        ClayRenderVolumeFieldDesc fieldDesc{};
        if (!fieldNameStr.empty() && fieldNameStr != "density") {
            fieldDesc.struct_size = sizeof(ClayRenderVolumeFieldDesc);
            fieldDesc.field_name = fieldNameStr.c_str();
            if (usedGpu) {
                fieldDesc.sparse_header_buf = cache.headerBuf.Handle();
                fieldDesc.sparse_brick_pool = cache.poolBuf.Handle();
            } else {
                fieldDesc.host_sparse_header_bytes = data.headerAndTables.data();
                fieldDesc.host_sparse_header_size_bytes =
                    static_cast<uint64_t>(data.headerAndTables.size());
                fieldDesc.host_sparse_brick_pool_bytes = data.brickPool.data();
                fieldDesc.host_sparse_brick_pool_size_bytes =
                    static_cast<uint64_t>(data.brickPool.size() * sizeof(float));
            }
            if (fieldNameStr == "temperature") {
                desc.temperature_field = &fieldDesc;
            } else if (fieldNameStr == "velocity") {
                desc.velocity_field = &fieldDesc;
            } else if (fieldNameStr == "albedo") {
                desc.albedo_field = &fieldDesc;
            } else {
                desc.density_field = &fieldDesc;
            }
        }

        std::string upsertErr;
        if (!prims.UpsertVolume(host, handleInOut, desc, upsertErr)) {
            if (outError) {
                *outError = std::move(upsertErr);
            }
            return false;
        }
        if (outUsedGpu) {
            *outUsedGpu = usedGpu;
        }
        return true;
    }

private:
    uint32_t dimX_ = 0u;
    uint32_t dimY_ = 0u;
    uint32_t dimZ_ = 0u;
    uint32_t brickDimX_ = 0u;
    uint32_t brickDimY_ = 0u;
    uint32_t brickDimZ_ = 0u;
    float voxelSize_ = 1.0f;
    float threshold_ = 1e-5f;
    Vec3 origin_ = Vec3::Zero();
    Mat4 indexToWorld_ = Mat4::Identity();
    Mat4 worldToIndex_ = Mat4::Identity();
    BBox3 localBounds_{};

    Vec3 scatterAlbedo_{0.88f, 0.90f, 0.95f};
    float densityScale_ = 1.0f;
    float anisotropyG_ = 0.0f;
    float emissionScale_ = 0.0f;
    bool castShadows_ = true;
    std::string ownerPrimPath_;
    std::string materialPrimPath_;
    std::string customVolumeShaderId_;

    std::vector<uint32_t> brickLookup_;
    std::vector<std::array<uint32_t, 3u>> brickCoords_;
    std::vector<float> voxelPool_;
};

} // namespace clay::ext
