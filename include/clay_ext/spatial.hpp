/**
 * @file clay_ext/spatial.hpp
 * @brief C++20 RAII wrapper over clay_abi/clay_spatial.h
 *        ("clay.spatial", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_spatial.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct SpatialHit {
    bool hit = false;
    uint32_t primIndex = 0u;
    uint32_t faceId = CLAY_INVALID_INDEX;
    int32_t faceIndex = -1;
    int32_t triangleIndex = -1;
    float distance = 0.0f;
    Vec3 point{};
    Vec3 normal{};
    Vec3 barycentric{};

    static SpatialHit FromRaw(const ClaySpatialHit& raw) noexcept {
        return SpatialHit{
            raw.hit != CLAY_FALSE,
            raw.prim_index,
            raw.face_id,
            raw.face_index,
            raw.triangle_index,
            raw.distance,
            Vec3(raw.point),
            Vec3(raw.normal),
            Vec3(raw.barycentric)
        };
    }
};

struct GeodesicField {
    std::vector<uint32_t> vertexIds;
    std::vector<float> weights;
    std::vector<float> distances;
};

struct SymmetrySettings {
    bool enabled = false;
    ClaySymmetryAxis axis = CLAY_SYMMETRY_AXIS_X;
    ClaySymmetryTopologyMode topologyMode = CLAY_SYMMETRY_TOPO_SPATIAL;
    float tolerance = 1e-4f;
    Vec3 pivotWorld{};

    ClaySymmetrySettings ToRaw() const noexcept {
        ClaySymmetrySettings raw{};
        raw.struct_size = sizeof(ClaySymmetrySettings);
        raw.enabled = enabled ? CLAY_TRUE : CLAY_FALSE;
        raw.axis = static_cast<uint32_t>(axis);
        raw.topology_mode = static_cast<uint32_t>(topologyMode);
        raw.tolerance = tolerance;
        raw.pivot_world = pivotWorld;
        return raw;
    }

    static SymmetrySettings FromRaw(const ClaySymmetrySettings& raw) noexcept {
        return SymmetrySettings{
            raw.enabled != CLAY_FALSE,
            static_cast<ClaySymmetryAxis>(raw.axis),
            static_cast<ClaySymmetryTopologyMode>(raw.topology_mode),
            raw.tolerance,
            Vec3(raw.pivot_world)
        };
    }
};

/** Movable RAII handle owning an acquired multi-prim ClaySpatialBvhHandle. */
class SpatialBvh {
public:
    SpatialBvh() noexcept = default;
    SpatialBvh(const ClaySpatialApi* api,
               ClayOwnerToken owner,
               ClaySpatialBvhHandle handle) noexcept
        : api_(api), owner_(owner), handle_(handle) {}

    ~SpatialBvh() { Release(); }

    SpatialBvh(const SpatialBvh&) = delete;
    SpatialBvh& operator=(const SpatialBvh&) = delete;

    SpatialBvh(SpatialBvh&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    SpatialBvh& operator=(SpatialBvh&& other) noexcept {
        if (this != &other) {
            Release();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept { return handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClaySpatialBvhHandle Raw() const noexcept { return handle_; }

    void Release() noexcept {
        if (api_ && api_->release_bvh && handle_ != CLAY_INVALID_HANDLE) {
            api_->release_bvh(owner_, handle_);
        }
        handle_ = CLAY_INVALID_HANDLE;
        api_ = nullptr;
        owner_ = nullptr;
    }

    Result<SpatialHit> Raycast(
        const Ray& ray,
        float maxDistance = std::numeric_limits<float>::max()) const {
        if (!api_ || !api_->raycast || handle_ == CLAY_INVALID_HANDLE) {
            return Result<SpatialHit>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid SpatialBvh.");
        }
        ClaySpatialHit raw{};
        raw.struct_size = sizeof(ClaySpatialHit);
        const ClayStatus st = api_->raycast(handle_, ray, maxDistance, &raw);
        if (st != CLAY_OK) {
            return Result<SpatialHit>::Fail(st, "Spatial BVH raycast failed.");
        }
        return Result<SpatialHit>::Success(SpatialHit::FromRaw(raw));
    }

    Result<std::vector<SpatialHit>> RaycastBatch(
        std::span<const Ray> rays,
        float maxDistance = std::numeric_limits<float>::max()) const {
        if (!api_ || !api_->raycast_batch || handle_ == CLAY_INVALID_HANDLE) {
            return Result<std::vector<SpatialHit>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid SpatialBvh.");
        }
        std::vector<ClayRay3> rawRays;
        rawRays.reserve(rays.size());
        for (const Ray& r : rays) {
            rawRays.push_back(r);
        }
        std::vector<ClaySpatialHit> rawHits(rays.size());
        for (auto& h : rawHits) {
            h.struct_size = sizeof(ClaySpatialHit);
        }
        const ClayStatus st = api_->raycast_batch(
            handle_, rawRays.empty() ? nullptr : rawRays.data(),
            static_cast<uint64_t>(rawRays.size()), maxDistance,
            rawHits.empty() ? nullptr : rawHits.data());
        if (st != CLAY_OK) {
            return Result<std::vector<SpatialHit>>::Fail(
                st, "Spatial BVH batch raycast failed.");
        }
        std::vector<SpatialHit> out;
        out.reserve(rawHits.size());
        for (const auto& h : rawHits) {
            out.push_back(SpatialHit::FromRaw(h));
        }
        return Result<std::vector<SpatialHit>>::Success(std::move(out));
    }

    Result<SpatialHit> ClosestPoint(
        Vec3 queryPoint,
        float maxDistance = std::numeric_limits<float>::max()) const {
        if (!api_ || !api_->closest_point || handle_ == CLAY_INVALID_HANDLE) {
            return Result<SpatialHit>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid SpatialBvh.");
        }
        ClaySpatialHit raw{};
        raw.struct_size = sizeof(ClaySpatialHit);
        const ClayStatus st =
            api_->closest_point(handle_, queryPoint, maxDistance, &raw);
        if (st != CLAY_OK) {
            return Result<SpatialHit>::Fail(st, "Spatial BVH closest point failed.");
        }
        return Result<SpatialHit>::Success(SpatialHit::FromRaw(raw));
    }

    Result<std::vector<SpatialHit>> ClosestPointBatch(
        std::span<const Vec3> queryPoints,
        float maxDistance = std::numeric_limits<float>::max()) const {
        if (!api_ || !api_->closest_point_batch || handle_ == CLAY_INVALID_HANDLE) {
            return Result<std::vector<SpatialHit>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid SpatialBvh.");
        }
        std::vector<ClayVec3> rawPts;
        rawPts.reserve(queryPoints.size());
        for (const Vec3& p : queryPoints) {
            rawPts.push_back(p);
        }
        std::vector<ClaySpatialHit> rawHits(queryPoints.size());
        for (auto& h : rawHits) {
            h.struct_size = sizeof(ClaySpatialHit);
        }
        const ClayStatus st = api_->closest_point_batch(
            handle_, rawPts.empty() ? nullptr : rawPts.data(),
            static_cast<uint64_t>(rawPts.size()), maxDistance,
            rawHits.empty() ? nullptr : rawHits.data());
        if (st != CLAY_OK) {
            return Result<std::vector<SpatialHit>>::Fail(
                st, "Spatial BVH batch closest point failed.");
        }
        std::vector<SpatialHit> out;
        out.reserve(rawHits.size());
        for (const auto& h : rawHits) {
            out.push_back(SpatialHit::FromRaw(h));
        }
        return Result<std::vector<SpatialHit>>::Success(std::move(out));
    }

    Result<std::vector<SpatialHit>> SphereOverlap(Vec3 center, float radius) const {
        if (!api_ || !api_->sphere_overlap || handle_ == CLAY_INVALID_HANDLE) {
            return Result<std::vector<SpatialHit>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid SpatialBvh.");
        }
        std::vector<SpatialHit> out;
        auto visitor = [](void* ud,
                          const ClaySpatialHit* hits,
                          uint64_t count) -> ClayStatus {
            auto* dst = static_cast<std::vector<SpatialHit>*>(ud);
            dst->clear();
            dst->reserve(static_cast<size_t>(count));
            for (uint64_t i = 0; i < count; ++i) {
                dst->push_back(SpatialHit::FromRaw(hits[i]));
            }
            return CLAY_OK;
        };
        const ClayStatus st =
            api_->sphere_overlap(handle_, center, radius, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<std::vector<SpatialHit>>::Fail(
                st, "Spatial BVH sphere overlap failed.");
        }
        return Result<std::vector<SpatialHit>>::Success(std::move(out));
    }

private:
    const ClaySpatialApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClaySpatialBvhHandle handle_ = CLAY_INVALID_HANDLE;
};

/** Client wrapping ClaySpatialApi ("clay.spatial"). */
class Spatial {
public:
    Spatial() noexcept = default;
    explicit Spatial(const HostContext& host) noexcept
        : owner_(host.Owner()),
          api_(host.QueryInterface<ClaySpatialApi>(CLAY_IFACE_SPATIAL)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClaySpatialApi* Raw() const noexcept { return api_; }

    /* --- Multi-Prim BVH Assembly --- */

    Result<SpatialBvh> AcquireBvh(
        ClayCommandContext* ctx,
        const std::vector<std::string>& primPaths,
        ClaySpatialMeshSource meshSource = CLAY_SPATIAL_EVALUATED,
        bool worldSpace = true) const {
        if (!api_ || !api_->acquire_bvh || !owner_) {
            return Result<SpatialBvh>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        std::vector<const char*> ptrs;
        ptrs.reserve(primPaths.size());
        for (const std::string& p : primPaths) {
            ptrs.push_back(p.c_str());
        }
        ClaySpatialBvhDesc desc{};
        desc.struct_size = sizeof(ClaySpatialBvhDesc);
        desc.prim_paths = ptrs.empty() ? nullptr : ptrs.data();
        desc.prim_count = static_cast<uint32_t>(ptrs.size());
        desc.mesh_source = static_cast<uint32_t>(meshSource);
        desc.world_space = worldSpace ? CLAY_TRUE : CLAY_FALSE;

        ClaySpatialBvhHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        const ClayStatus st =
            api_->acquire_bvh(owner_, ctx, &desc, &handle, err.Raw());
        if (st != CLAY_OK || handle == CLAY_INVALID_HANDLE) {
            return err.FailResult<SpatialBvh>(st, "Failed to acquire spatial BVH.");
        }
        return Result<SpatialBvh>::Success(SpatialBvh(api_, owner_, handle));
    }

    Result<SpatialBvh> AcquireBvh(
        ClayCommandContext* ctx,
        const char* primPath,
        ClaySpatialMeshSource meshSource = CLAY_SPATIAL_EVALUATED,
        bool worldSpace = true) const {
        if (!primPath || !*primPath) {
            return Result<SpatialBvh>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Prim path must be non-empty.");
        }
        return AcquireBvh(ctx, std::vector<std::string>{primPath}, meshSource, worldSpace);
    }

    /* --- Geodesics & Surface Navigation --- */

    Result<GeodesicField> GeodesicDistances(ClayCommandContext* ctx,
                                            const char* primPath,
                                            std::span<const uint32_t> seedVertexIds,
                                            float maxDistance,
                                            bool smoothFalloff = true) const {
        if (!api_ || !api_->geodesic_distances) {
            return Result<GeodesicField>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        GeodesicField out;
        auto visitor = [](void* ud,
                          const uint32_t* ids,
                          const float* weights,
                          const float* distances,
                          uint64_t count) -> ClayStatus {
            auto* dst = static_cast<GeodesicField*>(ud);
            dst->vertexIds.assign(ids, ids + count);
            if (weights) {
                dst->weights.assign(weights, weights + count);
            }
            if (distances) {
                dst->distances.assign(distances, distances + count);
            }
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->geodesic_distances(
            ctx, primPath, seedVertexIds.data(),
            static_cast<uint64_t>(seedVertexIds.size()), maxDistance,
            smoothFalloff ? CLAY_TRUE : CLAY_FALSE,
            &out, +visitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<GeodesicField>(
                st, "Failed to compute geodesic distances.");
        }
        return Result<GeodesicField>::Success(std::move(out));
    }

    Result<std::vector<uint32_t>> ShortestPath(ClayCommandContext* ctx,
                                               const char* primPath,
                                               uint32_t startVertexId,
                                               uint32_t endVertexId) const {
        if (!api_ || !api_->shortest_path) {
            return Result<std::vector<uint32_t>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        std::vector<uint32_t> out;
        auto visitor = [](void* ud, const uint32_t* ids, uint64_t count) -> ClayStatus {
            static_cast<std::vector<uint32_t>*>(ud)->assign(ids, ids + count);
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->shortest_path(
            ctx, primPath, startVertexId, endVertexId, &out, +visitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::vector<uint32_t>>(
                st, "Failed to compute shortest surface path.");
        }
        return Result<std::vector<uint32_t>>::Success(std::move(out));
    }

    Result<std::vector<Vec3>> SurfaceSlide(ClayCommandContext* ctx,
                                           const char* primPath,
                                           std::span<const uint32_t> sourceVertexIds,
                                           std::span<const Vec3> targetPositions) const {
        if (!api_ || !api_->surface_slide) {
            return Result<std::vector<Vec3>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        const size_t n = std::min(sourceVertexIds.size(), targetPositions.size());
        std::vector<ClayVec3> rawTargets;
        rawTargets.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            rawTargets.push_back(targetPositions[i]);
        }
        std::vector<ClayVec3> rawOut(n);
        ErrorScope err;
        const ClayStatus st = api_->surface_slide(
            ctx, primPath,
            n > 0 ? sourceVertexIds.data() : nullptr,
            n > 0 ? rawTargets.data() : nullptr,
            static_cast<uint64_t>(n),
            n > 0 ? rawOut.data() : nullptr,
            err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::vector<Vec3>>(st, "Failed to slide along surface.");
        }
        std::vector<Vec3> out;
        out.reserve(n);
        for (const ClayVec3& p : rawOut) {
            out.emplace_back(p);
        }
        return Result<std::vector<Vec3>>::Success(std::move(out));
    }

    /* --- Host Symmetry Service --- */

    Result<SymmetrySettings> GetSymmetrySettings(
        ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->get_symmetry_settings) {
            return Result<SymmetrySettings>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        ClaySymmetrySettings raw{};
        raw.struct_size = sizeof(ClaySymmetrySettings);
        const ClayStatus st = api_->get_symmetry_settings(ctx, &raw);
        if (st != CLAY_OK) {
            return Result<SymmetrySettings>::Fail(
                st, "Failed to query symmetry settings.");
        }
        return Result<SymmetrySettings>::Success(SymmetrySettings::FromRaw(raw));
    }

    Result<void> SetSymmetrySettings(ClayCommandContext* ctx,
                                     const SymmetrySettings& settings) const {
        if (!api_ || !api_->set_symmetry_settings) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        const ClaySymmetrySettings raw = settings.ToRaw();
        ErrorScope err;
        const ClayStatus st = api_->set_symmetry_settings(ctx, &raw, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to update symmetry settings.");
        }
        return Result<void>::Success();
    }

    Result<Vec3> MirrorPosition(const SymmetrySettings& settings,
                                Vec3 position) const {
        if (!api_ || !api_->mirror_position) {
            return Result<Vec3>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        const ClaySymmetrySettings raw = settings.ToRaw();
        ClayVec3 out{};
        const ClayStatus st = api_->mirror_position(&raw, position, &out);
        if (st != CLAY_OK) {
            return Result<Vec3>::Fail(st, "Failed to mirror position.");
        }
        return Result<Vec3>::Success(Vec3(out));
    }

    Result<Vec3> MirrorDirection(const SymmetrySettings& settings,
                                 Vec3 direction) const {
        if (!api_ || !api_->mirror_direction) {
            return Result<Vec3>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        const ClaySymmetrySettings raw = settings.ToRaw();
        ClayVec3 out{};
        const ClayStatus st = api_->mirror_direction(&raw, direction, &out);
        if (st != CLAY_OK) {
            return Result<Vec3>::Fail(st, "Failed to mirror direction.");
        }
        return Result<Vec3>::Success(Vec3(out));
    }

    Result<std::vector<uint32_t>> FindSymmetricVertices(
        ClayCommandContext* ctx,
        const char* primPath,
        std::span<const uint32_t> vertexIds,
        std::optional<SymmetrySettings> settingsOverride = std::nullopt) const {
        if (!api_ || !api_->find_symmetric_vertices) {
            return Result<std::vector<uint32_t>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        ClaySymmetrySettings rawSettings{};
        const ClaySymmetrySettings* settingsPtr = nullptr;
        if (settingsOverride) {
            rawSettings = settingsOverride->ToRaw();
            settingsPtr = &rawSettings;
        }
        std::vector<uint32_t> out(vertexIds.size(), CLAY_INVALID_INDEX);
        ErrorScope err;
        const ClayStatus st = api_->find_symmetric_vertices(
            ctx, primPath, settingsPtr,
            vertexIds.empty() ? nullptr : vertexIds.data(),
            static_cast<uint64_t>(vertexIds.size()),
            out.empty() ? nullptr : out.data(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::vector<uint32_t>>(
                st, "Failed to find symmetric vertices.");
        }
        return Result<std::vector<uint32_t>>::Success(std::move(out));
    }

    Result<std::vector<uint32_t>> FindSymmetricEdges(
        ClayCommandContext* ctx,
        const char* primPath,
        std::span<const uint32_t> edgeIds,
        std::optional<SymmetrySettings> settingsOverride = std::nullopt) const {
        if (!api_ || !api_->find_symmetric_edges) {
            return Result<std::vector<uint32_t>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        ClaySymmetrySettings rawSettings{};
        const ClaySymmetrySettings* settingsPtr = nullptr;
        if (settingsOverride) {
            rawSettings = settingsOverride->ToRaw();
            settingsPtr = &rawSettings;
        }
        std::vector<uint32_t> out(edgeIds.size(), CLAY_INVALID_INDEX);
        ErrorScope err;
        const ClayStatus st = api_->find_symmetric_edges(
            ctx, primPath, settingsPtr,
            edgeIds.empty() ? nullptr : edgeIds.data(),
            static_cast<uint64_t>(edgeIds.size()),
            out.empty() ? nullptr : out.data(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::vector<uint32_t>>(
                st, "Failed to find symmetric edges.");
        }
        return Result<std::vector<uint32_t>>::Success(std::move(out));
    }

    Result<std::vector<uint32_t>> FindSymmetricFaces(
        ClayCommandContext* ctx,
        const char* primPath,
        std::span<const uint32_t> faceIds,
        std::optional<SymmetrySettings> settingsOverride = std::nullopt) const {
        if (!api_ || !api_->find_symmetric_faces) {
            return Result<std::vector<uint32_t>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.spatial.");
        }
        ClaySymmetrySettings rawSettings{};
        const ClaySymmetrySettings* settingsPtr = nullptr;
        if (settingsOverride) {
            rawSettings = settingsOverride->ToRaw();
            settingsPtr = &rawSettings;
        }
        std::vector<uint32_t> out(faceIds.size(), CLAY_INVALID_INDEX);
        ErrorScope err;
        const ClayStatus st = api_->find_symmetric_faces(
            ctx, primPath, settingsPtr,
            faceIds.empty() ? nullptr : faceIds.data(),
            static_cast<uint64_t>(faceIds.size()),
            out.empty() ? nullptr : out.data(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::vector<uint32_t>>(
                st, "Failed to find symmetric faces.");
        }
        return Result<std::vector<uint32_t>>::Success(std::move(out));
    }

private:
    ClayOwnerToken owner_ = nullptr;
    const ClaySpatialApi* api_ = nullptr;
};

} // namespace clay::ext
