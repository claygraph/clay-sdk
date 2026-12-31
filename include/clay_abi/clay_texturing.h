/**
 * @file clay_abi/clay_texturing.h
 * @brief Canonical C11 ABI for GPU/CPU procedural texture generators, mesh-to-
 *        texture bakers, image filters, material texture targets, and image I/O
 *        — "clay.texturing" (Host ABI 1.0).
 *
 * Uses unified ClayPixelFormat from clay_types.h. Asset path resolution belongs
 * to "clay.assets".
 */
#ifndef CLAY_ABI_CLAY_TEXTURING_H
#define CLAY_ABI_CLAY_TEXTURING_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_TEXTURING "clay.texturing"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayTextureComponentKind {
    CLAY_TEX_COMPONENT_RGB = 0,
    CLAY_TEX_COMPONENT_R = 1,
    CLAY_TEX_COMPONENT_G = 2,
    CLAY_TEX_COMPONENT_B = 3,
    CLAY_TEX_COMPONENT_A = 4
} ClayTextureComponentKind;

typedef struct ClayTextureParamKV {
    uint32_t struct_size;
    const char* key_utf8;
    double number_value;
    const char* string_value_utf8;
} ClayTextureParamKV;

typedef struct ClayTextureMeshView {
    uint32_t struct_size;
    const ClayVec3* positions;
    const ClayVec3* normals;          /* Optional */
    const ClayVec2* uvs;              /* Optional */
    uint64_t vertex_count;
    const uint32_t* triangle_indices; /* 3 * triangle_count, optional */
    uint64_t triangle_count;
} ClayTextureMeshView;

typedef struct ClayTextureImageBuffer {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    uint32_t format;    /* ClayPixelFormat */
    uint8_t* pixels;    /* Owned by caller; length == byte_size */
    uint64_t byte_size;
} ClayTextureImageBuffer;

typedef struct ClayTextureGenRequest {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    uint64_t seed;
    const ClayTextureMeshView* mesh; /* Optional: non-NULL for mesh-to-texture bakers */
    const ClayTextureParamKV* params;
    uint64_t param_count;
    CLAY_THREAD_SAFE
    ClayBool (CLAY_EXT_CALL *is_cancelled)(void* host_ctx);
    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *report_progress)(void* host_ctx, float progress, const char* status_utf8);
    void* host_ctx;
} ClayTextureGenRequest;

typedef ClayStatus (CLAY_EXT_CALL *ClayTextureGenerateCpuFn)(
    void* user_data,
    const ClayTextureGenRequest* request,
    ClayTextureImageBuffer* out_image,
    ClayErrorBuffer* out_error);

typedef ClayStatus (CLAY_EXT_CALL *ClayTextureGenerateGpuFn)(
    void* user_data,
    const ClayTextureGenRequest* request,
    ClayGpuImageHandle out_gpu_image,
    ClayErrorBuffer* out_error);

typedef ClayStatus (CLAY_EXT_CALL *ClayTextureFilterCpuFn)(
    void* user_data,
    const ClayTextureImageBuffer* input_image,
    const ClayTextureParamKV* params,
    uint64_t param_count,
    ClayTextureImageBuffer* out_image,
    ClayErrorBuffer* out_error);

typedef ClayStatus (CLAY_EXT_CALL *ClayTextureFilterGpuFn)(
    void* user_data,
    ClayGpuImageHandle in_gpu_image,
    uint32_t width,
    uint32_t height,
    uint32_t format, /* ClayPixelFormat */
    const ClayTextureParamKV* params,
    uint64_t param_count,
    ClayGpuImageHandle out_gpu_image,
    ClayErrorBuffer* out_error);

typedef struct ClayTextureGeneratorDesc {
    uint32_t struct_size;
    const char* generator_id_utf8;
    const char* display_name_utf8;
    const char* category_utf8;     /* e.g. "Noise", "Pattern", "MeshBake" */
    const char* default_role_utf8; /* e.g. "albedo", "roughness", "ao", "curvature" */
    uint32_t output_format;        /* ClayPixelFormat */
    ClayBool requires_mesh;
    ClayBool supports_gpu;         /* CLAY_TRUE if generate_gpu is implemented */
    uint8_t reserved0[2];
    void* user_data;
    CLAY_THREAD_EVAL_WORKER
    ClayTextureGenerateCpuFn generate_cpu; /* Optional if generate_gpu is set */
    CLAY_THREAD_MAIN_ONLY
    ClayTextureGenerateGpuFn generate_gpu; /* Optional zero-copy GPU path */
} ClayTextureGeneratorDesc;

typedef struct ClayTextureFilterDesc {
    uint32_t struct_size;
    const char* filter_id_utf8;
    const char* display_name_utf8;
    const char* category_utf8;
    ClayBool supports_gpu;         /* CLAY_TRUE if apply_gpu is implemented */
    uint8_t reserved0[3];
    void* user_data;
    CLAY_THREAD_EVAL_WORKER
    ClayTextureFilterCpuFn apply_cpu; /* Optional if apply_gpu is set */
    CLAY_THREAD_MAIN_ONLY
    ClayTextureFilterGpuFn apply_gpu; /* Optional zero-copy GPU path */
} ClayTextureFilterDesc;

typedef struct ClayMaterialTextureTargetInfo {
    uint32_t struct_size;
    const char* material_prim_path;
    const char* channel_name;        /* Canonical OpenPBR surface input name */
    const char* key;                 /* Unique target key (e.g. "<material>|<channel>") */
    const char* file_property_path;  /* USD file property path when bound, else "" */
    const char* authored_asset_path; /* Authored USD asset path when bound, else "" */
    const char* resolved_file_path;  /* Resolved filesystem/asset path when bound, else "" */
    const char* uv_primvar_name;     /* Bound UV primvar name if authored, else "" */
    int32_t uv_set_index;            /* Resolved mesh UV set slot index, or -1 if unmatched */
    uint32_t component_kind;         /* ClayTextureComponentKind */
    ClayBool is_srgb;                /* CLAY_TRUE = sRGB, CLAY_FALSE = RawLinear */
    ClayBool has_existing_texture;   /* CLAY_TRUE if an existing texture is bound */
    uint8_t reserved0[2];
} ClayMaterialTextureTargetInfo;

typedef ClayStatus (CLAY_EXT_CALL *ClayMaterialTextureTargetsVisitorFn)(
    void* user_data,
    const ClayMaterialTextureTargetInfo* targets,
    uint32_t count);

typedef struct ClayDecodedTextureView {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    uint32_t format;            /* ClayPixelFormat */
    int32_t bits_per_component; /* 8, 16, 32, or 0 if unknown */
    ClayBool is_srgb;
    ClayBool is_floating_point;
    uint8_t reserved0[2];
    const uint8_t* rgba8;       /* RGBA8 pixels (width * height * 4 bytes) */
    uint64_t rgba8_byte_size;
    const float* rgba32f;       /* Optional RGBA32F pixels (width * height * 4 floats) for HDR/EXR */
    uint64_t rgba32f_float_count;
} ClayDecodedTextureView;

typedef ClayStatus (CLAY_EXT_CALL *ClayDecodedTextureVisitorFn)(
    void* user_data,
    const ClayDecodedTextureView* texture);

/**
 * Host ABI 1.0 texturing service table ("clay.texturing").
 * Thread-safety: registration, GPU evaluation, and scene target queries are
 * CLAY_THREAD_MAIN_ONLY; decode_texture_asset and write_texture_file are
 * CLAY_THREAD_SAFE when ctx_or_null is NULL.
 */
typedef struct ClayTexturingApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_generator)(
        ClayOwnerToken owner,
        const ClayTextureGeneratorDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_generator)(
        ClayOwnerToken owner,
        const char* generator_id_utf8);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_filter)(
        ClayOwnerToken owner,
        const ClayTextureFilterDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_filter)(
        ClayOwnerToken owner,
        const char* filter_id_utf8);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *evaluate_generator_gpu)(
        ClayOwnerToken owner,
        const char* generator_id_utf8,
        const ClayTextureGenRequest* request,
        ClayGpuImageHandle out_gpu_image,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *apply_filter_gpu)(
        ClayOwnerToken owner,
        const char* filter_id_utf8,
        ClayGpuImageHandle in_gpu_image,
        const ClayTextureParamKV* params,
        uint64_t param_count,
        ClayGpuImageHandle out_gpu_image,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *list_material_texture_targets)(
        ClayCommandContext* ctx_or_null,
        const char* mesh_prim_path,
        void* user_data,
        ClayMaterialTextureTargetsVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *decode_texture_asset)(
        ClayCommandContext* ctx_or_null,
        const char* asset_or_file_path,
        uint32_t max_dimension_or_zero,
        void* user_data,
        ClayDecodedTextureVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *write_texture_file)(
        ClayCommandContext* ctx_or_null,
        const char* file_path,
        uint32_t width,
        uint32_t height,
        uint32_t format, /* ClayPixelFormat */
        const uint8_t* pixels,
        uint64_t byte_size,
        ClayErrorBuffer* out_error);
} ClayTexturingApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_TEXTURING_H */
