/**
 * @file clay_render.h
 * @brief Public C11 ABI for custom batch render engines, viewport render
 *        delegates, and AOV post-process passes — clay.render.v1 (ABI 1.10).
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_RENDER_H
#define CLAY_ABI_CLAY_RENDER_H

#include "clay_abi/clay_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CLAY_IFACE_RENDER_V1 "clay.render.v1"
#define CLAY_IFACE_RENDER_V1_VERSION 1u

typedef enum ClayRenderPixelFormat {
    CLAY_RENDER_FMT_RGBA8 = 0,
    CLAY_RENDER_FMT_RGBA16F = 1,
    CLAY_RENDER_FMT_RGBA32F = 2,
    CLAY_RENDER_FMT_R32F = 3
} ClayRenderPixelFormat;

typedef enum ClayRenderColorSpace {
    CLAY_RENDER_CS_LINEAR = 0,
    CLAY_RENDER_CS_SRGB = 1,
    CLAY_RENDER_CS_DATA = 2
} ClayRenderColorSpace;

typedef struct ClayRenderAovPlaneView {
    uint32_t struct_size;
    const char* aov_id_utf8;
    int32_t pixel_format;   /* ClayRenderPixelFormat */
    int32_t color_space;    /* ClayRenderColorSpace */
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint8_t* bytes;
    uint64_t byte_size;
} ClayRenderAovPlaneView;

typedef struct ClayRenderPostContext {
    uint32_t struct_size;
    double time_code;
    const char* engine_id_utf8;
    const char* settings_json_utf8;
} ClayRenderPostContext;

typedef int32_t (CLAY_EXT_CALL* ClayRenderAovPostFn)(
    void* user_data,
    const ClayRenderPostContext* context,
    ClayRenderAovPlaneView* in_out_plane,
    ClayErrorBuffer* out_error);

typedef struct ClayRenderPostPassDesc {
    uint32_t struct_size;
    const char* pass_id_utf8;
    const char* display_name_utf8;
    const char* target_aov_utf8; /* e.g. "beauty", "*" for all planes */
    int32_t priority;            /* lower runs earlier */
    void* user_data;
    ClayRenderAovPostFn process;
} ClayRenderPostPassDesc;

typedef struct ClayBatchRenderFrameRequestView {
    uint32_t struct_size;
    double time_code;
    uint32_t width;
    uint32_t height;
    const char* const* aov_ids_utf8;
    uint64_t aov_count;
    const char* camera_id_utf8;
    const char* settings_json_utf8;
} ClayBatchRenderFrameRequestView;

typedef int32_t (CLAY_EXT_CALL* ClayBatchPlaneEmitFn)(
    void* host_emit_ctx,
    const ClayRenderAovPlaneView* plane);

typedef int32_t (CLAY_EXT_CALL* ClayBatchEngineRenderFn)(
    void* user_data,
    const ClayBatchRenderFrameRequestView* request,
    ClayBatchPlaneEmitFn emit_plane,
    void* host_emit_ctx,
    ClayErrorBuffer* out_error);

typedef struct ClayBatchRenderEngineDesc {
    uint32_t struct_size;
    const char* engine_id_utf8;
    const char* label_utf8;
    const char* hydra_plugin_id_utf8; /* optional */
    int32_t order;
    const char* const* aov_ids_utf8;
    uint64_t aov_count;
    void* user_data;
    ClayBatchEngineRenderFn render_frame;
} ClayBatchRenderEngineDesc;

typedef struct ClayViewportRendererDesc {
    uint32_t struct_size;
    const char* renderer_id_utf8;
    const char* label_utf8;
    const char* short_label_utf8;
    const char* hydra_plugin_id_utf8; /* optional */
    int32_t order;
    void* user_data;
} ClayViewportRendererDesc;

typedef struct ClayRenderApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL* register_post_pass)(
        ClayOwnerToken owner,
        const ClayRenderPostPassDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL* unregister_post_pass)(
        ClayOwnerToken owner,
        const char* pass_id_utf8);

    int32_t (CLAY_EXT_CALL* register_batch_engine)(
        ClayOwnerToken owner,
        const ClayBatchRenderEngineDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL* unregister_batch_engine)(
        ClayOwnerToken owner,
        const char* engine_id_utf8);

    int32_t (CLAY_EXT_CALL* register_viewport_renderer)(
        ClayOwnerToken owner,
        const ClayViewportRendererDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL* unregister_viewport_renderer)(
        ClayOwnerToken owner,
        const char* renderer_id_utf8);
} ClayRenderApiV1;

#ifdef __cplusplus
}
#endif

#endif /* CLAY_ABI_CLAY_RENDER_H */
