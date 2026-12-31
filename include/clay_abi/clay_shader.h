/**
 * @file clay_abi/clay_shader.h
 * @brief Canonical C11 ABI for Unified GLSL Surface, VFX/NPR, and Volume
 *        Shaders — "clay.shader" (Host ABI 1.0).
 *
 * Pure C11, zero STL/OpenUSD/Vulkan headers. Registered shaders compile in the
 * host via the in-tree SPIR-V compiler against `sdk/shaders/clay_surface_api.glsl`
 * and hot-swap atomically across ClayRaster and ClayRay with zero base
 * uber-shader recompilation.
 */
#ifndef CLAY_ABI_CLAY_SHADER_H
#define CLAY_ABI_CLAY_SHADER_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_SHADER "clay.shader"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayShaderTier {
    CLAY_SHADER_TIER_SURFACE_OPENPBR = 0, /* Unified surface shader (ClayRaster + ClayRay) */
    CLAY_SHADER_TIER_RASTER_VFX = 1,      /* Forward ClayRaster VFX/NPR + optional surface fallback */
    CLAY_SHADER_TIER_VOLUME = 2           /* Volumetric shader implementing clayEvaluateVolume */
} ClayShaderTier;

typedef enum ClayShaderBlendPreset {
    CLAY_SHADER_BLEND_OPAQUE = 0,
    CLAY_SHADER_BLEND_ALPHA_BLEND = 1,
    CLAY_SHADER_BLEND_PREMULT_ALPHA = 2,
    CLAY_SHADER_BLEND_ADDITIVE = 3,
    CLAY_SHADER_BLEND_MULTIPLY = 4
} ClayShaderBlendPreset;

typedef enum ClayShaderParamType {
    CLAY_SHADER_PARAM_FLOAT = 0,
    CLAY_SHADER_PARAM_VEC2 = 1,
    CLAY_SHADER_PARAM_VEC3 = 2,
    CLAY_SHADER_PARAM_VEC4 = 3,
    CLAY_SHADER_PARAM_INT = 4,
    CLAY_SHADER_PARAM_BOOL = 5,
    CLAY_SHADER_PARAM_COLOR3 = 6,
    CLAY_SHADER_PARAM_COLOR4 = 7,
    CLAY_SHADER_PARAM_TEXTURE2D = 8
} ClayShaderParamType;

typedef enum ClayShaderCompileStatus {
    CLAY_SHADER_COMPILE_PENDING = 0,
    CLAY_SHADER_COMPILE_READY = 1,
    CLAY_SHADER_COMPILE_FAILED = 2
} ClayShaderCompileStatus;

/** Parameter metadata enabling Material Inspector UI auto-generation. */
typedef struct ClayShaderParamDesc {
    uint32_t struct_size;
    const char* name;
    const char* display_name;
    const char* group;          /* Optional Material Inspector section/group name */
    const char* tooltip;        /* Optional tooltip string */
    uint32_t type;              /* ClayShaderParamType */
    float default_floats[4];
    int32_t default_int;
    float min_value;
    float max_value;
    float step_size;            /* UI drag step hint (0 == host default) */
    ClayBool has_range;         /* CLAY_TRUE to clamp/slider between min_value..max_value */
    uint8_t reserved0[3];
} ClayShaderParamDesc;

typedef struct ClayShaderDesc {
    uint32_t struct_size;
    const char* shader_id;
    const char* display_name;
    uint32_t tier;                      /* ClayShaderTier */
    uint32_t blend_preset;              /* ClayShaderBlendPreset (used by RASTER_VFX) */
    const char* glsl_source;            /* UTF-8 GLSL implementing tier entrypoint */
    const char* fallback_surface_glsl;  /* Optional OpenPBR fallback for ClayRay when tier == RASTER_VFX */
    const ClayShaderParamDesc* params;
    uint32_t param_count;
    ClayBool double_sided;              /* CLAY_TRUE to disable backface culling (RASTER_VFX) */
    ClayBool writes_depth;              /* CLAY_TRUE to write depth (RASTER_VFX) */
    uint8_t reserved0[2];
} ClayShaderDesc;

/**
 * Descriptor for registering a bindless 2D texture handle usable with
 * CLAY_SHADER_PARAM_TEXTURE2D and `claySampleTexture2D(...)`.
 * Provide either a zero-copy `gpu_image` from "clay.gpu_compute" OR `asset_path`.
 */
typedef struct ClayShaderTextureDesc {
    uint32_t struct_size;
    ClayGpuImageHandle gpu_image;       /* Optional GPU image lease (CLAY_INVALID_HANDLE if asset_path) */
    const char* asset_path;             /* Optional UTF-8 asset/file path (NULL if gpu_image) */
    ClayBool is_srgb;
    ClayBool generate_mips;
    uint8_t reserved0[2];
} ClayShaderTextureDesc;

/**
 * Host ABI 1.0 custom shader service table ("clay.shader").
 * Thread-safety: registration, binding, texture registration, and parameter
 * updates are CLAY_THREAD_MAIN_ONLY; status queries are CLAY_THREAD_SAFE.
 */
typedef struct ClayShaderApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_shader)(
        ClayOwnerToken owner,
        const ClayShaderDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_shader)(
        ClayOwnerToken owner,
        const char* shader_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *update_shader_source)(
        ClayOwnerToken owner,
        const char* shader_id,
        const char* glsl_source,
        const char* fallback_surface_glsl, /* Optional; may be NULL */
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *bind_material_shader)(
        ClayOwnerToken owner,
        const char* material_prim_path,
        const char* shader_id,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unbind_material_shader)(
        ClayOwnerToken owner,
        const char* material_prim_path);

    /**
     * Uploads a tightly packed shader parameter blob (up to 256 bytes inline in
     * ClayShaderParams.slots, or extended BDA storage) for a bound material prim.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_material_shader_params)(
        ClayOwnerToken owner,
        const char* material_prim_path,
        const void* param_bytes,
        uint64_t param_size_bytes,
        ClayErrorBuffer* out_error);

    /**
     * Reads back the currently bound shader parameter blob for a material prim
     * into `out_param_bytes`.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_material_shader_params)(
        ClayOwnerToken owner,
        const char* material_prim_path,
        ClayByteWriter* out_param_bytes,
        ClayErrorBuffer* out_error);

    /**
     * Registers a GPU image or asset texture into the renderer's bindless
     * texture table, writing the resulting bindless ID into `*out_tex_id`
     * (passable directly to `CLAY_SHADER_PARAM_TEXTURE2D` / `claySampleTexture2D`).
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_shader_texture)(
        ClayOwnerToken owner,
        const ClayShaderTextureDesc* desc,
        uint32_t* out_tex_id,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_shader_texture)(
        ClayOwnerToken owner,
        uint32_t tex_id);

    /**
     * Queries asynchronous compilation status and optional compiler diagnostics
     * log for a registered custom shader. `out_log_utf8` may be NULL.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *query_shader_status)(
        ClayOwnerToken owner,
        const char* shader_id,
        uint32_t* out_compile_status,  /* ClayShaderCompileStatus */
        ClayByteWriter* out_log_utf8); /* Optional; may be NULL */
} ClayShaderApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_SHADER_H */
