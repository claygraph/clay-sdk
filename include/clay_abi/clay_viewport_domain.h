/**
 * @file clay_abi/clay_viewport_domain.h
 * @brief Canonical C11 ABI for custom 2D/3D viewport domains, hosted canvas
 *        panels, built-in 2D pan/zoom camera transforms, 2D gizmos & snapping,
 *        and transient mesh/prim presentation overrides
 *        ("clay.viewport_domain", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_VIEWPORT_DOMAIN_H
#define CLAY_ABI_CLAY_VIEWPORT_DOMAIN_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_overlay.h"
#include "clay_abi/clay_ui.h"

#define CLAY_IFACE_VIEWPORT_DOMAIN "clay.viewport_domain"

CLAY_ABI_BEGIN_DECLS

/** Opaque handle for a transient mesh presentation override lease. */
typedef uint64_t ClayTransientOverrideHandle;

typedef enum ClayMeshPresentationMode {
    CLAY_MESH_PRES_INHERIT = 0,
    CLAY_MESH_PRES_CLAY = 1,
    CLAY_MESH_PRES_GHOST = 2,
    CLAY_MESH_PRES_WIRE = 3
} ClayMeshPresentationMode;

typedef enum ClayGizmo2DMode {
    CLAY_GIZMO_2D_TRANSLATE = 0,
    CLAY_GIZMO_2D_ROTATE = 1,
    CLAY_GIZMO_2D_SCALE = 2,
    CLAY_GIZMO_2D_UNIVERSAL = 3
} ClayGizmo2DMode;

typedef enum ClaySnap2DFlags {
    CLAY_SNAP_2D_NONE  = 0u,
    CLAY_SNAP_2D_GRID  = 1u << 0,
    CLAY_SNAP_2D_POINT = 1u << 1,
    CLAY_SNAP_2D_EDGE  = 1u << 2,
    CLAY_SNAP_2D_GUIDE = 1u << 3
} ClaySnap2DFlags;

typedef struct ClayViewportDomainDesc {
    uint32_t struct_size;
    const char* domain_id;          /* e.g. "cloth2d" */
    const char* display_name;       /* e.g. "Cloth Pattern 2D" */
    uint32_t coordinate_space;      /* ClayCoordinateSpace */
} ClayViewportDomainDesc;

/** Built-in 2D canvas camera transform state for interactive 2D viewport domains. */
typedef struct ClayCanvas2DCamera {
    uint32_t struct_size;
    float pan_x;                    /* Canvas-space origin offset X */
    float pan_y;                    /* Canvas-space origin offset Y */
    float zoom;                     /* Pixels per canvas unit (> 0) */
    float viewport_width;
    float viewport_height;
    float min_zoom;                 /* <= 0 uses host default */
    float max_zoom;                 /* <= 0 uses host default */
} ClayCanvas2DCamera;

typedef struct ClayCanvasFrameInfo {
    uint32_t struct_size;
    uint32_t coordinate_space;      /* ClayCoordinateSpace */
    uint64_t viewport_id;
    uint64_t presentation_token;
    uint64_t frame_index;
    int32_t width_px;
    int32_t height_px;
    float width;
    float height;
    float dpr;
    const char* domain_id;
    ClayBool hovered;
    ClayBool focused;
    ClayBool allow_gpu_resource_updates;
    uint8_t reserved0;
    ClayVec2 content_min;
    ClayVec2 content_size;
    ClayVec2 mouse_local;
    ClayCanvas2DCamera camera_2d;
} ClayCanvasFrameInfo;

typedef struct ClayGizmo2DDesc {
    uint32_t struct_size;
    uint32_t mode;                  /* ClayGizmo2DMode */
    ClayVec2 pivot_canvas;
    float rotation_radians;
    float handle_size_px;           /* <= 0 uses host default */
    ClayBool enabled;
    uint8_t reserved0[3];
    const char* channel;            /* Optional overlay channel */
    const char* owner_id;           /* Optional hit-proxy owner */
} ClayGizmo2DDesc;

typedef struct ClayGizmo2DResult {
    uint32_t struct_size;
    ClayBool active;
    ClayBool changed;
    ClayBool committed;
    uint8_t reserved0;
    ClayVec2 delta_translation;
    float delta_rotation_radians;
    ClayVec2 delta_scale;
} ClayGizmo2DResult;

typedef struct ClaySnap2DRequest {
    uint32_t struct_size;
    uint32_t snap_flags;            /* Bitmask of ClaySnap2DFlags */
    ClayVec2 query_canvas;
    float snap_radius_px;           /* <= 0 uses host default */
    float grid_spacing_canvas;      /* Used when CLAY_SNAP_2D_GRID is set */
    const ClayVec2* candidate_points;
    uint32_t candidate_point_count;
    const ClayVec2* candidate_segments; /* Pairs (a, b) of length 2 * segment_count */
    uint32_t candidate_segment_count;
} ClaySnap2DRequest;

typedef struct ClaySnap2DResult {
    uint32_t struct_size;
    ClayBool snapped;
    uint8_t reserved0[3];
    uint32_t matched_flag;          /* ClaySnap2DFlags */
    uint32_t matched_index;         /* Index into candidate array or CLAY_INVALID_INDEX */
    ClayVec2 snapped_canvas;
} ClaySnap2DResult;

typedef struct ClayTransientMeshOverrideDesc {
    uint32_t struct_size;
    const char* prim_path;
    uint32_t mode;                  /* ClayMeshPresentationMode */
    ClayColor4 tint;                /* tint.a <= 0 uses host neutral default */
} ClayTransientMeshOverrideDesc;

typedef void (CLAY_EXT_CALL *ClayCanvasDrawToolbarFn)(
    void* user_data,
    const ClayUiBuilder* ui);

typedef void (CLAY_EXT_CALL *ClayCanvasBuildOverlayFn)(
    void* user_data,
    const ClayCanvasFrameInfo* frame,
    const ClayOverlayDrawer* drawer);

typedef void (CLAY_EXT_CALL *ClayCanvasPanZoomFn)(
    void* user_data,
    ClayVec2 pan_delta_px,
    float zoom_factor,
    ClayVec2 cursor_px);

typedef struct ClayCanvasViewportPanelDesc {
    uint32_t struct_size;
    const char* panel_id;
    const char* display_name;
    const char* domain_id;          /* Registered custom domain_id */
    const char* window_menu_section;
    int32_t menu_order;
    uint32_t dock_preference;       /* ClayUiDockPreference */
    ClayBool visible_by_default;
    ClayBool use_builtin_2d_camera; /* Host manages ClayCanvas2DCamera pan/zoom automatically */
    uint8_t reserved0[2];
    ClayColor4 clear_color;
    void* user_data;
    ClayCanvasDrawToolbarFn draw_toolbar;            /* Optional header controls */
    ClayCanvasBuildOverlayFn build_overlay_frame;    /* Optional overlay builder */
    ClayCanvasPanZoomFn on_pan_zoom;                 /* Optional custom pan/zoom hook */
} ClayCanvasViewportPanelDesc;

/**
 * Host ABI 1.0 viewport domain & presentation service table ("clay.viewport_domain").
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayMeshPreviewTextureChannel {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    int32_t target_uv_set_index;
    ClayBool is_srgb;
    uint8_t reserved0[3];
    const char* channel_name;        /* e.g. "albedo", "normal", "roughness", "metallic", "emissive", "opacity" */
    const char* expected_target_key; /* optional UV/material target key */
    const uint8_t* rgba8_pixels;     /* width * height * 4 bytes */
    uint64_t rgba8_byte_size;
} ClayMeshPreviewTextureChannel;

typedef struct ClayMeshRenderPreviewDesc {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* prim_path;
    const char* preview_owner_id;    /* optional stable owner tag, e.g. "mesh.transfer.preview" */
    const ClayVec3* positions;       /* optional dense local positions (count == mesh vertex count) */
    uint64_t position_count;
    const ClayVec4* vertex_colors;   /* optional dense RGBA vertex heatmap colors */
    uint64_t vertex_color_count;
    const char* material_prim_path;  /* optional material prim for texture overrides */
    const ClayMeshPreviewTextureChannel* preview_textures;
    uint64_t preview_texture_count;
} ClayMeshRenderPreviewDesc;

typedef struct ClayViewportDomainApi {
    uint32_t struct_size;
    uint32_t abi_version;

    /* ---- Custom Domains & Hosted Canvas Panels ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_domain)(
        ClayOwnerToken owner,
        const ClayViewportDomainDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_domain)(
        ClayOwnerToken owner,
        const char* domain_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_canvas_viewport_panel)(
        ClayOwnerToken owner,
        const ClayCanvasViewportPanelDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_canvas_viewport_panel)(
        ClayOwnerToken owner,
        const char* panel_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_panel_visible)(
        const char* panel_id,
        ClayBool visible);

    /* ---- Built-in 2D Camera Transforms, Gizmos & Snapping ---- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *canvas_to_screen)(
        const ClayCanvas2DCamera* camera,
        ClayVec2 canvas_pos,
        ClayVec2* out_screen_pos);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *screen_to_canvas)(
        const ClayCanvas2DCamera* camera,
        ClayVec2 screen_pos,
        ClayVec2* out_canvas_pos);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *handle_pan_zoom_input)(
        ClayCanvas2DCamera* in_out_camera,
        ClayVec2 pan_delta_px,
        float zoom_factor,
        ClayVec2 cursor_screen_px,
        ClayBool* out_changed_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *draw_2d_gizmo)(
        const ClayOverlayDrawer* drawer,
        const ClayCanvas2DCamera* camera,
        const ClayCanvasFrameInfo* frame,
        const ClayGizmo2DDesc* desc,
        ClayGizmo2DResult* out_result);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *snap_2d_point)(
        const ClayCanvas2DCamera* camera,
        const ClaySnap2DRequest* request,
        ClaySnap2DResult* out_result);

    /* ---- Non-Authoring Transient Mesh & Prim Presentation Overrides ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_transient_mesh_override)(
        ClayOwnerToken owner,
        const ClayTransientMeshOverrideDesc* desc,
        ClayTransientOverrideHandle* out_handle,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_transient_mesh_override)(
        ClayOwnerToken owner,
        ClayTransientOverrideHandle handle);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_transient_prim_transform)(
        ClayOwnerToken owner,
        const char* prim_path,
        const ClayMat4* world_matrix,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_transient_prim_transform)(
        ClayOwnerToken owner,
        const char* prim_path_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *publish_mesh_render_preview)(
        ClayOwnerToken owner,
        const ClayMeshRenderPreviewDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_mesh_render_preview)(
        ClayOwnerToken owner,
        const char* prim_path,
        const char* preview_owner_id);
} ClayViewportDomainApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_VIEWPORT_DOMAIN_H */
