// Tier 1 Unified OpenPBR Surface Shader (ClayRaster + ClayRay)
// Demonstrates procedural shading + bindless 2D detail texture sampling via claySampleTexture2D.
#include "clay_surface_api.glsl"

float acmeHash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float acmeNoise3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float n000 = acmeHash31(i + vec3(0.0, 0.0, 0.0));
    float n100 = acmeHash31(i + vec3(1.0, 0.0, 0.0));
    float n010 = acmeHash31(i + vec3(0.0, 1.0, 0.0));
    float n110 = acmeHash31(i + vec3(1.0, 1.0, 0.0));
    float n001 = acmeHash31(i + vec3(0.0, 0.0, 1.0));
    float n101 = acmeHash31(i + vec3(1.0, 0.0, 1.0));
    float n011 = acmeHash31(i + vec3(0.0, 1.0, 1.0));
    float n111 = acmeHash31(i + vec3(1.0, 1.0, 1.0));

    float nx00 = mix(n000, n100, f.x);
    float nx10 = mix(n010, n110, f.x);
    float nx01 = mix(n001, n101, f.x);
    float nx11 = mix(n011, n111, f.x);

    return mix(mix(nx00, nx10, f.y), mix(nx01, nx11, f.y), f.z);
}

float acmeFbm(vec3 p) {
    float value = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; ++i) {
        value += amp * acmeNoise3D(p);
        p = p * 2.03 + vec3(17.1, 31.7, 11.3);
        amp *= 0.5;
    }
    return value;
}

void clayEvaluateSurface(in ClaySurfaceContext ctx,
                         in ClayShaderParams params,
                         inout ClayOpenPbrSurface surf) {
    // Parameter packing matches MarbleParams in Native/src/extension.cpp:
    //   word 0     : scale (float)
    //   word 1     : veinSharpness (float)
    //   word 2     : textureBlend (float)
    //   word 3     : detailTextureId (uint / CLAY_SHADER_PARAM_TEXTURE2D)
    //   words 4..6 : baseColor (vec3)
    //   words 7..9 : veinColor (vec3)
    //   word 10    : roughness (float)
    //   word 11    : clearcoat (float)
    float scale         = max(clayParamFloat(params, 0u), 0.1);
    float veinSharpness = max(clayParamFloat(params, 1u), 0.5);
    float textureBlend  = claySaturate(clayParamFloat(params, 2u));
    uint  detailTexId   = clayParamTextureId(params, 3u);
    vec3  baseColor     = clayParamColor(params, 4u);
    vec3  veinColor     = clayParamColor(params, 7u);
    float roughness     = claySaturate(clayParamFloat(params, 10u));
    float clearcoat     = claySaturate(clayParamFloat(params, 11u));

    if (dot(baseColor, baseColor) < 1e-6) {
        baseColor = vec3(0.92, 0.90, 0.86);
    }
    if (dot(veinColor, veinColor) < 1e-6) {
        veinColor = vec3(0.18, 0.24, 0.30);
    }

    vec3 p = ctx.objectPos * scale;
    float turb = acmeFbm(p);
    float wave = sin(p.x * 2.4 + turb * 6.5);
    float vein = pow(1.0 - abs(wave), veinSharpness);

    vec3 proceduralAlbedo = mix(baseColor, veinColor, vein);

    // Sample optional bindless 2D detail texture registered via RegisterShaderTexture()
    if (detailTexId != CLAY_INVALID_TEXTURE_ID && textureBlend > 0.001) {
        vec3 texSample = claySampleTexture2D(detailTexId, ctx.uv0 * max(scale * 0.5, 1.0)).rgb;
        proceduralAlbedo = mix(proceduralAlbedo, proceduralAlbedo * texSample, textureBlend);
    }

    surf.baseColor = proceduralAlbedo;
    surf.roughness = mix(roughness, claySaturate(roughness + 0.22), vein);
    surf.metallic = 0.0;
    surf.clearcoat = clearcoat;
    surf.clearcoatRoughness = 0.06;
    surf.normal = ctx.worldNormal;
}
