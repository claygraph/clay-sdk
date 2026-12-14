/**
 * @file clay_texturing.h
 * @brief Public C11 ABI for custom procedural texture generators, mesh-to-texture
 *        bakers, and RGBA image filters — clay.texturing.v1 (ABI 1.9).
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_TEXTURING_H
#define CLAY_ABI_CLAY_TEXTURING_H

#include "clay_abi/clay_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CLAY_IFACE_TEXTURING_V1 "clay.texturing.v1"
#define CLAY_IFACE_TEXTURING_V1_VERSION 1u

typedef enum ClayTexturePixelFormat {
    CLAY_TEX_FMT_RGBA8 = 0,
    CLAY_TEX_FMT_RGBA32F = 1,
    CLAY_TEX_FMT_R16_UNORM = 2
} ClayTexturePixelFormat;

typedef struct ClayTextureParamKV {
    const char* key_utf8;
    double number_value;
    const char* string_value_utf8;
} ClayTextureParamKV;

typedef struct ClayTextureMeshView {
    uint32_t struct_size;
    const ClayVec3* positions;
    const ClayVec3* normals;      /* optional */
    const ClayVec2* uvs;          /* optional */
    uint64_t vertex_count;
    const uint32_t* triangle_indices; /* 3 * triangle_count, optional */
    uint64_t triangle_count;
} ClayTextureMeshView;

typedef struct ClayTextureImageBuffer {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    int32_t format;    /* ClayTexturePixelFormat */
    uint8_t* pixels;   /* owned by caller; length == byte_size */
    uint64_t byte_size;
} ClayTextureImageBuffer;

typedef struct ClayTextureGenRequest {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    uint64_t seed;
    const ClayTextureMeshView* mesh; /* optional: non-null for mesh-to-texture bakers */
    const ClayTextureParamKV* params;
    uint64_t param_count;
    int32_t (CLAY_EXT_CALL* is_cancelled)(void* host_ctx);
    void (CLAY_EXT_CALL* report_progress)(void* host_ctx, float progress, const char* status_utf8);
    void* host_ctx;
} ClayTextureGenRequest;

typedef int32_t (CLAY_EXT_CALL* ClayTextureGenerateFn)(
    void* user_data,
    const ClayTextureGenRequest* request,
    ClayTextureImageBuffer* out_image,
    ClayErrorBuffer* out_error);

typedef int32_t (CLAY_EXT_CALL* ClayTextureFilterFn)(
    void* user_data,
    const ClayTextureImageBuffer* input_image,
    const ClayTextureParamKV* params,
    uint64_t param_count,
    ClayTextureImageBuffer* out_image,
    ClayErrorBuffer* out_error);

typedef struct ClayTextureGeneratorDesc {
    uint32_t struct_size;
    const char* generator_id_utf8;
    const char* display_name_utf8;
    const char* category_utf8;   /* e.g. "Noise", "Pattern", "MeshBake" */
    const char* default_role_utf8; /* e.g. "albedo", "roughness", "ao", "curvature" */
    uint32_t requires_mesh;
    int32_t output_format;       /* ClayTexturePixelFormat */
    void* user_data;
    ClayTextureGenerateFn generate;
} ClayTextureGeneratorDesc;

typedef struct ClayTextureFilterDesc {
    uint32_t struct_size;
    const char* filter_id_utf8;
    const char* display_name_utf8;
    const char* category_utf8;
    void* user_data;
    ClayTextureFilterFn apply;
} ClayTextureFilterDesc;

typedef struct ClayTexturingApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL* register_generator)(
        ClayOwnerToken owner,
        const ClayTextureGeneratorDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL* unregister_generator)(
        ClayOwnerToken owner,
        const char* generator_id_utf8);

    int32_t (CLAY_EXT_CALL* register_filter)(
        ClayOwnerToken owner,
        const ClayTextureFilterDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL* unregister_filter)(
        ClayOwnerToken owner,
        const char* filter_id_utf8);
} ClayTexturingApiV1;

#ifdef __cplusplus
}
#endif

#endif /* CLAY_ABI_CLAY_TEXTURING_H */
