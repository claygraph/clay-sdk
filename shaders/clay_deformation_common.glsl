// Shared MIT helpers for Clay Graph Vulkan GPU deformation compute kernels.

#ifndef CLAY_DEFORMATION_COMMON_GLSL
#define CLAY_DEFORMATION_COMMON_GLSL

vec4 clayPoint(vec3 position) {
    return vec4(position, 1.0);
}

float claySaturatedWeight(float weight) {
    return clamp(weight, 0.0, 1.0);
}

vec3 clayNormalizeOr(vec3 value, vec3 fallback) {
    float lenSq = dot(value, value);
    if (lenSq <= 1e-20)
        return fallback;
    return value * inversesqrt(lenSq);
}

vec3 clayFallbackTangent(vec3 normal) {
    vec3 axis = abs(normal.y) < 0.9
        ? vec3(0.0, 1.0, 0.0)
        : vec3(1.0, 0.0, 0.0);
    return clayNormalizeOr(cross(axis, normal), vec3(1.0, 0.0, 0.0));
}

vec4 clayQuatFromMat3(mat3 m) {
    float traceValue = m[0][0] + m[1][1] + m[2][2];
    vec4 q;
    if (traceValue > 0.0) {
        float s = sqrt(traceValue + 1.0) * 2.0;
        q.w = 0.25 * s;
        q.x = (m[1][2] - m[2][1]) / s;
        q.y = (m[2][0] - m[0][2]) / s;
        q.z = (m[0][1] - m[1][0]) / s;
    } else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
        float s = sqrt(max(1.0 + m[0][0] - m[1][1] - m[2][2], 1e-20)) * 2.0;
        q.w = (m[1][2] - m[2][1]) / s;
        q.x = 0.25 * s;
        q.y = (m[1][0] + m[0][1]) / s;
        q.z = (m[2][0] + m[0][2]) / s;
    } else if (m[1][1] > m[2][2]) {
        float s = sqrt(max(1.0 + m[1][1] - m[0][0] - m[2][2], 1e-20)) * 2.0;
        q.w = (m[2][0] - m[0][2]) / s;
        q.x = (m[1][0] + m[0][1]) / s;
        q.y = 0.25 * s;
        q.z = (m[2][1] + m[1][2]) / s;
    } else {
        float s = sqrt(max(1.0 + m[2][2] - m[0][0] - m[1][1], 1e-20)) * 2.0;
        q.w = (m[0][1] - m[1][0]) / s;
        q.x = (m[2][0] + m[0][2]) / s;
        q.y = (m[2][1] + m[1][2]) / s;
        q.z = 0.25 * s;
    }
    q = normalize(q);
    if (q.w < 0.0)
        q = -q;
    return q;
}

mat3 clayMat3FromQuat(vec4 q) {
    q = normalize(q);
    float x = q.x;
    float y = q.y;
    float z = q.z;
    float w = q.w;
    float xx = x * x;
    float yy = y * y;
    float zz = z * z;
    float xy = x * y;
    float xz = x * z;
    float yz = y * z;
    float wx = w * x;
    float wy = w * y;
    float wz = w * z;
    return mat3(
        1.0 - 2.0 * (yy + zz), 2.0 * (xy + wz),       2.0 * (xz - wy),
        2.0 * (xy - wz),       1.0 - 2.0 * (xx + zz), 2.0 * (yz + wx),
        2.0 * (xz + wy),       2.0 * (yz - wx),       1.0 - 2.0 * (xx + yy));
}

vec4 clayNormal(vec3 normal) {
    return vec4(clayNormalizeOr(normal, vec3(0.0, 1.0, 0.0)), 0.0);
}

vec4 clayTangentFrame(vec3 tangent, vec3 normal) {
    vec3 n = clayNormalizeOr(normal, vec3(0.0, 1.0, 0.0));
    vec3 t = clayNormalizeOr(tangent - n * dot(tangent, n),
                             clayFallbackTangent(n));
    return clayQuatFromMat3(mat3(t, cross(n, t), n));
}

void clayFrameVectors(vec4 frame,
                      out vec3 tangent,
                      out vec3 bitangent,
                      out vec3 normal) {
    mat3 m = clayMat3FromQuat(frame);
    tangent = m[0];
    bitangent = m[1];
    normal = m[2];
}

#endif
