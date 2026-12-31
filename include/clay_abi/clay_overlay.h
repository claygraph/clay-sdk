/**
 * @file clay_abi/clay_overlay.h
 * @brief Canonical C11 ABI for immediate-mode, retained GPU, and GPU-buffer-driven
 *        viewport overlays, channels, hit proxies, and interaction regions
 *        ("clay.overlay", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_OVERLAY_H
#define CLAY_ABI_CLAY_OVERLAY_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_OVERLAY "clay.overlay"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayCoordinateSpace {
    CLAY_COORD_SPACE_CANVAS_2D = 0,
    CLAY_COORD_SPACE_WORLD_3D = 1
} ClayCoordinateSpace;

typedef enum ClayOverlayPhase {
    CLAY_OVERLAY_PHASE_DEPTH_TESTED = 0,
    CLAY_OVERLAY_PHASE_OVERLAY = 1,
    CLAY_OVERLAY_PHASE_SCREEN_SPACE = 2
} ClayOverlayPhase;

typedef enum ClayOverlayDepthMode {
    CLAY_OVERLAY_DEPTH_SCENE = 0,
    CLAY_OVERLAY_DEPTH_ALWAYS = 1,
    CLAY_OVERLAY_DEPTH_XRAY = 2
} ClayOverlayDepthMode;

typedef enum ClayOverlayBlendMode {
    CLAY_OVERLAY_BLEND_OPAQUE = 0,
    CLAY_OVERLAY_BLEND_ALPHA = 1,
    CLAY_OVERLAY_BLEND_ADDITIVE = 2
} ClayOverlayBlendMode;

typedef enum ClayOverlayPointShape {
    CLAY_OVERLAY_POINT_SQUARE = 0,
    CLAY_OVERLAY_POINT_CIRCLE = 1
} ClayOverlayPointShape;

typedef enum ClayOverlayTopology {
    CLAY_OVERLAY_TOPO_POINTS = 0,
    CLAY_OVERLAY_TOPO_LINES = 1,
    CLAY_OVERLAY_TOPO_TRIANGLES = 2
} ClayOverlayTopology;

typedef enum ClayOverlayGpuPrimitive {
    CLAY_OVERLAY_GPU_PRIM_POINTS = 0,
    CLAY_OVERLAY_GPU_PRIM_LINES = 1,
    CLAY_OVERLAY_GPU_PRIM_ARROWS = 2,
    CLAY_OVERLAY_GPU_PRIM_BOXES = 3,
    CLAY_OVERLAY_GPU_PRIM_SPHERES = 4,
    CLAY_OVERLAY_GPU_PRIM_TRIANGLES = 5
} ClayOverlayGpuPrimitive;

#define CLAY_OVERLAY_CAP_NONE       0u
#define CLAY_OVERLAY_CAP_POINT      (1u << 0)
#define CLAY_OVERLAY_CAP_AREA       (1u << 1)
#define CLAY_OVERLAY_CAP_HOVER      (1u << 2)
#define CLAY_OVERLAY_CAP_MANIPULATE (1u << 3)
#define CLAY_OVERLAY_CAP_SNAP       (1u << 4)

typedef enum ClayOverlayPickGeometry {
    CLAY_OVERLAY_PICK_WIRE = 0,
    CLAY_OVERLAY_PICK_SOLID = 1,
    CLAY_OVERLAY_PICK_WIRE_AND_SURFACE = 2
} ClayOverlayPickGeometry;

typedef enum ClayOverlayDepthPolicy {
    CLAY_OVERLAY_DEPTH_POLICY_OVERLAY_PRIORITY = 0,
    CLAY_OVERLAY_DEPTH_POLICY_SCENE_SURFACE = 1
} ClayOverlayDepthPolicy;

typedef enum ClayOverlayComponentKind {
    CLAY_OVERLAY_COMP_NONE = 0,
    CLAY_OVERLAY_COMP_VERTEX = 1,
    CLAY_OVERLAY_COMP_EDGE = 2,
    CLAY_OVERLAY_COMP_FACE = 3
} ClayOverlayComponentKind;

typedef enum ClayOverlaySnapTargetKind {
    CLAY_OVERLAY_SNAP_POINT = 0,
    CLAY_OVERLAY_SNAP_CURVE = 1
} ClayOverlaySnapTargetKind;

typedef enum ClayInteractionRegionShape {
    CLAY_INTERACTION_SHAPE_CIRCLE = 0,
    CLAY_INTERACTION_SHAPE_SEGMENT = 1,
    CLAY_INTERACTION_SHAPE_SEGMENT_LIST = 2,
    CLAY_INTERACTION_SHAPE_POLYGON = 3
} ClayInteractionRegionShape;

/** Packed 4-byte RGBA8 vertex/instance color POD. */
typedef struct ClayColorRgba8 {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} ClayColorRgba8;

/** Packed vertex POD for shaded/translucent overlay triangles. */
typedef struct ClayOverlayTriangleVertex {
    ClayVec3 position;
    ClayVec3 normal;
    ClayColor4 color;
} ClayOverlayTriangleVertex;

/** Packed instance POD for CPU-uploaded retained instanced geometry. */
typedef struct ClayOverlayInstance {
    ClayMat4 transform;
    ClayColorRgba8 color;
} ClayOverlayInstance;

typedef struct ClayOverlayChannelDesc {
    uint32_t struct_size;
    const char* channel_id;
    uint32_t phase;                   /* ClayOverlayPhase */
    uint32_t depth_mode;              /* ClayOverlayDepthMode */
    uint32_t blend_mode;              /* ClayOverlayBlendMode */
    ClayBool selected_only;
    ClayBool respect_isolation;
    ClayBool hidden_by_default;
    ClayBool ignore_owner_visibility;
    uint64_t max_lines;               /* 0 = host default */
    uint64_t max_points;              /* 0 = host default */
    uint64_t max_triangles;           /* 0 = host default */
    uint64_t max_instances;           /* 0 = host default */
} ClayOverlayChannelDesc;

typedef struct ClayOverlayStyle {
    uint32_t struct_size;
    ClayColor4 color;
    float line_width_px;
    float point_size_px;
    uint32_t blend_mode;              /* ClayOverlayBlendMode */
    ClayBool write_depth;
    ClayBool text_bold;
    uint8_t reserved0[2];
    uint32_t point_shape;             /* ClayOverlayPointShape */
    float text_size_px;               /* <= 0 uses host default */
    float depth_bias;
    float instance_scale;             /* <= 0 uses 1.0 */
} ClayOverlayStyle;

typedef struct ClayOverlayGpuInstancedDesc {
    uint32_t struct_size;
    uint32_t primitive;               /* ClayOverlayGpuPrimitive */
    ClayGpuBufferHandle instance_buffer;
    uint64_t buffer_offset_bytes;
    uint32_t instance_count;
    uint32_t stride_bytes;
    ClayGpuBufferHandle indirect_count_buffer; /* Optional 0; uint32 GPU count */
    uint64_t indirect_count_offset_bytes;
    ClayMat4 model_matrix;
    ClayOverlayStyle style;
} ClayOverlayGpuInstancedDesc;

typedef struct ClayOverlayHitProxyDesc {
    uint32_t struct_size;
    const char* owner_id;
    const char* sub_id;
    const char* label;
    int32_t priority;
    ClayBool selectable;
    ClayBool use_fixed_hit_point;
    uint8_t reserved0[2];
    uint32_t capabilities;            /* CLAY_OVERLAY_CAP_* bitmask */
    float point_padding_px;           /* <= 0 uses host default */
    float area_padding_px;
    uint32_t pick_geometry;           /* ClayOverlayPickGeometry */
    uint32_t depth_policy;            /* ClayOverlayDepthPolicy */
    uint32_t component_kind;          /* ClayOverlayComponentKind */
    uint32_t component_id;
    uint32_t snap_target_kind;        /* ClayOverlaySnapTargetKind */
    ClayVec3 fixed_hit_point;
} ClayOverlayHitProxyDesc;

typedef struct ClayInteractionRegion {
    uint32_t struct_size;
    uint32_t shape;                   /* ClayInteractionRegionShape */
    uint32_t capabilities;            /* CLAY_OVERLAY_CAP_* bitmask */
    uint32_t point_count;
    const ClayVec2* points;           /* Viewport-local logical pixels */
    float radius_px;
    float distance_bias;
    const char* owner_id;
    const char* sub_id;
    const char* label;
    uint32_t component_kind;          /* ClayOverlayComponentKind */
    uint32_t component_id;
    uint32_t snap_target_kind;        /* ClayOverlaySnapTargetKind */
    uint32_t depth_policy;            /* ClayOverlayDepthPolicy */
    ClayVec3 segment_start;
    ClayVec3 segment_end;
    ClayVec2 sort_point;
    ClayVec3 hit_point;
    ClayVec3 normal;
    int32_t priority;
    ClayBool has_normal;
    ClayBool selectable;
    uint8_t reserved0[2];
} ClayInteractionRegion;

typedef struct ClayOverlayFrameContext {
    uint32_t struct_size;
    uint32_t coordinate_space;        /* ClayCoordinateSpace */
    uint64_t presentation_token;
    uint64_t frame_index;
    const char* viewport_domain_id;
    const char* active_camera_id;
    ClayBool allow_gpu_resource_updates;
    ClayBool wireframe_only;
    ClayBool has_camera;
    uint8_t reserved0;
    ClayViewportCamera camera;
} ClayOverlayFrameContext;

/**
 * Canonical viewport overlay draw sink (forward-declared in clay_prim.h).
 * Valid only during the invoking main-thread draw callback.
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayOverlayDrawer {
    uint32_t struct_size;
    void* host_ctx;

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *is_channel_visible)(
        void* host_ctx,
        const char* channel);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *allow_gpu_resource_updates)(
        void* host_ctx);

    /* ---- 3D & 2D Immediate Primitives ---- */

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *line)(
        void* host_ctx,
        const char* channel,
        ClayVec3 a,
        ClayVec3 b,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *polyline)(
        void* host_ctx,
        const char* channel,
        const ClayVec3* points,
        uint32_t point_count,
        ClayBool closed,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *point)(
        void* host_ctx,
        const char* channel,
        ClayVec3 pos,
        ClayColor4 rgba,
        float size_px,
        uint32_t shape, /* ClayOverlayPointShape */
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *circle_2d)(
        void* host_ctx,
        const char* channel,
        ClayVec2 center,
        float radius,
        ClayColor4 rgba,
        float thickness,
        ClayBool filled,
        uint32_t segments,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *sphere)(
        void* host_ctx,
        const char* channel,
        ClayVec3 center,
        float radius,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *capsule)(
        void* host_ctx,
        const char* channel,
        ClayMat4 transform,
        float radius,
        float half_length,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *box)(
        void* host_ctx,
        const char* channel,
        ClayVec3 min_pt,
        ClayVec3 max_pt,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *oriented_box)(
        void* host_ctx,
        const char* channel,
        ClayMat4 transform,
        ClayVec3 half_extents,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *arrow)(
        void* host_ctx,
        const char* channel,
        ClayVec3 start,
        ClayVec3 end,
        float head_length,
        float head_radius,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *plane_grid)(
        void* host_ctx,
        const char* channel,
        ClayMat4 transform,
        ClayVec2 half_extents,
        float spacing,
        ClayColor4 rgba,
        float thickness,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *text)(
        void* host_ctx,
        const char* channel,
        ClayVec3 pos,
        ClayStringView utf8_text,
        ClayColor4 rgba,
        float size_px,
        ClayBool screen_space,
        ClayBool bold,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *triangles)(
        void* host_ctx,
        const char* channel,
        const ClayOverlayTriangleVertex* vertices,
        uint32_t vertex_count,
        ClayBool write_depth,
        float depth_bias,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *screen_textured_quad)(
        void* host_ctx,
        const char* channel,
        ClayMat4 mvp,
        ClayUiTextureHandle texture,
        float opacity,
        ClayBool flip_y,
        const char* owner_id);

    /* ---- 2D Bezier Curves & Filled Polygons (Cloth Patterns / 2D Editors) ---- */

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *bezier_cubic_2d)(
        void* host_ctx,
        const char* channel,
        ClayVec2 p0,
        ClayVec2 p1,
        ClayVec2 p2,
        ClayVec2 p3,
        ClayColor4 rgba,
        float thickness,
        uint32_t segments, /* 0 = host adaptive tessellation */
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *bezier_quadratic_2d)(
        void* host_ctx,
        const char* channel,
        ClayVec2 p0,
        ClayVec2 p1,
        ClayVec2 p2,
        ClayColor4 rgba,
        float thickness,
        uint32_t segments, /* 0 = host adaptive tessellation */
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *polygon_filled_2d)(
        void* host_ctx,
        const char* channel,
        const ClayVec2* points,
        uint32_t point_count,
        ClayColor4 rgba,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    /* ---- Retained & Zero-Readback GPU-Buffer-Driven Instanced Draw ---- */

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *draw_retained)(
        void* host_ctx,
        const char* channel,
        ClayOverlayResourceHandle handle,
        ClayMat4 mvp,
        const ClayOverlayStyle* style,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    /**
     * Draws instanced overlay primitives directly from a managed GPU storage
     * buffer (`clay.gpu_compute`) with zero CPU readback (ideal for fluid
     * velocity vectors, hair guides, and particle debug overlays).
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *draw_gpu_instanced)(
        void* host_ctx,
        const char* channel,
        const ClayOverlayGpuInstancedDesc* desc,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    /* ---- Hit Proxies & 2D/3D Interaction Regions ---- */

    CLAY_THREAD_MAIN_ONLY
    ClayHitProxyHandle (CLAY_EXT_CALL *register_hit_proxy)(
        void* host_ctx,
        const ClayOverlayHitProxyDesc* desc);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *submit_interaction_regions)(
        void* host_ctx,
        const char* channel,
        const ClayInteractionRegion* regions,
        uint32_t region_count);
} ClayOverlayDrawer;

typedef void (CLAY_EXT_CALL *ClayOverlayDrawSceneFn)(
    void* user_data,
    const ClayOverlayFrameContext* frame,
    const ClayOverlayDrawer* drawer);

typedef void (CLAY_EXT_CALL *ClayOverlayDrawConsumerFn)(
    void* user_data,
    const char* host_prim_path,
    const char* consumer_path,
    ClayMat4 host_world_transform,
    ClayBool selected,
    ClayBool active,
    const ClayOverlayDrawer* drawer);

typedef struct ClayOverlayProviderDesc {
    uint32_t struct_size;
    const char* provider_id;
    /** NULL/empty for global scene overlay producer; non-empty for schema consumer debug draw. */
    const char* consumer_type_id;
    int32_t order;
    uint32_t demand_channel_count;
    const char* const* demand_channels;
    void* user_data;
    ClayOverlayDrawSceneFn draw_scene;
    ClayOverlayDrawConsumerFn draw_consumer;
} ClayOverlayProviderDesc;

/**
 * Host ABI 1.0 viewport overlay service table ("clay.overlay").
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayOverlayApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_channel)(
        ClayOwnerToken owner,
        const ClayOverlayChannelDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_channel)(
        ClayOwnerToken owner,
        const char* channel_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_provider)(
        ClayOwnerToken owner,
        const ClayOverlayProviderDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_provider)(
        ClayOwnerToken owner,
        const char* provider_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *create_retained_geometry)(
        ClayOwnerToken owner,
        const char* resource_name,
        uint32_t topology,            /* ClayOverlayTopology */
        uint32_t position_components, /* 2 or 3 */
        ClayBool dynamic,
        ClayOverlayResourceHandle* out_handle,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *update_retained_geometry)(
        ClayOwnerToken owner,
        ClayOverlayResourceHandle handle,
        const float* positions,
        const ClayColorRgba8* colors, /* Optional NULL */
        uint32_t vertex_count,
        uint64_t revision);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *update_retained_vertex_range)(
        ClayOwnerToken owner,
        ClayOverlayResourceHandle handle,
        uint32_t first_vertex,
        const float* positions,
        uint32_t vertex_count,
        uint64_t revision);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *update_retained_instances)(
        ClayOwnerToken owner,
        ClayOverlayResourceHandle handle,
        const ClayOverlayInstance* instances,
        uint32_t instance_count,
        uint64_t revision);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *destroy_retained_geometry)(
        ClayOwnerToken owner,
        ClayOverlayResourceHandle handle);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *draw_retained)(
        const ClayOverlayDrawer* drawer,
        const char* channel,
        ClayOverlayResourceHandle handle,
        ClayMat4 mvp,
        const ClayOverlayStyle* style,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *draw_gpu_instanced)(
        const ClayOverlayDrawer* drawer,
        const char* channel,
        const ClayOverlayGpuInstancedDesc* desc,
        const char* owner_id,
        ClayHitProxyHandle hit_proxy);
} ClayOverlayApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_OVERLAY_H */
