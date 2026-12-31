/**
 * @file clay_abi/clay_render_primitives.h
 * @brief Canonical C11 ABI for GPU/CPU procedural render primitives —
 *        "clay.render_primitives" (Host ABI 1.0).
 *
 * Pure C11, zero STL/OpenUSD/Vulkan headers. Extensions submit zero-copy
 * ClayGpuBufferHandle / ClayGpuImageHandle leases (from "clay.gpu_compute")
 * or optional CPU host arrays for Strands/Hair Curves, Particles/Sprites/Ribbons,
 * Procedural GPU Mesh Instance Batches, and Sparse ('VOL8') / Dense 3D Volumes.
 *
 * All submitted primitives feed both ClayRaster and ClayRay through the shared
 * render scene pipeline and preserve O(1) GPU picking. Owned handles are
 * automatically released when the owning extension unloads.
 */
#ifndef CLAY_ABI_CLAY_RENDER_PRIMITIVES_H
#define CLAY_ABI_CLAY_RENDER_PRIMITIVES_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_RENDER_PRIMITIVES "clay.render_primitives"

/* ========================================================================= */
/* Exact Binary 'VOL8' Sparse Volume ABI Constants                           */
/* ========================================================================= */

/** FourCC magic 'VOL8' (0x564F4C38u) identifying 2-level 8^3 sparse brick volumes. */
#define CLAY_SPARSE_VOLUME_MAGIC 0x564F4C38u
#define CLAY_SPARSE_VOLUME_VERSION 1u
#define CLAY_SPARSE_VOLUME_BRICK_DIM 8u
#define CLAY_SPARSE_VOLUME_BRICK_VOXELS 512u
#define CLAY_SPARSE_VOLUME_MAX_BRICKS 65536u

/** ClaySparseVolumeHeader::flags bitfield. */
#define CLAY_SPARSE_VOLUME_FLAG_FP16 (1u << 0)
#define CLAY_SPARSE_VOLUME_FLAG_TWO_CHANNEL (1u << 1)
#define CLAY_SPARSE_VOLUME_FLAG_TEMP_KELVIN (1u << 2)

/** ClaySparseBrickDesc::flags bitfield. */
#define CLAY_SPARSE_BRICK_FLAG_ACTIVE (1u << 0)

CLAY_ABI_BEGIN_DECLS

/** Opaque owner-scoped handle to a registered render primitive stream (CLAY_INVALID_HANDLE == invalid). */
typedef uint64_t ClayRenderPrimitiveHandle;

typedef enum ClayRenderStrandBasis {
    CLAY_RENDER_STRAND_BASIS_LINEAR = 0,
    CLAY_RENDER_STRAND_BASIS_CATMULL_ROM = 1,
    CLAY_RENDER_STRAND_BASIS_BSPLINE = 2
} ClayRenderStrandBasis;

typedef enum ClayRenderParticleMode {
    CLAY_RENDER_PARTICLE_SPHERE_IMPOSTOR = 0,
    CLAY_RENDER_PARTICLE_CAMERA_SPRITE = 1,
    CLAY_RENDER_PARTICLE_VELOCITY_STRETCHED = 2,
    CLAY_RENDER_PARTICLE_RIBBON = 3
} ClayRenderParticleMode;

typedef enum ClayRenderVolumeLayout {
    CLAY_RENDER_VOLUME_LAYOUT_DENSE_3D_IMAGE = 0,
    CLAY_RENDER_VOLUME_LAYOUT_SPARSE_BRICK_8X8X8 = 1
} ClayRenderVolumeLayout;

/* ========================================================================= */
/* Exact Binary 'VOL8' GPU Sparse Volume Structs                             */
/* Binary-identical to ClayRay GPUSparseBrickDesc (32B) and                  */
/* GPUSparseVolumeHeader (80B). Do NOT add struct_size or reorder fields.    */
/* ========================================================================= */

/** 32-byte active brick descriptor (Layout 1: 8^3 sparse brick tree). */
typedef struct ClaySparseBrickDesc {
    int32_t brick_coord[3];
    uint32_t voxel_offset;
    float min_density;
    float max_density;
    float max_emission;
    uint32_t flags; /* bit 0: CLAY_SPARSE_BRICK_FLAG_ACTIVE */
} ClaySparseBrickDesc;

/** 80-byte 2-level sparse brick volume header (Layout 1: 'VOL8'). */
typedef struct ClaySparseVolumeHeader {
    uint32_t magic;            /* CLAY_SPARSE_VOLUME_MAGIC ('VOL8') */
    uint32_t version;          /* CLAY_SPARSE_VOLUME_VERSION (1u) */
    uint32_t flags;            /* CLAY_SPARSE_VOLUME_FLAG_* bitmask */
    uint32_t active_brick_count;
    uint32_t brick_grid_dims[3];
    uint32_t brick_table_offset;
    uint32_t super_grid_dims[3];
    uint32_t super_table_offset;
    int32_t min_brick_coord[3];
    uint32_t brick_descs_offset;
    float global_max_density;
    float global_min_density;
    uint32_t pad0;
    uint32_t pad1;
} ClaySparseVolumeHeader;

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(ClaySparseBrickDesc) == 32u,
               "ClaySparseBrickDesc must be exactly 32 bytes.");
_Static_assert(sizeof(ClaySparseVolumeHeader) == 80u,
               "ClaySparseVolumeHeader must be exactly 80 bytes.");
#endif

/* ========================================================================= */
/* Arbitrary Per-Primitive / Per-Point GPU or Host Primvar Attachment        */
/* ========================================================================= */

/**
 * Arbitrary primvar buffer bound to a strand or particle stream for custom
 * surface, hair, or VFX shader evaluation.
 */
typedef struct ClayRenderPrimvarBufferDesc {
    uint32_t struct_size;
    const char* name;                 /* Primvar name (e.g. "groomRootUV", "age", "melanin") */
    uint32_t domain;                  /* ClayPrimvarDomain (VERTEX, UNIFORM, CONSTANT, ...) */
    uint32_t value_type;              /* ClayValueType */
    uint32_t element_count;
    uint32_t stride_bytes;            /* 0 == tightly packed according to value_type */
    ClayGpuBufferHandle gpu_buffer;   /* Zero-copy GPU buffer handle or CLAY_INVALID_HANDLE */
    const void* host_data;            /* Optional CPU fallback when gpu_buffer == 0 */
    uint64_t host_size_bytes;
} ClayRenderPrimvarBufferDesc;

/* ========================================================================= */
/* Render Primitive Stream Descriptors                                       */
/* ========================================================================= */

/**
 * Strands / Hair Curves stream (SoA, BDA-pulled on GPU or uploaded from host).
 * Provide either zero-copy GPU buffer handles (`points_xyz_radius`, `curve_offsets`)
 * OR CPU host fallback arrays (`host_points_xyz_radius`, `host_curve_offsets`).
 */
typedef struct ClayRenderStrandDesc {
    uint32_t struct_size;
    const char* owner_prim_path;              /* Maps into picker instance slot paths */
    ClayMat4 object_to_world;
    ClayGpuBufferHandle points_xyz_radius;    /* float4[vertex_count]: (x, y, z, radius) */
    ClayGpuBufferHandle curve_offsets;        /* uint32[curve_count + 1] */
    ClayGpuBufferHandle tangents_or_zero;     /* Optional float4[vertex_count] */
    ClayGpuBufferHandle uvs_or_zero;          /* Optional float2[vertex_count]: (root_to_tip, strand_hash) */
    ClayGpuBufferHandle colors_or_zero;       /* Optional uint32 rgba8[vertex_count] */
    ClayGpuBufferHandle indirect_draw_buffer; /* Optional GPU indirect strand count / draw args buffer */
    uint32_t curve_count;
    uint32_t vertex_count;
    uint32_t basis;                           /* ClayRenderStrandBasis */
    ClayBool cast_shadows;
    uint8_t reserved0[3];
    const char* material_prim_path;           /* OpenPBR, Hair Marschner, or bound material prim */
    const char* custom_shader_id;             /* Optional registered "clay.shader" ID override */
    ClayBBox3 local_bounds;
    const ClayRenderPrimvarBufferDesc* primvars; /* Optional arbitrary per-strand/per-point primvars */
    uint32_t primvar_count;
    uint32_t reserved1;

    /* Optional CPU host upload fallbacks (NULL when using zero-copy GPU handles). */
    const float* host_points_xyz_radius;      /* 4 * vertex_count floats: (x, y, z, radius) */
    const uint32_t* host_curve_offsets;       /* curve_count + 1 uint32 offsets */
    const float* host_tangents;               /* Optional 4 * vertex_count floats */
    const float* host_uvs;                    /* Optional 2 * vertex_count floats */
    const uint32_t* host_colors_rgba8;        /* Optional vertex_count packed RGBA8 */
} ClayRenderStrandDesc;

/**
 * Particles / Points / Sprites / Ribbons stream.
 * Provide either zero-copy GPU buffer handle `pos_radius` OR CPU fallback `host_pos_radius`.
 */
typedef struct ClayRenderParticleDesc {
    uint32_t struct_size;
    const char* owner_prim_path;
    ClayMat4 object_to_world;
    uint32_t mode;                              /* ClayRenderParticleMode */
    uint32_t max_count;
    ClayGpuBufferHandle pos_radius;             /* float4[max_count]: (x, y, z, radius) */
    ClayGpuBufferHandle vel_rot_or_zero;        /* Optional float4[max_count]: (vx, vy, vz, roll_rad) */
    ClayGpuBufferHandle color_rgba8_or_zero;    /* Optional uint32[max_count] */
    ClayGpuBufferHandle sprite_frame_or_zero;   /* Optional uint32[max_count] */
    ClayGpuBufferHandle indirect_count_or_zero; /* Optional uint32 GPU count buffer */
    ClayBool cast_shadows;
    uint8_t reserved0[3];
    uint32_t reserved1;
    const char* material_prim_path;
    const char* custom_shader_id;               /* Optional registered "clay.shader" ID override */
    ClayBBox3 local_bounds;
    const ClayRenderPrimvarBufferDesc* primvars; /* Optional per-particle primvar buffers */
    uint32_t primvar_count;
    uint32_t reserved2;

    /* Optional CPU host upload fallbacks (NULL when using zero-copy GPU handles). */
    const float* host_pos_radius;               /* 4 * max_count floats: (x, y, z, radius) */
    const float* host_vel_rot;                  /* Optional 4 * max_count floats: (vx, vy, vz, roll_rad) */
    const uint32_t* host_color_rgba8;           /* Optional max_count packed RGBA8 */
    const uint32_t* host_sprite_frame;          /* Optional max_count uint32 */
} ClayRenderParticleDesc;

/**
 * Procedural GPU Mesh Instance Batch.
 * Provide either zero-copy GPU buffer handle `transforms_3x4` OR CPU fallback `host_transforms_3x4`.
 */
typedef struct ClayRenderInstanceBatchDesc {
    uint32_t struct_size;
    const char* owner_prim_path;
    const char* prototype_mesh_prim_path;
    ClayGpuBufferHandle transforms_3x4;         /* float[12 * max_count] row-major mat3x4 (48B/inst) */
    ClayGpuBufferHandle custom_vec4_or_zero;    /* Optional float4[max_count] readable by shaders */
    ClayGpuBufferHandle indirect_count_or_zero; /* Optional uint32 GPU count buffer */
    uint32_t max_count;
    ClayBool cast_shadows;
    uint8_t reserved0[3];
    const char* override_material_path;         /* Optional material prim override */
    const char* custom_shader_id;               /* Optional registered "clay.shader" ID override */
    ClayBBox3 world_bounds;

    /* Optional CPU host upload fallbacks (NULL when using zero-copy GPU handles). */
    const float* host_transforms_3x4;           /* 12 * max_count floats row-major mat3x4 */
    const float* host_custom_vec4;              /* Optional 4 * max_count floats */
} ClayRenderInstanceBatchDesc;

/**
 * Named 3D volume grid channel descriptor for multi-field volumes
 * (density, temperature, velocity, albedo).
 */
typedef struct ClayRenderVolumeFieldDesc {
    uint32_t struct_size;
    const char* field_name;                     /* Optional custom grid name */
    ClayGpuImageHandle image_3d;                /* Layout 0 dense 3D image or CLAY_INVALID_HANDLE */
    ClayGpuBufferHandle sparse_header_buf;      /* Layout 1 'VOL8' header or CLAY_INVALID_HANDLE */
    ClayGpuBufferHandle sparse_brick_pool;      /* Layout 1 voxel brick pool or CLAY_INVALID_HANDLE */
    uint32_t host_dim_x;
    uint32_t host_dim_y;
    uint32_t host_dim_z;
    uint32_t host_channels;                     /* 1 = scalar, 3 = vec3, 4 = vec4 */
    const float* host_data_f32;
    const void* host_sparse_header_bytes;
    uint64_t host_sparse_header_size_bytes;
    const void* host_sparse_brick_pool_bytes;
    uint64_t host_sparse_brick_pool_size_bytes;
} ClayRenderVolumeFieldDesc;

/**
 * Sparse ('VOL8') or Dense 3D Volume Grid.
 *
 * Layout 0 (DENSE_3D_IMAGE): bind `density_img3d` (and optional `emission_img3d`),
 * or provide multi-field descriptors (`density_field`, `temperature_field`,
 * `velocity_field`, `albedo_field`), or CPU host fallback arrays.
 * Layout 1 (SPARSE_BRICK_8X8X8): bind `sparse_header_buf` (ClaySparseVolumeHeader +
 * tables + ClaySparseBrickDesc[]) and `sparse_brick_pool`, or multi-field sparse
 * descriptors, or CPU host fallback buffers.
 */
typedef struct ClayRenderVolumeDesc {
    uint32_t struct_size;
    const char* owner_prim_path;
    ClayMat4 index_to_world;
    ClayMat4 world_to_index;
    uint32_t layout;                            /* ClayRenderVolumeLayout */
    ClayBool cast_shadows;
    uint8_t reserved0[3];

    /* Primary zero-copy GPU handles */
    ClayGpuImageHandle density_img3d;           /* Layout 0: R16F or RGBA16F (density, temp, ...) */
    ClayGpuImageHandle emission_img3d;          /* Optional Layout 0 emission/velocity */
    ClayGpuBufferHandle sparse_header_buf;      /* Layout 1: 'VOL8' header + brick tables + descs */
    ClayGpuBufferHandle sparse_brick_pool;      /* Layout 1: dense 8^3 brick voxel pool (FP16/FP32) */

    /* Optional named multi-field grid descriptors (NULL when unused) */
    const ClayRenderVolumeFieldDesc* density_field;
    const ClayRenderVolumeFieldDesc* temperature_field;
    const ClayRenderVolumeFieldDesc* velocity_field;
    const ClayRenderVolumeFieldDesc* albedo_field;

    /* Optional material / custom volume shader bindings */
    const char* material_prim_path;
    const char* custom_volume_shader_id;        /* Registered CLAY_SHADER_TIER_VOLUME shader ID */

    /* Optical parameters */
    ClayVec3 scatter_albedo;
    float density_scale;
    float anisotropy_g;                         /* Henyey-Greenstein g in (-1, 1) */
    float emission_scale;
    float majorant_density;
    ClayBBox3 local_bounds;

    /* Optional CPU host upload fallbacks (NULL/0 when using zero-copy GPU handles). */
    uint32_t host_dim_x;
    uint32_t host_dim_y;
    uint32_t host_dim_z;
    const float* host_density_f32;              /* Optional host_dim_x * host_dim_y * host_dim_z floats */
    const float* host_emission_rgb_f32;         /* Optional 3 * host_dim_x * host_dim_y * host_dim_z floats */
    const void* host_sparse_header_bytes;       /* Optional Layout 1 CPU fallback 'VOL8' header payload */
    uint64_t host_sparse_header_size_bytes;
    const void* host_sparse_brick_pool_bytes;   /* Optional Layout 1 CPU fallback voxel brick pool */
    uint64_t host_sparse_brick_pool_size_bytes;
} ClayRenderVolumeDesc;

/* ========================================================================= */
/* Canonical Render Primitives Service Table                                 */
/* ========================================================================= */

/**
 * Host ABI 1.0 render primitives service table ("clay.render_primitives").
 * Thread-safety: all submission and removal calls are CLAY_THREAD_MAIN_ONLY.
 *
 * Upsert semantics: pass `*handle_in_out == CLAY_INVALID_HANDLE` to allocate a
 * new handle (written back on success), or pass an existing handle owned by
 * `owner` to update it in place and advance its revision.
 */
typedef struct ClayRenderPrimitivesApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *upsert_strands)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle* handle_in_out,
        const ClayRenderStrandDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *remove_strands)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle handle);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *upsert_particles)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle* handle_in_out,
        const ClayRenderParticleDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *remove_particles)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle handle);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *upsert_instance_batch)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle* handle_in_out,
        const ClayRenderInstanceBatchDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *remove_instance_batch)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle handle);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *upsert_volume)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle* handle_in_out,
        const ClayRenderVolumeDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *remove_volume)(
        ClayOwnerToken owner,
        ClayRenderPrimitiveHandle handle);
} ClayRenderPrimitivesApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_RENDER_PRIMITIVES_H */
