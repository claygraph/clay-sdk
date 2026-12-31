/**
 * @file clay_ext/mesh_edit.hpp
 * @brief C++20 RAII wrapper over clay_abi/clay_mesh_edit.h
 *        ("clay.mesh_edit", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_mesh_edit.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct MeshPositionsData {
    std::vector<uint32_t> vertexIds;
    std::vector<Vec3> positions;
};

struct MeshCornerNormalsData {
    std::vector<uint32_t> cornerIds;
    std::vector<Vec3> normals;
};

struct MeshPatchResultData {
    std::vector<uint32_t> createdVertexIds;
    std::vector<uint32_t> createdEdgeIds;
    std::vector<uint32_t> createdFaceIds;
    std::vector<uint32_t> deletedVertexIds;
    std::vector<uint32_t> deletedFaceIds;
};

struct MeshLockedEdgesData {
    std::vector<ClayMeshEdgeVertices> denseVertexPairs;
    std::vector<uint32_t> edgeIds;
};

struct MeshUvSetInfo {
    int32_t slot = 0;
    uint32_t uvVertexCount = 0u;
    std::string name;
};

struct MeshUvSetData {
    std::string name = "st";
    std::vector<Vec2> uvValues;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<int32_t> loopUvIndices;
};

struct MeshUvIslandData {
    std::vector<uint32_t> faceIds;
    std::vector<uint32_t> uvVertexIds;
};

struct MeshIndexedSnapshot {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<uint32_t> denseVertexIds;
    std::vector<uint32_t> denseFaceIds;
    std::vector<Vec3> cornerNormals;
    uint64_t topologyRevision = 0u;
    uint64_t positionRevision = 0u;
    uint64_t attributeRevision = 0u;

    bool Empty() const noexcept {
        return positions.empty() || faceVertexCounts.empty();
    }
};

struct MeshTopologyData {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<Vec2> cornerUvs;
    std::vector<Vec3> cornerNormals;
    uint64_t reusedVertexCount = 0u;
    bool deleteUnreusedSourceVertices = false;
};

/** Movable RAII atomic topology patch builder with optional provenance. */
class MeshPatchBuilder {
public:
    MeshPatchBuilder() noexcept = default;
    explicit MeshPatchBuilder(const ClayMeshEditApi* api) noexcept : api_(api) {
        if (api_ && api_->create_patch) {
            patch_ = api_->create_patch();
        }
    }
    ~MeshPatchBuilder() { Reset(); }

    MeshPatchBuilder(const MeshPatchBuilder&) = delete;
    MeshPatchBuilder& operator=(const MeshPatchBuilder&) = delete;

    MeshPatchBuilder(MeshPatchBuilder&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          patch_(std::exchange(other.patch_, nullptr)) {}

    MeshPatchBuilder& operator=(MeshPatchBuilder&& other) noexcept {
        if (this != &other) {
            Reset();
            api_ = std::exchange(other.api_, nullptr);
            patch_ = std::exchange(other.patch_, nullptr);
        }
        return *this;
    }

    bool Valid() const noexcept { return patch_ != nullptr; }
    explicit operator bool() const noexcept { return Valid(); }
    const ClayMeshPatchBuilder* Raw() const noexcept { return patch_; }

    void Reset() noexcept {
        if (api_ && api_->destroy_patch && patch_) {
            api_->destroy_patch(patch_);
        }
        patch_ = nullptr;
        api_ = nullptr;
    }

    uint32_t AddVertex(Vec3 position,
                       std::span<const uint32_t> sourceVertexIds = {},
                       std::span<const float> sourceWeights = {}) noexcept {
        if (!api_ || !api_->patch_add_vertex || !patch_) {
            return CLAY_INVALID_INDEX;
        }
        const uint64_t n = static_cast<uint64_t>(
            std::min(sourceVertexIds.size(), sourceWeights.size()));
        return api_->patch_add_vertex(
            patch_, position,
            n > 0u ? sourceVertexIds.data() : nullptr,
            n > 0u ? sourceWeights.data() : nullptr, n);
    }

    Result<void> CreateFace(std::span<const ClayMeshVertexRef> vertices,
                            uint32_t sourceFaceId = CLAY_INVALID_INDEX,
                            std::span<const uint32_t> cornerSourceFaces = {},
                            std::span<const uint32_t> cornerSourceIndices = {}) noexcept {
        if (!api_ || !api_->patch_create_face || !patch_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshPatchBuilder.");
        }
        const bool hasCorners =
            !vertices.empty() &&
            cornerSourceFaces.size() == vertices.size() &&
            cornerSourceIndices.size() == vertices.size();
        const ClayStatus st = api_->patch_create_face(
            patch_, vertices.data(), static_cast<uint64_t>(vertices.size()),
            sourceFaceId,
            hasCorners ? cornerSourceFaces.data() : nullptr,
            hasCorners ? cornerSourceIndices.data() : nullptr);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to append created face.");
    }

    Result<void> ReplaceFace(uint32_t faceId,
                             std::span<const ClayMeshVertexRef> vertices,
                             uint32_t sourceFaceId = CLAY_INVALID_INDEX,
                             std::span<const uint32_t> cornerSourceFaces = {},
                             std::span<const uint32_t> cornerSourceIndices = {}) noexcept {
        if (!api_ || !api_->patch_replace_face || !patch_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshPatchBuilder.");
        }
        const bool hasCorners =
            !vertices.empty() &&
            cornerSourceFaces.size() == vertices.size() &&
            cornerSourceIndices.size() == vertices.size();
        const ClayStatus st = api_->patch_replace_face(
            patch_, faceId, vertices.data(), static_cast<uint64_t>(vertices.size()),
            sourceFaceId,
            hasCorners ? cornerSourceFaces.data() : nullptr,
            hasCorners ? cornerSourceIndices.data() : nullptr);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to append replaced face.");
    }

    Result<void> DeleteFace(uint32_t faceId) noexcept {
        if (!api_ || !api_->patch_delete_face || !patch_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshPatchBuilder.");
        }
        const ClayStatus st = api_->patch_delete_face(patch_, faceId);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to append deleted face.");
    }

    Result<void> DeleteVertex(uint32_t vertexId) noexcept {
        if (!api_ || !api_->patch_delete_vertex || !patch_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshPatchBuilder.");
        }
        const ClayStatus st = api_->patch_delete_vertex(patch_, vertexId);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to append deleted vertex.");
    }

private:
    const ClayMeshEditApi* api_ = nullptr;
    ClayMeshPatchBuilder* patch_ = nullptr;
};

/** Movable RAII live DynamicMesh edit session (cancels on unwind if uncommitted). */
class MeshEditSession {
public:
    MeshEditSession() noexcept = default;
    MeshEditSession(const ClayMeshEditApi* api,
                    ClayMeshEditSession* session) noexcept
        : api_(api), session_(session) {}

    ~MeshEditSession() { Cancel(); }

    MeshEditSession(const MeshEditSession&) = delete;
    MeshEditSession& operator=(const MeshEditSession&) = delete;

    MeshEditSession(MeshEditSession&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          session_(std::exchange(other.session_, nullptr)) {}

    MeshEditSession& operator=(MeshEditSession&& other) noexcept {
        if (this != &other) {
            Cancel();
            api_ = std::exchange(other.api_, nullptr);
            session_ = std::exchange(other.session_, nullptr);
        }
        return *this;
    }

    bool Valid() const noexcept { return session_ != nullptr; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayMeshEditSession* Raw() const noexcept { return session_; }

    /* --- Session Lifecycle --- */

    Result<ClayMeshPatchSummary> Commit() {
        if (!api_ || !api_->commit_edit_session || !session_) {
            return Result<ClayMeshPatchSummary>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "MeshEditSession is not active.");
        }
        ClayMeshEditSession* s = std::exchange(session_, nullptr);
        ClayMeshPatchSummary summary{};
        summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->commit_edit_session(s, &summary, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshPatchSummary>(
                st, "Failed to commit mesh edit session.");
        }
        return Result<ClayMeshPatchSummary>::Success(summary);
    }

    void Cancel() noexcept {
        if (api_ && api_->cancel_edit_session && session_) {
            api_->cancel_edit_session(session_);
        }
        session_ = nullptr;
        api_ = nullptr;
    }

    Result<ClayMeshAllocationCheckpoint> CaptureAllocationCheckpoint() const {
        if (!api_ || !api_->capture_allocation_checkpoint || !session_) {
            return Result<ClayMeshAllocationCheckpoint>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ClayMeshAllocationCheckpoint cp{};
        cp.struct_size = sizeof(ClayMeshAllocationCheckpoint);
        const ClayStatus st = api_->capture_allocation_checkpoint(session_, &cp);
        if (st != CLAY_OK) {
            return Result<ClayMeshAllocationCheckpoint>::Fail(
                st, "Failed to capture allocation checkpoint.");
        }
        return Result<ClayMeshAllocationCheckpoint>::Success(cp);
    }

    Result<void> RewindSpeculativeAllocations(
        const ClayMeshAllocationCheckpoint& checkpoint) const {
        if (!api_ || !api_->rewind_speculative_allocations || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ErrorScope err;
        const ClayStatus st =
            api_->rewind_speculative_allocations(session_, &checkpoint, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to rewind speculative allocations.");
        }
        return Result<void>::Success();
    }

    Result<void> DeferNormalUpdates(bool defer) const {
        if (!api_ || !api_->defer_normal_updates || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        const ClayStatus st =
            api_->defer_normal_updates(session_, defer ? CLAY_TRUE : CLAY_FALSE);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to toggle normal deferral.");
    }

    Result<MeshCornerNormalsData> ComputePreviewNormals(
        std::span<const uint32_t> movedVertexIds) const {
        if (!api_ || !api_->compute_preview_normals || !session_) {
            return Result<MeshCornerNormalsData>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        MeshCornerNormalsData out;
        auto visitor = [](void* ud,
                          const uint32_t* cornerIds,
                          const ClayVec3* normals,
                          uint64_t count) -> ClayStatus {
            auto* dst = static_cast<MeshCornerNormalsData*>(ud);
            dst->cornerIds.assign(cornerIds, cornerIds + count);
            dst->normals.clear();
            dst->normals.reserve(static_cast<size_t>(count));
            for (uint64_t i = 0; i < count; ++i) {
                dst->normals.emplace_back(normals[i]);
            }
            return CLAY_OK;
        };
        const ClayStatus st = api_->compute_preview_normals(
            session_, movedVertexIds.data(),
            static_cast<uint64_t>(movedVertexIds.size()), &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshCornerNormalsData>::Fail(
                st, "Failed to compute preview normals.");
        }
        return Result<MeshCornerNormalsData>::Success(std::move(out));
    }

    /* --- Topology & Adjacency Inspection --- */

    Result<ClayMeshCounts> GetCounts() const {
        if (!api_ || !api_->get_counts || !session_) {
            return Result<ClayMeshCounts>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ClayMeshCounts counts{};
        counts.struct_size = sizeof(ClayMeshCounts);
        const ClayStatus st = api_->get_counts(session_, &counts);
        if (st != CLAY_OK) {
            return Result<ClayMeshCounts>::Fail(st, "Failed to query mesh counts.");
        }
        return Result<ClayMeshCounts>::Success(counts);
    }

    bool IsAlive(ClayMeshElementKind kind, uint32_t id) const noexcept {
        if (!api_ || !api_->is_alive || !session_) {
            return false;
        }
        ClayBool alive = CLAY_FALSE;
        return api_->is_alive(session_, static_cast<uint32_t>(kind), id, &alive) == CLAY_OK &&
               alive != CLAY_FALSE;
    }

    std::vector<uint32_t> GetAliveElements(ClayMeshElementKind kind) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_alive_elements && session_) {
            (void)api_->get_alive_elements(
                session_, static_cast<uint32_t>(kind), &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> GetVertexNeighbors(uint32_t vertexId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_vertex_neighbors && session_) {
            (void)api_->get_vertex_neighbors(session_, vertexId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> GetVertexEdges(uint32_t vertexId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_vertex_edges && session_) {
            (void)api_->get_vertex_edges(session_, vertexId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> GetVertexFaces(uint32_t vertexId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_vertex_faces && session_) {
            (void)api_->get_vertex_faces(session_, vertexId, &ids, &CopyIdList);
        }
        return ids;
    }

    Result<ClayMeshEdgeVertices> GetEdgeVertices(uint32_t edgeId) const {
        if (!api_ || !api_->get_edge_vertices || !session_) {
            return Result<ClayMeshEdgeVertices>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ClayMeshEdgeVertices out{};
        const ClayStatus st = api_->get_edge_vertices(session_, edgeId, &out);
        if (st != CLAY_OK) {
            return Result<ClayMeshEdgeVertices>::Fail(
                st, "Failed to query edge vertices.");
        }
        return Result<ClayMeshEdgeVertices>::Success(out);
    }

    std::vector<uint32_t> GetEdgeFaces(uint32_t edgeId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_edge_faces && session_) {
            (void)api_->get_edge_faces(session_, edgeId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> GetFaceVertices(uint32_t faceId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_face_vertices && session_) {
            (void)api_->get_face_vertices(session_, faceId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> GetFaceEdges(uint32_t faceId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_face_edges && session_) {
            (void)api_->get_face_edges(session_, faceId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> GetFaceCorners(uint32_t faceId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->get_face_corners && session_) {
            (void)api_->get_face_corners(session_, faceId, &ids, &CopyIdList);
        }
        return ids;
    }

    Result<std::vector<ClayMeshFaceProperties>> GetFaceProperties(
        std::span<const uint32_t> faceIds) const {
        if (!api_ || !api_->get_face_properties || !session_) {
            return Result<std::vector<ClayMeshFaceProperties>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<ClayMeshFaceProperties> out(faceIds.size());
        const ClayStatus st = api_->get_face_properties(
            session_,
            faceIds.empty() ? nullptr : faceIds.data(),
            static_cast<uint64_t>(faceIds.size()),
            out.empty() ? nullptr : out.data());
        if (st != CLAY_OK) {
            return Result<std::vector<ClayMeshFaceProperties>>::Fail(
                st, "Failed to query face properties.");
        }
        return Result<std::vector<ClayMeshFaceProperties>>::Success(std::move(out));
    }

    std::vector<uint32_t> FindEdgeLoop(uint32_t seedEdgeId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->find_edge_loop && session_) {
            (void)api_->find_edge_loop(session_, seedEdgeId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> FindEdgeRing(uint32_t seedEdgeId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->find_edge_ring && session_) {
            (void)api_->find_edge_ring(session_, seedEdgeId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> FindConnectedIsland(ClayMeshElementKind kind,
                                              uint32_t seedId) const {
        std::vector<uint32_t> ids;
        if (api_ && api_->find_connected_island && session_) {
            (void)api_->find_connected_island(
                session_, static_cast<uint32_t>(kind), seedId, &ids, &CopyIdList);
        }
        return ids;
    }

    std::vector<uint32_t> FindOpenBorders() const {
        std::vector<uint32_t> ids;
        if (api_ && api_->find_open_borders && session_) {
            (void)api_->find_open_borders(session_, &ids, &CopyIdList);
        }
        return ids;
    }

    /* --- Positions, Normals, Creases, Locked Edges & Visibility --- */

    Result<MeshPositionsData> GetPositions() const {
        if (!api_ || !api_->get_positions || !session_) {
            return Result<MeshPositionsData>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        MeshPositionsData out;
        auto visitor = [](void* ud,
                          const uint32_t* ids,
                          const ClayVec3* pos,
                          uint64_t n) -> ClayStatus {
            auto* dst = static_cast<MeshPositionsData*>(ud);
            dst->vertexIds.assign(ids, ids + n);
            dst->positions.clear();
            dst->positions.reserve(static_cast<size_t>(n));
            for (uint64_t i = 0; i < n; ++i) {
                dst->positions.emplace_back(pos[i]);
            }
            return CLAY_OK;
        };
        const ClayStatus st = api_->get_positions(session_, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshPositionsData>::Fail(st, "Failed to read vertex positions.");
        }
        return Result<MeshPositionsData>::Success(std::move(out));
    }

    Result<void> SetVertexPositionsSparse(std::span<const uint32_t> vertexIds,
                                          std::span<const Vec3> positions) const {
        if (!api_ || !api_->set_vertex_positions_sparse || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        const size_t n = std::min(vertexIds.size(), positions.size());
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            rawPos.push_back(positions[i]);
        }
        ErrorScope err;
        const ClayStatus st = api_->set_vertex_positions_sparse(
            session_,
            n > 0 ? vertexIds.data() : nullptr,
            n > 0 ? rawPos.data() : nullptr,
            static_cast<uint64_t>(n), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set vertex positions.");
        }
        return Result<void>::Success();
    }

    Result<void> SetCornerNormals(std::span<const Vec3> cornerNormals) const {
        if (!api_ || !api_->set_corner_normals || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<ClayVec3> raw;
        raw.reserve(cornerNormals.size());
        for (const Vec3& n : cornerNormals) {
            raw.push_back(n);
        }
        ErrorScope err;
        const ClayStatus st = api_->set_corner_normals(
            session_, raw.empty() ? nullptr : raw.data(),
            static_cast<uint64_t>(raw.size()), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set corner normals.");
        }
        return Result<void>::Success();
    }

    Result<MeshLockedEdgesData> GetLockedEdges() const {
        if (!api_ || !api_->get_locked_edges || !session_) {
            return Result<MeshLockedEdgesData>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        MeshLockedEdgesData out;
        auto visitor = [](void* ud,
                          const ClayMeshEdgeVertices* pairs,
                          const uint32_t* edgeIds,
                          uint64_t count) -> ClayStatus {
            auto* dst = static_cast<MeshLockedEdgesData*>(ud);
            if (pairs && count > 0u) {
                dst->denseVertexPairs.assign(pairs, pairs + count);
            }
            if (edgeIds && count > 0u) {
                dst->edgeIds.assign(edgeIds, edgeIds + count);
            }
            return CLAY_OK;
        };
        const ClayStatus st = api_->get_locked_edges(session_, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshLockedEdgesData>::Fail(st, "Failed to query locked edges.");
        }
        return Result<MeshLockedEdgesData>::Success(std::move(out));
    }

    Result<std::vector<uint8_t>> GetVertexVisibility(
        std::span<const uint32_t> vertexIds) const {
        if (!api_ || !api_->get_vertex_visibility || !session_) {
            return Result<std::vector<uint8_t>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<uint8_t> out(vertexIds.size(), CLAY_FALSE);
        const ClayStatus st = api_->get_vertex_visibility(
            session_,
            vertexIds.empty() ? nullptr : vertexIds.data(),
            static_cast<uint64_t>(vertexIds.size()),
            out.empty() ? nullptr : out.data());
        if (st != CLAY_OK) {
            return Result<std::vector<uint8_t>>::Fail(
                st, "Failed to query vertex visibility.");
        }
        return Result<std::vector<uint8_t>>::Success(std::move(out));
    }

    Result<std::vector<float>> GetEdgeCreases(std::span<const uint32_t> edgeIds) const {
        if (!api_ || !api_->get_edge_creases || !session_) {
            return Result<std::vector<float>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<float> out(edgeIds.size(), 0.0f);
        const ClayStatus st = api_->get_edge_creases(
            session_,
            edgeIds.empty() ? nullptr : edgeIds.data(),
            static_cast<uint64_t>(edgeIds.size()),
            out.empty() ? nullptr : out.data());
        if (st != CLAY_OK) {
            return Result<std::vector<float>>::Fail(st, "Failed to read edge creases.");
        }
        return Result<std::vector<float>>::Success(std::move(out));
    }

    Result<void> SetEdgeCreases(std::span<const uint32_t> edgeIds,
                                std::span<const float> sharpness) const {
        if (!api_ || !api_->set_edge_creases || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        const size_t n = std::min(edgeIds.size(), sharpness.size());
        ErrorScope err;
        const ClayStatus st = api_->set_edge_creases(
            session_,
            n > 0 ? edgeIds.data() : nullptr,
            n > 0 ? sharpness.data() : nullptr,
            static_cast<uint64_t>(n), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set edge creases.");
        }
        return Result<void>::Success();
    }

    /* --- Multi-UV Sets, Primvars & GeomSubsets --- */

    Result<std::vector<MeshUvSetInfo>> ListUvSets() const {
        if (!api_ || !api_->list_uv_sets || !session_) {
            return Result<std::vector<MeshUvSetInfo>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<MeshUvSetInfo> out;
        auto visitor = [](void* ud,
                          const ClayMeshUvSetInfo* sets,
                          uint64_t count) -> ClayStatus {
            auto* dst = static_cast<std::vector<MeshUvSetInfo>*>(ud);
            dst->clear();
            dst->reserve(static_cast<size_t>(count));
            for (uint64_t i = 0; i < count; ++i) {
                dst->push_back(MeshUvSetInfo{
                    sets[i].slot,
                    sets[i].uv_vertex_count,
                    sets[i].name ? sets[i].name : ""
                });
            }
            return CLAY_OK;
        };
        const ClayStatus st = api_->list_uv_sets(session_, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<std::vector<MeshUvSetInfo>>::Fail(st, "Failed to list UV sets.");
        }
        return Result<std::vector<MeshUvSetInfo>>::Success(std::move(out));
    }

    Result<MeshUvSetData> ReadUvSet(int32_t uvSetIndex) const {
        if (!api_ || !api_->read_uv_set || !session_) {
            return Result<MeshUvSetData>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        MeshUvSetData out;
        auto visitor = [](void* ud, const ClayMeshUvSetView* view) -> ClayStatus {
            auto* dst = static_cast<MeshUvSetData*>(ud);
            if (!dst || !view) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            dst->name = view->name ? view->name : "";
            dst->uvValues.clear();
            if (view->uv_values && view->uv_count > 0u) {
                dst->uvValues.reserve(static_cast<size_t>(view->uv_count));
                for (uint64_t i = 0; i < view->uv_count; ++i) {
                    dst->uvValues.emplace_back(view->uv_values[i]);
                }
            }
            dst->faceVertexCounts.clear();
            if (view->face_vertex_counts && view->face_count > 0u) {
                dst->faceVertexCounts.assign(
                    view->face_vertex_counts,
                    view->face_vertex_counts + view->face_count);
            }
            dst->loopUvIndices.clear();
            if (view->loop_uv_indices && view->loop_count > 0u) {
                dst->loopUvIndices.assign(
                    view->loop_uv_indices, view->loop_uv_indices + view->loop_count);
            }
            return CLAY_OK;
        };
        const ClayStatus st = api_->read_uv_set(session_, uvSetIndex, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshUvSetData>::Fail(st, "Failed to read UV set.");
        }
        return Result<MeshUvSetData>::Success(std::move(out));
    }

    Result<void> ReplaceUvSet(int32_t uvSetIndex, const MeshUvSetData& uvSet) const {
        if (!api_ || !api_->replace_uv_set || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<ClayVec2> rawUvs;
        rawUvs.reserve(uvSet.uvValues.size());
        for (const Vec2& uv : uvSet.uvValues) {
            rawUvs.push_back(uv);
        }
        ClayMeshUvSetView view{};
        view.struct_size = sizeof(ClayMeshUvSetView);
        view.name = uvSet.name.c_str();
        view.uv_values = rawUvs.empty() ? nullptr : rawUvs.data();
        view.uv_count = static_cast<uint64_t>(rawUvs.size());
        view.face_vertex_counts =
            uvSet.faceVertexCounts.empty() ? nullptr : uvSet.faceVertexCounts.data();
        view.face_count = static_cast<uint64_t>(uvSet.faceVertexCounts.size());
        view.loop_uv_indices =
            uvSet.loopUvIndices.empty() ? nullptr : uvSet.loopUvIndices.data();
        view.loop_count = static_cast<uint64_t>(uvSet.loopUvIndices.size());

        ErrorScope err;
        const ClayStatus st = api_->replace_uv_set(session_, uvSetIndex, &view, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to replace UV set.");
        }
        return Result<void>::Success();
    }

    Result<MeshUvIslandData> ExtractUvIsland(int32_t uvSetIndex,
                                             int32_t seedUvVertex) const {
        if (!api_ || !api_->extract_uv_island || !session_) {
            return Result<MeshUvIslandData>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        MeshUvIslandData out;
        auto faceVisitor = [](void* ud, const uint32_t* ids, uint64_t n) -> ClayStatus {
            static_cast<MeshUvIslandData*>(ud)->faceIds.assign(ids, ids + n);
            return CLAY_OK;
        };
        auto uvVisitor = [](void* ud, const uint32_t* ids, uint64_t n) -> ClayStatus {
            static_cast<MeshUvIslandData*>(ud)->uvVertexIds.assign(ids, ids + n);
            return CLAY_OK;
        };
        const ClayStatus st = api_->extract_uv_island(
            session_, uvSetIndex, seedUvVertex, &out, +faceVisitor, +uvVisitor);
        if (st != CLAY_OK) {
            return Result<MeshUvIslandData>::Fail(st, "Failed to extract UV island.");
        }
        return Result<MeshUvIslandData>::Success(std::move(out));
    }

    Result<ClayMeshPrimvarHandle> CreatePrimvar(const char* name,
                                                ClayPrimvarDomain domain,
                                                ClayMeshPrimvarValueType valueType,
                                                uint32_t componentCount = 1u,
                                                uint32_t elementSize = 1u) const {
        if (!api_ || !api_->create_primvar || !session_) {
            return Result<ClayMeshPrimvarHandle>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ClayMeshPrimvarDesc desc{};
        desc.struct_size = sizeof(ClayMeshPrimvarDesc);
        desc.domain = static_cast<uint32_t>(domain);
        desc.value_type = static_cast<uint32_t>(valueType);
        desc.component_count = componentCount;
        desc.element_size = elementSize;
        desc.name = name;
        ClayMeshPrimvarHandle handle = CLAY_INVALID_INDEX;
        ErrorScope err;
        const ClayStatus st = api_->create_primvar(session_, &desc, &handle, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshPrimvarHandle>(st, "Failed to create primvar.");
        }
        return Result<ClayMeshPrimvarHandle>::Success(handle);
    }

    Result<ClayMeshPrimvarHandle> FindPrimvar(const char* name,
                                              ClayPrimvarDomain domain) const {
        if (!api_ || !api_->find_primvar || !session_) {
            return Result<ClayMeshPrimvarHandle>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ClayMeshPrimvarHandle handle = CLAY_INVALID_INDEX;
        const ClayStatus st =
            api_->find_primvar(session_, name, static_cast<uint32_t>(domain), &handle);
        if (st != CLAY_OK) {
            return Result<ClayMeshPrimvarHandle>::Fail(st, "Primvar not found.");
        }
        return Result<ClayMeshPrimvarHandle>::Success(handle);
    }

    Result<std::vector<float>> ReadPrimvarFloat(ClayMeshPrimvarHandle handle,
                                                uint32_t elementId = 0u) const {
        if (!api_ || !api_->read_primvar_float || !session_) {
            return Result<std::vector<float>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<float> out;
        auto visitor = [](void* ud, const float* vals, uint64_t n) -> ClayStatus {
            static_cast<std::vector<float>*>(ud)->assign(vals, vals + n);
            return CLAY_OK;
        };
        const ClayStatus st =
            api_->read_primvar_float(session_, handle, elementId, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<std::vector<float>>::Fail(st, "Failed to read float primvar.");
        }
        return Result<std::vector<float>>::Success(std::move(out));
    }

    Result<void> WritePrimvarFloatSparse(ClayMeshPrimvarHandle handle,
                                         std::span<const uint32_t> elementIds,
                                         std::span<const float> flatValues,
                                         uint32_t valuesPerElement) const {
        if (!api_ || !api_->write_primvar_float_sparse || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ErrorScope err;
        const ClayStatus st = api_->write_primvar_float_sparse(
            session_, handle,
            elementIds.empty() ? nullptr : elementIds.data(),
            flatValues.empty() ? nullptr : flatValues.data(),
            static_cast<uint64_t>(elementIds.size()),
            valuesPerElement, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write float primvar.");
        }
        return Result<void>::Success();
    }

    Result<std::vector<int32_t>> ReadPrimvarInt(ClayMeshPrimvarHandle handle,
                                                uint32_t elementId = 0u) const {
        if (!api_ || !api_->read_primvar_int || !session_) {
            return Result<std::vector<int32_t>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<int32_t> out;
        auto visitor = [](void* ud, const int32_t* vals, uint64_t n) -> ClayStatus {
            static_cast<std::vector<int32_t>*>(ud)->assign(vals, vals + n);
            return CLAY_OK;
        };
        const ClayStatus st =
            api_->read_primvar_int(session_, handle, elementId, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<std::vector<int32_t>>::Fail(st, "Failed to read int primvar.");
        }
        return Result<std::vector<int32_t>>::Success(std::move(out));
    }

    Result<void> WritePrimvarIntSparse(ClayMeshPrimvarHandle handle,
                                       std::span<const uint32_t> elementIds,
                                       std::span<const int32_t> flatValues,
                                       uint32_t valuesPerElement) const {
        if (!api_ || !api_->write_primvar_int_sparse || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ErrorScope err;
        const ClayStatus st = api_->write_primvar_int_sparse(
            session_, handle,
            elementIds.empty() ? nullptr : elementIds.data(),
            flatValues.empty() ? nullptr : flatValues.data(),
            static_cast<uint64_t>(elementIds.size()),
            valuesPerElement, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write int primvar.");
        }
        return Result<void>::Success();
    }

    Result<void> DeletePrimvar(ClayMeshPrimvarHandle handle) const {
        if (!api_ || !api_->delete_primvar || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        const ClayStatus st = api_->delete_primvar(session_, handle);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to delete primvar.");
    }

    Result<void> SetFaceSubset(const char* familyName,
                               const char* subsetName,
                               std::span<const int32_t> faceIndices) const {
        if (!api_ || !api_->set_face_subset || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        ErrorScope err;
        const ClayStatus st = api_->set_face_subset(
            session_, familyName, subsetName,
            faceIndices.empty() ? nullptr : faceIndices.data(),
            static_cast<uint64_t>(faceIndices.size()), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set face subset.");
        }
        return Result<void>::Success();
    }

    /* --- Patch Application & Topology Replacement --- */

    Result<ClayMeshPatchSummary> ApplyPatch(const MeshPatchBuilder& patch) const {
        if (!api_ || !api_->apply_patch || !session_ || !patch.Valid()) {
            return Result<ClayMeshPatchSummary>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid session or MeshPatchBuilder.");
        }
        ClayMeshPatchSummary summary{};
        summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->apply_patch(session_, patch.Raw(), &summary, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshPatchSummary>(st, "Failed to apply mesh patch.");
        }
        return Result<ClayMeshPatchSummary>::Success(summary);
    }

    Result<MeshPatchResultData> GetLastPatchResult() const {
        if (!api_ || !api_->get_last_patch_result || !session_) {
            return Result<MeshPatchResultData>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        MeshPatchResultData out;
        auto visitor = [](void* ud, const ClayMeshPatchResultView* r) -> ClayStatus {
            auto* dst = static_cast<MeshPatchResultData*>(ud);
            if (!dst || !r) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            if (r->created_vertex_ids && r->created_vertex_count > 0u) {
                dst->createdVertexIds.assign(
                    r->created_vertex_ids, r->created_vertex_ids + r->created_vertex_count);
            }
            if (r->created_edge_ids && r->created_edge_count > 0u) {
                dst->createdEdgeIds.assign(
                    r->created_edge_ids, r->created_edge_ids + r->created_edge_count);
            }
            if (r->created_face_ids && r->created_face_count > 0u) {
                dst->createdFaceIds.assign(
                    r->created_face_ids, r->created_face_ids + r->created_face_count);
            }
            if (r->deleted_vertex_ids && r->deleted_vertex_count > 0u) {
                dst->deletedVertexIds.assign(
                    r->deleted_vertex_ids, r->deleted_vertex_ids + r->deleted_vertex_count);
            }
            if (r->deleted_face_ids && r->deleted_face_count > 0u) {
                dst->deletedFaceIds.assign(
                    r->deleted_face_ids, r->deleted_face_ids + r->deleted_face_count);
            }
            return CLAY_OK;
        };
        const ClayStatus st = api_->get_last_patch_result(session_, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshPatchResultData>::Fail(
                st, "Failed to read last patch result.");
        }
        return Result<MeshPatchResultData>::Success(std::move(out));
    }

    Result<ClayMeshPatchSummary> ReplaceTopology(const MeshTopologyData& topology) const {
        if (!api_ || !api_->replace_session_topology || !session_) {
            return Result<ClayMeshPatchSummary>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid MeshEditSession.");
        }
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(topology.positions.size());
        for (const Vec3& p : topology.positions) {
            rawPos.push_back(p);
        }
        std::vector<ClayVec2> rawUvs;
        rawUvs.reserve(topology.cornerUvs.size());
        for (const Vec2& uv : topology.cornerUvs) {
            rawUvs.push_back(uv);
        }
        std::vector<ClayVec3> rawNormals;
        rawNormals.reserve(topology.cornerNormals.size());
        for (const Vec3& n : topology.cornerNormals) {
            rawNormals.push_back(n);
        }

        ClayMeshTopologyInput in{};
        in.struct_size = sizeof(ClayMeshTopologyInput);
        in.delete_unreused_source_vertices =
            topology.deleteUnreusedSourceVertices ? CLAY_TRUE : CLAY_FALSE;
        in.positions = rawPos.empty() ? nullptr : rawPos.data();
        in.vertex_count = static_cast<uint64_t>(rawPos.size());
        in.face_vertex_counts =
            topology.faceVertexCounts.empty() ? nullptr : topology.faceVertexCounts.data();
        in.face_count = static_cast<uint64_t>(topology.faceVertexCounts.size());
        in.face_vertex_indices =
            topology.faceVertexIndices.empty() ? nullptr : topology.faceVertexIndices.data();
        in.index_count = static_cast<uint64_t>(topology.faceVertexIndices.size());
        in.corner_uvs = rawUvs.empty() ? nullptr : rawUvs.data();
        in.corner_uv_count = static_cast<uint64_t>(rawUvs.size());
        in.corner_normals = rawNormals.empty() ? nullptr : rawNormals.data();
        in.corner_normal_count = static_cast<uint64_t>(rawNormals.size());
        in.reused_vertex_count = topology.reusedVertexCount;

        ClayMeshPatchSummary summary{};
        summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st =
            api_->replace_session_topology(session_, &in, &summary, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshPatchSummary>(
                st, "Failed to replace session topology.");
        }
        return Result<ClayMeshPatchSummary>::Success(summary);
    }

private:
    static ClayStatus CLAY_EXT_CALL CopyIdList(void* ud,
                                               const uint32_t* ids,
                                               uint64_t count) {
        auto* dst = static_cast<std::vector<uint32_t>*>(ud);
        if (!dst) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        dst->assign(ids, ids + count);
        return CLAY_OK;
    }

    const ClayMeshEditApi* api_ = nullptr;
    ClayMeshEditSession* session_ = nullptr;
};

/** Client wrapping ClayMeshEditApi ("clay.mesh_edit"). */
class MeshEdit {
public:
    MeshEdit() noexcept = default;
    explicit MeshEdit(const HostContext& host) noexcept
        : owner_(host.Owner()),
          api_(host.QueryInterface<ClayMeshEditApi>(CLAY_IFACE_MESH_EDIT)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayMeshEditApi* Raw() const noexcept { return api_; }

    MeshPatchBuilder CreatePatch() const noexcept { return MeshPatchBuilder(api_); }

    Result<MeshEditSession> BeginEdit(
        const char* primPath,
        const char* editName,
        ClayMeshEditIntent intent = CLAY_MESH_EDIT_INTENT_GENERIC,
        ClayMeshRenderUpdateMode renderMode = CLAY_MESH_RENDER_FULL_REBUILD,
        ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->begin_edit_session || !owner_) {
            return Result<MeshEditSession>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_edit.");
        }
        ClayMeshEditSession* rawSession = nullptr;
        ErrorScope err;
        const ClayStatus st = api_->begin_edit_session(
            owner_, ctx, primPath, editName,
            static_cast<uint32_t>(intent), static_cast<uint32_t>(renderMode),
            &rawSession, err.Raw());
        if (st != CLAY_OK || !rawSession) {
            return err.FailResult<MeshEditSession>(
                st, "Failed to begin mesh edit session.");
        }
        return Result<MeshEditSession>::Success(MeshEditSession(api_, rawSession));
    }

    Result<MeshIndexedSnapshot> ReadMeshTopology(const char* primPath,
                                                 bool evaluated = false,
                                                 ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->read_mesh_topology) {
            return Result<MeshIndexedSnapshot>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_edit.");
        }
        MeshIndexedSnapshot out;
        auto visitor = [](void* ud,
                          const ClayMeshIndexedSnapshotView* view) -> ClayStatus {
            auto* dst = static_cast<MeshIndexedSnapshot*>(ud);
            if (!dst || !view) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            dst->positions.clear();
            if (view->positions && view->vertex_count > 0u) {
                dst->positions.reserve(static_cast<size_t>(view->vertex_count));
                for (uint64_t i = 0; i < view->vertex_count; ++i) {
                    dst->positions.emplace_back(view->positions[i]);
                }
            }
            if (view->face_vertex_counts && view->face_count > 0u) {
                dst->faceVertexCounts.assign(
                    view->face_vertex_counts,
                    view->face_vertex_counts + view->face_count);
            }
            if (view->face_vertex_indices && view->index_count > 0u) {
                dst->faceVertexIndices.assign(
                    view->face_vertex_indices,
                    view->face_vertex_indices + view->index_count);
            }
            if (view->dense_vertex_ids && view->vertex_count > 0u) {
                dst->denseVertexIds.assign(
                    view->dense_vertex_ids, view->dense_vertex_ids + view->vertex_count);
            }
            if (view->dense_face_ids && view->face_count > 0u) {
                dst->denseFaceIds.assign(
                    view->dense_face_ids, view->dense_face_ids + view->face_count);
            }
            dst->cornerNormals.clear();
            if (view->corner_normals && view->corner_normal_count > 0u) {
                dst->cornerNormals.reserve(static_cast<size_t>(view->corner_normal_count));
                for (uint64_t i = 0; i < view->corner_normal_count; ++i) {
                    dst->cornerNormals.emplace_back(view->corner_normals[i]);
                }
            }
            dst->topologyRevision = view->topology_revision;
            dst->positionRevision = view->position_revision;
            dst->attributeRevision = view->attribute_revision;
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->read_mesh_topology(
            ctx, primPath, evaluated ? CLAY_TRUE : CLAY_FALSE,
            &out, +visitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<MeshIndexedSnapshot>(
                st, "Failed to read mesh topology.");
        }
        return Result<MeshIndexedSnapshot>::Success(std::move(out));
    }

    Result<void> WriteMeshTopology(const char* primPath,
                                   const MeshTopologyData& topology,
                                   ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->write_mesh_topology) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_edit.");
        }
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(topology.positions.size());
        for (const Vec3& p : topology.positions) {
            rawPos.push_back(p);
        }
        std::vector<ClayVec2> rawUvs;
        rawUvs.reserve(topology.cornerUvs.size());
        for (const Vec2& uv : topology.cornerUvs) {
            rawUvs.push_back(uv);
        }
        std::vector<ClayVec3> rawNormals;
        rawNormals.reserve(topology.cornerNormals.size());
        for (const Vec3& n : topology.cornerNormals) {
            rawNormals.push_back(n);
        }

        ClayMeshTopologyInput in{};
        in.struct_size = sizeof(ClayMeshTopologyInput);
        in.delete_unreused_source_vertices =
            topology.deleteUnreusedSourceVertices ? CLAY_TRUE : CLAY_FALSE;
        in.positions = rawPos.empty() ? nullptr : rawPos.data();
        in.vertex_count = static_cast<uint64_t>(rawPos.size());
        in.face_vertex_counts =
            topology.faceVertexCounts.empty() ? nullptr : topology.faceVertexCounts.data();
        in.face_count = static_cast<uint64_t>(topology.faceVertexCounts.size());
        in.face_vertex_indices =
            topology.faceVertexIndices.empty() ? nullptr : topology.faceVertexIndices.data();
        in.index_count = static_cast<uint64_t>(topology.faceVertexIndices.size());
        in.corner_uvs = rawUvs.empty() ? nullptr : rawUvs.data();
        in.corner_uv_count = static_cast<uint64_t>(rawUvs.size());
        in.corner_normals = rawNormals.empty() ? nullptr : rawNormals.data();
        in.corner_normal_count = static_cast<uint64_t>(rawNormals.size());
        in.reused_vertex_count = topology.reusedVertexCount;

        ErrorScope err;
        const ClayStatus st = api_->write_mesh_topology(ctx, primPath, &in, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write mesh topology.");
        }
        return Result<void>::Success();
    }

    Result<void> EnsureMeshEditable(const char* primPath,
                                    ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->ensure_mesh_editable) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_edit.");
        }
        ErrorScope err;
        const ClayStatus st = api_->ensure_mesh_editable(ctx, primPath, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Target mesh is not editable.");
        }
        return Result<void>::Success();
    }

    bool IsRenderModelLoading(const char* primPath,
                              ClayCommandContext* ctx = nullptr) const noexcept {
        if (!api_ || !api_->is_render_model_loading) {
            return false;
        }
        ClayBool loading = CLAY_FALSE;
        return api_->is_render_model_loading(ctx, primPath, &loading) == CLAY_OK &&
               loading != CLAY_FALSE;
    }

    Result<void> CommitVertexDeformStroke(
        const char* primPath,
        const char* strokeName,
        std::span<const uint32_t> vertexIds,
        std::span<const Vec3> beforePositions,
        std::span<const Vec3> afterPositions,
        ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->commit_vertex_deform_stroke) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_edit.");
        }
        const size_t n = std::min({vertexIds.size(), beforePositions.size(), afterPositions.size()});
        std::vector<ClayVec3> rawBefore;
        std::vector<ClayVec3> rawAfter;
        rawBefore.reserve(n);
        rawAfter.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            rawBefore.push_back(beforePositions[i]);
            rawAfter.push_back(afterPositions[i]);
        }
        ErrorScope err;
        const ClayStatus st = api_->commit_vertex_deform_stroke(
            ctx, primPath, strokeName,
            n > 0 ? vertexIds.data() : nullptr,
            n > 0 ? rawBefore.data() : nullptr,
            n > 0 ? rawAfter.data() : nullptr,
            static_cast<uint64_t>(n), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to commit vertex deform stroke.");
        }
        return Result<void>::Success();
    }

    Result<void> PublishProceduralPreview(const char* primPath,
                                          const MeshTopologyData& topology) const {
        if (!api_ || !api_->publish_procedural_preview) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_edit.");
        }
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(topology.positions.size());
        for (const Vec3& p : topology.positions) {
            rawPos.push_back(p);
        }
        std::vector<ClayVec2> rawUvs;
        rawUvs.reserve(topology.cornerUvs.size());
        for (const Vec2& uv : topology.cornerUvs) {
            rawUvs.push_back(uv);
        }
        std::vector<ClayVec3> rawNormals;
        rawNormals.reserve(topology.cornerNormals.size());
        for (const Vec3& n : topology.cornerNormals) {
            rawNormals.push_back(n);
        }

        ClayMeshTopologyInput in{};
        in.struct_size = sizeof(ClayMeshTopologyInput);
        in.positions = rawPos.empty() ? nullptr : rawPos.data();
        in.vertex_count = static_cast<uint64_t>(rawPos.size());
        in.face_vertex_counts =
            topology.faceVertexCounts.empty() ? nullptr : topology.faceVertexCounts.data();
        in.face_count = static_cast<uint64_t>(topology.faceVertexCounts.size());
        in.face_vertex_indices =
            topology.faceVertexIndices.empty() ? nullptr : topology.faceVertexIndices.data();
        in.index_count = static_cast<uint64_t>(topology.faceVertexIndices.size());
        in.corner_uvs = rawUvs.empty() ? nullptr : rawUvs.data();
        in.corner_uv_count = static_cast<uint64_t>(rawUvs.size());
        in.corner_normals = rawNormals.empty() ? nullptr : rawNormals.data();
        in.corner_normal_count = static_cast<uint64_t>(rawNormals.size());

        ErrorScope err;
        const ClayStatus st = api_->publish_procedural_preview(owner_, primPath, &in, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to publish procedural preview.");
        }
        return Result<void>::Success();
    }

    Result<void> ClearProceduralPreview(const char* primPath) const {
        if (!api_ || !api_->clear_procedural_preview) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_edit.");
        }
        const ClayStatus st = api_->clear_procedural_preview(owner_, primPath);
        if (st != CLAY_OK) {
            return Result<void>::Fail(st, "Failed to clear procedural preview.");
        }
        return Result<void>::Success();
    }

private:
    ClayOwnerToken owner_ = nullptr;
    const ClayMeshEditApi* api_ = nullptr;
};

} // namespace clay::ext
