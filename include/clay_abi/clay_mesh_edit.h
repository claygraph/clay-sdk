/**
 * @file clay_abi/clay_mesh_edit.h
 * @brief Canonical C11 ABI for live DynamicMesh edit sessions, topology and
 *        adjacency inspection, UVs, primvars, GeomSubsets, creases, and atomic
 *        PatchBuilder topology edits ("clay.mesh_edit", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 * Spatial BVH/geodesic/symmetry queries live in clay_spatial.h.
 * Modeling and surface generation kernels live in clay_mesh_kernels.h.
 */
#ifndef CLAY_ABI_CLAY_MESH_EDIT_H
#define CLAY_ABI_CLAY_MESH_EDIT_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_MESH_EDIT "clay.mesh_edit"

CLAY_ABI_BEGIN_DECLS

/** Opaque handle for an active undo-tracked DynamicMesh edit session. */
typedef struct ClayMeshEditSession ClayMeshEditSession;

/** Opaque builder for atomic topology mutations with optional attribute provenance. */
typedef struct ClayMeshPatchBuilder ClayMeshPatchBuilder;

/** Handle identifying a primvar channel inside an active edit session. */
typedef uint32_t ClayMeshPrimvarHandle;

typedef enum ClayMeshEditIntent {
    CLAY_MESH_EDIT_INTENT_GENERIC = 0,
    CLAY_MESH_EDIT_INTENT_INTERACTIVE_DEFORM = 1,
    CLAY_MESH_EDIT_INTENT_FINALIZE_DEFORM = 2,
    CLAY_MESH_EDIT_INTENT_TOPOLOGY = 3,
    CLAY_MESH_EDIT_INTENT_REPLACEMENT = 4
} ClayMeshEditIntent;

typedef enum ClayMeshRenderUpdateMode {
    CLAY_MESH_RENDER_NONE = 0,
    CLAY_MESH_RENDER_INTERACTIVE_POSITIONS = 1,
    CLAY_MESH_RENDER_FINAL_POSITIONS = 2,
    CLAY_MESH_RENDER_FULL_REBUILD = 3,
    CLAY_MESH_RENDER_QUEUED_FULL_REBUILD = 4
} ClayMeshRenderUpdateMode;

typedef enum ClayMeshElementKind {
    CLAY_MESH_ELEM_VERTEX = 0,
    CLAY_MESH_ELEM_EDGE = 1,
    CLAY_MESH_ELEM_FACE = 2,
    CLAY_MESH_ELEM_CORNER = 3
} ClayMeshElementKind;

typedef enum ClayMeshPrimvarValueType {
    CLAY_MESH_PRIMVAR_FLOAT = 0,
    CLAY_MESH_PRIMVAR_INT = 1
} ClayMeshPrimvarValueType;

typedef struct ClayMeshAllocationCheckpoint {
    uint32_t struct_size;
    uint32_t reserved0;
    uint64_t vertex_slots;
    uint64_t face_slots;
    uint64_t edge_slots;
} ClayMeshAllocationCheckpoint;

typedef struct ClayMeshCounts {
    uint32_t struct_size;
    uint32_t reserved0;
    uint64_t vertex_count;
    uint64_t edge_count;
    uint64_t face_count;
    uint64_t corner_count;
    uint64_t vertex_slot_count;
    uint64_t edge_slot_count;
    uint64_t face_slot_count;
    uint64_t corner_slot_count;
} ClayMeshCounts;

typedef struct ClayMeshPatchSummary {
    uint32_t struct_size;
    ClayBool changed;
    uint8_t reserved0[3];
    uint64_t created_vertex_count;
    uint64_t deleted_vertex_count;
    uint64_t created_face_count;
    uint64_t deleted_face_count;
    uint64_t replaced_face_count;
    uint64_t topology_revision;
    uint64_t position_revision;
    uint64_t attribute_revision;
} ClayMeshPatchSummary;

/** Pure binary element ID lists from the most recently applied patch. */
typedef struct ClayMeshPatchResultView {
    uint32_t struct_size;
    uint32_t reserved0;
    const uint32_t* created_vertex_ids;
    uint64_t created_vertex_count;
    const uint32_t* created_edge_ids;
    uint64_t created_edge_count;
    const uint32_t* created_face_ids;
    uint64_t created_face_count;
    const uint32_t* deleted_vertex_ids;
    uint64_t deleted_vertex_count;
    const uint32_t* deleted_face_ids;
    uint64_t deleted_face_count;
} ClayMeshPatchResultView;

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshPatchResultVisitorFn)(
    void* user_data,
    const ClayMeshPatchResultView* result);

typedef struct ClayMeshEdgeVertices {
    uint32_t a;
    uint32_t b;
} ClayMeshEdgeVertices;

typedef struct ClayMeshEdgePair {
    uint32_t edge_a;
    uint32_t edge_b;
} ClayMeshEdgePair;

typedef struct ClayMeshEdgeSplitPoint {
    uint32_t vertex_a;
    uint32_t vertex_b;
    float t;
} ClayMeshEdgeSplitPoint;

typedef struct ClayMeshFaceProperties {
    uint32_t face_id;
    float area;
    ClayVec3 center;
    ClayVec3 normal;
} ClayMeshFaceProperties;

typedef struct ClayMeshVertexRef {
    ClayBool is_created; /* CLAY_FALSE = existing VertexId, CLAY_TRUE = patch-local index */
    uint8_t reserved0[3];
    uint32_t id;
} ClayMeshVertexRef;

typedef struct ClayMeshUvSetInfo {
    uint32_t struct_size;
    int32_t slot;
    uint32_t uv_vertex_count;
    uint32_t reserved0;
    const char* name; /* Borrowed UTF-8 name valid for visitor duration */
} ClayMeshUvSetInfo;

typedef struct ClayMeshUvSetView {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* name;
    const ClayVec2* uv_values;
    uint64_t uv_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const int32_t* loop_uv_indices;
    uint64_t loop_count;
} ClayMeshUvSetView;

typedef struct ClayMeshPrimvarDesc {
    uint32_t struct_size;
    uint32_t domain;          /* ClayPrimvarDomain */
    uint32_t value_type;      /* ClayMeshPrimvarValueType */
    uint32_t component_count; /* e.g. 1 scalar, 2 uv, 3 color/normal, 4 rgba */
    uint32_t element_size;    /* Default 1 */
    uint32_t reserved0;
    const char* name;
} ClayMeshPrimvarDesc;

/** Borrowed read-only snapshot of indexed mesh geometry and stable IDs. */
typedef struct ClayMeshIndexedSnapshotView {
    uint32_t struct_size;
    uint32_t reserved0;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const uint32_t* dense_vertex_ids; /* length vertex_count (stable VertexId) */
    const uint32_t* dense_face_ids;   /* length face_count (stable FaceId) */
    const ClayVec3* corner_normals;   /* length index_count, or NULL */
    uint64_t corner_normal_count;
    uint64_t topology_revision;
    uint64_t position_revision;
    uint64_t attribute_revision;
} ClayMeshIndexedSnapshotView;

/** Input geometry for direct whole-mesh topology write/replacement. */
typedef struct ClayMeshTopologyInput {
    uint32_t struct_size;
    ClayBool delete_unreused_source_vertices;
    uint8_t reserved0[3];
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const ClayVec2* corner_uvs;     /* Optional (NULL or length == index_count) */
    uint64_t corner_uv_count;
    const ClayVec3* corner_normals; /* Optional (NULL or length == index_count) */
    uint64_t corner_normal_count;
    uint64_t reused_vertex_count;   /* Prefix of source vertices reused in place (0 if fresh) */
} ClayMeshTopologyInput;

/* --- Zero-Copy Visitor Callbacks --- */

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshIdListVisitorFn)(
    void* user_data,
    const uint32_t* ids,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshPositionsVisitorFn)(
    void* user_data,
    const uint32_t* vertex_ids,
    const ClayVec3* positions,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshNormalsVisitorFn)(
    void* user_data,
    const uint32_t* corner_ids,
    const ClayVec3* normals,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshLockedEdgesVisitorFn)(
    void* user_data,
    const ClayMeshEdgeVertices* dense_vertex_pairs,
    const uint32_t* edge_ids,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshUvSetListVisitorFn)(
    void* user_data,
    const ClayMeshUvSetInfo* sets,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshUvReadVisitorFn)(
    void* user_data,
    const ClayMeshUvSetView* uv_set);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshFloatVisitorFn)(
    void* user_data,
    const float* values,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshIntVisitorFn)(
    void* user_data,
    const int32_t* values,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshIndexedSnapshotVisitorFn)(
    void* user_data,
    const ClayMeshIndexedSnapshotView* view);

/**
 * Canonical live DynamicMesh editing & inspection API
 * ("clay.mesh_edit", Host ABI 1.0).
 */
typedef struct ClayMeshEditApi {
    uint32_t struct_size;

    /* --- Edit Session Lifecycle --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *begin_edit_session)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* edit_name,
        uint32_t intent,      /* ClayMeshEditIntent */
        uint32_t render_mode, /* ClayMeshRenderUpdateMode */
        ClayMeshEditSession** out_session,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *commit_edit_session)(
        ClayMeshEditSession* session,
        ClayMeshPatchSummary* out_summary_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *cancel_edit_session)(
        ClayMeshEditSession* session);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *capture_allocation_checkpoint)(
        ClayMeshEditSession* session,
        ClayMeshAllocationCheckpoint* out_checkpoint);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *rewind_speculative_allocations)(
        ClayMeshEditSession* session,
        const ClayMeshAllocationCheckpoint* checkpoint,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *defer_normal_updates)(
        ClayMeshEditSession* session,
        ClayBool defer);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *compute_preview_normals)(
        ClayMeshEditSession* session,
        const uint32_t* moved_vertex_ids,
        uint64_t moved_count,
        void* user_data,
        ClayMeshNormalsVisitorFn visitor);

    /* --- Non-Session Direct Prim Topology & Deform Stroke Commit --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_mesh_topology)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool evaluated,
        void* user_data,
        ClayMeshIndexedSnapshotVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_mesh_topology)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClayMeshTopologyInput* input,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *ensure_mesh_editable)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *is_render_model_loading)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool* out_loading);

    /** Commits a compact binary undo delta for sparse vertex deformation strokes. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *commit_vertex_deform_stroke)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* stroke_name,
        const uint32_t* vertex_ids,
        const ClayVec3* before_positions,
        const ClayVec3* after_positions,
        uint64_t count,
        ClayErrorBuffer* out_error);

    /* --- Topology, Adjacency & Component Inspection --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_counts)(
        ClayMeshEditSession* session,
        ClayMeshCounts* out_counts);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *is_alive)(
        ClayMeshEditSession* session,
        uint32_t element_kind, /* ClayMeshElementKind */
        uint32_t id,
        ClayBool* out_alive);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_alive_elements)(
        ClayMeshEditSession* session,
        uint32_t element_kind, /* ClayMeshElementKind */
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_vertex_neighbors)(
        ClayMeshEditSession* session,
        uint32_t vertex_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_vertex_edges)(
        ClayMeshEditSession* session,
        uint32_t vertex_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_vertex_faces)(
        ClayMeshEditSession* session,
        uint32_t vertex_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_edge_vertices)(
        ClayMeshEditSession* session,
        uint32_t edge_id,
        ClayMeshEdgeVertices* out_vertices);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_edge_faces)(
        ClayMeshEditSession* session,
        uint32_t edge_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_face_vertices)(
        ClayMeshEditSession* session,
        uint32_t face_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_face_edges)(
        ClayMeshEditSession* session,
        uint32_t face_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_face_corners)(
        ClayMeshEditSession* session,
        uint32_t face_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    /** Evaluates face center, normal, and area for `face_ids` into `out_props`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_face_properties)(
        ClayMeshEditSession* session,
        const uint32_t* face_ids,
        uint64_t face_count,
        ClayMeshFaceProperties* out_props);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *find_edge_loop)(
        ClayMeshEditSession* session,
        uint32_t seed_edge_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *find_edge_ring)(
        ClayMeshEditSession* session,
        uint32_t seed_edge_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *find_connected_island)(
        ClayMeshEditSession* session,
        uint32_t element_kind, /* Vertex or Face */
        uint32_t seed_id,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *find_open_borders)(
        ClayMeshEditSession* session,
        void* user_data,
        ClayMeshIdListVisitorFn visitor);

    /* --- Positions, Normals, Creases, Locked Edges & Visibility --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_positions)(
        ClayMeshEditSession* session,
        void* user_data,
        ClayMeshPositionsVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_vertex_positions_sparse)(
        ClayMeshEditSession* session,
        const uint32_t* vertex_ids,
        const ClayVec3* positions,
        uint64_t count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_corner_normals)(
        ClayMeshEditSession* session,
        const ClayVec3* corner_normals,
        uint64_t corner_count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_locked_edges)(
        ClayMeshEditSession* session,
        void* user_data,
        ClayMeshLockedEdgesVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_vertex_visibility)(
        ClayMeshEditSession* session,
        const uint32_t* vertex_ids,
        uint64_t count,
        ClayBool* out_visible);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_edge_creases)(
        ClayMeshEditSession* session,
        const uint32_t* edge_ids,
        uint64_t edge_count,
        float* out_sharpness);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_edge_creases)(
        ClayMeshEditSession* session,
        const uint32_t* edge_ids,
        const float* sharpness,
        uint64_t edge_count,
        ClayErrorBuffer* out_error);

    /* --- Multi-UV Sets, Primvars & GeomSubsets --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *list_uv_sets)(
        ClayMeshEditSession* session,
        void* user_data,
        ClayMeshUvSetListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_uv_set)(
        ClayMeshEditSession* session,
        int32_t uv_set_index,
        void* user_data,
        ClayMeshUvReadVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *replace_uv_set)(
        ClayMeshEditSession* session,
        int32_t uv_set_index,
        const ClayMeshUvSetView* uv_set,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *extract_uv_island)(
        ClayMeshEditSession* session,
        int32_t uv_set_index,
        int32_t seed_uv_vertex,
        void* user_data,
        ClayMeshIdListVisitorFn face_visitor,
        ClayMeshIdListVisitorFn uv_vertex_visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *create_primvar)(
        ClayMeshEditSession* session,
        const ClayMeshPrimvarDesc* desc,
        ClayMeshPrimvarHandle* out_handle,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *find_primvar)(
        ClayMeshEditSession* session,
        const char* name,
        uint32_t domain, /* ClayPrimvarDomain */
        ClayMeshPrimvarHandle* out_handle);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_primvar_float)(
        ClayMeshEditSession* session,
        ClayMeshPrimvarHandle handle,
        uint32_t element_id,
        void* user_data,
        ClayMeshFloatVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_primvar_float_sparse)(
        ClayMeshEditSession* session,
        ClayMeshPrimvarHandle handle,
        const uint32_t* element_ids,
        const float* flat_values,
        uint64_t element_count,
        uint32_t values_per_element,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_primvar_int)(
        ClayMeshEditSession* session,
        ClayMeshPrimvarHandle handle,
        uint32_t element_id,
        void* user_data,
        ClayMeshIntVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_primvar_int_sparse)(
        ClayMeshEditSession* session,
        ClayMeshPrimvarHandle handle,
        const uint32_t* element_ids,
        const int32_t* flat_values,
        uint64_t element_count,
        uint32_t values_per_element,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *delete_primvar)(
        ClayMeshEditSession* session,
        ClayMeshPrimvarHandle handle);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_face_subset)(
        ClayMeshEditSession* session,
        const char* family_name,
        const char* subset_name,
        const int32_t* face_indices,
        uint64_t face_count,
        ClayErrorBuffer* out_error);

    /* --- Unified Atomic Patch Builder (Optional Provenance) --- */

    CLAY_THREAD_SAFE
    ClayMeshPatchBuilder* (CLAY_EXT_CALL *create_patch)(void);

    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *destroy_patch)(ClayMeshPatchBuilder* patch);

    /**
     * Appends a created vertex to `patch` and returns its patch-local index.
     * Pass NULL/`0` for source arrays when attribute provenance is not needed.
     */
    CLAY_THREAD_SAFE
    uint32_t (CLAY_EXT_CALL *patch_add_vertex)(
        ClayMeshPatchBuilder* patch,
        ClayVec3 position,
        const uint32_t* source_vertex_ids_or_null,
        const float* source_weights_or_null,
        uint64_t source_count);

    /**
     * Appends a created polygon face. Pass CLAY_INVALID_INDEX for `source_face_id`
     * and NULL for corner provenance arrays when provenance is not needed.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *patch_create_face)(
        ClayMeshPatchBuilder* patch,
        const ClayMeshVertexRef* vertices,
        uint64_t count,
        uint32_t source_face_id,
        const uint32_t* corner_source_faces_or_null,
        const uint32_t* corner_source_indices_or_null);

    /** Replaces `face_id` in place with optional face/corner provenance. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *patch_replace_face)(
        ClayMeshPatchBuilder* patch,
        uint32_t face_id,
        const ClayMeshVertexRef* vertices,
        uint64_t count,
        uint32_t source_face_id,
        const uint32_t* corner_source_faces_or_null,
        const uint32_t* corner_source_indices_or_null);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *patch_delete_face)(
        ClayMeshPatchBuilder* patch,
        uint32_t face_id);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *patch_delete_vertex)(
        ClayMeshPatchBuilder* patch,
        uint32_t vertex_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *apply_patch)(
        ClayMeshEditSession* session,
        const ClayMeshPatchBuilder* patch,
        ClayMeshPatchSummary* out_summary_or_null,
        ClayErrorBuffer* out_error);

    /** Reads binary element ID deltas from the last applied patch/kernel in `session`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_last_patch_result)(
        ClayMeshEditSession* session,
        void* user_data,
        ClayMeshPatchResultVisitorFn visitor);

    /** Atomically replaces the session's DynamicMesh from an indexed topology input. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *replace_session_topology)(
        ClayMeshEditSession* session,
        const ClayMeshTopologyInput* input,
        ClayMeshPatchSummary* out_summary_or_null,
        ClayErrorBuffer* out_error);

    /**
     * Publishes a transient procedural preview topology onto `prim_path`'s
     * renderable DynamicMesh without mutating its source DynamicMesh or
     * activating IMeshRenderSourceService.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *publish_procedural_preview)(
        ClayOwnerToken owner,
        const char* prim_path,
        const ClayMeshTopologyInput* input,
        ClayErrorBuffer* out_error);

    /** Restores `prim_path` from an active procedural preview. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_procedural_preview)(
        ClayOwnerToken owner,
        const char* prim_path);
} ClayMeshEditApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_MESH_EDIT_H */
