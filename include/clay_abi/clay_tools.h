/**
 * @file clay_abi/clay_tools.h
 * @brief Public C11 ABI for interactive viewport tools, raycasting, and
 *        tool options ("clay.tools.v1").
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_TOOLS_H
#define CLAY_ABI_CLAY_TOOLS_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_overlay.h"

CLAY_ABI_BEGIN_DECLS

#define CLAY_TOOLS_INTERFACE_ID "clay.tools.v1"
#define CLAY_TOOLS_INTERFACE_VERSION 1u

#define CLAY_TOOL_KEY_ESCAPE 256

#define CLAY_TOOL_FLAG_TRANSIENT                           (1u << 0)
#define CLAY_TOOL_FLAG_SHOWS_SELECTION_PROPERTIES          (1u << 1)
#define CLAY_TOOL_FLAG_STAYS_ACTIVE_ON_SELECTION_MODE_CHG  (1u << 2)

typedef enum ClayToolStatusSeverity {
    CLAY_TOOL_STATUS_INFO = 0,
    CLAY_TOOL_STATUS_SUCCESS = 1,
    CLAY_TOOL_STATUS_WARNING = 2,
    CLAY_TOOL_STATUS_ERROR = 3
} ClayToolStatusSeverity;

typedef enum ClayToolOptionKind {
    CLAY_TOOL_OPT_LABEL = 0,
    CLAY_TOOL_OPT_BUTTON = 1,
    CLAY_TOOL_OPT_TOGGLE = 2,
    CLAY_TOOL_OPT_FLOAT = 3,
    CLAY_TOOL_OPT_INT = 4,
    CLAY_TOOL_OPT_ENUM = 5,
    CLAY_TOOL_OPT_TEXT = 6
} ClayToolOptionKind;

typedef struct ClayToolOptionDesc {
    const char* id;
    const char* label;
    uint32_t kind;            /* ClayToolOptionKind */
    int32_t bool_value;
    float float_value;
    int32_t int_value;
    float min_value;
    float max_value;
    const char* string_value;
    const char* const* enum_options;
    uint32_t enum_option_count;
    const char* tooltip;
    int32_t enabled;
} ClayToolOptionDesc;

typedef struct ClayToolPointerEvent {
    uint32_t struct_size;
    float screen_x;
    float screen_y;
    float viewport_x;
    float viewport_y;
    float viewport_width;
    float viewport_height;
    int32_t button;       /* 0=left, 1=right, 2=middle */
    uint32_t modifiers;   /* bit 0=Shift, bit 1=Ctrl, bit 2=Alt */
    ClayVec3 ray_origin;
    ClayVec3 ray_direction;
    uint32_t has_ray;
} ClayToolPointerEvent;

typedef struct ClayToolRaycastHit {
    uint32_t hit;
    float distance;
    ClayVec3 point;
    ClayVec3 normal;
    uint32_t has_normal;
    char prim_path[512];
} ClayToolRaycastHit;

typedef struct ClayToolHostView {
    uint32_t struct_size;
    void* ctx;

    int32_t (CLAY_EXT_CALL *raycast_scene)(
        void* ctx,
        ClayVec3 origin,
        ClayVec3 direction,
        ClayToolRaycastHit* out_hit);

    int32_t (CLAY_EXT_CALL *execute_command_json)(
        void* ctx,
        const char* command_id,
        const char* args_json,
        ClayByteWriter* out_result_json,
        ClayErrorBuffer* out_error);

    /* Added in Host ABI v1.11 (check struct_size before calling). */
    int32_t (CLAY_EXT_CALL *activate_tool)(
        void* ctx,
        const char* tool_id);

    int32_t (CLAY_EXT_CALL *get_previous_tool_id)(
        void* ctx,
        char* out_buf,
        uint64_t capacity);

    void (CLAY_EXT_CALL *set_status)(
        void* ctx,
        uint32_t severity,
        const char* message_utf8);

    int32_t (CLAY_EXT_CALL *find_selected_prim_of_type)(
        void* ctx,
        const char* registry_type_id,
        char* out_buf,
        uint64_t capacity);
} ClayToolHostView;

typedef void* (CLAY_EXT_CALL *ClayToolCreateInstanceFn)(void* user_data);
typedef void  (CLAY_EXT_CALL *ClayToolDestroyInstanceFn)(void* user_data, void* instance);
typedef void  (CLAY_EXT_CALL *ClayToolLifecycleFn)(void* user_data, void* instance, const ClayToolHostView* host);
typedef int32_t (CLAY_EXT_CALL *ClayToolPointerFn)(
    void* user_data,
    void* instance,
    const ClayToolPointerEvent* ev,
    const ClayToolHostView* host);
typedef int32_t (CLAY_EXT_CALL *ClayToolScrollFn)(
    void* user_data,
    void* instance,
    float delta,
    const ClayToolHostView* host);
typedef int32_t (CLAY_EXT_CALL *ClayToolKeyFn)(
    void* user_data,
    void* instance,
    int32_t key_code,
    const ClayToolHostView* host);
typedef void (CLAY_EXT_CALL *ClayToolDrawOverlayFn)(
    void* user_data,
    void* instance,
    const ClayOverlayDrawer* drawer);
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
    const ClayToolHostView* host);

typedef struct ClayToolDesc {
    uint32_t struct_size;
    const char* tool_id;
    const char* display_name;
    const char* category;     /* e.g. "Extensions", "Modeling", "Rigging" */
    const char* domain_id;    /* Optional: defaults to "scene3d" */
    int32_t order;
    uint32_t uses_brush_resize;

    void* user_data;
    ClayToolCreateInstanceFn create_instance;
    ClayToolDestroyInstanceFn destroy_instance;
    ClayToolLifecycleFn on_activate;
    ClayToolLifecycleFn on_deactivate;
    ClayToolPointerFn on_pointer_down;
    ClayToolPointerFn on_pointer_move;
    ClayToolPointerFn on_pointer_up;
    ClayToolScrollFn on_scroll;
    ClayToolKeyFn on_key_down;
    ClayToolDrawOverlayFn on_draw_overlay;
    ClayToolCollectOptionsFn collect_options;
    ClayToolOptionChangedFn on_option_changed;

    /* Added in Host ABI v1.11 (host checks struct_size before reading). */
    uint32_t flags;
    const char* contextual_help_body;
} ClayToolDesc;

typedef struct ClayToolsApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_tool)(
        ClayOwnerToken owner,
        const ClayToolDesc* desc,
        ClayErrorBuffer* out_error);
    int32_t (CLAY_EXT_CALL *unregister_tool)(
        ClayOwnerToken owner,
        const char* tool_id,
        const char* domain_id);
    int32_t (CLAY_EXT_CALL *activate_tool)(
        const char* tool_id);
} ClayToolsApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_TOOLS_H */
