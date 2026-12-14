/**
 * @file clay_ext/math.hpp
 * @brief Header-only C++20 3D math utilities over ClayVec3, ClayQuat, and ClayTransform.
 *
 * Zero dependencies beyond the C++20 standard library and clay_abi.h.
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_abi.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace clay::ext::math {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kEps = 1e-6f;

constexpr ClayVec3 Vec3(float x, float y, float z) noexcept { return {x, y, z}; }
constexpr ClayVec3 ZeroVec3() noexcept { return {0.0f, 0.0f, 0.0f}; }
constexpr ClayVec3 OneVec3() noexcept { return {1.0f, 1.0f, 1.0f}; }
constexpr ClayQuat IdentityQuat() noexcept { return {0.0f, 0.0f, 0.0f, 1.0f}; }
constexpr ClayTransform IdentityTransform() noexcept {
    return {ZeroVec3(), IdentityQuat(), OneVec3()};
}

constexpr ClayVec3 Add(ClayVec3 a, ClayVec3 b) noexcept {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
constexpr ClayVec3 Sub(ClayVec3 a, ClayVec3 b) noexcept {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
constexpr ClayVec3 Mul(ClayVec3 a, float s) noexcept {
    return {a.x * s, a.y * s, a.z * s};
}
constexpr ClayVec3 Mul(ClayVec3 a, ClayVec3 b) noexcept {
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}
constexpr ClayVec3 DivSafe(ClayVec3 a, ClayVec3 b) noexcept {
    const float ax = b.x < 0.0f ? -b.x : b.x;
    const float ay = b.y < 0.0f ? -b.y : b.y;
    const float az = b.z < 0.0f ? -b.z : b.z;
    return {
        ax > kEps ? a.x / b.x : a.x,
        ay > kEps ? a.y / b.y : a.y,
        az > kEps ? a.z / b.z : a.z,
    };
}
constexpr float Dot(ClayVec3 a, ClayVec3 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
constexpr ClayVec3 Cross(ClayVec3 a, ClayVec3 b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}
inline float LengthSq(ClayVec3 v) noexcept { return Dot(v, v); }
inline float Length(ClayVec3 v) noexcept { return std::sqrt(LengthSq(v)); }
inline float Distance(ClayVec3 a, ClayVec3 b) noexcept { return Length(Sub(a, b)); }

inline ClayVec3 Normalize(ClayVec3 v, ClayVec3 fallback = {0.0f, 1.0f, 0.0f}) noexcept {
    const float len = Length(v);
    return len > kEps ? Mul(v, 1.0f / len) : fallback;
}

constexpr ClayVec3 Lerp(ClayVec3 a, ClayVec3 b, float t) noexcept {
    return Add(a, Mul(Sub(b, a), t));
}

inline ClayQuat Normalize(ClayQuat q) noexcept {
    const float len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (len <= kEps)
        return IdentityQuat();
    const float inv = 1.0f / len;
    return {q.x * inv, q.y * inv, q.z * inv, q.w * inv};
}

constexpr ClayQuat Conjugate(ClayQuat q) noexcept {
    return {-q.x, -q.y, -q.z, q.w};
}

constexpr ClayQuat Mul(ClayQuat a, ClayQuat b) noexcept {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    };
}

inline ClayVec3 Rotate(ClayQuat q, ClayVec3 v) noexcept {
    const ClayVec3 qv{q.x, q.y, q.z};
    const ClayVec3 t = Mul(Cross(qv, v), 2.0f);
    return Add(v, Add(Mul(t, q.w), Cross(qv, t)));
}

inline ClayQuat FromAxisAngle(ClayVec3 axis, float radians) noexcept {
    const ClayVec3 n = Normalize(axis, {0.0f, 1.0f, 0.0f});
    const float half = 0.5f * radians;
    const float s = std::sin(half);
    return Normalize({n.x * s, n.y * s, n.z * s, std::cos(half)});
}

inline ClayQuat FromToRotation(ClayVec3 from, ClayVec3 to) noexcept {
    const ClayVec3 a = Normalize(from, {1.0f, 0.0f, 0.0f});
    const ClayVec3 b = Normalize(to, {1.0f, 0.0f, 0.0f});
    const float d = std::clamp(Dot(a, b), -1.0f, 1.0f);
    if (d > 1.0f - 1e-6f)
        return IdentityQuat();
    if (d < -1.0f + 1e-6f) {
        ClayVec3 ortho = Cross({1.0f, 0.0f, 0.0f}, a);
        if (LengthSq(ortho) < 1e-4f)
            ortho = Cross({0.0f, 1.0f, 0.0f}, a);
        return FromAxisAngle(ortho, kPi);
    }
    const ClayVec3 c = Cross(a, b);
    return Normalize({c.x, c.y, c.z, 1.0f + d});
}

inline ClayQuat Slerp(ClayQuat a, ClayQuat b, float t) noexcept {
    a = Normalize(a);
    b = Normalize(b);
    float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (dot < 0.0f) {
        b = {-b.x, -b.y, -b.z, -b.w};
        dot = -dot;
    }
    if (dot > 0.9995f) {
        return Normalize({
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t,
            a.w + (b.w - a.w) * t,
        });
    }
    const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
    const float theta = theta0 * t;
    const float sinTheta = std::sin(theta);
    const float sinTheta0 = std::sin(theta0);
    const float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
    const float s1 = sinTheta / sinTheta0;
    return Normalize({
        a.x * s0 + b.x * s1,
        a.y * s0 + b.y * s1,
        a.z * s0 + b.z * s1,
        a.w * s0 + b.w * s1,
    });
}

inline ClayTransform Combine(const ClayTransform& parent,
                             const ClayTransform& child) noexcept {
    ClayTransform out;
    out.position = Add(parent.position,
                       Rotate(parent.rotation, Mul(parent.scale, child.position)));
    out.rotation = Normalize(Mul(parent.rotation, child.rotation));
    out.scale = Mul(parent.scale, child.scale);
    return out;
}

inline ClayTransform ToLocal(const ClayTransform& parent,
                             const ClayTransform& object) noexcept {
    const ClayQuat inv = Conjugate(Normalize(parent.rotation));
    ClayTransform out;
    out.position = DivSafe(Rotate(inv, Sub(object.position, parent.position)),
                           parent.scale);
    out.rotation = Normalize(Mul(inv, object.rotation));
    out.scale = DivSafe(object.scale, parent.scale);
    return out;
}

inline ClayTransform Blend(const ClayTransform& a,
                           const ClayTransform& b,
                           float t) noexcept {
    return {
        Lerp(a.position, b.position, t),
        Slerp(a.rotation, b.rotation, t),
        Lerp(a.scale, b.scale, t),
    };
}

} // namespace clay::ext::math
