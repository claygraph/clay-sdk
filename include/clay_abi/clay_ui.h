/**
 * @file clay_abi/clay_ui.h
 * @brief Canonical C11 ABI for themed UI panels, tables, 2D canvas draw lists,
 *        popups, multi-edit inspectors, action modals, menus, contextual/creation
 *        actions, notifications, and native file dialogs ("clay.ui", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero raw ImGui C++ ABI leakage across DLLs.
 */
#ifndef CLAY_ABI_CLAY_UI_H
#define CLAY_ABI_CLAY_UI_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_UI "clay.ui"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayUiDockPreference {
    CLAY_UI_DOCK_RIGHT = 0,
    CLAY_UI_DOCK_CENTER = 1,
    CLAY_UI_DOCK_STAGE_LAYERS = 2,
    CLAY_UI_DOCK_LEFT = 3,
    CLAY_UI_DOCK_BOTTOM = 4
} ClayUiDockPreference;

typedef enum ClaySchemaViewKind {
    CLAY_SCHEMA_VIEW_TYPED = 0,
    CLAY_SCHEMA_VIEW_APPLIED_API = 1
} ClaySchemaViewKind;

typedef enum ClayFileDialogMode {
    CLAY_FILE_DIALOG_OPEN_FILE = 0,
    CLAY_FILE_DIALOG_SAVE_FILE = 1,
    CLAY_FILE_DIALOG_SELECT_FOLDER = 2
} ClayFileDialogMode;

typedef enum ClayActionIntentKind {
    CLAY_ACTION_INTENT_NOOP = 0,
    CLAY_ACTION_INTENT_COMMAND = 1,
    CLAY_ACTION_INTENT_TOOL = 2,
    CLAY_ACTION_INTENT_EDITOR = 3,
    CLAY_ACTION_INTENT_MODAL = 4,
    CLAY_ACTION_INTENT_DEFERRED_COMMAND_LIST = 5
} ClayActionIntentKind;

typedef enum ClayActionParamType {
    CLAY_ACTION_PARAM_BOOL = 0,
    CLAY_ACTION_PARAM_INT = 1,
    CLAY_ACTION_PARAM_FLOAT = 2,
    CLAY_ACTION_PARAM_STRING = 3,
    CLAY_ACTION_PARAM_ENUM = 4,
    CLAY_ACTION_PARAM_VEC2 = 5,
    CLAY_ACTION_PARAM_VEC3 = 6,
    CLAY_ACTION_PARAM_OBJECT = 7,
    CLAY_ACTION_PARAM_FILE_PATH = 8
} ClayActionParamType;

typedef enum ClayActionButtonStyle {
    CLAY_ACTION_BTN_NORMAL = 0,
    CLAY_ACTION_BTN_PRIMARY = 1,
    CLAY_ACTION_BTN_DANGER = 2,
    CLAY_ACTION_BTN_SUBTLE = 3
} ClayActionButtonStyle;

#define CLAY_ACTION_SURFACE_NONE             0u
#define CLAY_ACTION_SURFACE_PANEL            (1u << 0)
#define CLAY_ACTION_SURFACE_OUTLINER_CONTEXT (1u << 1)
#define CLAY_ACTION_SURFACE_CREATE           (1u << 2)
#define CLAY_ACTION_SURFACE_ALL \
    (CLAY_ACTION_SURFACE_PANEL | CLAY_ACTION_SURFACE_OUTLINER_CONTEXT)

/**
 * Themed immediate-mode UI builder passed to panel, modal, tool-inspector, and
 * canvas-toolbar callbacks on the main UI thread.
 * Interactive controls return CLAY_TRUE when triggered/edited.
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayUiBuilder {
    uint32_t struct_size;
    void* ctx;

    /* ---- Text, Layout & Item Queries ---- */

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *text)(void* ctx, const char* utf8);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *text_colored)(void* ctx, ClayColor4 rgba, const char* utf8);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *text_disabled)(void* ctx, const char* utf8);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *separator)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *same_line)(void* ctx, float spacing);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *spacing)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *indent)(void* ctx, float width);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *unindent)(void* ctx, float width);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_next_item_width)(void* ctx, float width);

    CLAY_THREAD_MAIN_ONLY
    ClayVec2 (CLAY_EXT_CALL *get_content_region_avail)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *is_item_deactivated_after_edit)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *is_item_hovered)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *is_item_active)(void* ctx);

    /* ---- Containers, Trees, Tabs, Popups & Scopes ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *collapsing_header)(
        void* ctx,
        const char* label,
        ClayBool default_open);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *begin_child)(
        void* ctx,
        const char* id,
        float width,
        float height,
        ClayBool border);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_child)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *tree_node)(
        void* ctx,
        const char* label,
        ClayBool default_open);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *tree_pop)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *begin_tab_bar)(void* ctx, const char* id);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *begin_tab_item)(void* ctx, const char* label);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_tab_item)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_tab_bar)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *open_popup)(void* ctx, const char* popup_id);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *begin_popup)(void* ctx, const char* popup_id);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_popup)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *tooltip)(void* ctx, const char* utf8);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *push_id)(void* ctx, const char* str_id);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *push_id_int)(void* ctx, int32_t int_id);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *pop_id)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *begin_disabled)(void* ctx, ClayBool disabled);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_disabled)(void* ctx);

    /* ---- Interactive Controls ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *button)(
        void* ctx,
        const char* label,
        float width,
        float height);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *checkbox)(
        void* ctx,
        const char* label,
        ClayBool* in_out_checked);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *radio_button)(
        void* ctx,
        const char* label,
        ClayBool active);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *selectable)(
        void* ctx,
        const char* label,
        ClayBool selected,
        float width,
        float height);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *slider_float)(
        void* ctx,
        const char* label,
        float* in_out_value,
        float min_v,
        float max_v);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *slider_int)(
        void* ctx,
        const char* label,
        int32_t* in_out_value,
        int32_t min_v,
        int32_t max_v);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *drag_float)(
        void* ctx,
        const char* label,
        float* in_out_value,
        float speed,
        float min_v,
        float max_v);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *drag_int)(
        void* ctx,
        const char* label,
        int32_t* in_out_value,
        float speed,
        int32_t min_v,
        int32_t max_v);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *drag_vec2)(
        void* ctx,
        const char* label,
        ClayVec2* in_out_value,
        float speed);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *drag_vec3)(
        void* ctx,
        const char* label,
        ClayVec3* in_out_value,
        float speed);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *drag_vec4)(
        void* ctx,
        const char* label,
        ClayVec4* in_out_value,
        float speed);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *input_float)(
        void* ctx,
        const char* label,
        float* in_out_value,
        float step,
        float step_fast);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *input_int)(
        void* ctx,
        const char* label,
        int32_t* in_out_value);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *input_text)(
        void* ctx,
        const char* label,
        const char* current_utf8,
        ClayByteWriter* out_edited_utf8);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *input_text_multiline)(
        void* ctx,
        const char* label,
        const char* current_utf8,
        float width,
        float height,
        ClayByteWriter* out_edited_utf8);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *combo)(
        void* ctx,
        const char* label,
        int32_t* in_out_index,
        const char* const* items,
        uint32_t item_count);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *color_edit3)(
        void* ctx,
        const char* label,
        float in_out_rgb[3]);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *color_edit4)(
        void* ctx,
        const char* label,
        float in_out_rgba[4]);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *progress_bar)(
        void* ctx,
        float fraction,
        const char* overlay_utf8);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *image)(
        void* ctx,
        ClayUiTextureHandle texture,
        float width,
        float height,
        ClayVec2 uv0,
        ClayVec2 uv1);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *curve_editor_2d)(
        void* ctx,
        const char* id,
        float width,
        float height,
        ClayVec2* in_out_points,
        uint32_t point_count,
        ClayVec2 domain_min,
        ClayVec2 domain_max);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *draw_message_box)(
        void* ctx,
        const char* id,
        const char* message_utf8,
        uint32_t severity); /* ClayStatusSeverity */

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *modal_footer_button_size)(
        void* ctx,
        int32_t button_count,
        ClayVec2* out_size);

    /* ---- Tables ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *begin_table)(
        void* ctx,
        const char* id,
        int32_t columns);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *table_setup_column)(
        void* ctx,
        const char* label);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *table_headers_row)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *table_next_row)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *table_set_column_index)(
        void* ctx,
        int32_t column);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_table)(void* ctx);

    /* ---- 2D Interactive Canvas Draw List ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *canvas_begin)(
        void* ctx,
        const char* id,
        float width,
        float height,
        ClayColor4 bg_rgba,
        ClayVec2* out_origin,
        ClayVec2* out_size,
        ClayVec2* out_mouse_local,
        ClayBool* out_hovered,
        ClayBool* out_clicked);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_line)(
        void* ctx,
        ClayVec2 a,
        ClayVec2 b,
        ClayColor4 rgba,
        float thickness);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_rect)(
        void* ctx,
        ClayVec2 p_min,
        ClayVec2 p_max,
        ClayColor4 rgba,
        float rounding,
        float thickness);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_rect_filled)(
        void* ctx,
        ClayVec2 p_min,
        ClayVec2 p_max,
        ClayColor4 rgba,
        float rounding);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_circle)(
        void* ctx,
        ClayVec2 center,
        float radius,
        ClayColor4 rgba,
        float thickness);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_circle_filled)(
        void* ctx,
        ClayVec2 center,
        float radius,
        ClayColor4 rgba);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_polyline)(
        void* ctx,
        const ClayVec2* points,
        uint32_t point_count,
        ClayColor4 rgba,
        ClayBool closed,
        float thickness);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_bezier_cubic)(
        void* ctx,
        ClayVec2 p0,
        ClayVec2 p1,
        ClayVec2 p2,
        ClayVec2 p3,
        ClayColor4 rgba,
        float thickness,
        uint32_t segments);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_polygon_filled)(
        void* ctx,
        const ClayVec2* points,
        uint32_t point_count,
        ClayColor4 rgba);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_add_text)(
        void* ctx,
        ClayVec2 pos,
        ClayColor4 rgba,
        const char* utf8);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *canvas_end)(void* ctx);

    /* ---- Drag & Drop ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *begin_drag_drop_source)(
        void* ctx,
        const char* payload_type,
        const void* payload_data,
        uint64_t payload_size,
        const char* preview_label);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_drag_drop_source)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *begin_drag_drop_target)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *accept_drag_drop_payload)(
        void* ctx,
        const char* payload_type,
        ClayByteWriter* out_bytes);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_drag_drop_target)(void* ctx);
} ClayUiBuilder;

/* ---- Dockable Panels ---- */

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
    ClayBool visible_by_default;
    uint8_t reserved0[3];
    void* user_data;
    ClayUiDrawPanelFn draw;
} ClayUiPanelDesc;

/* ---- Menus ---- */

typedef void (CLAY_EXT_CALL *ClayUiMenuActionFn)(void* user_data);
typedef ClayBool (CLAY_EXT_CALL *ClayUiMenuBoolFn)(void* user_data);

typedef struct ClayUiMenuItemDesc {
    uint32_t struct_size;
    const char* path;            /* e.g. "Extensions/My Tool/Run" */
    const char* display_label;   /* Optional override */
    const char* command_id;      /* Optional command to invoke on click */
    const char* section;         /* Optional section header */
    int32_t order;
    ClayBool separator_before;
    uint8_t reserved0[3];
    void* user_data;
    ClayUiMenuActionFn on_click; /* Optional when command_id is supplied */
    ClayUiMenuBoolFn is_checked; /* Optional */
    ClayUiMenuBoolFn is_enabled; /* Optional */
} ClayUiMenuItemDesc;

/* ---- Multi-Edit Inspector Rows & Schema Views ---- */

typedef struct ClayStatsBarItem {
    uint32_t struct_size;
    const char* value;
    const char* label;
} ClayStatsBarItem;

/**
 * Shared styling, range, mixed-value, and animatable metadata for multi-edit
 * compliant ClayInspectorContext row widgets.
 */
typedef struct ClayInspectorRowOptions {
    uint32_t struct_size;
    const char* row_id;          /* Optional stable widget ID suffix */
    const char* tooltip;         /* Optional hover tooltip */
    const char* property_id;     /* Optional USD/Clay property ID for keyframe diamond */
    float speed;                 /* Drag speed (<= 0 uses host default) */
    float min_value;
    float max_value;
    float default_value;
    ClayBool has_range;
    ClayBool has_default;
    ClayBool is_mixed;           /* Renders multi-selection mixed-value indicator */
    ClayBool read_only;
    ClayBool animatable;
    uint8_t reserved0[3];
} ClayInspectorRowOptions;

CLAY_THREAD_MAIN_ONLY
typedef struct ClayInspectorContext {
    uint32_t struct_size;
    void* ctx;
    const char* primary_prim_path;
    const char* schema_instance_name;
    const char* const* target_prim_paths;
    uint32_t target_prim_count;
    uint32_t selection_mode;     /* ClaySelectionMode */
    const char* common_type_id;
    const ClayUiBuilder* ui;

    /* ---- Multi-Edit Compliant Typed Inspector Row Widgets ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *inspector_float_row)(
        void* ctx,
        const char* label,
        float* in_out_value,
        const ClayInspectorRowOptions* opts_or_null,
        ClayBool* out_committed_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *inspector_int_row)(
        void* ctx,
        const char* label,
        int32_t* in_out_value,
        const ClayInspectorRowOptions* opts_or_null,
        ClayBool* out_committed_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *inspector_bool_row)(
        void* ctx,
        const char* label,
        ClayBool* in_out_value,
        const ClayInspectorRowOptions* opts_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *inspector_vec3_row)(
        void* ctx,
        const char* label,
        ClayVec3* in_out_value,
        const ClayInspectorRowOptions* opts_or_null,
        ClayBool* out_committed_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *inspector_color_row)(
        void* ctx,
        const char* label,
        ClayColor4* in_out_value,
        ClayBool include_alpha,
        const ClayInspectorRowOptions* opts_or_null,
        ClayBool* out_committed_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *inspector_enum_row)(
        void* ctx,
        const char* label,
        int32_t* in_out_index,
        const char* const* items,
        uint32_t item_count,
        const ClayInspectorRowOptions* opts_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *inspector_prim_ref_row)(
        void* ctx,
        const char* label,
        const char* current_path,
        const char* capability_filter_or_null,
        const ClayInspectorRowOptions* opts_or_null,
        ClayByteWriter* out_selected_path);

    /* ---- Inspector Structural, Action & Animatable Property Rows ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *draw_property_row_button)(
        void* ctx,
        const char* label,
        const char* row_id,
        const char* button_label,
        const char* tooltip_or_null);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *draw_property_row_text)(
        void* ctx,
        const char* label,
        const char* row_id,
        const char* text,
        const char* tooltip_or_null,
        ClayBool disabled);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *draw_property_subsection_header)(
        void* ctx,
        const char* title);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *draw_indexed_animatable_float)(
        void* ctx,
        const char* label,
        const char* row_id,
        const char* property_id,
        int32_t component_index,
        const char* tooltip_or_null);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *draw_stats_bar)(
        void* ctx,
        const char* id,
        const ClayStatsBarItem* items,
        uint32_t count,
        int32_t max_columns);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *draw_property_message_box)(
        void* ctx,
        const char* id,
        const char* message,
        uint32_t severity); /* ClayStatusSeverity */

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *draw_animatable_float)(
        void* ctx,
        const char* label,
        const char* widget_id,
        const char* property_id,
        float* in_out_value,
        float default_value,
        float min_value,
        float max_value,
        const char* tooltip_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *execute_command)(
        void* ctx,
        const char* command_id,
        const char* args_json,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *open_editor)(
        void* ctx,
        const char* editor_id,
        const char* operation,
        const char* args_json);
} ClayInspectorContext;

typedef ClayBool (CLAY_EXT_CALL *ClaySchemaViewAvailableFn)(
    void* user_data,
    const char* primary_prim_path,
    const char* const* target_prim_paths,
    uint32_t target_prim_count);

typedef void (CLAY_EXT_CALL *ClaySchemaViewDrawFn)(
    void* user_data,
    const ClayInspectorContext* inspector);

typedef ClayBool (CLAY_EXT_CALL *ClayInspectorPanelDrawFn)(
    void* user_data,
    const ClayInspectorContext* inspector);

typedef struct ClaySchemaViewDesc {
    uint32_t struct_size;
    const char* view_id;
    const char* schema_identifier;
    const char* display_name;
    uint32_t kind;                   /* ClaySchemaViewKind */
    int32_t order;
    ClayBool default_open;
    uint8_t reserved0[3];
    const char* consumer_type_id;    /* Optional */
    const char* const* covered_properties;
    uint32_t covered_property_count;
    uint32_t primary_property_count;
    const char* const* primary_properties;
    void* user_data;
    ClaySchemaViewAvailableFn is_available; /* Optional */
    ClaySchemaViewDrawFn draw;
    ClaySchemaViewDrawFn draw_advanced;     /* Optional */
} ClaySchemaViewDesc;

typedef struct ClayInspectorPanelDesc {
    uint32_t struct_size;
    const char* panel_id;
    const char* slice_id;
    const char* display_name;
    int32_t order;
    void* user_data;
    ClayInspectorPanelDrawFn draw;
} ClayInspectorPanelDesc;

/* ---- Action Modals ---- */

typedef struct ClayActionModalOpenInfo {
    uint32_t struct_size;
    const char* args_json;
    const char* const* selected_prim_paths;
    uint32_t selected_count;
    uint32_t selection_mode;         /* ClaySelectionMode */
} ClayActionModalOpenInfo;

CLAY_THREAD_MAIN_ONLY
typedef struct ClayActionModalHost {
    uint32_t struct_size;
    void* ctx;

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *close)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *execute_command)(
        void* ctx,
        const char* command_id,
        const char* args_json,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *begin_history_group)(
        void* ctx,
        const char* label);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *close_history_group)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *rollback_history_group)(void* ctx);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_status)(
        void* ctx,
        uint32_t severity, /* ClayStatusSeverity */
        const char* message_utf8);
} ClayActionModalHost;

typedef void (CLAY_EXT_CALL *ClayActionModalOpenFn)(
    void* user_data,
    const ClayActionModalOpenInfo* info);

typedef void (CLAY_EXT_CALL *ClayActionModalDrawFn)(
    void* user_data,
    const ClayUiBuilder* ui,
    const ClayActionModalHost* host);

typedef void (CLAY_EXT_CALL *ClayActionModalCloseFn)(void* user_data);

typedef ClayStatus (CLAY_EXT_CALL *ClayActionModalIsolationFn)(
    void* user_data,
    const ClayActionModalOpenInfo* info,
    ClayCommandIsolationSink* sink);

typedef struct ClayActionModalDesc {
    uint32_t struct_size;
    const char* modal_id;
    const char* title;
    float preferred_width;           /* Optional (0 = default 620px) */
    uint32_t reserved0;
    void* user_data;
    ClayActionModalOpenFn on_open;   /* Optional */
    ClayActionModalDrawFn draw;
    ClayActionModalCloseFn on_close; /* Optional */
    ClayActionModalIsolationFn get_isolation_requirements; /* Optional */
} ClayActionModalDesc;

/* ---- Contextual & Creation Actions ---- */

typedef struct ClayActionParameterDesc {
    uint32_t struct_size;
    const char* id;
    const char* label;
    uint32_t type;                   /* ClayActionParamType */
    uint32_t enum_count;
    const char* default_value_json;  /* Optional JSON literal */
    const char* min_value_json;      /* Optional JSON literal */
    const char* max_value_json;      /* Optional JSON literal */
    const char* const* enum_options;
    const char* const* enum_labels;  /* Optional parallel display labels */
    ClayBool required;
    uint8_t reserved0[3];
    const char* section;
    const char* tooltip;
} ClayActionParameterDesc;

typedef struct ClayUiActionItem {
    uint32_t struct_size;
    const char* id;
    const char* label;
    const char* category;
    const char* group;
    const char* description;
    int32_t order;
    uint32_t surface_mask;           /* CLAY_ACTION_SURFACE_* */
    ClayBool enabled;
    uint8_t reserved0[3];
    const char* disabled_reason;
    uint32_t intent_kind;            /* ClayActionIntentKind */
    uint32_t button_style;           /* ClayActionButtonStyle */
    const char* command_id;
    const char* tool_id;
    const char* editor_id;
    const char* editor_operation;
    const char* modal_id;
    const char* options_modal_id;
    const char* args_json;
    const ClayActionParameterDesc* parameters;
    uint32_t parameter_count;
} ClayUiActionItem;

typedef struct ClayUiCreationActionItem {
    uint32_t struct_size;
    ClayUiActionItem action;
    const char* result_field;
    const char* result_item_field;
} ClayUiCreationActionItem;

typedef struct ClayUiSelectionSnapshotView {
    uint32_t struct_size;
    const char* domain_id;
    const char* editor_id;
    uint32_t selection_mode;         /* ClaySelectionMode */
    uint32_t selected_count;
    const char* active_prim_path;
    const char* common_type_id;
    const char* const* selected_prim_paths;
    uint64_t vertex_count;
    uint64_t edge_count;
    uint64_t face_count;
    uint64_t uv_vertex_count;
    uint64_t curve_point_count;
    uint64_t strand_count;
    uint64_t total_component_count;
    const char* domain_payload_json;
} ClayUiSelectionSnapshotView;

typedef struct ClayUiCreationContextView {
    uint32_t struct_size;
    const char* parent_prim_path;    /* NULL if unspecified */
    ClayBool has_parent_prim;
    ClayBool resolve_arguments;
    uint8_t reserved0[2];
    const char* requested_action_id;
} ClayUiCreationContextView;

typedef void (CLAY_EXT_CALL *ClayUiCollectActionsFn)(
    void* user_data,
    const ClayUiSelectionSnapshotView* snapshot,
    void* sink_ctx,
    void (CLAY_EXT_CALL *emit_action)(void* sink_ctx, const ClayUiActionItem* item));

typedef void (CLAY_EXT_CALL *ClayUiCollectCreationActionsFn)(
    void* user_data,
    const ClayUiCreationContextView* context,
    void* sink_ctx,
    void (CLAY_EXT_CALL *emit_creation)(void* sink_ctx, const ClayUiCreationActionItem* item));

typedef ClayStatus (CLAY_EXT_CALL *ClayUiPrepareActionCommandsFn)(
    void* user_data,
    const char* action_id,
    const ClayUiSelectionSnapshotView* snapshot,
    ClayByteWriter* out_commands_json,
    ClayErrorBuffer* out_error);

typedef struct ClayUiActionProviderDesc {
    uint32_t struct_size;
    const char* provider_id;
    int32_t order;
    uint32_t prepared_action_count;
    void* user_data;
    ClayUiCollectActionsFn collect;                 /* Optional */
    ClayUiCollectCreationActionsFn collect_creation;/* Optional */
    ClayUiPrepareActionCommandsFn prepare_commands; /* Optional */
    const char* const* prepared_action_ids;         /* Optional */
} ClayUiActionProviderDesc;

/* ---- Native File Dialogs ---- */

typedef struct ClayFileDialogRequest {
    uint32_t struct_size;
    uint32_t mode;                   /* ClayFileDialogMode */
    const char* title;
    const char* filter_description;  /* e.g. "USD Files" */
    const char* const* filters;      /* e.g. { "*.usd", "*.usda" } */
    uint32_t filter_count;
    const char* default_path;        /* Default directory or filename */
} ClayFileDialogRequest;

/**
 * Host ABI 1.0 UI service table ("clay.ui").
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayUiApi {
    uint32_t struct_size;
    uint32_t abi_version;

    /* ---- Panels ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_panel)(
        ClayOwnerToken owner,
        const ClayUiPanelDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_panel)(
        ClayOwnerToken owner,
        const char* panel_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_panel_visible)(
        const char* panel_id,
        ClayBool visible);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *is_panel_visible)(
        const char* panel_id,
        ClayBool* out_visible);

    /* ---- Menus (Exact Owner-Scoped Removal) ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_menu_item)(
        ClayOwnerToken owner,
        const ClayUiMenuItemDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_menu_item)(
        ClayOwnerToken owner,
        const char* path);

    /* ---- Notifications ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *publish_notification)(
        ClayOwnerToken owner,
        const char* notification_id,
        const char* title,
        const char* message,
        uint32_t severity); /* ClayStatusSeverity */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *dismiss_notification)(
        ClayOwnerToken owner,
        const char* notification_id);

    /* ---- Contextual & Creation Actions ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_action_provider)(
        ClayOwnerToken owner,
        const ClayUiActionProviderDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_action_provider)(
        ClayOwnerToken owner,
        const char* provider_id);

    /* ---- Multi-Edit Custom Inspectors ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_schema_view)(
        ClayOwnerToken owner,
        const ClaySchemaViewDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_schema_view)(
        ClayOwnerToken owner,
        const char* view_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_inspector_panel)(
        ClayOwnerToken owner,
        const ClayInspectorPanelDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_inspector_panel)(
        ClayOwnerToken owner,
        const char* panel_id);

    /* ---- Action Modals & Native File Dialogs ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_action_modal)(
        ClayOwnerToken owner,
        const ClayActionModalDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_action_modal)(
        ClayOwnerToken owner,
        const char* modal_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *open_action_modal)(
        const char* modal_id,
        const char* args_json);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *close_action_modal)(
        const char* modal_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *show_file_dialog)(
        const ClayFileDialogRequest* request,
        ClayByteWriter* out_path_utf8);
} ClayUiApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_UI_H */
