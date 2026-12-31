/**
 * @file clay_abi/clay_gpu_compute.h
 * @brief Canonical C11 ABI for managed Vulkan compute buffers, 2D/3D images,
 *        samplers, pipelines, command batches, transfer commands, device
 *        capabilities, zero-copy scene mesh borrowing, and compute->render
 *        barrier handoff ("clay.gpu_compute", Host ABI 1.0).
 *
 * Pure C11 with zero Vulkan headers. All GPU resources are owner-scoped 64-bit
 * handles automatically released on extension unload after multi-queue drain.
 *
 * Descriptor contract: Set 0, up to 32 bindings (StorageBuffer, UniformBuffer,
 * StorageImage, CombinedImageSampler), up to 128 bytes of push constants.
 */
#ifndef CLAY_ABI_CLAY_GPU_COMPUTE_H
#define CLAY_ABI_CLAY_GPU_COMPUTE_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_GPU_COMPUTE "clay.gpu_compute"

#define CLAY_GPU_MAX_DESCRIPTOR_BINDINGS 32u
#define CLAY_GPU_MAX_PUSH_CONSTANT_BYTES 128u

CLAY_ABI_BEGIN_DECLS

/** Opaque host-owned compute command batch handle (owner-tracked for cleanup). */
typedef struct ClayGpuBatch ClayGpuBatch;

typedef enum ClayGpuBufferUsageFlags {
    CLAY_GPU_BUFFER_USAGE_STORAGE      = 1u << 0,
    CLAY_GPU_BUFFER_USAGE_UNIFORM      = 1u << 1,
    CLAY_GPU_BUFFER_USAGE_INDIRECT     = 1u << 2,
    CLAY_GPU_BUFFER_USAGE_TRANSFER_SRC = 1u << 3,
    CLAY_GPU_BUFFER_USAGE_TRANSFER_DST = 1u << 4,
    CLAY_GPU_BUFFER_USAGE_VERTEX       = 1u << 5
} ClayGpuBufferUsageFlags;

typedef enum ClayGpuImageDim {
    CLAY_GPU_IMAGE_DIM_2D = 0,
    CLAY_GPU_IMAGE_DIM_3D = 1
} ClayGpuImageDim;

typedef enum ClayGpuImageUsageFlags {
    CLAY_GPU_IMAGE_USAGE_STORAGE      = 1u << 0,
    CLAY_GPU_IMAGE_USAGE_SAMPLED      = 1u << 1,
    CLAY_GPU_IMAGE_USAGE_TRANSFER_SRC = 1u << 2,
    CLAY_GPU_IMAGE_USAGE_TRANSFER_DST = 1u << 3,
    CLAY_GPU_IMAGE_USAGE_TRANSFER     = (1u << 2) | (1u << 3)
} ClayGpuImageUsageFlags;

typedef enum ClayGpuAccess {
    CLAY_GPU_ACCESS_READ       = 0,
    CLAY_GPU_ACCESS_WRITE      = 1,
    CLAY_GPU_ACCESS_READ_WRITE = 2
} ClayGpuAccess;

typedef enum ClayGpuSamplerFilter {
    CLAY_GPU_FILTER_NEAREST = 0,
    CLAY_GPU_FILTER_LINEAR  = 1
} ClayGpuSamplerFilter;

typedef enum ClayGpuSamplerAddressMode {
    CLAY_GPU_ADDRESS_CLAMP  = 0,
    CLAY_GPU_ADDRESS_REPEAT = 1,
    CLAY_GPU_ADDRESS_MIRROR = 2
} ClayGpuSamplerAddressMode;

typedef enum ClayGpuMeshSourceMode {
    CLAY_GPU_MESH_SOURCE_REST      = 0,
    CLAY_GPU_MESH_SOURCE_EVALUATED = 1
} ClayGpuMeshSourceMode;

typedef enum ClayGpuRenderConsumeFlags {
    CLAY_GPU_CONSUME_SHADER_READ   = 1u << 0,
    CLAY_GPU_CONSUME_VERTEX_READ   = 1u << 1,
    CLAY_GPU_CONSUME_INDIRECT_READ = 1u << 2,
    CLAY_GPU_CONSUME_RAYTRACE_READ = 1u << 3
} ClayGpuRenderConsumeFlags;

/** Sampler configuration for read-only sampled image bindings. */
typedef struct ClayGpuSamplerDesc {
    uint32_t struct_size;
    uint32_t filter;    /* ClayGpuSamplerFilter */
    uint32_t address_u; /* ClayGpuSamplerAddressMode */
    uint32_t address_v; /* ClayGpuSamplerAddressMode */
    uint32_t address_w; /* ClayGpuSamplerAddressMode */
} ClayGpuSamplerDesc;

/** GPU device limits, subgroup properties, VRAM budget, and feature support. */
typedef struct ClayGpuDeviceInfo {
    uint32_t struct_size;
    uint32_t subgroup_size;
    uint32_t max_workgroup_size_x;
    uint32_t max_workgroup_size_y;
    uint32_t max_workgroup_size_z;
    uint32_t max_workgroup_invocations;
    uint64_t dedicated_vram_bytes;
    uint64_t budget_vram_bytes;
    ClayBool supports_fp16;
    ClayBool supports_int64;
    ClayBool supports_float_atomics;
    ClayBool supports_subgroup_arithmetic;
    char device_name[256]; /* Null-terminated UTF-8 Vulkan physical device name */
} ClayGpuDeviceInfo;

/**
 * Borrowed read-only GPU buffer bundle for a scene MeshObject (rest or evaluated).
 * Caller destroys non-zero handles via `destroy_buffer` (or lets unload clean up).
 */
typedef struct ClayBorrowedMeshBuffers {
    uint32_t struct_size;
    uint32_t source_mode;               /* ClayGpuMeshSourceMode */
    ClayGpuBufferHandle position_buffer;
    ClayGpuBufferHandle index_buffer;
    ClayGpuBufferHandle normal_buffer;  /* Optional CLAY_INVALID_HANDLE */
    ClayGpuBufferHandle uv_buffer;      /* Optional CLAY_INVALID_HANDLE (float2 per vertex/corner) */
    ClayGpuBufferHandle tangent_buffer; /* Optional CLAY_INVALID_HANDLE (float4 per vertex/corner) */
    uint32_t vertex_count;
    uint32_t index_count;
    uint32_t uv_count;
    uint32_t tangent_count;
} ClayBorrowedMeshBuffers;

/**
 * Host ABI 1.0 managed GPU compute service table ("clay.gpu_compute").
 */
CLAY_THREAD_SAFE
typedef struct ClayGpuComputeApi {
    uint32_t struct_size;
    uint32_t abi_version;

    /* ---- Device Introspection ---- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_device_info)(
        ClayOwnerToken owner,
        ClayGpuDeviceInfo* out_info);

    /* ---- Buffers (size_bytes must be non-zero and 4-byte aligned) ---- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *create_buffer)(
        ClayOwnerToken owner,
        uint64_t size_bytes,
        uint32_t usage, /* Bitmask of ClayGpuBufferUsageFlags */
        ClayGpuBufferHandle* out_buffer,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *resize_buffer)(
        ClayOwnerToken owner,
        ClayGpuBufferHandle buffer,
        uint64_t new_size_bytes,
        ClayBool preserve_contents,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *destroy_buffer)(
        ClayOwnerToken owner,
        ClayGpuBufferHandle buffer);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *upload_buffer)(
        ClayOwnerToken owner,
        ClayGpuBufferHandle buffer,
        uint64_t offset_bytes,
        const void* data,
        uint64_t size_bytes,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *readback_buffer_sync)(
        ClayOwnerToken owner,
        ClayGpuBufferHandle buffer,
        uint64_t offset_bytes,
        uint64_t size_bytes,
        void* out_data,
        ClayErrorBuffer* out_error);

    /* ---- 2D & 3D Images (Unified ClayPixelFormat) ---- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *create_image)(
        ClayOwnerToken owner,
        uint32_t dim,    /* ClayGpuImageDim */
        uint32_t width,
        uint32_t height,
        uint32_t depth,  /* Must be 1 for 2D; >= 1 for 3D */
        uint32_t format, /* ClayPixelFormat */
        uint32_t usage,  /* Bitmask of ClayGpuImageUsageFlags */
        ClayGpuImageHandle* out_image,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *destroy_image)(
        ClayOwnerToken owner,
        ClayGpuImageHandle image);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *upload_image)(
        ClayOwnerToken owner,
        ClayGpuImageHandle image,
        const void* data,
        uint64_t size_bytes,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *readback_image_sync)(
        ClayOwnerToken owner,
        ClayGpuImageHandle image,
        void* out_data,
        uint64_t size_bytes,
        ClayErrorBuffer* out_error);

    /* ---- Compute Pipelines (In-Process glslang + Precompiled SPIR-V) ---- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *compile_glsl_compute)(
        ClayOwnerToken owner,
        const char* glsl_utf8,
        const char* entry_point, /* Optional; NULL or "" defaults to "main" */
        const char* const* include_dirs,
        uint32_t include_dir_count,
        ClayGpuPipelineHandle* out_pipeline,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *create_pipeline_from_spv)(
        ClayOwnerToken owner,
        const uint8_t* spv_bytes,
        uint64_t spv_size,
        const char* entry_point, /* Optional; NULL or "" defaults to "main" */
        ClayGpuPipelineHandle* out_pipeline,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *destroy_pipeline)(
        ClayOwnerToken owner,
        ClayGpuPipelineHandle pipeline);

    /* ---- Command Batch Recording, Transfers & Synchronization2 Barriers ---- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *begin_compute_batch)(
        ClayOwnerToken owner,
        ClayGpuBatch** out_batch,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_bind_pipeline)(
        ClayGpuBatch* batch,
        ClayGpuPipelineHandle pipeline);

    /**
     * Binds a buffer to Set 0 `binding`. Pass `size_bytes == 0` or `UINT64_MAX`
     * to bind from `offset_bytes` to the end of the buffer.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_bind_buffer)(
        ClayGpuBatch* batch,
        uint32_t binding,
        ClayGpuBufferHandle buffer,
        uint64_t offset_bytes,
        uint64_t size_bytes,
        uint32_t access); /* ClayGpuAccess */

    /**
     * Binds a storage or sampled image to Set 0 `binding`.
     * `sampler_or_null` configures filtering and address modes when sampling;
     * pass NULL for storage bindings or host linear-clamp defaults.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_bind_image)(
        ClayGpuBatch* batch,
        uint32_t binding,
        ClayGpuImageHandle image,
        uint32_t access, /* ClayGpuAccess */
        const ClayGpuSamplerDesc* sampler_or_null);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_push_constants)(
        ClayGpuBatch* batch,
        const void* bytes,
        uint32_t size_bytes); /* Must be <= CLAY_GPU_MAX_PUSH_CONSTANT_BYTES */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_dispatch)(
        ClayGpuBatch* batch,
        uint32_t group_count_x,
        uint32_t group_count_y,
        uint32_t group_count_z);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_dispatch_indirect)(
        ClayGpuBatch* batch,
        ClayGpuBufferHandle args_buffer,
        uint64_t offset_bytes);

    /** Fills a 4-byte-aligned buffer range with `data_word` (pass `size_bytes == 0` for whole buffer). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_fill_buffer)(
        ClayGpuBatch* batch,
        ClayGpuBufferHandle buffer,
        uint64_t offset_bytes,
        uint64_t size_bytes,
        uint32_t data_word);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_copy_buffer)(
        ClayGpuBatch* batch,
        ClayGpuBufferHandle src_buffer,
        uint64_t src_offset_bytes,
        ClayGpuBufferHandle dst_buffer,
        uint64_t dst_offset_bytes,
        uint64_t size_bytes);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_clear_image)(
        ClayGpuBatch* batch,
        ClayGpuImageHandle image,
        ClayColor4 clear_color);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_copy_image)(
        ClayGpuBatch* batch,
        ClayGpuImageHandle src_image,
        ClayGpuImageHandle dst_image);

    /** Emits automatic Synchronization2 SHADER_WRITE -> SHADER_READ|WRITE barrier. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_barrier)(
        ClayGpuBatch* batch);

    /**
     * Explicit compute-write -> renderer-read barrier handoff for zero-copy
     * strand, particle, instance, and volume buffers/images consumed by
     * ClayRaster and ClayRay.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cmd_compute_to_render_barrier)(
        ClayGpuBatch* batch,
        const ClayGpuBufferHandle* buffers_or_null,
        uint32_t buffer_count,
        const ClayGpuImageHandle* images_or_null,
        uint32_t image_count,
        uint32_t consume_flags); /* Bitmask of ClayGpuRenderConsumeFlags */

    /**
     * Submits and destroys `batch`. On success `batch` is consumed even if
     * `wait_for_completion == CLAY_FALSE`. `out_fence_serial` is optional.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *submit_batch)(
        ClayGpuBatch* batch,
        ClayBool wait_for_completion,
        uint64_t* out_fence_serial,
        ClayErrorBuffer* out_error);

    /** Cancels and frees an unsubmitted batch without dispatching GPU work. */
    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *discard_batch)(
        ClayGpuBatch* batch);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *wait_serial)(
        ClayOwnerToken owner,
        uint64_t fence_serial);

    /** Non-blocking completion check for a submitted batch fence serial. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *is_serial_complete)(
        ClayOwnerToken owner,
        uint64_t fence_serial,
        ClayBool* out_complete);

    /* ---- Zero-Copy Scene & UI Interop ---- */

    /**
     * Borrows read-only GPU buffers (positions, indices, optional normals, UVs,
     * and tangents) for a scene MeshObject in REST or EVALUATED mode.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *borrow_scene_mesh_buffers)(
        ClayOwnerToken owner,
        const char* prim_path,
        uint32_t source_mode, /* ClayGpuMeshSourceMode */
        ClayBorrowedMeshBuffers* out_buffers,
        ClayErrorBuffer* out_error);

    /**
     * Borrows a read-only GPU storage buffer for a mesh primvar (e.g. "pinWeight").
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *borrow_scene_mesh_primvar_buffer)(
        ClayOwnerToken owner,
        const char* prim_path,
        const char* primvar_name,
        ClayGpuBufferHandle* out_buf,
        uint32_t* out_count,
        uint32_t* out_stride_bytes,
        ClayErrorBuffer* out_error);

    /**
     * Exposes a sampled 2D `ClayGpuImageHandle` as a zero-copy UI texture for
     * `clay.ui` panels. Returns CLAY_ERR_UNSUPPORTED in headless mode.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *as_ui_texture)(
        ClayOwnerToken owner,
        ClayGpuImageHandle image,
        ClayUiTextureHandle* out_texture,
        ClayErrorBuffer* out_error);
} ClayGpuComputeApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_GPU_COMPUTE_H */
