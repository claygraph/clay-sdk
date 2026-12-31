// =============================================================================
// clay_surface_api.glsl — Canonical Shared GLSL Surface, VFX & Volume Shader API
//
// Included automatically by Clay Graph's host SPIR-V compiler for custom shaders
// registered through `clay.shader` (Host ABI 1.0).
//
// Authoring Contracts
// -------------------
// 1) Tier 1 — Unified OpenPBR Surface Shader (CLAY_SHADER_TIER_SURFACE_OPENPBR):
//    Compiles identically for BOTH ClayRaster (deferred compute tile shade) and
//    ClayRay (VK_SHADER_STAGE_CALLABLE_BIT_KHR pipeline library).
//    Implement:
//
//      void clayEvaluateSurface(in ClaySurfaceContext ctx,
//                               in ClayShaderParams params,
//                               inout ClayOpenPbrSurface surf);
//
//    `surf` arrives pre-initialized with the material's baseline OpenPBR inputs
//    (or defaults via clayDefaultOpenPbrSurface(ctx.worldNormal)). Mutate any
//    fields on `surf`; ClayRaster and ClayRay both feed the resulting surface
//    into the shared OpenPBR 1.1.2 / Marschner hair BSDF, lights, IBL, and
//    shadow pipelines.
//
// 2) Tier 2 — ClayRaster Forward VFX / NPR Shader (CLAY_SHADER_TIER_RASTER_VFX):
//    Compiles into a forward fragment pass in ClayRaster with the shader's
//    declared ClayShaderBlendPreset. Implement:
//
//      vec4 clayEvaluateVfx(in ClaySurfaceContext ctx,
//                           in ClayShaderParams params);
//
//    Return linear HDR RGBA (rgb = radiance/color, a = coverage/opacity).
//    Use `claySampleSceneDepth(ctx.screenUV)` or
//    `claySampleLinearSceneDepth(ctx.screenUV)` for soft particles, depth fades,
//    and screen-space contact effects. Optionally provide `fallback_surface_glsl`
//    implementing `clayEvaluateSurface` so ClayRay displays a matching surface
//    approximation.
//
// 3) Tier 3 — Heterogeneous Volume Shader (CLAY_SHADER_TIER_VOLUME):
//    Compiles for volumetric ray marching and path-traced delta tracking across
//    ClayRaster and ClayRay. Implement:
//
//      ClayVolumeSample clayEvaluateVolume(in ClayVolumeContext ctx,
//                                          in ClayShaderParams params);
//
//    Return heterogeneous `density`, `scatteringAlbedo`, `emission`, and
//    Henyey-Greenstein `anisotropyG`.
//
// Stage Defines Provided by Host Wrappers
// ---------------------------------------
//   CLAY_SHADER_STAGE_RASTER   — defined when compiling ClayRaster surface pass
//   CLAY_SHADER_STAGE_RAYTRACE — defined when compiling ClayRay callable pass
//   CLAY_SHADER_STAGE_VFX      — defined when compiling ClayRaster VFX pass
//   CLAY_SHADER_STAGE_VOLUME   — defined when compiling volume shader pass
//   CLAY_HAS_BINDLESS_TEXTURES — defined when bindless `textures[]` is bound
//   CLAY_HAS_SCENE_DEPTH       — defined when `claySceneDepth` is bound
// =============================================================================

#ifndef CLAY_SURFACE_API_GLSL
#define CLAY_SURFACE_API_GLSL

const float CLAY_PI      = 3.14159265358979323846;
const float CLAY_TWO_PI  = 6.28318530717958647692;
const float CLAY_INV_PI  = 0.31830988618379067154;
const uint  CLAY_INVALID_TEXTURE_ID = 0xFFFFFFFFu;
const uint  CLAY_MAX_INLINE_PARAM_WORDS = 64u;

// -----------------------------------------------------------------------------
// Surface Shading Context (identical in ClayRaster & ClayRay)
// -----------------------------------------------------------------------------
struct ClaySurfaceContext {
    vec3 worldPos;          // Hit/shading position in world space
    vec3 objectPos;         // Hit/shading position in object/local space
    vec3 worldNormal;       // Interpolated unit shading normal in world space
    vec3 geoNormal;         // Unit geometric face normal in world space
    vec3 worldTangent;      // Unit shading tangent in world space
    vec3 worldBitangent;    // Unit shading bitangent in world space
    vec3 viewDir;           // Unit direction from surface point toward camera/ray origin
    vec2 uv0;               // Primary UV set (st)
    vec2 uv1;               // Secondary UV set (st1)
    vec2 dUV0dx;            // Screen-space UV0 x-derivative (zero in ray tracing)
    vec2 dUV0dy;            // Screen-space UV0 y-derivative (zero in ray tracing)
    vec4 vertexColor;       // Interpolated linear displayColor / vertex color (RGBA)
    vec4 instanceCustom;    // Per-instance custom_vec4 from instance batch (0 if unset)
    vec2 screenUV;          // Normalized viewport coordinates in [0, 1]
    float time;             // Scene evaluation time in seconds
    uint instanceId;        // Renderer instance slot index
    uint primitiveId;       // Primitive index (triangle, strand segment, or particle)
    bool frontFacing;       // True when viewing the front side of the primitive
};

// -----------------------------------------------------------------------------
// Unified OpenPBR 1.1.2 + Marschner/Chiang Hair Surface Output
// -----------------------------------------------------------------------------
struct ClayOpenPbrSurface {
    vec3 baseColor;                 // Diffuse / base albedo (linear RGB, [0, 1])
    float baseRoughness;            // Oren-Nayar diffuse roughness ([0, 1])
    float metallic;                 // Metallic weight ([0, 1])
    float roughness;                // Specular GGX roughness ([0, 1])
    vec3 specularColor;             // Specular tint (linear RGB, [0, 1])
    float specularWeight;           // Specular weight ([0, 1])
    float ior;                      // Dielectric index of refraction (default 1.5)
    float anisotropy;               // Specular anisotropy strength ([0, 1])
    float anisotropyRotation;       // Specular anisotropy rotation in turns ([0, 1])
    float clearcoat;                // Coat weight ([0, 1])
    float clearcoatRoughness;       // Coat roughness ([0, 1])
    vec3 normal;                    // World-space shading normal (initialized to ctx.worldNormal)
    vec3 emissiveColor;             // Emissive radiance (linear HDR RGB, >= 0)
    float occlusion;                // Ambient occlusion factor ([0, 1])
    float opacity;                  // Cutout / presence opacity ([0, 1])
    float subsurfaceWeight;         // Subsurface scattering weight ([0, 1])
    vec3 subsurfaceColor;           // Subsurface scattering albedo (linear RGB)
    float transmissionWeight;       // Specular transmission weight ([0, 1])
    float fuzzWeight;               // Sheen / fuzz weight ([0, 1])
    vec3 fuzzColor;                 // Sheen / fuzz tint (linear RGB)

    // Marschner / Chiang physically based hair lobe controls
    float hairMelanin;              // Melanin concentration ([0, 1])
    float hairMelaninRedness;       // Pheomelanin redness ratio ([0, 1])
    float hairLongitudinalRoughness;// Longitudinal roughness beta_M ([0.05, 1])
    float hairAzimuthalRoughness;   // Azimuthal roughness beta_N ([0.05, 1])
    float hairShift;                // Cuticle scale tilt angle in radians (~0.035)
    float hairWeight;               // Blend weight activating the Marschner hair BSDF ([0, 1])
};

// -----------------------------------------------------------------------------
// Heterogeneous Volume Shading Context & Output (CLAY_SHADER_TIER_VOLUME)
// -----------------------------------------------------------------------------
struct ClayVolumeContext {
    vec3 worldPos;          // Current volume sample position in world space
    vec3 objectPos;         // Current volume sample position in object/grid local space
    vec3 rayDir;            // Unit ray direction in world space
    float stepSize;         // Local marching step size (0 in delta tracking)
    float time;             // Scene evaluation time in seconds
    float density;          // Pre-sampled primary density field value
    float temperature;      // Pre-sampled temperature field value (Kelvin or normalized)
    vec3 velocity;          // Pre-sampled velocity field vector
    vec3 albedo;            // Pre-sampled albedo field color
    vec3 emission;          // Pre-sampled emission field radiance
    uint primitiveId;       // Volume primitive slot index
};

struct ClayVolumeSample {
    float density;          // Extinction density (>= 0)
    vec3 scatteringAlbedo;  // Single-scattering albedo (linear RGB, [0, 1])
    vec3 emission;          // Volumetric emission radiance (linear HDR RGB, >= 0)
    float anisotropyG;      // Henyey-Greenstein phase anisotropy in (-1, 1)
};

// -----------------------------------------------------------------------------
// Packed Shader Parameter Block (256 bytes inline + metadata)
//
// `slots[0..15]` holds up to 64 packed 32-bit parameter words populated from
// `ClayShaderApi::set_material_shader_params` (or declared parameter defaults).
// `meta`: x = wordCount, y = flags, z = extendedParamAddrLo, w = extendedParamAddrHi.
// -----------------------------------------------------------------------------
struct ClayShaderParams {
    uvec4 slots[16];
    uvec4 meta;
};

// -----------------------------------------------------------------------------
// Default Struct Constructors
// -----------------------------------------------------------------------------
ClayOpenPbrSurface clayDefaultOpenPbrSurface(vec3 worldNormal) {
    ClayOpenPbrSurface s;
    s.baseColor                 = vec3(0.8);
    s.baseRoughness             = 0.0;
    s.metallic                  = 0.0;
    s.roughness                 = 0.5;
    s.specularColor             = vec3(1.0);
    s.specularWeight            = 1.0;
    s.ior                       = 1.5;
    s.anisotropy                = 0.0;
    s.anisotropyRotation        = 0.0;
    s.clearcoat                 = 0.0;
    s.clearcoatRoughness        = 0.05;
    s.normal                    = worldNormal;
    s.emissiveColor             = vec3(0.0);
    s.occlusion                 = 1.0;
    s.opacity                   = 1.0;
    s.subsurfaceWeight          = 0.0;
    s.subsurfaceColor           = vec3(0.8);
    s.transmissionWeight        = 0.0;
    s.fuzzWeight                = 0.0;
    s.fuzzColor                 = vec3(1.0);
    s.hairMelanin               = 0.3;
    s.hairMelaninRedness        = 0.25;
    s.hairLongitudinalRoughness = 0.25;
    s.hairAzimuthalRoughness    = 0.35;
    s.hairShift                 = 0.035;
    s.hairWeight                = 0.0;
    return s;
}

ClayVolumeSample clayDefaultVolumeSample() {
    ClayVolumeSample v;
    v.density          = 0.0;
    v.scatteringAlbedo = vec3(0.8);
    v.emission         = vec3(0.0);
    v.anisotropyG      = 0.0;
    return v;
}

// -----------------------------------------------------------------------------
// Typed Parameter Accessors (wordOffset in [0, 63])
// -----------------------------------------------------------------------------
uint clayParamUint(in ClayShaderParams p, uint wordOffset) {
    if (wordOffset >= CLAY_MAX_INLINE_PARAM_WORDS)
        return 0u;
    return p.slots[wordOffset >> 2u][wordOffset & 3u];
}

int clayParamInt(in ClayShaderParams p, uint wordOffset) {
    return int(clayParamUint(p, wordOffset));
}

bool clayParamBool(in ClayShaderParams p, uint wordOffset) {
    return clayParamUint(p, wordOffset) != 0u;
}

float clayParamFloat(in ClayShaderParams p, uint wordOffset) {
    return uintBitsToFloat(clayParamUint(p, wordOffset));
}

vec2 clayParamVec2(in ClayShaderParams p, uint wordOffset) {
    return vec2(
        clayParamFloat(p, wordOffset + 0u),
        clayParamFloat(p, wordOffset + 1u));
}

vec3 clayParamVec3(in ClayShaderParams p, uint wordOffset) {
    return vec3(
        clayParamFloat(p, wordOffset + 0u),
        clayParamFloat(p, wordOffset + 1u),
        clayParamFloat(p, wordOffset + 2u));
}

vec4 clayParamVec4(in ClayShaderParams p, uint wordOffset) {
    return vec4(
        clayParamFloat(p, wordOffset + 0u),
        clayParamFloat(p, wordOffset + 1u),
        clayParamFloat(p, wordOffset + 2u),
        clayParamFloat(p, wordOffset + 3u));
}

vec3 clayParamColor(in ClayShaderParams p, uint wordOffset) {
    return clayParamVec3(p, wordOffset);
}

uint clayParamTextureId(in ClayShaderParams p, uint wordOffset) {
    return clayParamUint(p, wordOffset);
}

// -----------------------------------------------------------------------------
// Bindless Texture Sampling Helpers
// -----------------------------------------------------------------------------
vec4 claySampleTexture2D(uint texId, vec2 uv) {
#if defined(CLAY_HAS_BINDLESS_TEXTURES)
    if (texId == CLAY_INVALID_TEXTURE_ID || texId >= MAX_TEXTURES)
        return vec4(1.0);
    return textureLod(textures[nonuniformEXT(texId)], uv, 0.0);
#else
    return vec4(1.0);
#endif
}

vec4 claySampleTexture2DGrad(uint texId, vec2 uv, vec2 ddx, vec2 ddy) {
#if defined(CLAY_HAS_BINDLESS_TEXTURES)
    if (texId == CLAY_INVALID_TEXTURE_ID || texId >= MAX_TEXTURES)
        return vec4(1.0);
    return textureGrad(textures[nonuniformEXT(texId)], uv, ddx, ddy);
#else
    return vec4(1.0);
#endif
}

// -----------------------------------------------------------------------------
// Scene Depth Sampling Helpers (Tier 2 Forward VFX Pass)
// -----------------------------------------------------------------------------
float claySampleSceneDepth(vec2 screenUV) {
#if defined(CLAY_HAS_SCENE_DEPTH)
    return textureLod(claySceneDepth, clamp(screenUV, vec2(0.0), vec2(1.0)), 0.0).r;
#else
    return 1.0;
#endif
}

float claySampleLinearSceneDepth(vec2 screenUV) {
#if defined(CLAY_HAS_SCENE_DEPTH)
    float rawDepth = claySampleSceneDepth(screenUV);
    return clayLinearizeDepth(rawDepth);
#else
    return 1.0e6;
#endif
}

// -----------------------------------------------------------------------------
// Common Shading & Procedural Math Utilities
// -----------------------------------------------------------------------------
float claySaturate(float x) {
    return clamp(x, 0.0, 1.0);
}

vec2 claySaturate2(vec2 v) {
    return clamp(v, vec2(0.0), vec2(1.0));
}

vec3 claySaturate3(vec3 v) {
    return clamp(v, vec3(0.0), vec3(1.0));
}

vec4 claySaturate4(vec4 v) {
    return clamp(v, vec4(0.0), vec4(1.0));
}

float clayLuminance3(vec3 c) {
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

float clayRemap(float v, float inMin, float inMax, float outMin, float outMax) {
    float denom = inMax - inMin;
    float t = abs(denom) > 1e-8 ? clamp((v - inMin) / denom, 0.0, 1.0) : 0.0;
    return mix(outMin, outMax, t);
}

vec3 claySafeNormalize3(vec3 v, vec3 fallback) {
    float len2 = dot(v, v);
    if (len2 <= 1e-12)
        return fallback;
    return v * inversesqrt(len2);
}

vec3 claySrgbToLinear(vec3 srgb) {
    vec3 c = max(srgb, vec3(0.0));
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec3 clayLinearToSrgb(vec3 lin) {
    vec3 c = max(lin, vec3(0.0));
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

vec3 clayFresnelSchlick(float cosTheta, vec3 f0) {
    float x = claySaturate(1.0 - cosTheta);
    float x2 = x * x;
    return f0 + (vec3(1.0) - f0) * (x2 * x2 * x);
}

vec3 clayTangentToWorld(in ClaySurfaceContext ctx, vec3 tangentNormal) {
    mat3 tbn = mat3(ctx.worldTangent, ctx.worldBitangent, ctx.worldNormal);
    return claySafeNormalize3(tbn * tangentNormal, ctx.worldNormal);
}

float clayHash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float clayHash13(vec3 p3) {
    p3 = fract(p3 * 0.1031);
    p3 += dot(p3, p3.zyx + 31.32);
    return fract((p3.x + p3.y) * p3.z);
}

float clayValueNoise3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * (3.0 - 2.0 * f);
    float n000 = clayHash13(i + vec3(0.0, 0.0, 0.0));
    float n100 = clayHash13(i + vec3(1.0, 0.0, 0.0));
    float n010 = clayHash13(i + vec3(0.0, 1.0, 0.0));
    float n110 = clayHash13(i + vec3(1.0, 1.0, 0.0));
    float n001 = clayHash13(i + vec3(0.0, 0.0, 1.0));
    float n101 = clayHash13(i + vec3(1.0, 0.0, 1.0));
    float n011 = clayHash13(i + vec3(0.0, 1.0, 1.0));
    float n111 = clayHash13(i + vec3(1.0, 1.0, 1.0));
    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    float nxy0 = mix(nx00, nx10, u.y);
    float nxy1 = mix(nx01, nx11, u.y);
    return mix(nxy0, nxy1, u.z);
}

float clayFbm3D(vec3 p, int octaves) {
    float value = 0.0;
    float amplitude = 0.5;
    vec3 q = p;
    int count = clamp(octaves, 1, 8);
    for (int i = 0; i < count; ++i) {
        value += amplitude * clayValueNoise3D(q);
        q = q * 2.03 + vec3(17.13, 31.7, 47.3);
        amplitude *= 0.5;
    }
    return value;
}

// Convenience macros for checking which shader stage is currently compiling.
#if defined(CLAY_SHADER_STAGE_RAYTRACE)
#define CLAY_IS_RAYTRACE 1
#else
#define CLAY_IS_RAYTRACE 0
#endif

#if defined(CLAY_SHADER_STAGE_RASTER)
#define CLAY_IS_RASTER 1
#else
#define CLAY_IS_RASTER 0
#endif

#if defined(CLAY_SHADER_STAGE_VFX)
#define CLAY_IS_VFX 1
#else
#define CLAY_IS_VFX 0
#endif

#if defined(CLAY_SHADER_STAGE_VOLUME)
#define CLAY_IS_VOLUME 1
#else
#define CLAY_IS_VOLUME 0
#endif

#endif // CLAY_SURFACE_API_GLSL
