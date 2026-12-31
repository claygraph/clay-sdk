/**
 * @file clay_abi/clay_mesh_kernels.h
 * @brief Canonical C11 ABI for strongly typed binary modeling and surface
 *        generation kernels ("clay.mesh_kernels", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 * Zero JSON-over-ABI serialization: every parameter, metric, cleanup report,
 * provenance table, and surface generation evidence record flows through
 * strictly typed binary C11 structs.
 */
#ifndef CLAY_ABI_CLAY_MESH_KERNELS_H
#define CLAY_ABI_CLAY_MESH_KERNELS_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"
#include "clay_abi/clay_curves.h"
#include "clay_abi/clay_mesh_edit.h"

#define CLAY_IFACE_MESH_KERNELS "clay.mesh_kernels"

CLAY_ABI_BEGIN_DECLS

/* ========================================================================= */
/* Modeling Kernel Enums                                                     */
/* ========================================================================= */

typedef enum ClayMeshExtrudeMode {
    CLAY_MESH_EXTRUDE_AVERAGE = 0,
    CLAY_MESH_EXTRUDE_NORMAL = 1,
    CLAY_MESH_EXTRUDE_FACE = 2
} ClayMeshExtrudeMode;

typedef enum ClayMeshExtrudeGrouping {
    CLAY_MESH_EXTRUDE_GROUP_CONNECTED = 0,
    CLAY_MESH_EXTRUDE_GROUP_SEPARATE = 1
} ClayMeshExtrudeGrouping;

typedef enum ClayMeshEdgeExtrudeDirection {
    CLAY_MESH_EDGE_EXTRUDE_OUTWARD = 0,
    CLAY_MESH_EDGE_EXTRUDE_NORMAL = 1
} ClayMeshEdgeExtrudeDirection;

typedef enum ClayMeshBridgeMode {
    CLAY_MESH_BRIDGE_ZIPPER = 0,
    CLAY_MESH_BRIDGE_PATCH = 1
} ClayMeshBridgeMode;

typedef enum ClayMeshThicknessPlacement {
    CLAY_MESH_THICKNESS_POSITIVE = 0,
    CLAY_MESH_THICKNESS_NEGATIVE = 1,
    CLAY_MESH_THICKNESS_CENTERED = 2
} ClayMeshThicknessPlacement;

typedef enum ClayMeshNormalOp {
    CLAY_MESH_NORMALS_CONFORM = 0,
    CLAY_MESH_NORMALS_AVERAGE = 1,
    CLAY_MESH_NORMALS_FLAT = 2,
    CLAY_MESH_NORMALS_CLEAR = 3,
    CLAY_MESH_NORMALS_RECALCULATE = 4
} ClayMeshNormalOp;

/* ========================================================================= */
/* Surface Modeling Enums                                                    */
/* ========================================================================= */

typedef enum ClaySurfaceWinding {
    CLAY_SURFACE_WINDING_CCW = 0,
    CLAY_SURFACE_WINDING_CW = 1
} ClaySurfaceWinding;

typedef enum ClaySurfaceCapMode {
    CLAY_SURFACE_CAP_DELAUNAY = 0,
    CLAY_SURFACE_CAP_NGON = 1,
    CLAY_SURFACE_CAP_POLE = 2,
    CLAY_SURFACE_CAP_GRID_FILL = 3
} ClaySurfaceCapMode;

typedef enum ClaySurfaceRevolveAxisMode {
    CLAY_REVOLVE_AXIS_OPEN_ENDS = 0,
    CLAY_REVOLVE_AXIS_DIRECTIONAL = 1,
    CLAY_REVOLVE_AXIS_EXPLICIT = 2
} ClaySurfaceRevolveAxisMode;

typedef enum ClaySurfaceRevolveAxisSpace {
    CLAY_REVOLVE_SPACE_LOCAL = 0,
    CLAY_REVOLVE_SPACE_GLOBAL = 1
} ClaySurfaceRevolveAxisSpace;

typedef enum ClaySurfaceRevolveAnchorMode {
    CLAY_REVOLVE_ANCHOR_NEAREST_ENDPOINT = 0,
    CLAY_REVOLVE_ANCHOR_CURVE_ORIGIN = 1,
    CLAY_REVOLVE_ANCHOR_BOUNDS_CENTER = 2,
    CLAY_REVOLVE_ANCHOR_START_POINT = 3,
    CLAY_REVOLVE_ANCHOR_END_POINT = 4,
    CLAY_REVOLVE_ANCHOR_POINT = 5,
    CLAY_REVOLVE_ANCHOR_OPEN_ENDS = 6,
    CLAY_REVOLVE_ANCHOR_EXPLICIT = 7
} ClaySurfaceRevolveAnchorMode;

typedef enum ClaySurfaceLoftCorrespondence {
    CLAY_LOFT_CORR_EXPLICIT = 0,
    CLAY_LOFT_CORR_AUTOMATIC = 1
} ClaySurfaceLoftCorrespondence;

typedef enum ClaySurfaceSweepProfileKind {
    CLAY_SWEEP_PROFILE_RAIL = 0,
    CLAY_SWEEP_PROFILE_CIRCLE = 1,
    CLAY_SWEEP_PROFILE_RECTANGLE = 2,
    CLAY_SWEEP_PROFILE_RIBBON = 3
} ClaySurfaceSweepProfileKind;

typedef enum ClaySurfacePatchBoundaryKind {
    CLAY_PATCH_BOUNDARY_CLOSED_RAIL = 0,
    CLAY_PATCH_BOUNDARY_FOUR_SIDES = 1
} ClaySurfacePatchBoundaryKind;

typedef enum ClaySurfacePatchTopologyMode {
    CLAY_PATCH_TOPO_AUTOMATIC = 0,
    CLAY_PATCH_TOPO_TRIANGULATED = 1,
    CLAY_PATCH_TOPO_RECTANGULAR_QUADS = 2
} ClaySurfacePatchTopologyMode;

typedef enum ClaySurfacePatchParamMode {
    CLAY_PATCH_PARAM_AUTOMATIC = 0,
    CLAY_PATCH_PARAM_BEST_FIT_PLANE = 1,
    CLAY_PATCH_PARAM_REFERENCE_PLANE = 2,
    CLAY_PATCH_PARAM_HARMONIC_DISK = 3
} ClaySurfacePatchParamMode;

typedef enum ClaySurfacePatchFairingMode {
    CLAY_PATCH_FAIRING_NONE = 0,
    CLAY_PATCH_FAIRING_MEMBRANE = 1,
    CLAY_PATCH_FAIRING_THIN_PLATE = 2,
    CLAY_PATCH_FAIRING_MEMBRANE_AND_BENDING = 3
} ClaySurfacePatchFairingMode;

typedef enum ClaySurfacePatchFalloffMode {
    CLAY_PATCH_FALLOFF_LINEAR = 0,
    CLAY_PATCH_FALLOFF_SMOOTH_STEP = 1,
    CLAY_PATCH_FALLOFF_SMOOTHER_STEP = 2
} ClaySurfacePatchFalloffMode;

/* ========================================================================= */
/* Common Binary Kernel Results, Visitors & Dual-Mode Topology Targets       */
/* ========================================================================= */

/** Structured binary outcome returned by modeling kernels. */
typedef struct ClayMeshKernelResult {
    uint32_t struct_size;
    ClayBool changed;
    ClayBool primvars_discarded;
    ClayBool partition_downgraded;
    ClayBool has_target_position;
    ClayMeshPatchSummary summary;
    uint64_t vertex_count;
    uint64_t face_count;
    uint64_t quad_count;
    uint64_t triangle_count;
    uint64_t flipped_face_count;
    uint64_t removed_face_count;
    uint64_t removed_vertex_count;
    uint64_t skipped_locked_face_count;
    ClayVec3 target_position;
    uint32_t reserved0;
} ClayMeshKernelResult;

/** Optional binary callback receiving created/front/cap element IDs. */
typedef struct ClayMeshKernelElementsView {
    uint32_t struct_size;
    uint32_t reserved0;
    const uint32_t* created_vertex_ids;
    uint64_t created_vertex_count;
    const uint32_t* created_edge_ids;
    uint64_t created_edge_count;
    const uint32_t* created_face_ids;
    uint64_t created_face_count;
    const uint32_t* front_vertex_ids;
    uint64_t front_vertex_count;
    const uint32_t* front_edge_ids;
    uint64_t front_edge_count;
    const uint32_t* cap_vertex_ids;
    uint64_t cap_vertex_count;
} ClayMeshKernelElementsView;

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshKernelElementsVisitorFn)(
    void* user_data,
    const ClayMeshKernelElementsView* elements);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshKernelStringListVisitorFn)(
    void* user_data,
    const char* const* strings,
    uint32_t count);

/** Worker-safe cancellation predicate for pure-topology kernel evaluation. */
CLAY_THREAD_SAFE
typedef ClayBool (CLAY_EXT_CALL *ClayMeshKernelCancelFn)(void* user_data);

/** Stateless indexed topology input for worker-safe pure-topology execution. */
typedef struct ClayMeshKernelTopologyInput {
    uint32_t struct_size;
    uint32_t reserved0;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    /** Optional active UV set used by UV-aware decimation/reduce kernels. */
    const ClayMeshUvSetView* active_uv_set;
} ClayMeshKernelTopologyInput;

/** Borrowed output geometry and correspondence arrays from pure-topology kernels. */
typedef struct ClayMeshKernelTopologyOutputView {
    uint32_t struct_size;
    uint32_t reserved0;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const uint32_t* vertex_source_offsets; /* length vertex_count + 1, or NULL */
    const int32_t* vertex_source_indices;  /* CSR weighted vertex provenance, or NULL */
    const float* vertex_source_weights;    /* Parallel with vertex_source_indices */
    const int32_t* face_sources;           /* length face_count, or NULL */
    const ClayBool* face_mirrored;         /* length face_count, or NULL */
    const int32_t* corner_sources;         /* length index_count, or NULL */
    uint64_t quad_count;
    uint64_t triangle_count;
} ClayMeshKernelTopologyOutputView;

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshKernelTopologyVisitorFn)(
    void* user_data,
    const ClayMeshKernelTopologyOutputView* output);

/**
 * Unified execution target for kernels that run BOTH on a live
 * ClayMeshEditSession AND worker-safe on pure ClayMeshKernelTopologyInput
 * (eliminating separate algo_* vs kernel_* duplicate pairs).
 */
typedef struct ClayMeshKernelTarget {
    uint32_t struct_size;
    uint32_t reserved0;
    /** Non-NULL: execute in-place on an active live ClayMeshEditSession. */
    ClayMeshEditSession* session;
    /** Non-NULL (with session == NULL): execute worker-safe on pure topology. */
    const ClayMeshKernelTopologyInput* topology_input;
    /** Optional cancellation callback polled during pure-topology evaluation. */
    ClayMeshKernelCancelFn is_cancelled;
    void* cancel_user_data;
    /** Receives generated mesh + provenance in pure-topology mode. */
    ClayMeshKernelTopologyVisitorFn topology_visitor;
    void* topology_user_data;
} ClayMeshKernelTarget;

/* ========================================================================= */
/* Typed Binary Modeling Kernel Parameter & Report Structs                   */
/* ========================================================================= */

typedef struct ClayMeshExtrudeParams {
    uint32_t struct_size;
    uint32_t element_kind;        /* CLAY_MESH_ELEM_FACE or CLAY_MESH_ELEM_EDGE */
    const uint32_t* element_ids;
    uint64_t element_count;
    float distance;
    float taper;
    float inset;
    int32_t divisions;
    uint32_t face_mode;           /* ClayMeshExtrudeMode */
    uint32_t grouping;            /* ClayMeshExtrudeGrouping */
    uint32_t edge_direction_mode; /* ClayMeshEdgeExtrudeDirection */
    uint32_t reserved0;
} ClayMeshExtrudeParams;

typedef struct ClayMeshBevelParams {
    uint32_t struct_size;
    uint32_t reserved0;
    const uint32_t* edge_ids;
    uint64_t edge_count;
    float width;
    int32_t segments;
    float profile; /* Signed profile bow in [-1, 1] */
    ClayBool remesh_perimeter;
    uint8_t reserved1[3];
} ClayMeshBevelParams;

typedef struct ClayMeshBevelResult {
    uint32_t struct_size;
    ClayBool width_clamped;
    uint8_t reserved0[3];
    ClayMeshPatchSummary summary;
    uint64_t strip_face_count;
    uint64_t junction_face_count;
    uint64_t affected_vertex_count;
    uint64_t rebuilt_face_count;
    uint64_t component_count;
    uint64_t clamped_component_count;
    double requested_width;
    double applied_width;
    double maximum_applied_width;
} ClayMeshBevelResult;

typedef struct ClayMeshBridgeParams {
    uint32_t struct_size;
    uint32_t mode; /* ClayMeshBridgeMode */
    ClayBool expand_to_connected;
    uint8_t reserved0[3];
    int32_t divisions;
    int32_t twist;
    const ClayMeshEdgePair* edge_pairs;
    uint64_t pair_count;
} ClayMeshBridgeParams;

typedef struct ClayMeshInsetParams {
    uint32_t struct_size;
    ClayBool individual;
    uint8_t reserved0[3];
    const uint32_t* face_ids;
    uint64_t face_count;
    float amount;
    float depth;
} ClayMeshInsetParams;

typedef struct ClayMeshThickenParams {
    uint32_t struct_size;
    uint32_t placement; /* ClayMeshThicknessPlacement */
    ClayBool solid_shell; /* CLAY_TRUE -> face_ids are shell opening faces */
    uint8_t reserved0[3];
    float thickness;
    const uint32_t* face_ids;
    uint64_t face_count;
} ClayMeshThickenParams;

typedef struct ClayMeshDissolveParams {
    uint32_t struct_size;
    uint32_t element_kind; /* VERTEX, EDGE, or FACE */
    ClayBool delete_orphaned_vertices;
    uint8_t reserved0[3];
    uint32_t reserved1;
    const uint32_t* element_ids;
    uint64_t element_count;
} ClayMeshDissolveParams;

typedef struct ClayMeshDeleteParams {
    uint32_t struct_size;
    uint32_t element_kind; /* VERTEX, EDGE, or FACE */
    ClayBool delete_orphaned_vertices;
    uint8_t reserved0[3];
    uint32_t reserved1;
    const uint32_t* element_ids;
    uint64_t element_count;
} ClayMeshDeleteParams;

typedef struct ClayMeshSplitEdgesParams {
    uint32_t struct_size;
    uint32_t reserved0;
    const ClayMeshEdgeSplitPoint* split_points;
    uint64_t count;
} ClayMeshSplitEdgesParams;

typedef struct ClayMeshInsertLoopParams {
    uint32_t struct_size;
    uint32_t start_edge_id;
    float t;
    uint32_t loop_count; /* Default 1 */
} ClayMeshInsertLoopParams;

typedef struct ClayMeshCutPath {
    uint32_t struct_size;
    ClayBool loop;
    uint8_t reserved0[3];
    const ClayMeshEdgeSplitPoint* points;
    uint64_t count;
} ClayMeshCutPath;

typedef struct ClayMeshCutPathsParams {
    uint32_t struct_size;
    uint32_t reserved0;
    const ClayMeshCutPath* paths;
    uint64_t path_count;
} ClayMeshCutPathsParams;

typedef struct ClayMeshPolyCutParams {
    uint32_t struct_size;
    ClayBool split_only;
    ClayBool fill_cut;
    ClayBool use_plane;
    uint8_t reserved0;
    ClayVec3 plane_origin;
    ClayVec3 plane_normal;
    const ClayVec3* polyline_points; /* Used when use_plane == CLAY_FALSE */
    uint64_t polyline_point_count;
} ClayMeshPolyCutParams;

typedef struct ClayMeshFillHoleParams {
    uint32_t struct_size;
    uint32_t seed_edge_id;
    int32_t relax_iterations;
    uint32_t reserved0;
} ClayMeshFillHoleParams;

typedef struct ClayMeshGridFillParams {
    uint32_t struct_size;
    int32_t span;
    int32_t offset;
    ClayBool follow_contour;
    uint8_t reserved0[3];
    const uint32_t* seed_edge_ids;
    uint64_t seed_edge_count;
} ClayMeshGridFillParams;

typedef struct ClayMeshCleanParams {
    uint32_t struct_size;
    ClayBool remove_zero_area;
    ClayBool remove_duplicates;
    ClayBool remove_isolated;
    ClayBool remove_floating;
} ClayMeshCleanParams;

/** 100% binary cleanup analysis report (zero JSON serialization). */
typedef struct ClayMeshCleanupReportView {
    uint32_t struct_size;
    float tolerance;
    uint64_t duplicate_face_pair_count;
    uint64_t boundary_edge_count;

    const uint32_t* zero_area_faces;
    uint64_t zero_area_face_count;
    const uint32_t* removable_duplicate_faces;
    uint64_t removable_duplicate_face_count;
    const uint32_t* isolated_vertices;
    uint64_t isolated_vertex_count;
    const uint32_t* floating_edge_vertices;
    uint64_t floating_edge_vertex_count;
    const uint32_t* invalid_face_loops;
    uint64_t invalid_face_loop_count;
    const uint32_t* non_finite_vertices;
    uint64_t non_finite_vertex_count;
    const uint32_t* zero_length_edges;
    uint64_t zero_length_edge_count;
    const uint32_t* non_planar_faces;
    uint64_t non_planar_face_count;
    const uint32_t* non_manifold_edges;
    uint64_t non_manifold_edge_count;
    const uint32_t* non_manifold_vertex_fans;
    uint64_t non_manifold_vertex_fan_count;
    const uint32_t* inconsistent_winding_edges;
    uint64_t inconsistent_winding_edge_count;

    const uint32_t* zero_area_candidate_vertices;
    uint64_t zero_area_candidate_vertex_count;
    const uint32_t* duplicate_face_candidate_vertices;
    uint64_t duplicate_face_candidate_vertex_count;
    const uint32_t* isolated_candidate_vertices;
    uint64_t isolated_candidate_vertex_count;
    const uint32_t* floating_candidate_vertices;
    uint64_t floating_candidate_vertex_count;
} ClayMeshCleanupReportView;

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshCleanupReportVisitorFn)(
    void* user_data,
    const ClayMeshCleanupReportView* report);

typedef struct ClayMeshSmoothParams {
    uint32_t struct_size;
    int32_t iterations;
    float factor;
    ClayBool preserve_boundaries;
    uint8_t reserved0[3];
    const uint32_t* face_ids; /* Optional (NULL/0 -> whole mesh) */
    uint64_t face_count;
} ClayMeshSmoothParams;

typedef struct ClayMeshSubdivideParams {
    uint32_t struct_size;
    int32_t iterations;
    ClayBool smooth;
    uint8_t reserved0[3];
    uint32_t reserved1;
    const uint32_t* face_ids; /* Optional (NULL/0 -> whole mesh) */
    uint64_t face_count;
} ClayMeshSubdivideParams;

typedef struct ClayMeshMirrorParams {
    uint32_t struct_size;
    int32_t axis; /* 0 = X, 1 = Y, 2 = Z */
    ClayBool positive_to_negative;
    ClayBool world_space;
    uint8_t reserved0[2];
    float merge_threshold;
} ClayMeshMirrorParams;

typedef struct ClayMeshPokeParams {
    uint32_t struct_size;
    float offset;
    const uint32_t* face_ids;
    uint64_t face_count;
} ClayMeshPokeParams;

typedef struct ClayMeshRetessellateParams {
    uint32_t struct_size;
    uint32_t max_new_vertices;
    const uint32_t* face_ids; /* Optional (NULL/0 -> whole mesh) */
    uint64_t face_count;
    float max_edge_length;
    float surface_tolerance;
    float gradation;
    float crease_angle;
    float triangle_ratio;
    uint32_t reserved0;
} ClayMeshRetessellateParams;

typedef struct ClayMeshRetessellateResult {
    uint32_t struct_size;
    uint32_t reserved0;
    ClayMeshPatchSummary summary;
    uint64_t input_triangle_count;
    uint64_t target_triangle_count;
    uint64_t region_count;
    uint64_t triangle_count;
    uint64_t supported_region_count;
    uint64_t skipped_face_count;
    double effective_surface_tolerance;
} ClayMeshRetessellateResult;

typedef struct ClayMeshMergeVerticesParams {
    uint32_t struct_size;
    uint32_t target_vertex_id; /* CLAY_INVALID_INDEX -> merge by distance_threshold */
    ClayBool preserve_target_position;
    uint8_t reserved0[3];
    float distance_threshold;
    const uint32_t* vertex_ids;
    uint64_t vertex_count;
} ClayMeshMergeVerticesParams;

typedef struct ClayMeshWeldEdgesParams {
    uint32_t struct_size;
    float threshold;
    const ClayMeshEdgePair* edge_pairs;
    uint64_t pair_count;
} ClayMeshWeldEdgesParams;

typedef struct ClayMeshDetachParams {
    uint32_t struct_size;
    ClayBool duplicate;
    uint8_t reserved0[3];
    const uint32_t* face_ids;
    uint64_t face_count;
} ClayMeshDetachParams;

typedef struct ClayMeshSeparateShellsParams {
    uint32_t struct_size;
    ClayBool by_loose_parts;
    uint8_t reserved0[3];
    const uint32_t* face_ids; /* Optional when by_loose_parts == CLAY_FALSE */
    uint64_t face_count;
} ClayMeshSeparateShellsParams;

typedef struct ClayMeshCombineMeshesParams {
    uint32_t struct_size;
    uint32_t source_count;
    ClayBool delete_sources;
    uint8_t reserved0[3];
    const char* const* source_prim_paths;
    const char* target_name;
    const char* parent_path_or_null;
} ClayMeshCombineMeshesParams;

typedef struct ClayMeshReduceParams {
    uint32_t struct_size;
    int32_t target_face_count;   /* > 0 to target face count */
    int32_t target_vertex_count; /* > 0 to target vertex count */
    float normal_deviation;
    ClayBool preserve_boundary_edges;
    uint8_t reserved0[3];
} ClayMeshReduceParams;

typedef struct ClayMeshRemeshParams {
    uint32_t struct_size;
    float target_edge_length;
    int32_t iterations;
    ClayBool use_projection;
    uint8_t reserved0[3];
} ClayMeshRemeshParams;

typedef struct ClayMeshRetopologizeParams {
    uint32_t struct_size;
    int32_t target_face_count;
    float crease_angle;
    int32_t smooth_iterations;
    ClayBool align_to_boundaries;
    ClayBool pure_quad;
    ClayBool deterministic;
    uint8_t reserved0;
} ClayMeshRetopologizeParams;

typedef struct ClayMeshCreaseParams {
    uint32_t struct_size;
    float sharpness; /* [0.0, 1.0+] */
    const uint32_t* edge_ids;
    uint64_t edge_count;
} ClayMeshCreaseParams;

typedef struct ClayMeshNormalsParams {
    uint32_t struct_size;
    uint32_t op; /* ClayMeshNormalOp */
    float angle_degrees;
    uint32_t reserved0;
    const uint32_t* face_ids; /* Optional (NULL/0 -> whole mesh) */
    uint64_t face_count;
} ClayMeshNormalsParams;

typedef struct ClayMeshSculptSmoothMaskParams {
    uint32_t struct_size;
    int32_t iterations;
    float strength;
    uint32_t reserved0;
    const char* mask_primvar_name; /* NULL/"" defaults to "sculptMask" */
    const uint32_t* vertex_ids;    /* Optional subset (NULL/0 -> all vertices) */
    uint64_t vertex_count;
} ClayMeshSculptSmoothMaskParams;

typedef struct ClayMeshSewEdgesParams {
    uint32_t struct_size;
    float tolerance;
    float slide_ratio; /* 0.0 -> edge_a, 0.5 -> midpoint, 1.0 -> edge_b */
    uint32_t reserved0;
    const ClayMeshEdgePair* edge_pairs;
    uint64_t pair_count;
} ClayMeshSewEdgesParams;

typedef struct ClayMeshSlideParams {
    uint32_t struct_size;
    uint32_t element_kind; /* VERTEX or EDGE */
    float factor;          /* Signed slide fraction in [-1, 1] */
    ClayBool clamp;
    ClayBool even;
    uint8_t reserved0[2];
    const uint32_t* element_ids;
    uint64_t element_count;
} ClayMeshSlideParams;

/* ========================================================================= */
/* 100% Binary Surface Modeling Params, Mesh Output & Evidence Structs       */
/* ========================================================================= */

typedef struct ClaySurfaceOutputOptions {
    uint32_t struct_size;
    uint32_t winding; /* ClaySurfaceWinding */
    ClayBool generate_uvs;
    uint8_t reserved0[3];
} ClaySurfaceOutputOptions;

typedef struct ClaySurfaceRevolveParams {
    uint32_t struct_size;
    uint32_t axis_mode;          /* ClaySurfaceRevolveAxisMode */
    uint32_t axis_space;         /* ClaySurfaceRevolveAxisSpace (DIRECTIONAL) */
    uint32_t anchor_mode;        /* ClaySurfaceRevolveAnchorMode (DIRECTIONAL) */
    int32_t cardinal_axis;       /* 0=X, 1=Y, 2=Z, -1=use axis_direction */
    ClayBool flip_axis;
    ClayBool cap_start;
    ClayBool cap_end;
    ClayBool weld_full_sweep;
    ClayVec3 axis_origin;        /* Explicit origin or POINT anchor */
    ClayVec3 axis_direction;     /* Explicit or custom directional vector */
    float start_angle_degrees;
    float sweep_angle_degrees;
    uint32_t radial_segments;
    uint32_t reserved0;
    ClayCurveRailSampling profile_sampling;
    ClaySurfaceOutputOptions output;
} ClaySurfaceRevolveParams;

typedef struct ClaySurfaceLoftSectionInput {
    uint32_t struct_size;
    ClayBool reverse;
    uint8_t reserved0[3];
    uint64_t seam_offset;
    ClayCurveRailInput rail;
} ClaySurfaceLoftSectionInput;

typedef struct ClaySurfaceLoftParams {
    uint32_t struct_size;
    uint32_t correspondence;             /* ClaySurfaceLoftCorrespondence */
    uint32_t longitudinal_interpolation; /* ClayCurveRailInterpolation */
    uint32_t spans_per_pair;
    uint32_t cap_mode;                   /* ClaySurfaceCapMode */
    ClayBool close_across_sections;
    ClayBool cap_start;
    ClayBool cap_end;
    uint8_t reserved0;
    ClayCurveRailSampling section_sampling;
    ClaySurfaceOutputOptions output;
} ClaySurfaceLoftParams;

typedef struct ClaySurfaceSweepParams {
    uint32_t struct_size;
    uint32_t profile_kind; /* ClaySurfaceSweepProfileKind */
    uint32_t cap_mode;     /* ClaySurfaceCapMode */
    uint32_t circle_segments;
    uint32_t width_subdivisions;
    uint32_t height_subdivisions;
    float radius;
    float width;
    float height;
    ClayVec3 initial_up;
    float twist_degrees;
    float start_scale;
    float end_scale;
    ClayBool cap_start;
    ClayBool cap_end;
    ClayBool weld_closed_path;
    uint8_t reserved0;
    ClayCurveRailSampling path_sampling;
    ClayCurveRailSampling profile_sampling;
    ClaySurfaceOutputOptions output;
} ClaySurfaceSweepParams;

typedef struct ClaySurfaceExtrudeCurveParams {
    uint32_t struct_size;
    uint32_t side_subdivisions;
    uint32_t cap_mode; /* ClaySurfaceCapMode */
    ClayBool cap_start;
    ClayBool cap_end;
    uint8_t reserved0[2];
    ClayVec3 direction;
    float distance;
    ClayCurveRailSampling profile_sampling;
    ClaySurfaceOutputOptions output;
} ClaySurfaceExtrudeCurveParams;

typedef struct ClaySurfacePatchBoundaryInput {
    uint32_t struct_size;
    ClayBool reverse;
    ClayBool has_corners;
    uint8_t reserved0[2];
    float corners[4]; /* Optional 4 corner params when CLOSED_RAIL */
    ClayCurveRailInput rail;
    ClayCurveRailSampling sampling;
} ClaySurfacePatchBoundaryInput;

typedef struct ClaySurfacePatchReferencePlane {
    ClayVec3 origin;
    ClayVec3 normal;
    ClayVec3 x_axis;
} ClaySurfacePatchReferencePlane;

typedef struct ClaySurfacePatchConstraint {
    uint32_t struct_size;
    uint32_t falloff; /* ClaySurfacePatchFalloffMode */
    ClayBool hard;
    uint8_t reserved0[3];
    ClayVec2 uv;
    ClayVec3 position;
    float weight;
    float radius;
} ClaySurfacePatchConstraint;

typedef struct ClaySurfacePatchParams {
    uint32_t struct_size;
    uint32_t boundary_kind;         /* ClaySurfacePatchBoundaryKind */
    uint32_t topology_mode;         /* ClaySurfacePatchTopologyMode */
    uint32_t parameterization_mode; /* ClaySurfacePatchParamMode */
    uint32_t fairing_mode;          /* ClaySurfacePatchFairingMode */
    ClayBool has_reference_plane;
    uint8_t reserved0[3];
    ClaySurfacePatchReferencePlane reference_plane;
    float target_edge_length;
    uint32_t max_interior_points;
    uint32_t u_segments;
    uint32_t v_segments;
    float membrane_weight;
    float bending_weight;
    const ClaySurfacePatchConstraint* position_constraints;
    uint64_t position_constraint_count;
    ClaySurfaceOutputOptions output;
} ClaySurfacePatchParams;

/** Borrowed indexed mesh returned by surface generation kernels. */
typedef struct ClaySurfaceMeshView {
    uint32_t struct_size;
    uint32_t reserved0;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const ClayVec2* corner_uvs;     /* Optional */
    uint64_t corner_uv_count;
    const ClayVec3* corner_normals; /* Optional */
    uint64_t corner_normal_count;
} ClaySurfaceMeshView;

typedef struct ClaySurfaceRegionView {
    const char* name;
    const uint32_t* face_indices;
    uint64_t face_count;
} ClaySurfaceRegionView;

typedef struct ClaySurfaceResolvedSection {
    ClayBool reverse;
    uint8_t reserved0[3];
    uint32_t reserved1;
    uint64_t seam_offset;
} ClaySurfaceResolvedSection;

typedef struct ClaySurfaceResolvedRevolveAxis {
    uint32_t requested_mode; /* ClaySurfaceRevolveAxisMode */
    uint32_t anchor;         /* ClaySurfaceRevolveAnchorMode */
    ClayBool has_anchor_point_index;
    uint8_t reserved0[3];
    uint64_t anchor_point_index;
    ClayVec3 origin;
    ClayVec3 direction;
} ClaySurfaceResolvedRevolveAxis;

typedef struct ClaySurfaceResolvedSweepAttachment {
    ClayBool path_reversed;
    ClayBool lead_in_trimmed;
    ClayBool profile_winding_reversed;
    uint8_t reserved0;
    ClayVec3 path_attachment;
    ClayVec3 profile_center;
    ClayVec3 transported_offset;
} ClaySurfaceResolvedSweepAttachment;

typedef struct ClaySurfacePatchEvidence {
    uint32_t resolved_topology;         /* ClaySurfacePatchTopologyMode */
    uint32_t resolved_parameterization; /* ClaySurfacePatchParamMode */
    ClayBool converged;
    uint8_t reserved0[3];
    uint64_t boundary_sample_count;
    uint64_t interior_vertex_count;
    uint64_t resolved_constraint_count;
    uint64_t solve_iterations;
    double energy_before;
    double energy_after;
    double maximum_boundary_deviation;
    double maximum_constraint_deviation;
    double minimum_triangle_angle_degrees;
    double maximum_triangle_aspect_ratio;
    uint64_t parameter_foldover_count;
} ClaySurfacePatchEvidence;

typedef struct ClaySurfaceDiagnosticView {
    uint32_t severity; /* ClayStatusSeverity */
    uint32_t reserved0;
    const char* code;
    const char* path;
    const char* message;
} ClaySurfaceDiagnosticView;

/** Typed binary surface generation evidence (replaces out_evidence_json). */
typedef struct ClaySurfaceEvidenceView {
    uint32_t struct_size;
    ClayBool manifold;
    ClayBool consistently_wound;
    ClayBool geometric_seam_welded;
    ClayBool uv_seam_authored;
    ClayBool has_resolved_revolve_axis;
    ClayBool has_resolved_sweep_attachment;
    ClayBool has_patch_evidence;
    uint8_t reserved0;

    uint64_t vertex_count;
    uint64_t edge_count;
    uint64_t face_count;
    uint64_t quad_count;
    uint64_t triangle_count;
    uint64_t boundary_loop_count;
    uint64_t connected_shell_count;
    uint64_t pole_count;

    double resolve_ms;
    double sample_ms;
    double emit_ms;
    double validate_ms;

    const ClaySurfaceRegionView* regions;
    uint64_t region_count;
    const ClaySurfaceResolvedSection* resolved_sections;
    uint64_t resolved_section_count;
    const ClaySurfaceDiagnosticView* diagnostics;
    uint64_t diagnostic_count;

    ClaySurfaceResolvedRevolveAxis resolved_revolve_axis;
    ClaySurfaceResolvedSweepAttachment resolved_sweep_attachment;
    ClaySurfacePatchEvidence patch_evidence;
} ClaySurfaceEvidenceView;

typedef struct ClaySurfaceOutputView {
    uint32_t struct_size;
    uint32_t reserved0;
    ClaySurfaceMeshView mesh;
    ClaySurfaceEvidenceView evidence;
} ClaySurfaceOutputView;

typedef ClayStatus (CLAY_EXT_CALL *ClaySurfaceOutputVisitorFn)(
    void* user_data,
    const ClaySurfaceOutputView* output);

/* ========================================================================= */
/* Typed Binary Text Mesh Provider Types                                     */
/* ========================================================================= */

typedef enum ClayTextHorizontalAlign {
    CLAY_TEXT_ALIGN_LEFT = 0,
    CLAY_TEXT_ALIGN_CENTER = 1,
    CLAY_TEXT_ALIGN_RIGHT = 2
} ClayTextHorizontalAlign;

typedef struct ClayTextFontEntry {
    const char* display_name;
    const char* font_path;
} ClayTextFontEntry;

typedef ClayStatus (CLAY_EXT_CALL *ClayTextFontVisitorFn)(
    void* user_data,
    const ClayTextFontEntry* fonts,
    uint64_t font_count);

typedef struct ClayTextMeshRequest {
    uint32_t struct_size;
    uint32_t align; /* ClayTextHorizontalAlign */
    const char* text;
    const char* font_path;
    float size;
    float depth;
    int32_t depth_divisions;
    float tracking;
    float line_spacing;
    float curve_tolerance;
} ClayTextMeshRequest;

typedef struct ClayTextMeshView {
    uint32_t struct_size;
    uint32_t reserved0;
    const float* vertices_xyz;
    uint64_t vertex_float_count;
    const uint32_t* face_counts;
    uint64_t face_count;
    const int32_t* face_indices;
    uint64_t face_index_count;
    ClayVec3 bounds_min;
    ClayVec3 bounds_max;
    ClayBool has_bounds;
    uint8_t reserved1[7];
    const char* resolved_font_path;
} ClayTextMeshView;

typedef ClayStatus (CLAY_EXT_CALL *ClayTextMeshVisitorFn)(
    void* user_data,
    const ClayTextMeshView* mesh);

typedef struct ClayTextMeshProviderDesc {
    uint32_t struct_size;
    uint32_t reserved0;
    void* user_data;
    ClayStatus (CLAY_EXT_CALL *list_fonts)(
        void* user_data,
        void* visitor_ctx,
        ClayTextFontVisitorFn visitor,
        ClayErrorBuffer* out_error);
    ClayStatus (CLAY_EXT_CALL *build_mesh)(
        void* user_data,
        const ClayTextMeshRequest* request,
        void* visitor_ctx,
        ClayTextMeshVisitorFn visitor,
        ClayErrorBuffer* out_error);
} ClayTextMeshProviderDesc;

/* ========================================================================= */
/* Canonical ClayMeshKernelsApi Table                                        */
/* ========================================================================= */

/**
 * Canonical typed binary modeling & surface kernels API
 * ("clay.mesh_kernels", Host ABI 1.0).
 */
typedef struct ClayMeshKernelsApi {
    uint32_t struct_size;

    /* --- Session Modeling Kernels --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *extrude)(
        ClayMeshEditSession* session,
        const ClayMeshExtrudeParams* params,
        ClayMeshKernelResult* out_result_or_null,
        void* elements_user_data,
        ClayMeshKernelElementsVisitorFn elements_visitor_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *bevel)(
        ClayMeshEditSession* session,
        const ClayMeshBevelParams* params,
        ClayMeshBevelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *bridge)(
        ClayMeshEditSession* session,
        const ClayMeshBridgeParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *inset)(
        ClayMeshEditSession* session,
        const ClayMeshInsetParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *thicken)(
        ClayMeshEditSession* session,
        const ClayMeshThickenParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *dissolve)(
        ClayMeshEditSession* session,
        const ClayMeshDissolveParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *delete_elements)(
        ClayMeshEditSession* session,
        const ClayMeshDeleteParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *split)(
        ClayMeshEditSession* session,
        const ClayMeshSplitEdgesParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *insert_loop)(
        ClayMeshEditSession* session,
        const ClayMeshInsertLoopParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *cut_mesh)(
        ClayMeshEditSession* session,
        const ClayMeshCutPathsParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *poly_cut)(
        ClayMeshEditSession* session,
        const ClayMeshPolyCutParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *fill_hole)(
        ClayMeshEditSession* session,
        const ClayMeshFillHoleParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *grid_fill)(
        ClayMeshEditSession* session,
        const ClayMeshGridFillParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clean_mesh)(
        ClayMeshEditSession* session,
        const ClayMeshCleanParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *analyze_cleanup)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool check_zero_area,
        ClayBool check_non_planar,
        void* user_data,
        ClayMeshCleanupReportVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *smooth)(
        ClayMeshEditSession* session,
        const ClayMeshSmoothParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    /** Dual-mode (live session OR worker-safe pure topology via target). */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *subdivide)(
        const ClayMeshKernelTarget* target,
        const ClayMeshSubdivideParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    /** Dual-mode (live session OR worker-safe pure topology via target). */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *mirror)(
        const ClayMeshKernelTarget* target,
        const ClayMeshMirrorParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *poke)(
        ClayMeshEditSession* session,
        const ClayMeshPokeParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *triangulate)(
        ClayMeshEditSession* session,
        const uint32_t* face_ids,
        uint64_t face_count,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *quadrangulate)(
        ClayMeshEditSession* session,
        const uint32_t* face_ids,
        uint64_t face_count,
        float max_angle_degrees,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *retessellate)(
        ClayMeshEditSession* session,
        const ClayMeshRetessellateParams* params,
        ClayMeshRetessellateResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *merge_vertices)(
        ClayMeshEditSession* session,
        const ClayMeshMergeVerticesParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *weld_edges)(
        ClayMeshEditSession* session,
        const ClayMeshWeldEdgesParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *detach)(
        ClayMeshEditSession* session,
        const ClayMeshDetachParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *separate_shells)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClayMeshSeparateShellsParams* params,
        void* user_data,
        ClayMeshKernelStringListVisitorFn created_prims_visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *combine_meshes)(
        ClayCommandContext* ctx_or_null,
        const ClayMeshCombineMeshesParams* params,
        ClayByteWriter* out_prim_path,
        ClayErrorBuffer* out_error);

    /** Dual-mode (live session OR worker-safe pure topology via target). */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *reduce)(
        const ClayMeshKernelTarget* target,
        const ClayMeshReduceParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    /** Dual-mode (live session OR worker-safe pure topology via target). */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *remesh)(
        const ClayMeshKernelTarget* target,
        const ClayMeshRemeshParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    /** Dual-mode (live session OR worker-safe pure topology via target). */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *retopologize)(
        const ClayMeshKernelTarget* target,
        const ClayMeshRetopologizeParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *crease)(
        ClayMeshEditSession* session,
        const ClayMeshCreaseParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *flip_normals)(
        ClayMeshEditSession* session,
        const uint32_t* face_ids_or_null,
        uint64_t face_count,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *recalculate_normals)(
        ClayMeshEditSession* session,
        const ClayMeshNormalsParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *sculpt_smooth_mask)(
        ClayMeshEditSession* session,
        const ClayMeshSculptSmoothMaskParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *sew_edges)(
        ClayMeshEditSession* session,
        const ClayMeshSewEdgesParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *slide_components)(
        ClayMeshEditSession* session,
        const ClayMeshSlideParams* params,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *spin_edge)(
        ClayMeshEditSession* session,
        const uint32_t* edge_ids,
        uint64_t edge_count,
        ClayBool counter_clockwise,
        ClayMeshKernelResult* out_result_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *create_mesh_from_topology)(
        ClayCommandContext* ctx_or_null,
        const char* name,
        const char* parent_path_or_null,
        const ClaySurfaceMeshView* mesh,
        ClayByteWriter* out_prim_path,
        ClayErrorBuffer* out_error);

    /* --- 100% Typed Binary Surface Modeling Kernels --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *revolve_surface)(
        ClayCommandContext* ctx_or_null,
        const ClayCurveRailInput* profile,
        const ClaySurfaceRevolveParams* params,
        void* user_data,
        ClaySurfaceOutputVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *loft_surface)(
        ClayCommandContext* ctx_or_null,
        const ClaySurfaceLoftSectionInput* sections,
        uint64_t section_count,
        const ClaySurfaceLoftParams* params,
        void* user_data,
        ClaySurfaceOutputVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *sweep_surface)(
        ClayCommandContext* ctx_or_null,
        const ClayCurveRailInput* path,
        const ClayCurveRailInput* profile_rail_or_null,
        const ClaySurfaceSweepParams* params,
        void* user_data,
        ClaySurfaceOutputVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *extrude_curve_surface)(
        ClayCommandContext* ctx_or_null,
        const ClayCurveRailInput* profile,
        const ClaySurfaceExtrudeCurveParams* params,
        void* user_data,
        ClaySurfaceOutputVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *patch_surface)(
        ClayCommandContext* ctx_or_null,
        const ClaySurfacePatchBoundaryInput* boundaries,
        uint64_t boundary_count,
        const ClaySurfacePatchParams* params,
        void* user_data,
        ClaySurfaceOutputVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /* --- Typed Binary Text Mesh Provider Registration --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_text_mesh_provider)(
        ClayOwnerToken owner,
        const ClayTextMeshProviderDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_text_mesh_provider)(
        ClayOwnerToken owner);
} ClayMeshKernelsApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_MESH_KERNELS_H */
