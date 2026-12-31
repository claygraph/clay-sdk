// =============================================================================
// clay_deformer.glsl — Canonical Vulkan 1.3 GLSL Include for GPU Deformers
//
// Provides the standard set = 0 storage buffer bindings, push-constant mesh
// counts, and helper functions used by Clay Graph's GPU deformation runtime
// (`clay.deformer`, Host ABI 1.0).
//
// Standard Binding Layout (set = 0, scalar block layout)
// ------------------------------------------------------
//   binding 0 : CLAY_DEFORM_STREAM_INPUT_POINTS           (readonly  vec4[])
//   binding 1 : CLAY_DEFORM_STREAM_REST_POINTS            (readonly  vec4[])
//   binding 2 : CLAY_DEFORM_STREAM_TOPOLOGY               (readonly  uint[])
//   binding 3 : CLAY_DEFORM_STREAM_INPUT_NORMALS          (readonly  vec4[])
//   binding 4 : CLAY_DEFORM_STREAM_INPUT_TANGENT_FRAMES   (readonly  vec4[])
//   binding 5 : CLAY_DEFORM_STREAM_PARAMETER_BLOCK        (user parameter SSBO)
//   binding 6 : CLAY_DEFORM_STREAM_EVALUATED_POINTS       (writeonly vec4[])
//   binding 7 : CLAY_DEFORM_STREAM_EVALUATED_NORMALS      (writeonly vec4[])
//   binding 8 : CLAY_DEFORM_STREAM_EVALUATED_TANGENT_FRAMES (writeonly vec4[])
//   binding 9 : Optional per-vertex weights               (readonly  float[],
//               enabled via `#define CLAY_DEFORMER_HAS_WEIGHTS 1` before include)
//
// Minimal ~10-line GPU Deformer Shader Example
// --------------------------------------------
//   #version 460
//   #extension GL_EXT_scalar_block_layout : require
//   #extension GL_GOOGLE_include_directive : require
//   #include "clay_deformer.glsl"
//
//   layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_PARAMS) readonly buffer Params {
//       float amplitude;
//       float frequency;
//   };
//
//   void main() {
//       uint idx = gl_GlobalInvocationID.x;
//       if (idx < clayVertexCount()) {
//           vec3 p = clayInputPos(idx);
//           p.y += sin(p.x * frequency) * amplitude * clayWeight(idx);
//           clayWritePos(idx, p);
//       }
//       clayPassthroughCorner(idx);
//   }
//
// Optional Compile-Time Knobs (define before `#include "clay_deformer.glsl"`)
// ---------------------------------------------------------------------------
//   CLAY_DEFORMER_HAS_WEIGHTS             : Bind per-vertex float weights SSBO
//   CLAY_DEFORMER_POINTS_ONLY             : Omit topology/normal/tangent bindings
//   CLAY_DEFORMER_CUSTOM_PUSH_CONSTANTS   : Supply your own push_constant block
//                                           (named `clayPc` with vertexCount/faceVaryingCount)
//   CLAY_DEFORMER_LOCAL_SIZE_X            : Override workgroup X size (default 64)
//   CLAY_DEFORMER_NO_DEFAULT_LOCAL_SIZE   : Suppress default `layout(local_size_x) in`
//   CLAY_DEFORMER_BINDING_*               : Override any individual binding index
// =============================================================================

#ifndef CLAY_DEFORMER_GLSL
#define CLAY_DEFORMER_GLSL

#include "clay_deformation_common.glsl"

#ifndef CLAY_DEFORMER_LOCAL_SIZE_X
#define CLAY_DEFORMER_LOCAL_SIZE_X 64
#endif

#ifndef CLAY_DEFORMER_NO_DEFAULT_LOCAL_SIZE
layout(local_size_x = CLAY_DEFORMER_LOCAL_SIZE_X) in;
#endif

// ---- Canonical Binding Indices (set = 0) ----

#ifndef CLAY_DEFORMER_BINDING_INPUT_POINTS
#define CLAY_DEFORMER_BINDING_INPUT_POINTS 0
#endif

#ifndef CLAY_DEFORMER_BINDING_REST_POINTS
#define CLAY_DEFORMER_BINDING_REST_POINTS 1
#endif

#ifndef CLAY_DEFORMER_BINDING_TOPOLOGY
#define CLAY_DEFORMER_BINDING_TOPOLOGY 2
#endif

#ifndef CLAY_DEFORMER_BINDING_INPUT_NORMALS
#define CLAY_DEFORMER_BINDING_INPUT_NORMALS 3
#endif

#ifndef CLAY_DEFORMER_BINDING_INPUT_TANGENT_FRAMES
#define CLAY_DEFORMER_BINDING_INPUT_TANGENT_FRAMES 4
#endif

#ifndef CLAY_DEFORMER_BINDING_PARAMS
#define CLAY_DEFORMER_BINDING_PARAMS 5
#endif

#ifndef CLAY_DEFORMER_BINDING_OUTPUT_POINTS
#define CLAY_DEFORMER_BINDING_OUTPUT_POINTS 6
#endif

#ifndef CLAY_DEFORMER_BINDING_OUTPUT_NORMALS
#define CLAY_DEFORMER_BINDING_OUTPUT_NORMALS 7
#endif

#ifndef CLAY_DEFORMER_BINDING_OUTPUT_TANGENT_FRAMES
#define CLAY_DEFORMER_BINDING_OUTPUT_TANGENT_FRAMES 8
#endif

#ifndef CLAY_DEFORMER_BINDING_WEIGHTS
#define CLAY_DEFORMER_BINDING_WEIGHTS 9
#endif

// ---- Storage Buffers ----

layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_INPUT_POINTS) readonly buffer ClayDeformerInputPoints {
    vec4 clayInputPoints[];
};

layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_REST_POINTS) readonly buffer ClayDeformerRestPoints {
    vec4 clayRestPoints[];
};

layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_OUTPUT_POINTS) writeonly buffer ClayDeformerOutputPoints {
    vec4 clayOutputPoints[];
};

#ifndef CLAY_DEFORMER_POINTS_ONLY
layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_TOPOLOGY) readonly buffer ClayDeformerTopology {
    uint clayTopology[];
};

layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_INPUT_NORMALS) readonly buffer ClayDeformerInputNormals {
    vec4 clayInputNormals[];
};

layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_INPUT_TANGENT_FRAMES) readonly buffer ClayDeformerInputTangentFrames {
    vec4 clayInputTangentFrames[];
};

layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_OUTPUT_NORMALS) writeonly buffer ClayDeformerOutputNormals {
    vec4 clayOutputNormals[];
};

layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_OUTPUT_TANGENT_FRAMES) writeonly buffer ClayDeformerOutputTangentFrames {
    vec4 clayOutputTangentFrames[];
};
#endif

#if defined(CLAY_DEFORMER_HAS_WEIGHTS) && (CLAY_DEFORMER_HAS_WEIGHTS != 0)
layout(scalar, set = 0, binding = CLAY_DEFORMER_BINDING_WEIGHTS) readonly buffer ClayDeformerWeights {
    float clayWeights[];
};
#endif

// ---- Push Constants (prepended automatically by the deformer runtime) ----

#ifndef CLAY_DEFORMER_CUSTOM_PUSH_CONSTANTS
layout(push_constant, scalar) uniform ClayDeformerPushConstants {
    uint vertexCount;
    uint faceVaryingCount;
} clayPc;
#endif

// ---- Standard Deformer Helpers ----

uint clayVertexCount() {
    return clayPc.vertexCount;
}

uint clayFaceVaryingCount() {
    return clayPc.faceVaryingCount;
}

vec3 clayInputPos(uint idx) {
    return clayInputPoints[idx].xyz;
}

vec3 clayRestPos(uint idx) {
    return clayRestPoints[idx].xyz;
}

void clayWritePos(uint idx, vec3 p) {
    clayOutputPoints[idx] = clayPoint(p);
}

float clayWeight(uint idx) {
#if defined(CLAY_DEFORMER_HAS_WEIGHTS) && (CLAY_DEFORMER_HAS_WEIGHTS != 0)
    return claySaturatedWeight(clayWeights[idx]);
#else
    return 1.0;
#endif
}

#ifndef CLAY_DEFORMER_POINTS_ONLY
uint clayCornerVertex(uint cornerIdx) {
    return clayTopology[cornerIdx];
}

vec3 clayInputNormal(uint cornerIdx) {
    return clayInputNormals[cornerIdx].xyz;
}

vec4 clayInputTangentFrame(uint cornerIdx) {
    return clayInputTangentFrames[cornerIdx];
}

void clayWriteNormal(uint cornerIdx, vec3 n) {
    clayOutputNormals[cornerIdx] = clayNormal(n);
}

void clayWriteTangentFrame(uint cornerIdx, vec4 frame) {
    clayOutputTangentFrames[cornerIdx] = frame;
}

void clayPassthroughCorner(uint cornerIdx) {
    if (cornerIdx < clayFaceVaryingCount()) {
        clayOutputNormals[cornerIdx] = clayInputNormals[cornerIdx];
        clayOutputTangentFrames[cornerIdx] = clayInputTangentFrames[cornerIdx];
    }
}
#endif

#endif // CLAY_DEFORMER_GLSL
