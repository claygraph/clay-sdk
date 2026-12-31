/**
 * @file clay_abi/clay_render_post.h
 * @brief Canonical C11 ABI for GPU interactive viewport and CPU/GPU batch
 *        multi-AOV post-process passes — "clay.render_post" (Host ABI 1.0).
 *
 * Pure C11, zero STL/OpenUSD/Vulkan headers. ClayRaster and ClayRay remain
 * the sole renderers; post-process extensions run priority-ordered GPU compute
 * passes directly on viewport/batch render AOV images or CPU multi-AOV passes
 * on offline batch frames.
 */
#ifndef CLAY_ABI_CLAY_RENDER_POST_H
#define CLAY_ABI_CLAY_RENDER_POST_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_gpu_compute.h"

#define CLAY_IFACE_RENDER_POST "clay.render_post"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayRenderPostTargetFlags {
    CLAY_RENDER_POST_TARGET_NONE = 0u,
    CLAY_RENDER_POST_TARGET_VIEWPORT_RASTER = 1u << 0,
    CLAY_RENDER_POST_TARGET_VIEWPORT_RAY = 1u << 1,
    CLAY_RENDER_POST_TARGET_BATCH = 1u << 2,
    CLAY_RENDER_POST_TARGET_ALL = (1u << 0) | (1u << 1) | (1u << 2)
} ClayRenderPostTargetFlags;

typedef enum ClayRenderColorSpace {
    CLAY_RENDER_CS_LINEAR = 0,
    CLAY_RENDER_CS_SRGB = 1,
    CLAY_RENDER_CS_DATA = 2
} ClayRenderColorSpace;

/* ========================================================================= */
/* GPU Interactive Viewport & Batch Multi-AOV View                           */
/* ========================================================================= */

typedef struct ClayRenderPostGpuAov {
    uint32_t struct_size;
    const char* aov_id_utf8;
    ClayGpuImageHandle image;
    uint32_t pixel_format; /* ClayPixelFormat */
    uint32_t color_space;  /* ClayRenderColorSpace */
} ClayRenderPostGpuAov;

/**
 * Multi-AOV GPU frame view supplied to interactive viewport & GPU batch
 * post-process passes. Extensions may record compute dispatches into `gpu_batch`
 * (when non-NULL) or via `gpu_api`.
 */
typedef struct ClayRenderPostGpuView {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    uint32_t target_kind;                  /* Active ClayRenderPostTargetFlags bit */
    ClayGpuImageHandle beauty_in;
    ClayGpuImageHandle beauty_out;
    ClayGpuImageHandle depth_image;        /* Optional (CLAY_INVALID_HANDLE if absent) */
    ClayGpuImageHandle normal_image;       /* Optional */
    ClayGpuImageHandle albedo_image;       /* Optional */
    ClayGpuImageHandle motion_image;       /* Optional */
    const ClayRenderPostGpuAov* custom_aovs;
    uint32_t custom_aov_count;
    uint32_t reserved0;
    ClayViewportCamera camera;
    double time_seconds;
    uint64_t frame_index;
    ClayBool is_offline_render;
    uint8_t reserved1[7];
    const char* engine_id_utf8;
    const char* settings_json_utf8;
    ClayGpuBatch* gpu_batch;               /* Optional active host compute command batch */
    const ClayGpuComputeApi* gpu_api;      /* Host GPU compute API table */
} ClayRenderPostGpuView;

typedef ClayStatus (CLAY_EXT_CALL *ClayRenderPostGpuFn)(
    void* user_data,
    const ClayRenderPostGpuView* view,
    ClayErrorBuffer* out_error);

/* ========================================================================= */
/* CPU Batch Multi-AOV View                                                  */
/* ========================================================================= */

typedef struct ClayRenderAovPlaneView {
    uint32_t struct_size;
    const char* aov_id_utf8;
    uint32_t pixel_format; /* ClayPixelFormat */
    uint32_t color_space;  /* ClayRenderColorSpace */
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t reserved0;
    uint8_t* bytes;
    uint64_t byte_size;
} ClayRenderAovPlaneView;

typedef struct ClayRenderPostCpuView {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    uint32_t aov_count;
    ClayRenderAovPlaneView* aovs;
    ClayViewportCamera camera;
    double time_seconds;
    uint64_t frame_index;
    ClayBool is_offline_render;
    uint8_t reserved0[7];
    const char* engine_id_utf8;
    const char* settings_json_utf8;
} ClayRenderPostCpuView;

typedef ClayStatus (CLAY_EXT_CALL *ClayRenderPostCpuFn)(
    void* user_data,
    ClayRenderPostCpuView* in_out_view,
    ClayErrorBuffer* out_error);

/* ========================================================================= */
/* Post-Process Pass Descriptor & Service Table                              */
/* ========================================================================= */

typedef struct ClayRenderPostPassDesc {
    uint32_t struct_size;
    const char* pass_id_utf8;
    const char* display_name_utf8;
    const char* target_aov_utf8; /* e.g. "beauty", "*" for all planes */
    uint32_t target_mask;        /* Bitwise OR of ClayRenderPostTargetFlags */
    int32_t priority;            /* Lower runs earlier */
    void* user_data;
    CLAY_THREAD_MAIN_ONLY
    ClayRenderPostGpuFn process_gpu; /* Optional; runs on GPU viewport/batch targets */
    CLAY_THREAD_EVAL_WORKER
    ClayRenderPostCpuFn process_cpu; /* Optional; runs on CPU batch multi-AOV targets */
    /*
     * Explicit AOV capability negotiation (appended for struct_size backward
     * compatibility). Recognized canonical AOV names:
     *   "beauty", "depth", "normal", "albedo", "motion"
     * plus any custom AOV IDs supplied in ClayRenderPostGpuView::custom_aovs.
     */
    const char* const* required_aovs;
    uint32_t required_aov_count;
    uint32_t reserved0;
    const char* const* optional_aovs;
    uint32_t optional_aov_count;
    uint32_t reserved1;
    const char* const* written_aovs;
    uint32_t written_aov_count;
    uint32_t reserved2;
} ClayRenderPostPassDesc;

/**
 * Host ABI 1.0 render post-process service table ("clay.render_post").
 * Thread-safety: registration and unregistration are CLAY_THREAD_MAIN_ONLY.
 */
typedef struct ClayRenderPostApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_post_pass)(
        ClayOwnerToken owner,
        const ClayRenderPostPassDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_post_pass)(
        ClayOwnerToken owner,
        const char* pass_id_utf8);
} ClayRenderPostApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_RENDER_POST_H */
