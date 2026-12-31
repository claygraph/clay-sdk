/**
 * @file clay_abi/clay_selection.h
 * @brief Canonical C11 ABI for object, component, strand, 2D canvas selection,
 *        active element, click-order, soft-selection, picking, snapshots, and
 *        2D/3D selection sync ("clay.selection", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_SELECTION_H
#define CLAY_ABI_CLAY_SELECTION_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_SELECTION "clay.selection"

CLAY_ABI_BEGIN_DECLS

/** Opaque host-issued selection snapshot token (CLAY_INVALID_HANDLE == invalid). */
typedef uint64_t ClaySelectionSnapshotHandle;

typedef enum ClaySelectionOp {
    CLAY_SEL_OP_REPLACE = 0,
    CLAY_SEL_OP_ADD = 1,
    CLAY_SEL_OP_REMOVE = 2,
    CLAY_SEL_OP_TOGGLE = 3
} ClaySelectionOp;

typedef enum ClayPickMaskFlags {
    CLAY_PICK_MASK_OBJECTS     = 1u << 0,
    CLAY_PICK_MASK_VERTICES    = 1u << 1,
    CLAY_PICK_MASK_EDGES       = 1u << 2,
    CLAY_PICK_MASK_FACES       = 1u << 3,
    CLAY_PICK_MASK_CURVE_CVS   = 1u << 4,
    CLAY_PICK_MASK_STRANDS     = 1u << 5,
    CLAY_PICK_MASK_STRAND_CVS  = 1u << 6,
    CLAY_PICK_MASK_CANVAS_2D   = 1u << 7,
    CLAY_PICK_MASK_HIT_PROXIES = 1u << 8
} ClayPickMaskFlags;

typedef enum ClayPickOcclusionMode {
    CLAY_PICK_OCCLUSION_FRONT_ONLY = 0,
    CLAY_PICK_OCCLUSION_XRAY = 1,
    CLAY_PICK_OCCLUSION_CULL_BACKFACES = 2
} ClayPickOcclusionMode;

/** Active selection element identity (mode + stable element index). */
typedef struct ClaySelectionElementRef {
    uint32_t struct_size;
    uint32_t mode;       /* ClaySelectionMode */
    uint32_t element_id; /* Stable component/strand/CV/2D ID or CLAY_INVALID_INDEX */
    ClayBool valid;
    uint8_t reserved0[3];
} ClaySelectionElementRef;

/** Summary counts across all active selection domains. */
typedef struct ClaySelectionCounts {
    uint32_t struct_size;
    uint32_t reserved0;
    uint64_t object_count;
    uint64_t vertex_count;
    uint64_t edge_count;
    uint64_t face_count;
    uint64_t uv_count;
    uint64_t curve_cv_count;
    uint64_t strand_count;
    uint64_t strand_cv_count;
    uint64_t canvas_2d_count;
} ClaySelectionCounts;

/**
 * Viewport pick result.
 * In visitor callbacks (`pick_marquee`, `pick_lasso`, `pick_brush_radius`),
 * `prim_path` and `sub_id` are borrowed UTF-8 strings valid for the callback.
 * In `pick_point`, string payloads are streamed to the caller's ClayByteWriter*
 * parameters and `prim_path`/`sub_id` may be NULL.
 */
typedef struct ClaySelectionPickHit {
    uint32_t struct_size;
    ClayBool hit;
    ClayBool has_normal;
    uint8_t reserved0[2];
    uint32_t kind;        /* ClaySelectionMode */
    uint32_t element_id;  /* Stable component ID or CLAY_INVALID_INDEX for object hits */
    float distance;
    ClayVec3 point;
    ClayVec3 normal;
    const char* prim_path;
    const char* sub_id;
} ClaySelectionPickHit;

typedef ClayStatus (CLAY_EXT_CALL *ClaySelectionStringListVisitorFn)(
    void* user_data,
    const char* const* items,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClaySelectionIdListVisitorFn)(
    void* user_data,
    const uint32_t* ids,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClaySelectionWeightsVisitorFn)(
    void* user_data,
    const uint32_t* vertex_ids,
    const float* weights,
    uint64_t count);

typedef ClayStatus (CLAY_EXT_CALL *ClaySelectionPickHitsVisitorFn)(
    void* user_data,
    const ClaySelectionPickHit* hits,
    uint64_t count);

/**
 * Host ABI 1.0 selection & picking service table ("clay.selection").
 * All functions operate on Clay Graph's main UI/scene thread.
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClaySelectionApi {
    uint32_t struct_size;
    uint32_t abi_version;

    /* ---- Selection Mode & Domain Counts ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_mode)(
        ClayCommandContext* ctx_or_null,
        uint32_t* out_mode); /* ClaySelectionMode */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_mode)(
        ClayCommandContext* ctx_or_null,
        uint32_t mode, /* ClaySelectionMode */
        const char* target_prim_path_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_selection_counts)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        ClaySelectionCounts* out_counts);

    /* ---- Object Selection & Active Object ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_selected_objects)(
        ClayCommandContext* ctx_or_null,
        void* user_data,
        ClaySelectionStringListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_selected_objects)(
        ClayCommandContext* ctx_or_null,
        const char* const* prim_paths,
        uint64_t count,
        uint32_t op, /* ClaySelectionOp */
        const char* active_prim_path_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_active_object)(
        ClayCommandContext* ctx_or_null,
        ClayByteWriter* out_prim_path);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_active_object)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path);

    /* ---- Component, Strand, CV & 2D Selection ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_selected_components)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        uint32_t kind, /* ClaySelectionMode */
        void* user_data,
        ClaySelectionIdListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_selected_components)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        uint32_t kind, /* ClaySelectionMode */
        const uint32_t* ids,
        uint64_t count,
        uint32_t op); /* ClaySelectionOp */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *convert_selection)(
        ClayCommandContext* ctx_or_null,
        uint32_t target_kind); /* ClaySelectionMode */

    /* ---- Active Element & Click-Selection Order ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_active_element)(
        ClayCommandContext* ctx_or_null,
        ClaySelectionElementRef* out_ref,
        ClayByteWriter* out_prim_path_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_active_element)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        uint32_t mode, /* ClaySelectionMode */
        uint32_t element_id);

    /**
     * Visits selected element IDs in exact user click/selection order
     * (most-recently selected last; e.g. for bridge, loft, stitch, or parent tools).
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_ordered_selection)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        uint32_t kind, /* ClaySelectionMode */
        void* user_data,
        ClaySelectionIdListVisitorFn visitor);

    /* ---- Soft Selection Weights ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_soft_selection_weights)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        void* user_data,
        ClaySelectionWeightsVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_soft_selection_weights)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        const uint32_t* vertex_ids,
        const float* weights,
        uint64_t count);

    /* ---- Hover & Live Selection Preview ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_hover_component)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        uint32_t kind, /* ClaySelectionMode */
        uint32_t element_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_hover)(
        ClayCommandContext* ctx_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_selection_preview)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null,
        uint32_t kind, /* ClaySelectionMode */
        const uint32_t* ids,
        uint64_t count);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_selection_preview)(
        ClayCommandContext* ctx_or_null);

    /* ---- Viewport Picking Queries (Canonical ClayViewportCamera) ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *pick_point)(
        ClayCommandContext* ctx_or_null,
        const ClayViewportCamera* camera,
        float screen_x,
        float screen_y,
        uint32_t mask,             /* Bitmask of ClayPickMaskFlags */
        ClayBool respect_backface,
        ClaySelectionPickHit* out_hit,
        ClayByteWriter* out_prim_path_or_null,
        ClayByteWriter* out_sub_id_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *pick_marquee)(
        ClayCommandContext* ctx_or_null,
        const ClayViewportCamera* camera,
        ClayVec2 rect_min,
        ClayVec2 rect_max,
        uint32_t mask,
        uint32_t occlusion_mode, /* ClayPickOcclusionMode */
        void* user_data,
        ClaySelectionPickHitsVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *pick_lasso)(
        ClayCommandContext* ctx_or_null,
        const ClayViewportCamera* camera,
        const ClayVec2* polygon_pts_2d,
        uint64_t pt_count,
        uint32_t mask,
        uint32_t occlusion_mode, /* ClayPickOcclusionMode */
        void* user_data,
        ClaySelectionPickHitsVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *pick_brush_radius)(
        ClayCommandContext* ctx_or_null,
        const ClayViewportCamera* camera,
        ClayVec2 center_px,
        float radius_px,
        uint32_t mask,
        void* user_data,
        ClaySelectionPickHitsVisitorFn visitor);

    /* ---- Lossless Snapshot Tokens & History Commit ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *capture_snapshot)(
        ClayCommandContext* ctx_or_null,
        ClaySelectionSnapshotHandle* out_snapshot);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *restore_snapshot)(
        ClayCommandContext* ctx_or_null,
        ClaySelectionSnapshotHandle snapshot);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *release_snapshot)(
        ClaySelectionSnapshotHandle snapshot);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *commit_selection_change)(
        ClayCommandContext* ctx_or_null,
        ClaySelectionSnapshotHandle before_snapshot,
        const char* action_name);

    /* ---- 2D <-> 3D Cross-Domain Selection Synchronization ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *sync_canvas_to_mesh_selection)(
        ClayCommandContext* ctx_or_null,
        const char* domain_id,
        const char* target_prim_path,
        uint32_t target_mode, /* ClaySelectionMode */
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *sync_mesh_to_canvas_selection)(
        ClayCommandContext* ctx_or_null,
        const char* source_prim_path,
        const char* domain_id,
        ClayErrorBuffer* out_error);

    /**
     * Resolves and applies a host-owned selection.state CommandPayloadStore
     * envelope (preserving object/component chronology, large sparse component
     * sets, and opaque sub-object selections such as skeleton joints), commits
     * the native SelectionAction + payload lifetime action onto `ctx_or_null`,
     * and writes summary result JSON, canonical params JSON, and status text.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *apply_state_payload)(
        ClayCommandContext* ctx_or_null,
        ClayStringView args_json,
        ClayByteWriter* out_result_json,
        ClayByteWriter* out_canonical_json,
        ClayByteWriter* out_status_utf8,
        ClayErrorBuffer* out_error);

    /**
     * Applies or clears an object-owned sub-selection payload (such as a skeleton
     * or hierarchy joint picked in Object mode via `pick_point`'s `out_sub_id`).
     * Passing NULL or an empty string clears the object's active sub-selection.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_sub_selection)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* sub_selection_json_or_null,
        uint32_t op); /* ClaySelectionOp */

    /**
     * Extended single-point viewport pick allowing explicit backface culling
     * in addition to occlusion/sidedness testing.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *pick_point_ex)(
        ClayCommandContext* ctx_or_null,
        const ClayViewportCamera* camera,
        float screen_x,
        float screen_y,
        uint32_t mask,             /* Bitmask of ClayPickMaskFlags */
        ClayBool respect_backface,
        ClayBool cull_backfaces,
        ClaySelectionPickHit* out_hit,
        ClayByteWriter* out_prim_path_or_null,
        ClayByteWriter* out_sub_id_or_null);
} ClaySelectionApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_SELECTION_H */
