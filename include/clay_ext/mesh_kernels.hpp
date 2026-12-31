/**
 * @file clay_ext/mesh_kernels.hpp
 * @brief C++20 strongly typed binary modeling and surface kernels wrapper over
 *        clay_abi/clay_mesh_kernels.h ("clay.mesh_kernels", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_mesh_kernels.h"
#include "clay_ext/curves.hpp"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/mesh_edit.hpp"
#include "clay_ext/result.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct MeshKernelElements {
    std::vector<uint32_t> createdVertexIds;
    std::vector<uint32_t> createdEdgeIds;
    std::vector<uint32_t> createdFaceIds;
    std::vector<uint32_t> frontVertexIds;
    std::vector<uint32_t> frontEdgeIds;
    std::vector<uint32_t> capVertexIds;
};

struct MeshExtrudeOutcome {
    ClayMeshKernelResult result{};
    MeshKernelElements elements{};
};

struct MeshCleanupReport {
    float tolerance = 0.0f;
    uint64_t duplicateFacePairCount = 0u;
    uint64_t boundaryEdgeCount = 0u;
    std::vector<uint32_t> zeroAreaFaces;
    std::vector<uint32_t> removableDuplicateFaces;
    std::vector<uint32_t> isolatedVertices;
    std::vector<uint32_t> floatingEdgeVertices;
    std::vector<uint32_t> invalidFaceLoops;
    std::vector<uint32_t> nonFiniteVertices;
    std::vector<uint32_t> zeroLengthEdges;
    std::vector<uint32_t> nonPlanarFaces;
    std::vector<uint32_t> nonManifoldEdges;
    std::vector<uint32_t> nonManifoldVertexFans;
    std::vector<uint32_t> inconsistentWindingEdges;
    std::vector<uint32_t> zeroAreaCandidateVertices;
    std::vector<uint32_t> duplicateFaceCandidateVertices;
    std::vector<uint32_t> isolatedCandidateVertices;
    std::vector<uint32_t> floatingCandidateVertices;
};

struct MeshTopologyOutput {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<uint32_t> vertexSourceOffsets;
    std::vector<int32_t> vertexSourceIndices;
    std::vector<float> vertexSourceWeights;
    std::vector<int32_t> faceSources;
    std::vector<uint8_t> faceMirrored;
    std::vector<int32_t> cornerSources;
    uint64_t quadCount = 0u;
    uint64_t triangleCount = 0u;

    bool Empty() const noexcept {
        return positions.empty() || faceVertexCounts.empty();
    }
};

struct SurfaceRegion {
    std::string name;
    std::vector<uint32_t> faceIndices;
};

struct SurfaceDiagnostic {
    ClayStatusSeverity severity = CLAY_SEVERITY_WARNING;
    std::string code;
    std::string path;
    std::string message;
};

struct SurfaceEvidence {
    bool manifold = false;
    bool consistentlyWound = false;
    bool geometricSeamWelded = false;
    bool uvSeamAuthored = false;
    uint64_t vertexCount = 0u;
    uint64_t edgeCount = 0u;
    uint64_t faceCount = 0u;
    uint64_t quadCount = 0u;
    uint64_t triangleCount = 0u;
    uint64_t boundaryLoopCount = 0u;
    uint64_t connectedShellCount = 0u;
    uint64_t poleCount = 0u;
    double resolveMs = 0.0;
    double sampleMs = 0.0;
    double emitMs = 0.0;
    double validateMs = 0.0;
    std::vector<SurfaceRegion> regions;
    std::vector<ClaySurfaceResolvedSection> resolvedSections;
    std::vector<SurfaceDiagnostic> diagnostics;
    std::optional<ClaySurfaceResolvedRevolveAxis> resolvedRevolveAxis;
    std::optional<ClaySurfaceResolvedSweepAttachment> resolvedSweepAttachment;
    std::optional<ClaySurfacePatchEvidence> patchEvidence;
};

struct SurfaceMesh {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<Vec2> cornerUvs;
    std::vector<Vec3> cornerNormals;

    bool Empty() const noexcept {
        return positions.empty() || faceVertexCounts.empty();
    }
};

struct SurfaceOutput {
    SurfaceMesh mesh;
    SurfaceEvidence evidence;

    bool Empty() const noexcept { return mesh.Empty(); }
};

/** Client wrapping ClayMeshKernelsApi ("clay.mesh_kernels"). */
class MeshKernels {
public:
    MeshKernels() noexcept = default;
    explicit MeshKernels(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayMeshKernelsApi>(CLAY_IFACE_MESH_KERNELS)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayMeshKernelsApi* Raw() const noexcept { return api_; }

    /* --- Session Modeling Kernels --- */

    Result<MeshExtrudeOutcome> Extrude(const MeshEditSession& session,
                                       const ClayMeshExtrudeParams& params) const {
        if (!api_ || !api_->extrude) {
            return Result<MeshExtrudeOutcome>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        MeshExtrudeOutcome out;
        out.result.struct_size = sizeof(ClayMeshKernelResult);
        out.result.summary.struct_size = sizeof(ClayMeshPatchSummary);
        auto elemVisitor = [](void* ud,
                              const ClayMeshKernelElementsView* e) -> ClayStatus {
            auto* dst = static_cast<MeshKernelElements*>(ud);
            if (!dst || !e) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            if (e->created_vertex_ids && e->created_vertex_count > 0u) {
                dst->createdVertexIds.assign(
                    e->created_vertex_ids, e->created_vertex_ids + e->created_vertex_count);
            }
            if (e->created_edge_ids && e->created_edge_count > 0u) {
                dst->createdEdgeIds.assign(
                    e->created_edge_ids, e->created_edge_ids + e->created_edge_count);
            }
            if (e->created_face_ids && e->created_face_count > 0u) {
                dst->createdFaceIds.assign(
                    e->created_face_ids, e->created_face_ids + e->created_face_count);
            }
            if (e->front_vertex_ids && e->front_vertex_count > 0u) {
                dst->frontVertexIds.assign(
                    e->front_vertex_ids, e->front_vertex_ids + e->front_vertex_count);
            }
            if (e->front_edge_ids && e->front_edge_count > 0u) {
                dst->frontEdgeIds.assign(
                    e->front_edge_ids, e->front_edge_ids + e->front_edge_count);
            }
            if (e->cap_vertex_ids && e->cap_vertex_count > 0u) {
                dst->capVertexIds.assign(
                    e->cap_vertex_ids, e->cap_vertex_ids + e->cap_vertex_count);
            }
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->extrude(
            session.Raw(), &params, &out.result, &out.elements, +elemVisitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<MeshExtrudeOutcome>(st, "Extrude kernel failed.");
        }
        return Result<MeshExtrudeOutcome>::Success(std::move(out));
    }

    Result<ClayMeshBevelResult> Bevel(const MeshEditSession& session,
                                      const ClayMeshBevelParams& params) const {
        if (!api_ || !api_->bevel) {
            return Result<ClayMeshBevelResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshBevelResult res{};
        res.struct_size = sizeof(ClayMeshBevelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->bevel(session.Raw(), &params, &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshBevelResult>(st, "Bevel kernel failed.");
        }
        return Result<ClayMeshBevelResult>::Success(res);
    }

    Result<ClayMeshKernelResult> Bridge(const MeshEditSession& session,
                                        const ClayMeshBridgeParams& params) const {
        return RunSessionKernel(api_ ? api_->bridge : nullptr,
                                session, &params, "Bridge kernel failed.");
    }

    Result<ClayMeshKernelResult> Inset(const MeshEditSession& session,
                                       const ClayMeshInsetParams& params) const {
        return RunSessionKernel(api_ ? api_->inset : nullptr,
                                session, &params, "Inset kernel failed.");
    }

    Result<ClayMeshKernelResult> Thicken(const MeshEditSession& session,
                                         const ClayMeshThickenParams& params) const {
        return RunSessionKernel(api_ ? api_->thicken : nullptr,
                                session, &params, "Thicken kernel failed.");
    }

    Result<ClayMeshKernelResult> Dissolve(const MeshEditSession& session,
                                          const ClayMeshDissolveParams& params) const {
        return RunSessionKernel(api_ ? api_->dissolve : nullptr,
                                session, &params, "Dissolve kernel failed.");
    }

    Result<ClayMeshKernelResult> DeleteElements(
        const MeshEditSession& session,
        const ClayMeshDeleteParams& params) const {
        return RunSessionKernel(api_ ? api_->delete_elements : nullptr,
                                session, &params, "Delete elements kernel failed.");
    }

    Result<ClayMeshKernelResult> Split(const MeshEditSession& session,
                                       const ClayMeshSplitEdgesParams& params) const {
        return RunSessionKernel(api_ ? api_->split : nullptr,
                                session, &params, "Split edges kernel failed.");
    }

    Result<ClayMeshKernelResult> InsertLoop(const MeshEditSession& session,
                                            const ClayMeshInsertLoopParams& params) const {
        return RunSessionKernel(api_ ? api_->insert_loop : nullptr,
                                session, &params, "Insert edge loop kernel failed.");
    }

    Result<ClayMeshKernelResult> CutMesh(const MeshEditSession& session,
                                         const ClayMeshCutPathsParams& params) const {
        return RunSessionKernel(api_ ? api_->cut_mesh : nullptr,
                                session, &params, "Cut mesh kernel failed.");
    }

    Result<ClayMeshKernelResult> PolyCut(const MeshEditSession& session,
                                         const ClayMeshPolyCutParams& params) const {
        return RunSessionKernel(api_ ? api_->poly_cut : nullptr,
                                session, &params, "Poly cut kernel failed.");
    }

    Result<ClayMeshKernelResult> FillHole(const MeshEditSession& session,
                                          const ClayMeshFillHoleParams& params) const {
        return RunSessionKernel(api_ ? api_->fill_hole : nullptr,
                                session, &params, "Fill hole kernel failed.");
    }

    Result<ClayMeshKernelResult> GridFill(const MeshEditSession& session,
                                          const ClayMeshGridFillParams& params) const {
        return RunSessionKernel(api_ ? api_->grid_fill : nullptr,
                                session, &params, "Grid fill kernel failed.");
    }

    Result<ClayMeshKernelResult> CleanMesh(const MeshEditSession& session,
                                           const ClayMeshCleanParams& params) const {
        return RunSessionKernel(api_ ? api_->clean_mesh : nullptr,
                                session, &params, "Clean mesh kernel failed.");
    }

    Result<MeshCleanupReport> AnalyzeCleanup(ClayCommandContext* ctx,
                                             const char* primPath,
                                             bool checkZeroArea = true,
                                             bool checkNonPlanar = true) const {
        if (!api_ || !api_->analyze_cleanup) {
            return Result<MeshCleanupReport>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        MeshCleanupReport out;
        auto visitor = [](void* ud,
                          const ClayMeshCleanupReportView* r) -> ClayStatus {
            auto* dst = static_cast<MeshCleanupReport*>(ud);
            if (!dst || !r) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            dst->tolerance = r->tolerance;
            dst->duplicateFacePairCount = r->duplicate_face_pair_count;
            dst->boundaryEdgeCount = r->boundary_edge_count;
            auto copy = [](const uint32_t* p, uint64_t n, std::vector<uint32_t>& v) {
                if (p && n > 0u) {
                    v.assign(p, p + n);
                }
            };
            copy(r->zero_area_faces, r->zero_area_face_count, dst->zeroAreaFaces);
            copy(r->removable_duplicate_faces, r->removable_duplicate_face_count,
                 dst->removableDuplicateFaces);
            copy(r->isolated_vertices, r->isolated_vertex_count, dst->isolatedVertices);
            copy(r->floating_edge_vertices, r->floating_edge_vertex_count,
                 dst->floatingEdgeVertices);
            copy(r->invalid_face_loops, r->invalid_face_loop_count, dst->invalidFaceLoops);
            copy(r->non_finite_vertices, r->non_finite_vertex_count, dst->nonFiniteVertices);
            copy(r->zero_length_edges, r->zero_length_edge_count, dst->zeroLengthEdges);
            copy(r->non_planar_faces, r->non_planar_face_count, dst->nonPlanarFaces);
            copy(r->non_manifold_edges, r->non_manifold_edge_count, dst->nonManifoldEdges);
            copy(r->non_manifold_vertex_fans, r->non_manifold_vertex_fan_count,
                 dst->nonManifoldVertexFans);
            copy(r->inconsistent_winding_edges, r->inconsistent_winding_edge_count,
                 dst->inconsistentWindingEdges);
            copy(r->zero_area_candidate_vertices, r->zero_area_candidate_vertex_count,
                 dst->zeroAreaCandidateVertices);
            copy(r->duplicate_face_candidate_vertices,
                 r->duplicate_face_candidate_vertex_count,
                 dst->duplicateFaceCandidateVertices);
            copy(r->isolated_candidate_vertices, r->isolated_candidate_vertex_count,
                 dst->isolatedCandidateVertices);
            copy(r->floating_candidate_vertices, r->floating_candidate_vertex_count,
                 dst->floatingCandidateVertices);
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->analyze_cleanup(
            ctx, primPath,
            checkZeroArea ? CLAY_TRUE : CLAY_FALSE,
            checkNonPlanar ? CLAY_TRUE : CLAY_FALSE,
            &out, +visitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<MeshCleanupReport>(st, "Analyze cleanup failed.");
        }
        return Result<MeshCleanupReport>::Success(std::move(out));
    }

    Result<ClayMeshKernelResult> Smooth(const MeshEditSession& session,
                                        const ClayMeshSmoothParams& params) const {
        return RunSessionKernel(api_ ? api_->smooth : nullptr,
                                session, &params, "Smooth kernel failed.");
    }

    Result<ClayMeshKernelResult> Subdivide(const MeshEditSession& session,
                                           const ClayMeshSubdivideParams& params) const {
        return RunDualSessionKernel(api_ ? api_->subdivide : nullptr,
                                    session, &params, "Subdivide kernel failed.");
    }

    Result<MeshTopologyOutput> SubdivideTopology(
        const ClayMeshKernelTopologyInput& input,
        const ClayMeshSubdivideParams& params,
        ClayMeshKernelCancelFn cancelFn = nullptr,
        void* cancelUserData = nullptr) const {
        return RunDualTopologyKernel(api_ ? api_->subdivide : nullptr,
                                     input, &params, cancelFn, cancelUserData,
                                     "Subdivide topology kernel failed.");
    }

    Result<ClayMeshKernelResult> Mirror(const MeshEditSession& session,
                                        const ClayMeshMirrorParams& params) const {
        return RunDualSessionKernel(api_ ? api_->mirror : nullptr,
                                    session, &params, "Mirror kernel failed.");
    }

    Result<MeshTopologyOutput> MirrorTopology(
        const ClayMeshKernelTopologyInput& input,
        const ClayMeshMirrorParams& params,
        ClayMeshKernelCancelFn cancelFn = nullptr,
        void* cancelUserData = nullptr) const {
        return RunDualTopologyKernel(api_ ? api_->mirror : nullptr,
                                     input, &params, cancelFn, cancelUserData,
                                     "Mirror topology kernel failed.");
    }

    Result<ClayMeshKernelResult> Poke(const MeshEditSession& session,
                                      const ClayMeshPokeParams& params) const {
        return RunSessionKernel(api_ ? api_->poke : nullptr,
                                session, &params, "Poke kernel failed.");
    }

    Result<ClayMeshKernelResult> Triangulate(
        const MeshEditSession& session,
        std::span<const uint32_t> faceIds) const {
        if (!api_ || !api_->triangulate) {
            return Result<ClayMeshKernelResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshKernelResult res{};
        res.struct_size = sizeof(ClayMeshKernelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->triangulate(
            session.Raw(),
            faceIds.empty() ? nullptr : faceIds.data(),
            static_cast<uint64_t>(faceIds.size()), &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshKernelResult>(st, "Triangulate kernel failed.");
        }
        return Result<ClayMeshKernelResult>::Success(res);
    }

    Result<ClayMeshKernelResult> Quadrangulate(const MeshEditSession& session,
                                               std::span<const uint32_t> faceIds,
                                               float maxAngleDegrees = 40.0f) const {
        if (!api_ || !api_->quadrangulate) {
            return Result<ClayMeshKernelResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshKernelResult res{};
        res.struct_size = sizeof(ClayMeshKernelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->quadrangulate(
            session.Raw(),
            faceIds.empty() ? nullptr : faceIds.data(),
            static_cast<uint64_t>(faceIds.size()), maxAngleDegrees, &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshKernelResult>(
                st, "Quadrangulate kernel failed.");
        }
        return Result<ClayMeshKernelResult>::Success(res);
    }

    Result<ClayMeshRetessellateResult> Retessellate(
        const MeshEditSession& session,
        const ClayMeshRetessellateParams& params) const {
        if (!api_ || !api_->retessellate) {
            return Result<ClayMeshRetessellateResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshRetessellateResult res{};
        res.struct_size = sizeof(ClayMeshRetessellateResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->retessellate(session.Raw(), &params, &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshRetessellateResult>(
                st, "Retessellate kernel failed.");
        }
        return Result<ClayMeshRetessellateResult>::Success(res);
    }

    Result<ClayMeshKernelResult> MergeVertices(
        const MeshEditSession& session,
        const ClayMeshMergeVerticesParams& params) const {
        return RunSessionKernel(api_ ? api_->merge_vertices : nullptr,
                                session, &params, "Merge vertices kernel failed.");
    }

    Result<ClayMeshKernelResult> WeldEdges(const MeshEditSession& session,
                                           const ClayMeshWeldEdgesParams& params) const {
        return RunSessionKernel(api_ ? api_->weld_edges : nullptr,
                                session, &params, "Weld edges kernel failed.");
    }

    Result<ClayMeshKernelResult> Detach(const MeshEditSession& session,
                                        const ClayMeshDetachParams& params) const {
        return RunSessionKernel(api_ ? api_->detach : nullptr,
                                session, &params, "Detach kernel failed.");
    }

    Result<std::vector<std::string>> SeparateShells(
        ClayCommandContext* ctx,
        const char* primPath,
        const ClayMeshSeparateShellsParams& params) const {
        if (!api_ || !api_->separate_shells) {
            return Result<std::vector<std::string>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        std::vector<std::string> created;
        auto visitor = [](void* ud, const char* const* strs, uint32_t n) -> ClayStatus {
            auto* dst = static_cast<std::vector<std::string>*>(ud);
            dst->reserve(n);
            for (uint32_t i = 0; i < n; ++i) {
                dst->emplace_back(strs[i] ? strs[i] : "");
            }
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->separate_shells(
            ctx, primPath, &params, &created, +visitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::vector<std::string>>(
                st, "Separate shells kernel failed.");
        }
        return Result<std::vector<std::string>>::Success(std::move(created));
    }

    Result<std::string> CombineMeshes(ClayCommandContext* ctx,
                                      const ClayMeshCombineMeshesParams& params) const {
        if (!api_ || !api_->combine_meshes) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        StringByteWriter pathWriter;
        ErrorScope err;
        const ClayStatus st =
            api_->combine_meshes(ctx, &params, pathWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Combine meshes kernel failed.");
        }
        return Result<std::string>::Success(pathWriter.Take());
    }

    Result<ClayMeshKernelResult> Reduce(const MeshEditSession& session,
                                        const ClayMeshReduceParams& params) const {
        return RunDualSessionKernel(api_ ? api_->reduce : nullptr,
                                    session, &params, "Reduce kernel failed.");
    }

    Result<MeshTopologyOutput> ReduceTopology(
        const ClayMeshKernelTopologyInput& input,
        const ClayMeshReduceParams& params,
        ClayMeshKernelCancelFn cancelFn = nullptr,
        void* cancelUserData = nullptr) const {
        return RunDualTopologyKernel(api_ ? api_->reduce : nullptr,
                                     input, &params, cancelFn, cancelUserData,
                                     "Reduce topology kernel failed.");
    }

    Result<ClayMeshKernelResult> Remesh(const MeshEditSession& session,
                                        const ClayMeshRemeshParams& params) const {
        return RunDualSessionKernel(api_ ? api_->remesh : nullptr,
                                    session, &params, "Remesh kernel failed.");
    }

    Result<MeshTopologyOutput> RemeshTopology(
        const ClayMeshKernelTopologyInput& input,
        const ClayMeshRemeshParams& params,
        ClayMeshKernelCancelFn cancelFn = nullptr,
        void* cancelUserData = nullptr) const {
        return RunDualTopologyKernel(api_ ? api_->remesh : nullptr,
                                     input, &params, cancelFn, cancelUserData,
                                     "Remesh topology kernel failed.");
    }

    Result<ClayMeshKernelResult> Retopologize(
        const MeshEditSession& session,
        const ClayMeshRetopologizeParams& params) const {
        return RunDualSessionKernel(api_ ? api_->retopologize : nullptr,
                                    session, &params, "Retopologize kernel failed.");
    }

    Result<MeshTopologyOutput> RetopologizeTopology(
        const ClayMeshKernelTopologyInput& input,
        const ClayMeshRetopologizeParams& params,
        ClayMeshKernelCancelFn cancelFn = nullptr,
        void* cancelUserData = nullptr) const {
        return RunDualTopologyKernel(api_ ? api_->retopologize : nullptr,
                                     input, &params, cancelFn, cancelUserData,
                                     "Retopologize topology kernel failed.");
    }

    Result<ClayMeshKernelResult> Crease(const MeshEditSession& session,
                                        const ClayMeshCreaseParams& params) const {
        return RunSessionKernel(api_ ? api_->crease : nullptr,
                                session, &params, "Crease kernel failed.");
    }

    Result<ClayMeshKernelResult> FlipNormals(
        const MeshEditSession& session,
        std::span<const uint32_t> faceIds = {}) const {
        if (!api_ || !api_->flip_normals) {
            return Result<ClayMeshKernelResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshKernelResult res{};
        res.struct_size = sizeof(ClayMeshKernelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->flip_normals(
            session.Raw(),
            faceIds.empty() ? nullptr : faceIds.data(),
            static_cast<uint64_t>(faceIds.size()), &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshKernelResult>(st, "Flip normals failed.");
        }
        return Result<ClayMeshKernelResult>::Success(res);
    }

    Result<ClayMeshKernelResult> RecalculateNormals(
        const MeshEditSession& session,
        const ClayMeshNormalsParams& params) const {
        return RunSessionKernel(api_ ? api_->recalculate_normals : nullptr,
                                session, &params, "Recalculate normals failed.");
    }

    Result<ClayMeshKernelResult> SculptSmoothMask(
        const MeshEditSession& session,
        const ClayMeshSculptSmoothMaskParams& params) const {
        return RunSessionKernel(api_ ? api_->sculpt_smooth_mask : nullptr,
                                session, &params, "Sculpt smooth mask failed.");
    }

    Result<ClayMeshKernelResult> SewEdges(const MeshEditSession& session,
                                          const ClayMeshSewEdgesParams& params) const {
        return RunSessionKernel(api_ ? api_->sew_edges : nullptr,
                                session, &params, "Sew edges kernel failed.");
    }

    Result<ClayMeshKernelResult> SlideComponents(
        const MeshEditSession& session,
        const ClayMeshSlideParams& params) const {
        return RunSessionKernel(api_ ? api_->slide_components : nullptr,
                                session, &params, "Slide components kernel failed.");
    }

    Result<ClayMeshKernelResult> SpinEdge(const MeshEditSession& session,
                                          std::span<const uint32_t> edgeIds,
                                          bool counterClockwise = false) const {
        if (!api_ || !api_->spin_edge) {
            return Result<ClayMeshKernelResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshKernelResult res{};
        res.struct_size = sizeof(ClayMeshKernelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = api_->spin_edge(
            session.Raw(),
            edgeIds.empty() ? nullptr : edgeIds.data(),
            static_cast<uint64_t>(edgeIds.size()),
            counterClockwise ? CLAY_TRUE : CLAY_FALSE,
            &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshKernelResult>(st, "Spin edge kernel failed.");
        }
        return Result<ClayMeshKernelResult>::Success(res);
    }

    Result<std::string> CreateMeshFromTopology(
        ClayCommandContext* ctx,
        const char* name,
        const char* parentPathOrNull,
        const SurfaceMesh& mesh) const {
        if (!api_ || !api_->create_mesh_from_topology) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(mesh.positions.size());
        for (const Vec3& p : mesh.positions) {
            rawPos.push_back(p);
        }
        std::vector<ClayVec2> rawUvs;
        rawUvs.reserve(mesh.cornerUvs.size());
        for (const Vec2& uv : mesh.cornerUvs) {
            rawUvs.push_back(uv);
        }
        std::vector<ClayVec3> rawNormals;
        rawNormals.reserve(mesh.cornerNormals.size());
        for (const Vec3& n : mesh.cornerNormals) {
            rawNormals.push_back(n);
        }

        ClaySurfaceMeshView view{};
        view.struct_size = sizeof(ClaySurfaceMeshView);
        view.positions = rawPos.empty() ? nullptr : rawPos.data();
        view.vertex_count = static_cast<uint64_t>(rawPos.size());
        view.face_vertex_counts =
            mesh.faceVertexCounts.empty() ? nullptr : mesh.faceVertexCounts.data();
        view.face_count = static_cast<uint64_t>(mesh.faceVertexCounts.size());
        view.face_vertex_indices =
            mesh.faceVertexIndices.empty() ? nullptr : mesh.faceVertexIndices.data();
        view.index_count = static_cast<uint64_t>(mesh.faceVertexIndices.size());
        view.corner_uvs = rawUvs.empty() ? nullptr : rawUvs.data();
        view.corner_uv_count = static_cast<uint64_t>(rawUvs.size());
        view.corner_normals = rawNormals.empty() ? nullptr : rawNormals.data();
        view.corner_normal_count = static_cast<uint64_t>(rawNormals.size());

        StringByteWriter pathWriter;
        ErrorScope err;
        const ClayStatus st = api_->create_mesh_from_topology(
            ctx, name, parentPathOrNull, &view, pathWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Create mesh from topology failed.");
        }
        return Result<std::string>::Success(pathWriter.Take());
    }

    /* --- 100% Typed Binary Surface Modeling Kernels --- */

    Result<SurfaceOutput> RevolveSurface(ClayCommandContext* ctx,
                                         const ClayCurveRailInput& profile,
                                         const ClaySurfaceRevolveParams& params) const {
        if (!api_ || !api_->revolve_surface) {
            return Result<SurfaceOutput>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        SurfaceOutput out;
        ErrorScope err;
        const ClayStatus st = api_->revolve_surface(
            ctx, &profile, &params, &out, &CopySurfaceOutput, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<SurfaceOutput>(st, "Revolve surface failed.");
        }
        return Result<SurfaceOutput>::Success(std::move(out));
    }

    Result<SurfaceOutput> LoftSurface(
        ClayCommandContext* ctx,
        std::span<const ClaySurfaceLoftSectionInput> sections,
        const ClaySurfaceLoftParams& params) const {
        if (!api_ || !api_->loft_surface) {
            return Result<SurfaceOutput>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        SurfaceOutput out;
        ErrorScope err;
        const ClayStatus st = api_->loft_surface(
            ctx, sections.empty() ? nullptr : sections.data(),
            static_cast<uint64_t>(sections.size()), &params,
            &out, &CopySurfaceOutput, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<SurfaceOutput>(st, "Loft surface failed.");
        }
        return Result<SurfaceOutput>::Success(std::move(out));
    }

    Result<SurfaceOutput> SweepSurface(
        ClayCommandContext* ctx,
        const ClayCurveRailInput& path,
        const ClayCurveRailInput* profileRailOrNull,
        const ClaySurfaceSweepParams& params) const {
        if (!api_ || !api_->sweep_surface) {
            return Result<SurfaceOutput>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        SurfaceOutput out;
        ErrorScope err;
        const ClayStatus st = api_->sweep_surface(
            ctx, &path, profileRailOrNull, &params,
            &out, &CopySurfaceOutput, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<SurfaceOutput>(st, "Sweep surface failed.");
        }
        return Result<SurfaceOutput>::Success(std::move(out));
    }

    Result<SurfaceOutput> ExtrudeCurveSurface(
        ClayCommandContext* ctx,
        const ClayCurveRailInput& profile,
        const ClaySurfaceExtrudeCurveParams& params) const {
        if (!api_ || !api_->extrude_curve_surface) {
            return Result<SurfaceOutput>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        SurfaceOutput out;
        ErrorScope err;
        const ClayStatus st = api_->extrude_curve_surface(
            ctx, &profile, &params, &out, &CopySurfaceOutput, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<SurfaceOutput>(st, "Extrude curve surface failed.");
        }
        return Result<SurfaceOutput>::Success(std::move(out));
    }

    Result<SurfaceOutput> PatchSurface(
        ClayCommandContext* ctx,
        std::span<const ClaySurfacePatchBoundaryInput> boundaries,
        const ClaySurfacePatchParams& params) const {
        if (!api_ || !api_->patch_surface) {
            return Result<SurfaceOutput>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        SurfaceOutput out;
        ErrorScope err;
        const ClayStatus st = api_->patch_surface(
            ctx, boundaries.empty() ? nullptr : boundaries.data(),
            static_cast<uint64_t>(boundaries.size()), &params,
            &out, &CopySurfaceOutput, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<SurfaceOutput>(st, "Patch surface failed.");
        }
        return Result<SurfaceOutput>::Success(std::move(out));
    }

private:
    template <typename TParams>
    static Result<ClayMeshKernelResult> RunSessionKernel(
        ClayStatus (CLAY_EXT_CALL *fn)(ClayMeshEditSession*,
                                       const TParams*,
                                       ClayMeshKernelResult*,
                                       ClayErrorBuffer*),
        const MeshEditSession& session,
        const TParams* params,
        const char* fallbackErr) {
        if (!fn) {
            return Result<ClayMeshKernelResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshKernelResult res{};
        res.struct_size = sizeof(ClayMeshKernelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = fn(session.Raw(), params, &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshKernelResult>(st, fallbackErr);
        }
        return Result<ClayMeshKernelResult>::Success(res);
    }

    template <typename TParams>
    static Result<ClayMeshKernelResult> RunDualSessionKernel(
        ClayStatus (CLAY_EXT_CALL *fn)(const ClayMeshKernelTarget*,
                                       const TParams*,
                                       ClayMeshKernelResult*,
                                       ClayErrorBuffer*),
        const MeshEditSession& session,
        const TParams* params,
        const char* fallbackErr) {
        if (!fn) {
            return Result<ClayMeshKernelResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        ClayMeshKernelTarget target{};
        target.struct_size = sizeof(ClayMeshKernelTarget);
        target.session = session.Raw();
        ClayMeshKernelResult res{};
        res.struct_size = sizeof(ClayMeshKernelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = fn(&target, params, &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ClayMeshKernelResult>(st, fallbackErr);
        }
        return Result<ClayMeshKernelResult>::Success(res);
    }

    template <typename TParams>
    static Result<MeshTopologyOutput> RunDualTopologyKernel(
        ClayStatus (CLAY_EXT_CALL *fn)(const ClayMeshKernelTarget*,
                                       const TParams*,
                                       ClayMeshKernelResult*,
                                       ClayErrorBuffer*),
        const ClayMeshKernelTopologyInput& input,
        const TParams* params,
        ClayMeshKernelCancelFn cancelFn,
        void* cancelUserData,
        const char* fallbackErr) {
        if (!fn) {
            return Result<MeshTopologyOutput>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_kernels.");
        }
        MeshTopologyOutput out;
        ClayMeshKernelTarget target{};
        target.struct_size = sizeof(ClayMeshKernelTarget);
        target.topology_input = &input;
        target.is_cancelled = cancelFn;
        target.cancel_user_data = cancelUserData;
        target.topology_visitor = &CopyTopologyOutput;
        target.topology_user_data = &out;

        ClayMeshKernelResult res{};
        res.struct_size = sizeof(ClayMeshKernelResult);
        res.summary.struct_size = sizeof(ClayMeshPatchSummary);
        ErrorScope err;
        const ClayStatus st = fn(&target, params, &res, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<MeshTopologyOutput>(st, fallbackErr);
        }
        return Result<MeshTopologyOutput>::Success(std::move(out));
    }

    static ClayStatus CLAY_EXT_CALL CopyTopologyOutput(
        void* ud,
        const ClayMeshKernelTopologyOutputView* view) {
        auto* dst = static_cast<MeshTopologyOutput*>(ud);
        if (!dst || !view) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        dst->quadCount = view->quad_count;
        dst->triangleCount = view->triangle_count;
        dst->positions.clear();
        if (view->positions && view->vertex_count > 0u) {
            dst->positions.reserve(static_cast<size_t>(view->vertex_count));
            for (uint64_t i = 0; i < view->vertex_count; ++i) {
                dst->positions.emplace_back(view->positions[i]);
            }
        }
        if (view->face_vertex_counts && view->face_count > 0u) {
            dst->faceVertexCounts.assign(
                view->face_vertex_counts, view->face_vertex_counts + view->face_count);
        }
        if (view->face_vertex_indices && view->index_count > 0u) {
            dst->faceVertexIndices.assign(
                view->face_vertex_indices, view->face_vertex_indices + view->index_count);
        }
        if (view->vertex_source_offsets && view->vertex_count > 0u) {
            dst->vertexSourceOffsets.assign(
                view->vertex_source_offsets,
                view->vertex_source_offsets + view->vertex_count + 1u);
            const uint32_t totalSources = dst->vertexSourceOffsets.back();
            if (view->vertex_source_indices && totalSources > 0u) {
                dst->vertexSourceIndices.assign(
                    view->vertex_source_indices,
                    view->vertex_source_indices + totalSources);
            }
            if (view->vertex_source_weights && totalSources > 0u) {
                dst->vertexSourceWeights.assign(
                    view->vertex_source_weights,
                    view->vertex_source_weights + totalSources);
            }
        }
        if (view->face_sources && view->face_count > 0u) {
            dst->faceSources.assign(
                view->face_sources, view->face_sources + view->face_count);
        }
        if (view->face_mirrored && view->face_count > 0u) {
            dst->faceMirrored.assign(
                view->face_mirrored, view->face_mirrored + view->face_count);
        }
        if (view->corner_sources && view->index_count > 0u) {
            dst->cornerSources.assign(
                view->corner_sources, view->corner_sources + view->index_count);
        }
        return CLAY_OK;
    }

    static ClayStatus CLAY_EXT_CALL CopySurfaceOutput(
        void* ud,
        const ClaySurfaceOutputView* view) {
        auto* dst = static_cast<SurfaceOutput*>(ud);
        if (!dst || !view) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        const ClaySurfaceMeshView& m = view->mesh;
        dst->mesh.positions.clear();
        if (m.positions && m.vertex_count > 0u) {
            dst->mesh.positions.reserve(static_cast<size_t>(m.vertex_count));
            for (uint64_t i = 0; i < m.vertex_count; ++i) {
                dst->mesh.positions.emplace_back(m.positions[i]);
            }
        }
        if (m.face_vertex_counts && m.face_count > 0u) {
            dst->mesh.faceVertexCounts.assign(
                m.face_vertex_counts, m.face_vertex_counts + m.face_count);
        }
        if (m.face_vertex_indices && m.index_count > 0u) {
            dst->mesh.faceVertexIndices.assign(
                m.face_vertex_indices, m.face_vertex_indices + m.index_count);
        }
        dst->mesh.cornerUvs.clear();
        if (m.corner_uvs && m.corner_uv_count > 0u) {
            dst->mesh.cornerUvs.reserve(static_cast<size_t>(m.corner_uv_count));
            for (uint64_t i = 0; i < m.corner_uv_count; ++i) {
                dst->mesh.cornerUvs.emplace_back(m.corner_uvs[i]);
            }
        }
        dst->mesh.cornerNormals.clear();
        if (m.corner_normals && m.corner_normal_count > 0u) {
            dst->mesh.cornerNormals.reserve(static_cast<size_t>(m.corner_normal_count));
            for (uint64_t i = 0; i < m.corner_normal_count; ++i) {
                dst->mesh.cornerNormals.emplace_back(m.corner_normals[i]);
            }
        }

        const ClaySurfaceEvidenceView& e = view->evidence;
        dst->evidence.manifold = e.manifold != CLAY_FALSE;
        dst->evidence.consistentlyWound = e.consistently_wound != CLAY_FALSE;
        dst->evidence.geometricSeamWelded = e.geometric_seam_welded != CLAY_FALSE;
        dst->evidence.uvSeamAuthored = e.uv_seam_authored != CLAY_FALSE;
        dst->evidence.vertexCount = e.vertex_count;
        dst->evidence.edgeCount = e.edge_count;
        dst->evidence.faceCount = e.face_count;
        dst->evidence.quadCount = e.quad_count;
        dst->evidence.triangleCount = e.triangle_count;
        dst->evidence.boundaryLoopCount = e.boundary_loop_count;
        dst->evidence.connectedShellCount = e.connected_shell_count;
        dst->evidence.poleCount = e.pole_count;
        dst->evidence.resolveMs = e.resolve_ms;
        dst->evidence.sampleMs = e.sample_ms;
        dst->evidence.emitMs = e.emit_ms;
        dst->evidence.validateMs = e.validate_ms;
        dst->evidence.regions.clear();
        if (e.regions && e.region_count > 0u) {
            dst->evidence.regions.reserve(static_cast<size_t>(e.region_count));
            for (uint64_t i = 0; i < e.region_count; ++i) {
                SurfaceRegion reg;
                reg.name = e.regions[i].name ? e.regions[i].name : "";
                if (e.regions[i].face_indices && e.regions[i].face_count > 0u) {
                    reg.faceIndices.assign(
                        e.regions[i].face_indices,
                        e.regions[i].face_indices + e.regions[i].face_count);
                }
                dst->evidence.regions.push_back(std::move(reg));
            }
        }
        dst->evidence.resolvedSections.clear();
        if (e.resolved_sections && e.resolved_section_count > 0u) {
            dst->evidence.resolvedSections.assign(
                e.resolved_sections, e.resolved_sections + e.resolved_section_count);
        }
        dst->evidence.diagnostics.clear();
        if (e.diagnostics && e.diagnostic_count > 0u) {
            dst->evidence.diagnostics.reserve(static_cast<size_t>(e.diagnostic_count));
            for (uint64_t i = 0; i < e.diagnostic_count; ++i) {
                dst->evidence.diagnostics.push_back(SurfaceDiagnostic{
                    static_cast<ClayStatusSeverity>(e.diagnostics[i].severity),
                    e.diagnostics[i].code ? e.diagnostics[i].code : "",
                    e.diagnostics[i].path ? e.diagnostics[i].path : "",
                    e.diagnostics[i].message ? e.diagnostics[i].message : ""
                });
            }
        }
        if (e.has_resolved_revolve_axis != CLAY_FALSE) {
            dst->evidence.resolvedRevolveAxis = e.resolved_revolve_axis;
        }
        if (e.has_resolved_sweep_attachment != CLAY_FALSE) {
            dst->evidence.resolvedSweepAttachment = e.resolved_sweep_attachment;
        }
        if (e.has_patch_evidence != CLAY_FALSE) {
            dst->evidence.patchEvidence = e.patch_evidence;
        }
        return CLAY_OK;
    }

    const ClayMeshKernelsApi* api_ = nullptr;
};

} // namespace clay::ext
