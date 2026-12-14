/**
 * @file clay_abi/clay_ui.h
 * @brief Public C11 ABI for dockable UI panels, 2D canvas drawing, menus,
 *        contextual actions, and notifications ("clay.ui.v1").
 *
 * Exposes Clay Graph's themed immediate-mode UI builder strictly through pure
 * C function pointers — zero raw ImGui C++ ABI leakage across extension DLLs.
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_UI_H
#define CLAY_ABI_CLAY_UI_H

#include "clay_abi/clay_abi.h"

CLAY_ABI_BEGIN_DECLS

#define CLAY_UI_INTERFACE_ID "clay.ui.v1"
#define CLAY_UI_INTERFACE_VERSION 1u

typedef enum ClayUiDockPreference {
    CLAY_UI_DOCK_RIGHT = 0,
    CLAY_UI_DOCK_CENTER = 1,
    CLAY_UI_DOCK_STAGE_LAYERS = 2
} ClayUiDockPreference;

typedef enum ClayUiNotificationSeverity {
    CLAY_UI_NOTIFY_INFO = 0,
    CLAY_UI_NOTIFY_WARNING = 1,
    CLAY_UI_NOTIFY_ERROR = 2
} ClayUiNotificationSeverity;

/**
 * Opaque UI draw-context passed to panel/canvas callbacks on the main UI thread.
 * Every control uses Clay Graph's active theme and returns 1 when triggered/edited.
 */
typedef struct ClayUiBuilder {
    uint32_t struct_size;
    void* ctx;

    void (CLAY_EXT_CALL *text)(void* ctx, const char* utf8);
    void (CLAY_EXT_CALL *text_colored)(void* ctx, ClayVec4 rgba, const char* utf8);
    void (CLAY_EXT_CALL *separator)(void* ctx);
    void (CLAY_EXT_CALL *same_line)(void* ctx, float spacing);
    void (CLAY_EXT_CALL *spacing)(void* ctx);
    void (CLAY_EXT_CALL *indent)(void* ctx, float width);
    void (CLAY_EXT_CALL *unindent)(void* ctx, float width);

    int32_t (CLAY_EXT_CALL *collapsing_header)(void* ctx, const char* label, int32_t default_open);
    int32_t (CLAY_EXT_CALL *begin_child)(void* ctx, const char* id, float width, float height, int32_t border);
    void    (CLAY_EXT_CALL *end_child)(void* ctx);

    int32_t (CLAY_EXT_CALL *button)(void* ctx, const char* label, float width, float height);
    int32_t (CLAY_EXT_CALL *checkbox)(void* ctx, const char* label, int32_t* in_out_checked);
    int32_t (CLAY_EXT_CALL *slider_float)(void* ctx, const char* label, float* in_out_value, float min_v, float max_v);
    int32_t (CLAY_EXT_CALL *drag_float)(void* ctx, const char* label, float* in_out_value, float speed, float min_v, float max_v);
    int32_t (CLAY_EXT_CALL *drag_vec3)(void* ctx, const char* label, ClayVec3* in_out_value, float speed);
    int32_t (CLAY_EXT_CALL *input_int)(void* ctx, const char* label, int32_t* in_out_value);
    int32_t (CLAY_EXT_CALL *input_text)(void* ctx, const char* label, char* utf8_buf, uint64_t buf_capacity);
    int32_t (CLAY_EXT_CALL *combo)(void* ctx, const char* label, int32_t* in_out_index, const char* const* items, uint32_t item_count);
    void    (CLAY_EXT_CALL *progress_bar)(void* ctx, float fraction, const char* overlay_utf8);

    int32_t (CLAY_EXT_CALL *begin_table)(void* ctx, const char* id, int32_t columns);
    void    (CLAY_EXT_CALL *table_setup_column)(void* ctx, const char* label);
    void    (CLAY_EXT_CALL *table_headers_row)(void* ctx);
    void    (CLAY_EXT_CALL *table_next_row)(void* ctx);
    int32_t (CLAY_EXT_CALL *table_set_column_index)(void* ctx, int32_t column);
    void    (CLAY_EXT_CALL *end_table)(void* ctx);

    /* 2D interactive canvas (e.g., rig pickers, custom curve/node viewers). */
    int32_t (CLAY_EXT_CALL *canvas_begin)(
        void* ctx,
        const char* id,
        float width,
        float height,
        ClayVec4 bg_rgba,
        ClayVec2* out_origin,
        ClayVec2* out_size,
        ClayVec2* out_mouse_local,
        int32_t* out_hovered,
        int32_t* out_clicked);
    void (CLAY_EXT_CALL *canvas_rect_filled)(void* ctx, ClayVec2 p_min, ClayVec2 p_max, ClayVec4 rgba, float rounding);
    void (CLAY_EXT_CALL *canvas_rect)(void* ctx, ClayVec2 p_min, ClayVec2 p_max, ClayVec4 rgba, float rounding, float thickness);
    void (CLAY_EXT_CALL *canvas_circle_filled)(void* ctx, ClayVec2 center, float radius, ClayVec4 rgba);
    void (CLAY_EXT_CALL *canvas_circle)(void* ctx, ClayVec2 center, float radius, ClayVec4 rgba, float thickness);
    void (CLAY_EXT_CALL *canvas_line)(void* ctx, ClayVec2 a, ClayVec2 b, ClayVec4 rgba, float thickness);
    void (CLAY_EXT_CALL *canvas_text)(void* ctx, ClayVec2 pos, ClayVec4 rgba, const char* utf8);
    void (CLAY_EXT_CALL *canvas_end)(void* ctx);
} ClayUiBuilder;

typedef void (CLAY_EXT_CALL *ClayUiDrawPanelFn)(
    void* user_data,
    const ClayUiBuilder* ui);

typedef struct ClayUiPanelDesc {
    uint32_t struct_size;
    const char* panel_id;
    const char* display_name;
    const char* window_menu_section; /* Optional, e.g. "Extensions" */
    int32_t menu_order;
    uint32_t dock_preference;        /* ClayUiDockPreference */
    uint32_t visible_by_default;     /* 0 or 1 */
    void* user_data;
    ClayUiDrawPanelFn draw;
} ClayUiPanelDesc;

typedef void (CLAY_EXT_CALL *ClayUiMenuActionFn)(void* user_data);
typedef int32_t (CLAY_EXT_CALL *ClayUiMenuBoolFn)(void* user_data);

typedef struct ClayUiMenuItemDesc {
    uint32_t struct_size;
    const char* path;            /* e.g. "Extensions/My Tool/Run" */
    const char* display_label;   /* Optional override */
    const char* command_id;      /* Optional command to invoke on click */
    const char* section;         /* Optional section header */
    int32_t order;
    uint32_t separator_before;
    void* user_data;
    ClayUiMenuActionFn on_click; /* Optional when command_id is supplied */
    ClayUiMenuBoolFn is_checked; /* Optional */
    ClayUiMenuBoolFn is_enabled; /* Optional */
} ClayUiMenuItemDesc;

typedef struct ClayUiActionItem {
    const char* id;
    const char* label;
    const char* category;
    const char* command_id;
    const char* tooltip;
    int32_t enabled;
} ClayUiActionItem;

typedef void (CLAY_EXT_CALL *ClayUiCollectActionsFn)(
    void* user_data,
    const char* const* selected_prim_paths,
    uint32_t selected_count,
    void* sink_ctx,
    void (CLAY_EXT_CALL *emit_action)(void* sink_ctx, const ClayUiActionItem* item));

typedef struct ClayUiActionProviderDesc {
    uint32_t struct_size;
    const char* provider_id;
    int32_t order;
    void* user_data;
    ClayUiCollectActionsFn collect;
} ClayUiActionProviderDesc;

typedef struct ClayUiApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_panel)(
        ClayOwnerToken owner,
        const ClayUiPanelDesc* desc,
        ClayErrorBuffer* out_error);
    int32_t (CLAY_EXT_CALL *unregister_panel)(
        ClayOwnerToken owner,
        const char* panel_id);
    int32_t (CLAY_EXT_CALL *set_panel_visible)(
        const char* panel_id,
        int32_t visible);

    int32_t (CLAY_EXT_CALL *register_menu_item)(
        ClayOwnerToken owner,
        const ClayUiMenuItemDesc* desc,
        ClayErrorBuffer* out_error);
    int32_t (CLAY_EXT_CALL *unregister_menu_item)(
        ClayOwnerToken owner,
        const char* path);

    int32_t (CLAY_EXT_CALL *register_action_provider)(
        ClayOwnerToken owner,
        const ClayUiActionProviderDesc* desc,
        ClayErrorBuffer* out_error);
    int32_t (CLAY_EXT_CALL *unregister_action_provider)(
        ClayOwnerToken owner,
        const char* provider_id);

    int32_t (CLAY_EXT_CALL *publish_notification)(
        ClayOwnerToken owner,
        const char* notification_id,
        const char* title,
        const char* message,
        uint32_t severity);
    int32_t (CLAY_EXT_CALL *dismiss_notification)(
        ClayOwnerToken owner,
        const char* notification_id);
} ClayUiApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_UI_H */
