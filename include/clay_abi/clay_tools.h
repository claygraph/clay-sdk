/**
 * @file clay_abi/clay_tools.h
 * @brief Canonical C11 ABI for interactive 3D/2D tools, optional Brush Service,
 *        3D/2D manipulators, transform gizmos, EditOperationHost, categories,
 *        hotkeys, and Shift+Drag hooks ("clay.tools", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_TOOLS_H
#define CLAY_ABI_CLAY_TOOLS_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_overlay.h"
#include "clay_abi/clay_ui.h"

#define CLAY_IFACE_TOOLS "clay.tools"

CLAY_ABI_BEGIN_DECLS

/* ---- Tool Capability Flags ---- */

#define CLAY_TOOL_FLAG_TRANSIENT                          (1u << 0)
#define CLAY_TOOL_FLAG_SHOWS_SELECTION_PROPERTIES         (1u << 1)
#define CLAY_TOOL_FLAG_STAYS_ACTIVE_ON_SELECTION_MODE_CHG (1u << 2)
#define CLAY_TOOL_FLAG_BRUSH                              (1u << 3)
#define CLAY_TOOL_FLAG_STANDARD_APPLY_CANCEL_FOOTER       (1u << 4)
#define CLAY_TOOL_FLAG_PARTICIPATES_IN_EDIT_OPERATIONS    (1u << 5)
#define CLAY_TOOL_FLAG_WANTS_MIDDLE_MOUSE_DRAG            (1u << 6)
#define CLAY_TOOL_FLAG_REQUIRES_OBJECT                    (1u << 7)
#define CLAY_TOOL_FLAG_REQUIRES_COMPONENT_SELECTION       (1u << 8)
#define CLAY_TOOL_FLAG_SUPPRESSES_SELECTION_TRANSFORM     (1u << 9)
#define CLAY_TOOL_FLAG_SOURCE_MESH_EDITING                (1u << 10)
#define CLAY_TOOL_FLAG_USES_BRUSH_RESIZE                  (1u << 11)

/* ---- Snapping Flags ---- */

#define CLAY_SNAP_FLAG_NONE    0u
#define CLAY_SNAP_FLAG_GRID    (1u << 0)
#define CLAY_SNAP_FLAG_POINT   (1u << 1)
#define CLAY_SNAP_FLAG_CURVE   (1u << 2)
#define CLAY_SNAP_FLAG_SURFACE (1u << 3)

/* ---- Tool Option Flags ---- */

#define CLAY_TOOL_OPT_FLAG_HAS_DEFAULT       (1u << 0)
#define CLAY_TOOL_OPT_FLAG_NO_CLAMP_MIN      (1u << 1)
#define CLAY_TOOL_OPT_FLAG_NO_CLAMP_MAX      (1u << 2)
#define CLAY_TOOL_OPT_FLAG_SEGMENTED         (1u << 3)
#define CLAY_TOOL_OPT_FLAG_NO_PERSIST        (1u << 4)
#define CLAY_TOOL_OPT_FLAG_USE_SLIDER        (1u << 5)
#define CLAY_TOOL_OPT_FLAG_HAS_ENUM_TOOLTIPS (1u << 6)

typedef enum ClayToolOptionKind {
    CLAY_TOOL_OPT_LABEL = 0,
    CLAY_TOOL_OPT_BUTTON = 1,
    CLAY_TOOL_OPT_TOGGLE = 2,
    CLAY_TOOL_OPT_FLOAT = 3,
    CLAY_TOOL_OPT_INT = 4,
    CLAY_TOOL_OPT_ENUM = 5,
    CLAY_TOOL_OPT_TEXT = 6,
    CLAY_TOOL_OPT_PRIM_REFERENCE = 7
} ClayToolOptionKind;

typedef enum ClayGizmoMode {
    CLAY_GIZMO_MOVE = 0,
    CLAY_GIZMO_ROTATE = 1,
    CLAY_GIZMO_SCALE = 2,
    CLAY_GIZMO_UNIVERSAL = 3
} ClayGizmoMode;

typedef enum ClayGizmoSpace {
    CLAY_GIZMO_SPACE_LOCAL = 0,
    CLAY_GIZMO_SPACE_WORLD = 1,
    CLAY_GIZMO_SPACE_NORMAL = 2
} ClayGizmoSpace;

typedef enum ClayGizmoAxis {
    CLAY_GIZMO_AXIS_NONE = 0,
    CLAY_GIZMO_AXIS_X = 1,
    CLAY_GIZMO_AXIS_Y = 2,
    CLAY_GIZMO_AXIS_Z = 3,
    CLAY_GIZMO_AXIS_XY = 4,
    CLAY_GIZMO_AXIS_XZ = 5,
    CLAY_GIZMO_AXIS_YZ = 6,
    CLAY_GIZMO_AXIS_XYZ = 7,
    CLAY_GIZMO_AXIS_VIEW = 8,
    CLAY_GIZMO_AXIS_TRACKBALL = 9
} ClayGizmoAxis;

typedef enum ClayEditOpFrameGrouping {
    CLAY_EDIT_OP_GROUP_CONNECTED = 0,
    CLAY_EDIT_OP_GROUP_PER_ELEMENT = 1
} ClayEditOpFrameGrouping;

typedef enum ClayTransformShiftDragResult {
    CLAY_SHIFT_DRAG_NOT_APPLICABLE = 0,
    CLAY_SHIFT_DRAG_STARTED = 1,
    CLAY_SHIFT_DRAG_FAILED = 2
} ClayTransformShiftDragResult;

#define CLAY_SHIFT_DRAG_MODE_MASK_ANY    0u
#define CLAY_SHIFT_DRAG_MODE_MASK_OBJECT (1u << CLAY_SELECT_OBJECT)
#define CLAY_SHIFT_DRAG_MODE_MASK_VERTEX (1u << CLAY_SELECT_VERTEX)
#define CLAY_SHIFT_DRAG_MODE_MASK_EDGE   (1u << CLAY_SELECT_EDGE)
#define CLAY_SHIFT_DRAG_MODE_MASK_FACE   (1u << CLAY_SELECT_FACE)

typedef struct ClayToolOptionDesc {
    uint32_t struct_size;
    uint32_t kind;                    /* ClayToolOptionKind */
    const char* id;
    const char* label;
    ClayBool bool_value;
    ClayBool enabled;
    uint8_t reserved0[2];
    float float_value;
    int32_t int_value;
    float min_value;
    float max_value;
    float default_value;
    float drag_speed;
    uint32_t option_flags;            /* CLAY_TOOL_OPT_FLAG_* */
    uint32_t enum_option_count;
    const char* string_value;
    const char* const* enum_options;
    const char* const* enum_tooltips; /* Optional when CLAY_TOOL_OPT_FLAG_HAS_ENUM_TOOLTIPS */
    const char* tooltip;
} ClayToolOptionDesc;

typedef struct ClayToolPointerEvent {
    uint32_t struct_size;
    uint32_t coordinate_space;        /* ClayCoordinateSpace */
    const char* domain_id;
    ClayViewportCamera camera;
    ClayVec2 screen_pos;
    ClayVec2 viewport_pos;
    uint32_t button;                  /* ClayMouseButton */
    uint32_t modifiers;               /* Bitmask of ClayKeyMod */
    ClayBool double_click;
    ClayBool has_ray;
    uint8_t reserved0[2];
    float pressure;                   /* [0, 1] tablet pressure (1.0 for mouse) */
    ClayRay3 ray;
} ClayToolPointerEvent;

typedef struct ClayToolRaycastHit {
    uint32_t struct_size;
    ClayBool hit;
    ClayBool has_normal;
    uint8_t reserved0[2];
    float distance;
    ClayVec3 point;
    ClayVec3 normal;
} ClayToolRaycastHit;

typedef struct ClaySnapHit {
    uint32_t struct_size;
    ClayBool hit;
    ClayBool has_normal;
    uint8_t reserved0[2];
    uint32_t matched_kind;            /* CLAY_SNAP_FLAG_* */
    ClayVec3 world_point;
    ClayVec3 world_normal;
} ClaySnapHit;

typedef struct ClayGizmoDragState {
    uint32_t struct_size;
    ClayBool active;
    uint8_t reserved0[3];
    uint32_t hovered_axis;            /* ClayGizmoAxis */
    uint32_t active_axis;             /* ClayGizmoAxis */
    ClayVec3 total_translation;
    ClayQuat total_rotation;
    ClayVec3 total_scale;
    ClayMat4 delta_world;
} ClayGizmoDragState;

typedef struct ClayViewportPresentationState {
    uint32_t struct_size;
    uint32_t view_mode;               /* 0=Wireframe, 1=Shaded, 2=Both */
    uint32_t view_type;               /* CameraViewType */
    ClayBool xray;
    ClayBool wireframe;
    ClayBool backface_culling;
    ClayBool has_presented_state;
    uint64_t frame_token;
    ClayViewportCamera camera;
} ClayViewportPresentationState;

typedef struct ClayToolHost ClayToolHost;

/**
 * Optional brush service sub-host obtained via `ClayToolHost::get_brush_host`
 * for tools registered with `CLAY_TOOL_FLAG_BRUSH` / `CLAY_TOOL_FLAG_USES_BRUSH_RESIZE`.
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayBrushToolHost {
    uint32_t struct_size;
    void* ctx;

    CLAY_THREAD_MAIN_ONLY
    float (CLAY_EXT_CALL *get_brush_size)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_brush_size)(void* ctx, float size);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *is_brush_resizing)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayVec2 (CLAY_EXT_CALL *get_brush_resize_anchor)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *handle_brush_resize)(
        void* ctx,
        const ClayToolPointerEvent* ev,
        float* in_out_radius,
        float min_radius,
        float max_radius,
        ClayBool world_space);

    CLAY_THREAD_MAIN_ONLY
    float (CLAY_EXT_CALL *get_brush_world_radius)(
        void* ctx,
        ClayVec3 world_pos);

    CLAY_THREAD_MAIN_ONLY
    float (CLAY_EXT_CALL *get_default_brush_size)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    float (CLAY_EXT_CALL *get_default_brush_world_radius)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_brush_hit)(
        void* ctx,
        ClayToolRaycastHit* out_hit,
        ClayByteWriter* out_prim_path_or_null,
        float* out_world_radius_or_null,
        float* out_world_per_pixel_or_null);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *update_brush_hit)(
        void* ctx,
        float screen_x,
        float screen_y);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_brush_preview_visible)(
        void* ctx,
        ClayBool visible);

    CLAY_THREAD_MAIN_ONLY
    float (CLAY_EXT_CALL *get_brush_screen_radius)(
        void* ctx,
        ClayVec3 world_pos,
        float world_radius);
} ClayBrushToolHost;

/* ---- EditOperationHost Contracts (Zero Fixed-Buffer Truncation) ---- */

/** Streaming commit descriptor sink replacing fixed-size commit structs. */
typedef struct ClayEditOpCommitSink {
    uint32_t struct_size;
    void* host_ctx;
    ClayStatus (CLAY_EXT_CALL *set_commit)(
        void* host_ctx,
        ClayStringView command_id,
        ClayStringView args_json,
        ClayStringView result_data_json);
} ClayEditOpCommitSink;

typedef void (CLAY_EXT_CALL *ClayEditOpEmitComponentPointsFn)(
    void* sink_ctx,
    const uint32_t* element_ids,
    const ClayVec3* positions_world,
    uint32_t count);

/** Generic source-to-target component binding for reference-frame transport. */
typedef struct ClayEditOpComponentBinding {
    uint32_t target_element_id;
    uint32_t source_element_id;
    uint32_t source_group_id; /* 0 = shared / unpartitioned */
} ClayEditOpComponentBinding;

typedef void (CLAY_EXT_CALL *ClayEditOpEmitComponentBindingsFn)(
    void* sink_ctx,
    const ClayEditOpComponentBinding* bindings,
    uint32_t count,
    uint32_t grouping); /* ClayEditOpFrameGrouping */

typedef struct ClayEditOpDesc {
    uint32_t struct_size;
    const char* name;
    const char* commit_command_id;
    const char* owner_prim_path;
    ClayVec3 source_pivot_world;
    ClayQuat source_plane_world;
    ClayQuat source_normal_world;
    void* user_data;

    ClayStatus (CLAY_EXT_CALL *on_begin)(void* ud, const ClayToolHost* host);
    ClayStatus (CLAY_EXT_CALL *on_accept)(void* ud, const ClayToolHost* host);
    void       (CLAY_EXT_CALL *on_cancel_preview)(void* ud, const ClayToolHost* host);
    ClayStatus (CLAY_EXT_CALL *describe_commit)(void* ud, const ClayEditOpCommitSink* sink);
    void       (CLAY_EXT_CALL *collect_options)(
        void* ud,
        void* sink_ctx,
        void (CLAY_EXT_CALL *emit_option)(void* sink_ctx, const ClayToolOptionDesc* opt));
    void       (CLAY_EXT_CALL *on_option_changed)(
        void* ud,
        const char* option_id,
        const ClayToolOptionDesc* value,
        ClayBool committed,
        const ClayToolHost* host);
    void       (CLAY_EXT_CALL *capture_component_points)(
        void* ud,
        void* sink_ctx,
        ClayEditOpEmitComponentPointsFn emit_points);
    void       (CLAY_EXT_CALL *capture_component_bindings)(
        void* ud,
        void* sink_ctx,
        ClayEditOpEmitComponentBindingsFn emit_bindings);
    ClayStatus (CLAY_EXT_CALL *on_transform_begin)(void* ud);
    void       (CLAY_EXT_CALL *on_transform_preview)(void* ud, ClayMat4 delta_world);
    void       (CLAY_EXT_CALL *on_transform_preview_points)(
        void* ud,
        ClayMat4 delta_world,
        const ClayVec3* points_world,
        const ClayMat4* point_deltas_world,
        uint32_t point_count);
    ClayStatus (CLAY_EXT_CALL *on_transform_commit)(void* ud, const char* name);
    void       (CLAY_EXT_CALL *on_transform_cancel)(void* ud);
    void*      (CLAY_EXT_CALL *capture_state_snapshot)(void* ud);
    void       (CLAY_EXT_CALL *restore_state_snapshot)(void* ud, const void* snapshot);
    void       (CLAY_EXT_CALL *destroy_state_snapshot)(void* ud, void* snapshot);
    void       (CLAY_EXT_CALL *on_destroy)(void* ud);
} ClayEditOpDesc;

/**
 * Clean main-thread host context passed to tool, manipulator, and EditOperation
 * callbacks. Brush utilities live in the separate optional `ClayBrushToolHost`.
 */
CLAY_THREAD_MAIN_ONLY
struct ClayToolHost {
    uint32_t struct_size;
    void* ctx;

    /* ---- Scene Queries & Commands ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *raycast_scene)(
        void* ctx,
        ClayRay3 ray,
        ClayToolRaycastHit* out_hit,
        ClayByteWriter* out_prim_path_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *execute_command_json)(
        void* ctx,
        const char* command_id,
        const char* args_json,
        ClayByteWriter* out_result_json_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *execute_command_independent_history_json)(
        void* ctx,
        const char* command_id,
        const char* args_json,
        ClayByteWriter* out_result_json_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *activate_tool)(
        void* ctx,
        const char* tool_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_previous_tool_id)(
        void* ctx,
        ClayByteWriter* out_tool_id);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_status)(
        void* ctx,
        uint32_t severity, /* ClayStatusSeverity */
        const char* message_utf8);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *find_selected_prim_of_type)(
        void* ctx,
        const char* registry_type_id,
        ClayByteWriter* out_prim_path);

    /* ---- Viewport Projection, Snapping & Presentation ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *screen_to_ray)(
        void* ctx,
        const ClayViewportCamera* camera,
        float screen_x,
        float screen_y,
        ClayRay3* out_ray);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *project_world_to_screen)(
        void* ctx,
        const ClayViewportCamera* camera,
        ClayVec3 world_pos,
        ClayVec2* out_screen_pos);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *snap_point)(
        void* ctx,
        const ClayViewportCamera* camera,
        float screen_x,
        float screen_y,
        uint32_t snap_flags,
        ClaySnapHit* out_hit,
        ClayByteWriter* out_prim_path_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_viewport_presentation_state)(
        void* ctx,
        ClayViewportPresentationState* out_state);

    /* ---- EditOperationHost & First-Class Sub-Step Commits ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *begin_edit_operation)(
        void* ctx,
        const ClayEditOpDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *accept_edit_operation)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *cancel_edit_operation)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *is_edit_operation_active)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *notify_edit_op_option_changed)(
        void* ctx,
        const char* option_id,
        const ClayToolOptionDesc* value,
        ClayBool committed);

    /**
     * Records a first-class interactive sub-step inside the active EditOperation
     * with optional serialized working-state JSON (replaces synthetic command
     * history transactions).
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *commit_sub_step)(
        void* ctx,
        const char* label_utf8,
        const char* working_state_json_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *prepare_edit_operation_frame)(
        void* ctx,
        const char* host_tool_id_or_null,
        ClayVec3* out_pivot_world,
        ClayQuat* out_plane_world,
        ClayQuat* out_normal_world);

    /* ---- Built-In Transform Gizmo, Shared Controller & Session State ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *show_transform_gizmo)(
        void* ctx,
        const ClayOverlayDrawer* drawer,
        uint32_t mode,  /* ClayGizmoMode */
        uint32_t space, /* ClayGizmoSpace */
        ClayVec3 pivot_world,
        ClayMat4 orientation,
        ClayGizmoDragState* out_drag_delta);

    CLAY_THREAD_MAIN_ONLY
    void* (CLAY_EXT_CALL *get_shared_controller)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *invoke_standard_tool_action)(
        void* ctx,
        const char* action_id);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_wants_pointer_capture)(void* ctx, ClayBool wants);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_has_selection_preview)(void* ctx, ClayBool has_preview);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *begin_history_group)(void* ctx, const char* label);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *close_history_group)(void* ctx);

    /** Returns optional Brush Tool sub-host (NULL for non-brush tools). */
    CLAY_THREAD_MAIN_ONLY
    const ClayBrushToolHost* (CLAY_EXT_CALL *get_brush_host)(void* ctx);

    /**
     * Reads a persisted boolean editor preference by key
     * (e.g. "tools.select.options.cullBackfaces.value").
     * Returns CLAY_OK when present and boolean, CLAY_ERR_NOT_FOUND otherwise.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_preference_bool)(
        void* ctx,
        const char* key_utf8,
        ClayBool* out_value);
};

/* ---- Hotkey Hints, Contexts & Bindings ---- */

typedef struct ClayHotkeyHintDesc {
    uint32_t struct_size;
    const char* id;
    const char* binding_id;
    const char* command_id;
    const char* label;
    const char* category;
    const char* description;
    const char* display_chord;
    int32_t order;
    ClayBool available;
    uint8_t reserved0[3];
    const char* unavailable_reason;
} ClayHotkeyHintDesc;

typedef struct ClayHotkeyContextDesc {
    uint32_t struct_size;
    const char* context_id;
    const char* display_name;
    int32_t priority;
    ClayBool local_only;
    uint8_t reserved0[3];
    const char* parent_id;
    const char* exclusive_group;
    const char* domain_id;           /* Optional: active when focused viewport matches */
    void* user_data;
    ClayBool (CLAY_EXT_CALL *is_active)(void* user_data); /* Optional predicate */
} ClayHotkeyContextDesc;

typedef struct ClayHotkeyBindingDesc {
    uint32_t struct_size;
    const char* binding_id;
    const char* context_id;
    const char* command_id;
    const char* command_args_json;
    const char* input_intent_id;
    const char* default_chord;       /* e.g. "Ctrl+Shift+S" */
    const char* display_name;
    const char* category;
    ClayBool held;
    ClayBool remappable;
    uint8_t reserved0[2];
} ClayHotkeyBindingDesc;

/* ---- Interactive Tool Descriptor ---- */

typedef void*    (CLAY_EXT_CALL *ClayToolCreateSharedControllerFn)(void* user_data);
typedef void     (CLAY_EXT_CALL *ClayToolDestroySharedControllerFn)(void* user_data, void* controller);
typedef void*    (CLAY_EXT_CALL *ClayToolCreateInstanceFn)(void* user_data, void* shared_controller);
typedef void     (CLAY_EXT_CALL *ClayToolDestroyInstanceFn)(void* user_data, void* instance);
typedef void     (CLAY_EXT_CALL *ClayToolLifecycleFn)(void* user_data, void* instance, const ClayToolHost* host);
typedef ClayBool (CLAY_EXT_CALL *ClayToolPointerFn)(
    void* user_data,
    void* instance,
    const ClayToolPointerEvent* ev,
    const ClayToolHost* host);
typedef ClayBool (CLAY_EXT_CALL *ClayToolScrollFn)(
    void* user_data,
    void* instance,
    float delta,
    const ClayViewportCamera* camera,
    const ClayToolHost* host);
typedef ClayBool (CLAY_EXT_CALL *ClayToolKeyFn)(
    void* user_data,
    void* instance,
    int32_t key_code, /* ClayKeyCode */
    uint32_t modifiers, /* ClayKeyMod */
    const ClayViewportCamera* camera,
    const ClayToolHost* host);
typedef void (CLAY_EXT_CALL *ClayToolDrawOverlayFn)(
    void* user_data,
    void* instance,
    const ClayViewportCamera* camera,
    const ClayOverlayDrawer* drawer,
    const ClayToolHost* host);
typedef void (CLAY_EXT_CALL *ClayToolCollectOptionsFn)(
    void* user_data,
    void* instance,
    void* sink_ctx,
    void (CLAY_EXT_CALL *emit_option)(void* sink_ctx, const ClayToolOptionDesc* opt));
typedef void (CLAY_EXT_CALL *ClayToolOptionChangedFn)(
    void* user_data,
    void* instance,
    const char* option_id,
    const ClayToolOptionDesc* new_value,
    const ClayToolHost* host);
typedef void (CLAY_EXT_CALL *ClayToolOptionCommitFn)(
    void* user_data,
    void* instance,
    const char* option_id,
    const ClayToolHost* host);
typedef ClayStatus (CLAY_EXT_CALL *ClayToolDebugStateJsonFn)(
    void* user_data,
    void* instance,
    ClayByteWriter* out_json);
typedef void (CLAY_EXT_CALL *ClayToolCollectHotkeyHintsFn)(
    void* user_data,
    void* instance,
    void* sink_ctx,
    void (CLAY_EXT_CALL *emit_hint)(void* sink_ctx, const ClayHotkeyHintDesc* hint));
typedef ClayBool (CLAY_EXT_CALL *ClayToolDrawPropertyUiFn)(
    void* user_data,
    void* instance,
    const ClayUiBuilder* ui,
    const ClayToolHost* host);

typedef struct ClayToolDesc {
    uint32_t struct_size;
    const char* tool_id;
    const char* display_name;
    const char* category;
    const char* domain_id;            /* Defaults to "scene3d" */
    const char* controller_group_id;  /* Optional shared controller group */
    int32_t order;
    uint32_t flags;                   /* CLAY_TOOL_FLAG_* */
    const char* icon_asset_path;
    const char* icon_glyph;
    const char* contextual_help_body;
    const char* activation_isolation_command_id;

    void* user_data;
    ClayToolCreateSharedControllerFn create_shared_controller;
    ClayToolDestroySharedControllerFn destroy_shared_controller;
    ClayToolCreateInstanceFn create_instance;
    ClayToolDestroyInstanceFn destroy_instance;
    ClayToolLifecycleFn on_activate;
    ClayToolLifecycleFn on_deactivate;
    ClayToolLifecycleFn on_update;
    ClayToolDestroyInstanceFn on_scene_will_change;
    ClayToolLifecycleFn on_history_changed;
    ClayToolLifecycleFn apply_tool_session;
    ClayToolLifecycleFn cancel_tool_session;
    ClayToolLifecycleFn on_cancel_selection_gesture;
    ClayToolPointerFn on_pointer_down;
    ClayToolPointerFn on_pointer_move;
    ClayToolPointerFn on_pointer_up;
    ClayToolScrollFn on_scroll;
    ClayToolKeyFn on_key_down;
    ClayToolKeyFn on_key_up;
    ClayToolDrawOverlayFn on_draw_overlay;
    ClayToolCollectOptionsFn collect_options;
    ClayToolOptionChangedFn on_option_changed;
    ClayToolOptionCommitFn on_option_change_commit;
    ClayToolDebugStateJsonFn query_debug_state_json;
    ClayToolCollectHotkeyHintsFn collect_hotkey_hints;
    ClayToolDrawPropertyUiFn on_draw_property_ui;
    ClayBool (CLAY_EXT_CALL *is_active)(void* user_data, void* instance);
    ClayBool (CLAY_EXT_CALL *can_deactivate)(void* user_data, void* instance);
    ClayBool (CLAY_EXT_CALL *is_available)(
        void* user_data,
        const ClayUiSelectionSnapshotView* snapshot);
    ClayBool (CLAY_EXT_CALL *can_apply_tool_session)(void* user_data, void* instance);
    ClayBool (CLAY_EXT_CALL *stays_active_on_selection_mode_change)(
        void* user_data,
        void* instance);
} ClayToolDesc;

/* ---- 3D/2D Manipulators & Tool Categories ---- */

typedef struct ClayPickCandidateView {
    uint32_t struct_size;
    const char* provider_id;
    const char* owner_id;
    const char* sub_id;
    const char* label;
    uint32_t component_kind;          /* ClayOverlayComponentKind */
    uint32_t component_id;
    ClayVec3 hit_point;
    ClayVec3 normal;
    ClayBool has_normal;
    uint8_t reserved0[3];
    float distance;
    int32_t priority;
} ClayPickCandidateView;

typedef struct ClayManipulatorDesc {
    uint32_t struct_size;
    const char* manipulator_id;
    const char* domain_id;            /* Defaults to "scene3d" */
    const char* subject_prefix;       /* Required hit proxy sub_id prefix */
    const char* const* tool_ids;
    uint32_t tool_id_count;
    void* user_data;

    void* (CLAY_EXT_CALL *begin_gesture)(
        void* ud,
        const ClayPickCandidateView* hit,
        const ClayToolPointerEvent* ev,
        const ClayToolHost* host);
    ClayBool (CLAY_EXT_CALL *is_gesture_valid)(void* ud, void* gesture);
    ClayBool (CLAY_EXT_CALL *preview_gesture)(
        void* ud,
        void* gesture,
        const ClayToolPointerEvent* ev,
        const ClayToolHost* host);
    void (CLAY_EXT_CALL *commit_gesture)(void* ud, void* gesture, const ClayToolHost* host);
    void (CLAY_EXT_CALL *cancel_gesture)(void* ud, void* gesture, const ClayToolHost* host);
    void (CLAY_EXT_CALL *destroy_gesture)(void* ud, void* gesture);
    void (CLAY_EXT_CALL *on_hover)(
        void* ud,
        const ClayPickCandidateView* hit,
        ClayBool entering,
        const ClayToolHost* host);
} ClayManipulatorDesc;

typedef struct ClayToolCategoryDesc {
    uint32_t struct_size;
    const char* category_id;
    ClayBool has_accent_color;
    uint8_t reserved0[3];
    ClayColor4 accent_color;
    const char* stage_menu_block;
    int32_t stage_menu_priority;
} ClayToolCategoryDesc;

/* ---- Shift+Drag Transform Operation Hooks ---- */

typedef struct ClayTransformShiftDragRequest {
    uint32_t struct_size;
    uint32_t selection_mode;          /* ClaySelectionMode */
    ClayVec3 pivot_world;
    ClayQuat plane_orientation_world;
    ClayQuat normal_orientation_world;
    const char* active_prim_path;     /* Optional */
} ClayTransformShiftDragRequest;

typedef uint32_t (CLAY_EXT_CALL *ClayTransformShiftDragFn)(
    void* user_data,
    const ClayTransformShiftDragRequest* request,
    const ClayToolHost* host); /* Returns ClayTransformShiftDragResult */

typedef struct ClayTransformShiftDragHandlerDesc {
    uint32_t struct_size;
    const char* handler_id;
    int32_t order;                    /* Lower runs first */
    uint32_t selection_mode_mask;     /* Bitmask of (1u << ClaySelectionMode); 0 = any */
    void* user_data;
    ClayTransformShiftDragFn try_start_operation;
} ClayTransformShiftDragHandlerDesc;

/**
 * Host ABI 1.0 interactive tools, manipulators, hotkeys & EditOperation table ("clay.tools").
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayToolsApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_tool)(
        ClayOwnerToken owner,
        const ClayToolDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_tool)(
        ClayOwnerToken owner,
        const char* tool_id,
        const char* domain_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *activate_tool)(
        const char* tool_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *activate_tool_in_domain)(
        const char* tool_id,
        const char* domain_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_tool_category)(
        ClayOwnerToken owner,
        const ClayToolCategoryDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_tool_category)(
        ClayOwnerToken owner,
        const char* category_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_manipulator)(
        ClayOwnerToken owner,
        const ClayManipulatorDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_manipulator)(
        ClayOwnerToken owner,
        const char* manipulator_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_hotkey_context)(
        ClayOwnerToken owner,
        const ClayHotkeyContextDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_hotkey_context)(
        ClayOwnerToken owner,
        const char* context_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_hotkey_binding)(
        ClayOwnerToken owner,
        const ClayHotkeyBindingDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_hotkey_binding)(
        ClayOwnerToken owner,
        const char* binding_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_hotkey_hints)(
        const char* domain_id,
        void* sink_ctx,
        void (CLAY_EXT_CALL *emit_hint)(void* sink_ctx, const ClayHotkeyHintDesc* hint));

    /* ---- Ambient EditOperationHost Controls ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *begin_edit_operation)(
        ClayOwnerToken owner,
        const ClayEditOpDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *accept_edit_operation)(ClayOwnerToken owner);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *cancel_edit_operation)(ClayOwnerToken owner);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *is_edit_operation_active)(ClayOwnerToken owner);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *notify_edit_op_option_changed)(
        ClayOwnerToken owner,
        const char* option_id,
        const ClayToolOptionDesc* value,
        ClayBool committed);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *commit_sub_step)(
        ClayOwnerToken owner,
        const char* label_utf8,
        const char* working_state_json_or_null,
        ClayErrorBuffer* out_error);

    /* ---- Declarative Shift+Drag Transform Operation Hooks ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_transform_shift_drag_handler)(
        ClayOwnerToken owner,
        const ClayTransformShiftDragHandlerDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_transform_shift_drag_handler)(
        ClayOwnerToken owner,
        const char* handler_id);
} ClayToolsApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_TOOLS_H */
