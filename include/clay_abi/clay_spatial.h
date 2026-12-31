/**
 * @file clay_abi/clay_spatial.h
 * @brief Canonical C11 ABI for multi-prim BVH acceleration, batched raycast /
 *        closest-point / sphere overlap queries, geodesics, surface sliding,
 *        and the host Symmetry Service ("clay.spatial", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_SPATIAL_H
#define CLAY_ABI_CLAY_SPATIAL_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_SPATIAL "clay.spatial"

CLAY_ABI_BEGIN_DECLS

/** Opaque multi-prim BVH handle (CLAY_INVALID_HANDLE == invalid). */
typedef uint64_t ClaySpatialBvhHandle;

typedef enum ClaySpatialMeshSource {
    /** Post-modifier / post-deformer evaluated geometry. */
    CLAY_SPATIAL_EVALUATED = 0,
    /** Authored source / rest geometry. */
    CLAY_SPATIAL_REST = 1
} ClaySpatialMeshSource;

typedef enum ClaySymmetryAxis {
    CLAY_SYMMETRY_AXIS_X = 0,
    CLAY_SYMMETRY_AXIS_Y = 1,
    CLAY_SYMMETRY_AXIS_Z = 2
} ClaySymmetryAxis;

typedef enum ClaySymmetryTopologyMode {
    CLAY_SYMMETRY_TOPO_SPATIAL = 0,
    CLAY_SYMMETRY_TOPO_TOPOLOGICAL = 1
} ClaySymmetryTopologyMode;

/** Descriptor for building a single- or multi-prim BVH assembly. */
typedef struct ClaySpatialBvhDesc {
    uint32_t struct_size;
    uint32_t prim_count;
    uint32_t mesh_source; /* ClaySpatialMeshSource */
    ClayBool world_space;
    uint8_t reserved0[3];
    const char* const* prim_paths;
} ClaySpatialBvhDesc;

/** Surface hit returned by raycast, closest-point, and sphere-overlap queries. */
typedef struct ClaySpatialHit {
    uint32_t struct_size;
    ClayBool hit;
    uint8_t reserved0[3];
    uint32_t prim_index;     /* Index into prim_paths passed to acquire_bvh */
    uint32_t face_id;        /* Stable FaceId or CLAY_INVALID_INDEX */
    int32_t face_index;      /* Dense polygon index */
    int32_t triangle_index;  /* Dense triangle index */
    float distance;
    ClayVec3 point;
    ClayVec3 normal;
    ClayVec3 barycentric;
} ClaySpatialHit;

/** Active host symmetry state for modeling, sculpting, retopo, and grooming. */
typedef struct ClaySymmetrySettings {
    uint32_t struct_size;
    ClayBool enabled;
    uint8_t reserved0[3];
    uint32_t axis;          /* ClaySymmetryAxis */
    uint32_t topology_mode; /* ClaySymmetryTopologyMode */
    float tolerance;
    ClayVec3 pivot_world;
} ClaySymmetrySettings;

typedef ClayStatus (CLAY_EXT_CALL *ClaySpatialHitListVisitorFn)(
    void* user_data,
    const ClaySpatialHit* hits,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClaySpatialGeodesicVisitorFn)(
    void* user_data,
    const uint32_t* vertex_ids,
    const float* weights,
    const float* distances,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClaySpatialIdListVisitorFn)(
    void* user_data,
    const uint32_t* ids,
    uint64_t count);

/**
 * Canonical spatial query, geodesic, and symmetry service API
 * ("clay.spatial", Host ABI 1.0).
 */
typedef struct ClaySpatialApi {
    uint32_t struct_size;

    /* --- Multi-Prim BVH Assembly & Batched Queries --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *acquire_bvh)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx_or_null,
        const ClaySpatialBvhDesc* desc,
        ClaySpatialBvhHandle* out_bvh,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *release_bvh)(
        ClayOwnerToken owner,
        ClaySpatialBvhHandle bvh);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *raycast)(
        ClaySpatialBvhHandle bvh,
        ClayRay3 ray,
        float max_distance,
        ClaySpatialHit* out_hit);

    /** Batched raycast writing `ray_count` results into caller-allocated `out_hits`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *raycast_batch)(
        ClaySpatialBvhHandle bvh,
        const ClayRay3* rays,
        uint64_t ray_count,
        float max_distance,
        ClaySpatialHit* out_hits);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *closest_point)(
        ClaySpatialBvhHandle bvh,
        ClayVec3 query_point,
        float max_distance,
        ClaySpatialHit* out_hit);

    /** Batched closest-point query writing `point_count` results into `out_hits`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *closest_point_batch)(
        ClaySpatialBvhHandle bvh,
        const ClayVec3* query_points,
        uint64_t point_count,
        float max_distance,
        ClaySpatialHit* out_hits);

    /** Reports all triangles/faces overlapping sphere `(center, radius)`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *sphere_overlap)(
        ClaySpatialBvhHandle bvh,
        ClayVec3 center,
        float radius,
        void* user_data,
        ClaySpatialHitListVisitorFn visitor);

    /* --- Geodesics & Surface Navigation --- */

    /** Computes single- or multi-source geodesic distances and falloff weights. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *geodesic_distances)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const uint32_t* seed_vertex_ids,
        uint64_t seed_count,
        float max_distance,
        ClayBool smooth_falloff,
        void* user_data,
        ClaySpatialGeodesicVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /** Computes the shortest edge/vertex path along `prim_path` between two vertices. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *shortest_path)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        uint32_t start_vertex_id,
        uint32_t end_vertex_id,
        void* user_data,
        ClaySpatialIdListVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /** Projects/slides target positions along the connected surface around source vertices. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *surface_slide)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const uint32_t* source_vertex_ids,
        const ClayVec3* target_positions,
        uint64_t count,
        ClayVec3* out_projected_positions,
        ClayErrorBuffer* out_error);

    /* --- Host Symmetry Service --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_symmetry_settings)(
        ClayCommandContext* ctx_or_null,
        ClaySymmetrySettings* out_settings);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_symmetry_settings)(
        ClayCommandContext* ctx_or_null,
        const ClaySymmetrySettings* settings,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *mirror_position)(
        const ClaySymmetrySettings* settings,
        ClayVec3 position,
        ClayVec3* out_mirrored);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *mirror_direction)(
        const ClaySymmetrySettings* settings,
        ClayVec3 direction,
        ClayVec3* out_mirrored);

    /**
     * Resolves symmetric counterpart vertex IDs (CLAY_INVALID_INDEX when unmatched).
     * Pass NULL for `settings_or_null` to use active host symmetry settings.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *find_symmetric_vertices)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClaySymmetrySettings* settings_or_null,
        const uint32_t* vertex_ids,
        uint64_t count,
        uint32_t* out_symmetric_ids,
        ClayErrorBuffer* out_error);

    /** Resolves symmetric counterpart edge IDs (CLAY_INVALID_INDEX when unmatched). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *find_symmetric_edges)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClaySymmetrySettings* settings_or_null,
        const uint32_t* edge_ids,
        uint64_t count,
        uint32_t* out_symmetric_ids,
        ClayErrorBuffer* out_error);

    /** Resolves symmetric counterpart face IDs (CLAY_INVALID_INDEX when unmatched). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *find_symmetric_faces)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClaySymmetrySettings* settings_or_null,
        const uint32_t* face_ids,
        uint64_t count,
        uint32_t* out_symmetric_ids,
        ClayErrorBuffer* out_error);
} ClaySpatialApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_SPATIAL_H */
