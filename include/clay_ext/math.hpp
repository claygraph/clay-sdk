/**
 * @file clay_ext/math.hpp
 * @brief Complete standalone C++20 2D/3D math library with zero-cost constexpr
 *        interop to Clay Graph C11 ABI POD math types (Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_types.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace clay::ext {

/* ========================================================================= */
/* Scalar Math Constants & Helpers                                           */
/* ========================================================================= */

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline constexpr float kHalfPi = 1.57079632679489661923f;
inline constexpr float kEps = 1e-6f;

constexpr float DegToRad(float degrees) noexcept {
    return degrees * (kPi / 180.0f);
}

constexpr float RadToDeg(float radians) noexcept {
    return radians * (180.0f / kPi);
}

constexpr float Clamp(float v, float lo, float hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

constexpr double Clamp(double v, double lo, double hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

constexpr int32_t Clamp(int32_t v, int32_t lo, int32_t hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

constexpr float Saturate(float v) noexcept {
    return Clamp(v, 0.0f, 1.0f);
}

constexpr float Lerp(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

constexpr double Lerp(double a, double b, double t) noexcept {
    return a + (b - a) * t;
}

constexpr float Smoothstep(float edge0, float edge1, float x) noexcept {
    const float span = edge1 - edge0;
    if (span == 0.0f) {
        return x < edge0 ? 0.0f : 1.0f;
    }
    const float t = Saturate((x - edge0) / span);
    return t * t * (3.0f - 2.0f * t);
}

constexpr float Remap(float v,
                      float inMin,
                      float inMax,
                      float outMin,
                      float outMax) noexcept {
    const float span = inMax - inMin;
    if (span == 0.0f) {
        return outMin;
    }
    return Lerp(outMin, outMax, (v - inMin) / span);
}

inline bool ApproxEqual(float a, float b, float eps = 1e-5f) noexcept {
    return std::fabs(a - b) <= eps;
}

inline bool ApproxEqual(double a, double b, double eps = 1e-9) noexcept {
    return std::fabs(a - b) <= eps;
}

/* ========================================================================= */
/* Forward Declarations                                                      */
/* ========================================================================= */

struct Vec2;
struct Vec3;
struct Vec4;
struct Vec2i;
struct Vec3i;
struct Vec4i;
struct Quat;
struct Mat4;
struct Transform;
struct EulerTRS;
struct BBox3;
struct Ray;
struct Color4;

/* ========================================================================= */
/* Vec2                                                                      */
/* ========================================================================= */

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() noexcept = default;
    constexpr Vec2(float x_, float y_) noexcept : x(x_), y(y_) {}
    explicit constexpr Vec2(float s) noexcept : x(s), y(s) {}
    constexpr Vec2(ClayVec2 v) noexcept : x(v.x), y(v.y) {}

    constexpr operator ClayVec2() const noexcept { return ClayVec2{x, y}; }

    static constexpr Vec2 Zero() noexcept { return {0.0f, 0.0f}; }
    static constexpr Vec2 One() noexcept { return {1.0f, 1.0f}; }
    static constexpr Vec2 UnitX() noexcept { return {1.0f, 0.0f}; }
    static constexpr Vec2 UnitY() noexcept { return {0.0f, 1.0f}; }

    constexpr float& operator[](size_t i) noexcept { return i == 0 ? x : y; }
    constexpr const float& operator[](size_t i) const noexcept { return i == 0 ? x : y; }

    constexpr Vec2 operator+() const noexcept { return *this; }
    constexpr Vec2 operator-() const noexcept { return {-x, -y}; }

    constexpr Vec2& operator+=(Vec2 rhs) noexcept { x += rhs.x; y += rhs.y; return *this; }
    constexpr Vec2& operator-=(Vec2 rhs) noexcept { x -= rhs.x; y -= rhs.y; return *this; }
    constexpr Vec2& operator*=(Vec2 rhs) noexcept { x *= rhs.x; y *= rhs.y; return *this; }
    constexpr Vec2& operator/=(Vec2 rhs) noexcept { x /= rhs.x; y /= rhs.y; return *this; }
    constexpr Vec2& operator*=(float s) noexcept { x *= s; y *= s; return *this; }
    constexpr Vec2& operator/=(float s) noexcept { x /= s; y /= s; return *this; }

    constexpr float Dot(Vec2 rhs) const noexcept { return x * rhs.x + y * rhs.y; }
    constexpr float Cross(Vec2 rhs) const noexcept { return x * rhs.y - y * rhs.x; }
    constexpr float LengthSq() const noexcept { return x * x + y * y; }
    inline float Length() const noexcept { return std::sqrt(LengthSq()); }
    inline Vec2 Normalized(Vec2 fallback = Zero()) const noexcept {
        const float len = Length();
        return len > kEps ? Vec2{x / len, y / len} : fallback;
    }
};

constexpr Vec2 operator+(Vec2 a, Vec2 b) noexcept { return {a.x + b.x, a.y + b.y}; }
constexpr Vec2 operator-(Vec2 a, Vec2 b) noexcept { return {a.x - b.x, a.y - b.y}; }
constexpr Vec2 operator*(Vec2 a, Vec2 b) noexcept { return {a.x * b.x, a.y * b.y}; }
constexpr Vec2 operator/(Vec2 a, Vec2 b) noexcept { return {a.x / b.x, a.y / b.y}; }
constexpr Vec2 operator*(Vec2 a, float s) noexcept { return {a.x * s, a.y * s}; }
constexpr Vec2 operator*(float s, Vec2 a) noexcept { return {a.x * s, a.y * s}; }
constexpr Vec2 operator/(Vec2 a, float s) noexcept { return {a.x / s, a.y / s}; }
constexpr bool operator==(Vec2 a, Vec2 b) noexcept { return a.x == b.x && a.y == b.y; }
constexpr bool operator!=(Vec2 a, Vec2 b) noexcept { return !(a == b); }

constexpr float Dot(Vec2 a, Vec2 b) noexcept { return a.Dot(b); }
constexpr float Cross(Vec2 a, Vec2 b) noexcept { return a.Cross(b); }
constexpr float LengthSq(Vec2 v) noexcept { return v.LengthSq(); }
inline float Length(Vec2 v) noexcept { return v.Length(); }
inline Vec2 Normalized(Vec2 v, Vec2 fallback = Vec2::Zero()) noexcept { return v.Normalized(fallback); }
constexpr float DistanceSq(Vec2 a, Vec2 b) noexcept { return (b - a).LengthSq(); }
inline float Distance(Vec2 a, Vec2 b) noexcept { return (b - a).Length(); }
constexpr Vec2 Lerp(Vec2 a, Vec2 b, float t) noexcept { return a + (b - a) * t; }
constexpr Vec2 Min(Vec2 a, Vec2 b) noexcept { return {a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y}; }
constexpr Vec2 Max(Vec2 a, Vec2 b) noexcept { return {a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y}; }
inline Vec2 Abs(Vec2 v) noexcept { return {std::fabs(v.x), std::fabs(v.y)}; }
constexpr Vec2 Clamp(Vec2 v, Vec2 lo, Vec2 hi) noexcept { return {Clamp(v.x, lo.x, hi.x), Clamp(v.y, lo.y, hi.y)}; }
constexpr Vec2 Reflect(Vec2 v, Vec2 normal) noexcept { return v - normal * (2.0f * Dot(v, normal)); }
inline Vec2 Project(Vec2 v, Vec2 onto) noexcept {
    const float denom = Dot(onto, onto);
    return denom > kEps * kEps ? onto * (Dot(v, onto) / denom) : Vec2::Zero();
}
inline bool ApproxEqual(Vec2 a, Vec2 b, float eps = 1e-5f) noexcept {
    return ApproxEqual(a.x, b.x, eps) && ApproxEqual(a.y, b.y, eps);
}

/* ========================================================================= */
/* Vec3                                                                      */
/* ========================================================================= */

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() noexcept = default;
    constexpr Vec3(float x_, float y_, float z_) noexcept : x(x_), y(y_), z(z_) {}
    constexpr Vec3(Vec2 xy, float z_) noexcept : x(xy.x), y(xy.y), z(z_) {}
    explicit constexpr Vec3(float s) noexcept : x(s), y(s), z(s) {}
    constexpr Vec3(ClayVec3 v) noexcept : x(v.x), y(v.y), z(v.z) {}

    constexpr operator ClayVec3() const noexcept { return ClayVec3{x, y, z}; }

    static constexpr Vec3 Zero() noexcept { return {0.0f, 0.0f, 0.0f}; }
    static constexpr Vec3 One() noexcept { return {1.0f, 1.0f, 1.0f}; }
    static constexpr Vec3 UnitX() noexcept { return {1.0f, 0.0f, 0.0f}; }
    static constexpr Vec3 UnitY() noexcept { return {0.0f, 1.0f, 0.0f}; }
    static constexpr Vec3 UnitZ() noexcept { return {0.0f, 0.0f, 1.0f}; }

    constexpr Vec2 XY() const noexcept { return {x, y}; }

    constexpr float& operator[](size_t i) noexcept { return i == 0 ? x : (i == 1 ? y : z); }
    constexpr const float& operator[](size_t i) const noexcept { return i == 0 ? x : (i == 1 ? y : z); }

    constexpr Vec3 operator+() const noexcept { return *this; }
    constexpr Vec3 operator-() const noexcept { return {-x, -y, -z}; }

    constexpr Vec3& operator+=(Vec3 rhs) noexcept { x += rhs.x; y += rhs.y; z += rhs.z; return *this; }
    constexpr Vec3& operator-=(Vec3 rhs) noexcept { x -= rhs.x; y -= rhs.y; z -= rhs.z; return *this; }
    constexpr Vec3& operator*=(Vec3 rhs) noexcept { x *= rhs.x; y *= rhs.y; z *= rhs.z; return *this; }
    constexpr Vec3& operator/=(Vec3 rhs) noexcept { x /= rhs.x; y /= rhs.y; z /= rhs.z; return *this; }
    constexpr Vec3& operator*=(float s) noexcept { x *= s; y *= s; z *= s; return *this; }
    constexpr Vec3& operator/=(float s) noexcept { x /= s; y /= s; z /= s; return *this; }

    constexpr float Dot(Vec3 rhs) const noexcept { return x * rhs.x + y * rhs.y + z * rhs.z; }
    constexpr Vec3 Cross(Vec3 rhs) const noexcept {
        return {
            y * rhs.z - z * rhs.y,
            z * rhs.x - x * rhs.z,
            x * rhs.y - y * rhs.x
        };
    }
    constexpr float LengthSq() const noexcept { return x * x + y * y + z * z; }
    inline float Length() const noexcept { return std::sqrt(LengthSq()); }
    inline Vec3 Normalized(Vec3 fallback = Zero()) const noexcept {
        const float len = Length();
        return len > kEps ? Vec3{x / len, y / len, z / len} : fallback;
    }
};

constexpr Vec3 operator+(Vec3 a, Vec3 b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(Vec3 a, Vec3 b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator*(Vec3 a, Vec3 b) noexcept { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
constexpr Vec3 operator/(Vec3 a, Vec3 b) noexcept { return {a.x / b.x, a.y / b.y, a.z / b.z}; }
constexpr Vec3 operator*(Vec3 a, float s) noexcept { return {a.x * s, a.y * s, a.z * s}; }
constexpr Vec3 operator*(float s, Vec3 a) noexcept { return {a.x * s, a.y * s, a.z * s}; }
constexpr Vec3 operator/(Vec3 a, float s) noexcept { return {a.x / s, a.y / s, a.z / s}; }
constexpr bool operator==(Vec3 a, Vec3 b) noexcept { return a.x == b.x && a.y == b.y && a.z == b.z; }
constexpr bool operator!=(Vec3 a, Vec3 b) noexcept { return !(a == b); }

constexpr float Dot(Vec3 a, Vec3 b) noexcept { return a.Dot(b); }
constexpr Vec3 Cross(Vec3 a, Vec3 b) noexcept { return a.Cross(b); }
constexpr float LengthSq(Vec3 v) noexcept { return v.LengthSq(); }
inline float Length(Vec3 v) noexcept { return v.Length(); }
inline Vec3 Normalized(Vec3 v, Vec3 fallback = Vec3::Zero()) noexcept { return v.Normalized(fallback); }
constexpr float DistanceSq(Vec3 a, Vec3 b) noexcept { return (b - a).LengthSq(); }
inline float Distance(Vec3 a, Vec3 b) noexcept { return (b - a).Length(); }
constexpr Vec3 Lerp(Vec3 a, Vec3 b, float t) noexcept { return a + (b - a) * t; }
constexpr Vec3 Min(Vec3 a, Vec3 b) noexcept {
    return {a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y, a.z < b.z ? a.z : b.z};
}
constexpr Vec3 Max(Vec3 a, Vec3 b) noexcept {
    return {a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y, a.z > b.z ? a.z : b.z};
}
inline Vec3 Abs(Vec3 v) noexcept { return {std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)}; }
constexpr Vec3 Clamp(Vec3 v, Vec3 lo, Vec3 hi) noexcept {
    return {Clamp(v.x, lo.x, hi.x), Clamp(v.y, lo.y, hi.y), Clamp(v.z, lo.z, hi.z)};
}
constexpr Vec3 Reflect(Vec3 v, Vec3 normal) noexcept { return v - normal * (2.0f * Dot(v, normal)); }
inline Vec3 Project(Vec3 v, Vec3 onto) noexcept {
    const float denom = Dot(onto, onto);
    return denom > kEps * kEps ? onto * (Dot(v, onto) / denom) : Vec3::Zero();
}
inline bool ApproxEqual(Vec3 a, Vec3 b, float eps = 1e-5f) noexcept {
    return ApproxEqual(a.x, b.x, eps) && ApproxEqual(a.y, b.y, eps) && ApproxEqual(a.z, b.z, eps);
}

/* ========================================================================= */
/* Vec4                                                                      */
/* ========================================================================= */

struct Vec4 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;

    constexpr Vec4() noexcept = default;
    constexpr Vec4(float x_, float y_, float z_, float w_) noexcept : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(Vec3 xyz, float w_) noexcept : x(xyz.x), y(xyz.y), z(xyz.z), w(w_) {}
    explicit constexpr Vec4(float s) noexcept : x(s), y(s), z(s), w(s) {}
    constexpr Vec4(ClayVec4 v) noexcept : x(v.x), y(v.y), z(v.z), w(v.w) {}

    constexpr operator ClayVec4() const noexcept { return ClayVec4{x, y, z, w}; }

    static constexpr Vec4 Zero() noexcept { return {0.0f, 0.0f, 0.0f, 0.0f}; }
    static constexpr Vec4 One() noexcept { return {1.0f, 1.0f, 1.0f, 1.0f}; }

    constexpr Vec2 XY() const noexcept { return {x, y}; }
    constexpr Vec3 XYZ() const noexcept { return {x, y, z}; }

    constexpr float& operator[](size_t i) noexcept {
        return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w));
    }
    constexpr const float& operator[](size_t i) const noexcept {
        return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w));
    }

    constexpr Vec4 operator+() const noexcept { return *this; }
    constexpr Vec4 operator-() const noexcept { return {-x, -y, -z, -w}; }

    constexpr Vec4& operator+=(Vec4 rhs) noexcept { x += rhs.x; y += rhs.y; z += rhs.z; w += rhs.w; return *this; }
    constexpr Vec4& operator-=(Vec4 rhs) noexcept { x -= rhs.x; y -= rhs.y; z -= rhs.z; w -= rhs.w; return *this; }
    constexpr Vec4& operator*=(Vec4 rhs) noexcept { x *= rhs.x; y *= rhs.y; z *= rhs.z; w *= rhs.w; return *this; }
    constexpr Vec4& operator/=(Vec4 rhs) noexcept { x /= rhs.x; y /= rhs.y; z /= rhs.z; w /= rhs.w; return *this; }
    constexpr Vec4& operator*=(float s) noexcept { x *= s; y *= s; z *= s; w *= s; return *this; }
    constexpr Vec4& operator/=(float s) noexcept { x /= s; y /= s; z /= s; w /= s; return *this; }

    constexpr float Dot(Vec4 rhs) const noexcept {
        return x * rhs.x + y * rhs.y + z * rhs.z + w * rhs.w;
    }
    constexpr float LengthSq() const noexcept { return Dot(*this); }
    inline float Length() const noexcept { return std::sqrt(LengthSq()); }
    inline Vec4 Normalized(Vec4 fallback = Zero()) const noexcept {
        const float len = Length();
        return len > kEps ? Vec4{x / len, y / len, z / len, w / len} : fallback;
    }
};

constexpr Vec4 operator+(Vec4 a, Vec4 b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
constexpr Vec4 operator-(Vec4 a, Vec4 b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
constexpr Vec4 operator*(Vec4 a, Vec4 b) noexcept { return {a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w}; }
constexpr Vec4 operator/(Vec4 a, Vec4 b) noexcept { return {a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w}; }
constexpr Vec4 operator*(Vec4 a, float s) noexcept { return {a.x * s, a.y * s, a.z * s, a.w * s}; }
constexpr Vec4 operator*(float s, Vec4 a) noexcept { return {a.x * s, a.y * s, a.z * s, a.w * s}; }
constexpr Vec4 operator/(Vec4 a, float s) noexcept { return {a.x / s, a.y / s, a.z / s, a.w / s}; }
constexpr bool operator==(Vec4 a, Vec4 b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}
constexpr bool operator!=(Vec4 a, Vec4 b) noexcept { return !(a == b); }

constexpr float Dot(Vec4 a, Vec4 b) noexcept { return a.Dot(b); }
constexpr float LengthSq(Vec4 v) noexcept { return v.LengthSq(); }
inline float Length(Vec4 v) noexcept { return v.Length(); }
inline Vec4 Normalized(Vec4 v, Vec4 fallback = Vec4::Zero()) noexcept { return v.Normalized(fallback); }
constexpr float DistanceSq(Vec4 a, Vec4 b) noexcept { return (b - a).LengthSq(); }
inline float Distance(Vec4 a, Vec4 b) noexcept { return (b - a).Length(); }
constexpr Vec4 Lerp(Vec4 a, Vec4 b, float t) noexcept { return a + (b - a) * t; }
constexpr Vec4 Min(Vec4 a, Vec4 b) noexcept {
    return {a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y,
            a.z < b.z ? a.z : b.z, a.w < b.w ? a.w : b.w};
}
constexpr Vec4 Max(Vec4 a, Vec4 b) noexcept {
    return {a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y,
            a.z > b.z ? a.z : b.z, a.w > b.w ? a.w : b.w};
}
inline Vec4 Abs(Vec4 v) noexcept { return {std::fabs(v.x), std::fabs(v.y), std::fabs(v.z), std::fabs(v.w)}; }
constexpr Vec4 Clamp(Vec4 v, Vec4 lo, Vec4 hi) noexcept {
    return {Clamp(v.x, lo.x, hi.x), Clamp(v.y, lo.y, hi.y),
            Clamp(v.z, lo.z, hi.z), Clamp(v.w, lo.w, hi.w)};
}
constexpr Vec4 Reflect(Vec4 v, Vec4 normal) noexcept { return v - normal * (2.0f * Dot(v, normal)); }
inline Vec4 Project(Vec4 v, Vec4 onto) noexcept {
    const float denom = Dot(onto, onto);
    return denom > kEps * kEps ? onto * (Dot(v, onto) / denom) : Vec4::Zero();
}
inline bool ApproxEqual(Vec4 a, Vec4 b, float eps = 1e-5f) noexcept {
    return ApproxEqual(a.x, b.x, eps) && ApproxEqual(a.y, b.y, eps) &&
           ApproxEqual(a.z, b.z, eps) && ApproxEqual(a.w, b.w, eps);
}

/* ========================================================================= */
/* Integer Vectors: Vec2i, Vec3i, Vec4i                                      */
/* ========================================================================= */

struct Vec2i {
    int32_t x = 0;
    int32_t y = 0;

    constexpr Vec2i() noexcept = default;
    constexpr Vec2i(int32_t x_, int32_t y_) noexcept : x(x_), y(y_) {}
    explicit constexpr Vec2i(int32_t s) noexcept : x(s), y(s) {}
    constexpr Vec2i(ClayVec2i v) noexcept : x(v.x), y(v.y) {}

    constexpr operator ClayVec2i() const noexcept { return ClayVec2i{x, y}; }

    constexpr Vec2i operator-() const noexcept { return {-x, -y}; }
    constexpr Vec2i& operator+=(Vec2i rhs) noexcept { x += rhs.x; y += rhs.y; return *this; }
    constexpr Vec2i& operator-=(Vec2i rhs) noexcept { x -= rhs.x; y -= rhs.y; return *this; }
    constexpr Vec2i& operator*=(Vec2i rhs) noexcept { x *= rhs.x; y *= rhs.y; return *this; }
    constexpr Vec2i& operator/=(Vec2i rhs) noexcept { x /= rhs.x; y /= rhs.y; return *this; }
    constexpr Vec2i& operator*=(int32_t s) noexcept { x *= s; y *= s; return *this; }
    constexpr Vec2i& operator/=(int32_t s) noexcept { x /= s; y /= s; return *this; }
};

constexpr Vec2i operator+(Vec2i a, Vec2i b) noexcept { return {a.x + b.x, a.y + b.y}; }
constexpr Vec2i operator-(Vec2i a, Vec2i b) noexcept { return {a.x - b.x, a.y - b.y}; }
constexpr Vec2i operator*(Vec2i a, Vec2i b) noexcept { return {a.x * b.x, a.y * b.y}; }
constexpr Vec2i operator/(Vec2i a, Vec2i b) noexcept { return {a.x / b.x, a.y / b.y}; }
constexpr Vec2i operator*(Vec2i a, int32_t s) noexcept { return {a.x * s, a.y * s}; }
constexpr Vec2i operator*(int32_t s, Vec2i a) noexcept { return {a.x * s, a.y * s}; }
constexpr Vec2i operator/(Vec2i a, int32_t s) noexcept { return {a.x / s, a.y / s}; }
constexpr bool operator==(Vec2i a, Vec2i b) noexcept { return a.x == b.x && a.y == b.y; }
constexpr bool operator!=(Vec2i a, Vec2i b) noexcept { return !(a == b); }

struct Vec3i {
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;

    constexpr Vec3i() noexcept = default;
    constexpr Vec3i(int32_t x_, int32_t y_, int32_t z_) noexcept : x(x_), y(y_), z(z_) {}
    explicit constexpr Vec3i(int32_t s) noexcept : x(s), y(s), z(s) {}
    constexpr Vec3i(ClayVec3i v) noexcept : x(v.x), y(v.y), z(v.z) {}

    constexpr operator ClayVec3i() const noexcept { return ClayVec3i{x, y, z}; }

    constexpr Vec3i operator-() const noexcept { return {-x, -y, -z}; }
    constexpr Vec3i& operator+=(Vec3i rhs) noexcept { x += rhs.x; y += rhs.y; z += rhs.z; return *this; }
    constexpr Vec3i& operator-=(Vec3i rhs) noexcept { x -= rhs.x; y -= rhs.y; z -= rhs.z; return *this; }
    constexpr Vec3i& operator*=(Vec3i rhs) noexcept { x *= rhs.x; y *= rhs.y; z *= rhs.z; return *this; }
    constexpr Vec3i& operator/=(Vec3i rhs) noexcept { x /= rhs.x; y /= rhs.y; z /= rhs.z; return *this; }
    constexpr Vec3i& operator*=(int32_t s) noexcept { x *= s; y *= s; z *= s; return *this; }
    constexpr Vec3i& operator/=(int32_t s) noexcept { x /= s; y /= s; z /= s; return *this; }
};

constexpr Vec3i operator+(Vec3i a, Vec3i b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3i operator-(Vec3i a, Vec3i b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3i operator*(Vec3i a, Vec3i b) noexcept { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
constexpr Vec3i operator/(Vec3i a, Vec3i b) noexcept { return {a.x / b.x, a.y / b.y, a.z / b.z}; }
constexpr Vec3i operator*(Vec3i a, int32_t s) noexcept { return {a.x * s, a.y * s, a.z * s}; }
constexpr Vec3i operator*(int32_t s, Vec3i a) noexcept { return {a.x * s, a.y * s, a.z * s}; }
constexpr Vec3i operator/(Vec3i a, int32_t s) noexcept { return {a.x / s, a.y / s, a.z / s}; }
constexpr bool operator==(Vec3i a, Vec3i b) noexcept { return a.x == b.x && a.y == b.y && a.z == b.z; }
constexpr bool operator!=(Vec3i a, Vec3i b) noexcept { return !(a == b); }

struct Vec4i {
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
    int32_t w = 0;

    constexpr Vec4i() noexcept = default;
    constexpr Vec4i(int32_t x_, int32_t y_, int32_t z_, int32_t w_) noexcept
        : x(x_), y(y_), z(z_), w(w_) {}
    explicit constexpr Vec4i(int32_t s) noexcept : x(s), y(s), z(s), w(s) {}
    constexpr Vec4i(ClayVec4i v) noexcept : x(v.x), y(v.y), z(v.z), w(v.w) {}

    constexpr operator ClayVec4i() const noexcept { return ClayVec4i{x, y, z, w}; }

    constexpr Vec4i operator-() const noexcept { return {-x, -y, -z, -w}; }
    constexpr Vec4i& operator+=(Vec4i rhs) noexcept { x += rhs.x; y += rhs.y; z += rhs.z; w += rhs.w; return *this; }
    constexpr Vec4i& operator-=(Vec4i rhs) noexcept { x -= rhs.x; y -= rhs.y; z -= rhs.z; w -= rhs.w; return *this; }
    constexpr Vec4i& operator*=(Vec4i rhs) noexcept { x *= rhs.x; y *= rhs.y; z *= rhs.z; w *= rhs.w; return *this; }
    constexpr Vec4i& operator/=(Vec4i rhs) noexcept { x /= rhs.x; y /= rhs.y; z /= rhs.z; w /= rhs.w; return *this; }
    constexpr Vec4i& operator*=(int32_t s) noexcept { x *= s; y *= s; z *= s; w *= s; return *this; }
    constexpr Vec4i& operator/=(int32_t s) noexcept { x /= s; y /= s; z /= s; w /= s; return *this; }
};

constexpr Vec4i operator+(Vec4i a, Vec4i b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w}; }
constexpr Vec4i operator-(Vec4i a, Vec4i b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w}; }
constexpr Vec4i operator*(Vec4i a, Vec4i b) noexcept { return {a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w}; }
constexpr Vec4i operator/(Vec4i a, Vec4i b) noexcept { return {a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w}; }
constexpr Vec4i operator*(Vec4i a, int32_t s) noexcept { return {a.x * s, a.y * s, a.z * s, a.w * s}; }
constexpr Vec4i operator*(int32_t s, Vec4i a) noexcept { return {a.x * s, a.y * s, a.z * s, a.w * s}; }
constexpr Vec4i operator/(Vec4i a, int32_t s) noexcept { return {a.x / s, a.y / s, a.z / s, a.w / s}; }
constexpr bool operator==(Vec4i a, Vec4i b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}
constexpr bool operator!=(Vec4i a, Vec4i b) noexcept { return !(a == b); }

/* ========================================================================= */
/* Color4                                                                    */
/* ========================================================================= */

struct Color4 {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    constexpr Color4() noexcept = default;
    constexpr Color4(float r_, float g_, float b_, float a_ = 1.0f) noexcept
        : r(r_), g(g_), b(b_), a(a_) {}
    constexpr Color4(ClayColor4 c) noexcept : r(c.r), g(c.g), b(c.b), a(c.a) {}
    explicit constexpr Color4(Vec4 v) noexcept : r(v.x), g(v.y), b(v.z), a(v.w) {}

    constexpr operator ClayColor4() const noexcept { return ClayColor4{r, g, b, a}; }
    constexpr Vec4 ToVec4() const noexcept { return {r, g, b, a}; }

    static constexpr Color4 White() noexcept { return {1.0f, 1.0f, 1.0f, 1.0f}; }
    static constexpr Color4 Black() noexcept { return {0.0f, 0.0f, 0.0f, 1.0f}; }
    static constexpr Color4 Transparent() noexcept { return {0.0f, 0.0f, 0.0f, 0.0f}; }
    static constexpr Color4 Red() noexcept { return {1.0f, 0.0f, 0.0f, 1.0f}; }
    static constexpr Color4 Green() noexcept { return {0.0f, 1.0f, 0.0f, 1.0f}; }
    static constexpr Color4 Blue() noexcept { return {0.0f, 0.0f, 1.0f, 1.0f}; }

    constexpr Color4& operator+=(Color4 rhs) noexcept { r += rhs.r; g += rhs.g; b += rhs.b; a += rhs.a; return *this; }
    constexpr Color4& operator-=(Color4 rhs) noexcept { r -= rhs.r; g -= rhs.g; b -= rhs.b; a -= rhs.a; return *this; }
    constexpr Color4& operator*=(Color4 rhs) noexcept { r *= rhs.r; g *= rhs.g; b *= rhs.b; a *= rhs.a; return *this; }
    constexpr Color4& operator*=(float s) noexcept { r *= s; g *= s; b *= s; a *= s; return *this; }
};

constexpr Color4 operator+(Color4 lhs, Color4 rhs) noexcept {
    return {lhs.r + rhs.r, lhs.g + rhs.g, lhs.b + rhs.b, lhs.a + rhs.a};
}
constexpr Color4 operator-(Color4 lhs, Color4 rhs) noexcept {
    return {lhs.r - rhs.r, lhs.g - rhs.g, lhs.b - rhs.b, lhs.a - rhs.a};
}
constexpr Color4 operator*(Color4 lhs, Color4 rhs) noexcept {
    return {lhs.r * rhs.r, lhs.g * rhs.g, lhs.b * rhs.b, lhs.a * rhs.a};
}
constexpr Color4 operator*(Color4 c, float s) noexcept { return {c.r * s, c.g * s, c.b * s, c.a * s}; }
constexpr Color4 operator*(float s, Color4 c) noexcept { return {c.r * s, c.g * s, c.b * s, c.a * s}; }
constexpr bool operator==(Color4 lhs, Color4 rhs) noexcept {
    return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
}
constexpr bool operator!=(Color4 lhs, Color4 rhs) noexcept { return !(lhs == rhs); }
constexpr Color4 Lerp(Color4 a, Color4 b, float t) noexcept {
    return {Lerp(a.r, b.r, t), Lerp(a.g, b.g, t), Lerp(a.b, b.b, t), Lerp(a.a, b.a, t)};
}

/* ========================================================================= */
/* Quat                                                                      */
/* ========================================================================= */

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    constexpr Quat() noexcept = default;
    constexpr Quat(float x_, float y_, float z_, float w_) noexcept
        : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Quat(ClayQuat q) noexcept : x(q.x), y(q.y), z(q.z), w(q.w) {}

    constexpr operator ClayQuat() const noexcept { return ClayQuat{x, y, z, w}; }

    static constexpr Quat Identity() noexcept { return {0.0f, 0.0f, 0.0f, 1.0f}; }

    static inline Quat FromAxisAngle(Vec3 axis, float radians) noexcept {
        const float len = axis.Length();
        if (len <= kEps) {
            return Identity();
        }
        const float half = 0.5f * radians;
        const float s = std::sin(half) / len;
        return Quat{axis.x * s, axis.y * s, axis.z * s, std::cos(half)}.Normalized();
    }

    static inline Quat FromToRotation(Vec3 from, Vec3 to) noexcept {
        const float fromLen = from.Length();
        const float toLen = to.Length();
        if (fromLen <= kEps || toLen <= kEps) {
            return Identity();
        }
        const Vec3 a = from / fromLen;
        const Vec3 b = to / toLen;
        const float d = Clamp(a.Dot(b), -1.0f, 1.0f);
        if (d > 1.0f - 1e-6f) {
            return Identity();
        }
        if (d < -1.0f + 1e-6f) {
            Vec3 ortho = Cross(Vec3::UnitX(), a);
            if (ortho.LengthSq() < 1e-4f) {
                ortho = Cross(Vec3::UnitY(), a);
            }
            return FromAxisAngle(ortho, kPi);
        }
        const Vec3 c = Cross(a, b);
        return Quat{c.x, c.y, c.z, 1.0f + d}.Normalized();
    }

    static inline Quat FromEulerRad(Vec3 radians,
                                    ClayRotationOrder order = CLAY_ROT_XYZ) noexcept;
    static inline Quat FromEulerDeg(Vec3 degrees,
                                    ClayRotationOrder order = CLAY_ROT_XYZ) noexcept;
    static inline Quat FromMat4(const Mat4& m) noexcept;

    inline Vec3 ToEulerRad(ClayRotationOrder order = CLAY_ROT_XYZ) const noexcept;
    inline Vec3 ToEulerDeg(ClayRotationOrder order = CLAY_ROT_XYZ) const noexcept;
    inline Mat4 ToMat4() const noexcept;

    constexpr Quat operator-() const noexcept { return {-x, -y, -z, -w}; }
    constexpr float Dot(Quat rhs) const noexcept {
        return x * rhs.x + y * rhs.y + z * rhs.z + w * rhs.w;
    }
    constexpr float LengthSq() const noexcept { return Dot(*this); }
    inline float Length() const noexcept { return std::sqrt(LengthSq()); }
    constexpr Quat Conjugate() const noexcept { return {-x, -y, -z, w}; }

    inline Quat Inverse() const noexcept {
        const float lenSq = LengthSq();
        if (lenSq <= kEps * kEps) {
            return Identity();
        }
        const float inv = 1.0f / lenSq;
        return {-x * inv, -y * inv, -z * inv, w * inv};
    }

    inline Quat Normalized() const noexcept {
        const float len = Length();
        if (len <= kEps) {
            return Identity();
        }
        const float inv = 1.0f / len;
        return {x * inv, y * inv, z * inv, w * inv};
    }

    inline Vec3 Rotate(Vec3 v) const noexcept {
        const Quat q = Normalized();
        const Vec3 qv{q.x, q.y, q.z};
        const Vec3 t = Cross(qv, v) * 2.0f;
        return v + t * q.w + Cross(qv, t);
    }

    static inline Quat Slerp(Quat a, Quat b, float t) noexcept {
        a = a.Normalized();
        b = b.Normalized();
        float dot = a.Dot(b);
        if (dot < 0.0f) {
            b = -b;
            dot = -dot;
        }
        dot = Clamp(dot, -1.0f, 1.0f);
        if (dot > 0.9995f) {
            return Quat{
                Lerp(a.x, b.x, t),
                Lerp(a.y, b.y, t),
                Lerp(a.z, b.z, t),
                Lerp(a.w, b.w, t)
            }.Normalized();
        }
        const float theta0 = std::acos(dot);
        const float sinTheta0 = std::sin(theta0);
        const float wa = std::sin((1.0f - t) * theta0) / sinTheta0;
        const float wb = std::sin(t * theta0) / sinTheta0;
        return Quat{
            a.x * wa + b.x * wb,
            a.y * wa + b.y * wb,
            a.z * wa + b.z * wb,
            a.w * wa + b.w * wb
        }.Normalized();
    }
};

constexpr Quat operator*(Quat a, Quat b) noexcept {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
    };
}

inline Vec3 operator*(Quat q, Vec3 v) noexcept { return q.Rotate(v); }

constexpr bool operator==(Quat a, Quat b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}
constexpr bool operator!=(Quat a, Quat b) noexcept { return !(a == b); }

constexpr float Dot(Quat a, Quat b) noexcept { return a.Dot(b); }
inline Quat Slerp(Quat a, Quat b, float t) noexcept { return Quat::Slerp(a, b, t); }

/* ========================================================================= */
/* Transform                                                                 */
/* ========================================================================= */

struct Transform {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Quat rotation{0.0f, 0.0f, 0.0f, 1.0f};
    Vec3 scale{1.0f, 1.0f, 1.0f};

    constexpr Transform() noexcept = default;
    constexpr Transform(Vec3 pos, Quat rot, Vec3 scl = Vec3::One()) noexcept
        : position(pos), rotation(rot), scale(scl) {}
    constexpr Transform(ClayTransform t) noexcept
        : position(t.position), rotation(t.rotation), scale(t.scale) {}

    constexpr operator ClayTransform() const noexcept {
        return ClayTransform{position, rotation, scale};
    }

    static constexpr Transform Identity() noexcept {
        return {Vec3::Zero(), Quat::Identity(), Vec3::One()};
    }

    inline Mat4 ToMat4() const noexcept;

    inline Transform Inverse() const noexcept {
        const Quat invRot = rotation.Normalized().Conjugate();
        const Vec3 invScale{
            std::fabs(scale.x) > kEps ? 1.0f / scale.x : 1.0f,
            std::fabs(scale.y) > kEps ? 1.0f / scale.y : 1.0f,
            std::fabs(scale.z) > kEps ? 1.0f / scale.z : 1.0f
        };
        const Vec3 invPos = invRot.Rotate(-position) * invScale;
        return {invPos, invRot, invScale};
    }

    inline Vec3 TransformPoint(Vec3 p) const noexcept {
        return position + rotation.Rotate(scale * p);
    }

    inline Vec3 TransformVector(Vec3 v) const noexcept {
        return rotation.Rotate(scale * v);
    }

    inline Transform Compose(const Transform& child) const noexcept {
        return {
            position + rotation.Rotate(scale * child.position),
            (rotation * child.rotation).Normalized(),
            scale * child.scale
        };
    }

    static inline Transform Blend(const Transform& a,
                                  const Transform& b,
                                  float t) noexcept {
        return {
            Lerp(a.position, b.position, t),
            Quat::Slerp(a.rotation, b.rotation, t),
            Lerp(a.scale, b.scale, t)
        };
    }
};

inline Transform operator*(const Transform& parent, const Transform& child) noexcept {
    return parent.Compose(child);
}

constexpr bool operator==(const Transform& a, const Transform& b) noexcept {
    return a.position == b.position && a.rotation == b.rotation && a.scale == b.scale;
}
constexpr bool operator!=(const Transform& a, const Transform& b) noexcept {
    return !(a == b);
}

/* ========================================================================= */
/* EulerTRS                                                                  */
/* ========================================================================= */

struct EulerTRS {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotationDeg{0.0f, 0.0f, 0.0f};
    Vec3 scale{1.0f, 1.0f, 1.0f};
    uint32_t rotationOrder = CLAY_ROT_XYZ;

    constexpr EulerTRS() noexcept = default;
    constexpr EulerTRS(Vec3 pos,
                       Vec3 rotDeg,
                       Vec3 scl = Vec3::One(),
                       ClayRotationOrder order = CLAY_ROT_XYZ) noexcept
        : position(pos),
          rotationDeg(rotDeg),
          scale(scl),
          rotationOrder(static_cast<uint32_t>(order)) {}
    constexpr EulerTRS(ClayEulerTRS t) noexcept
        : position(t.position),
          rotationDeg(t.rotation_deg),
          scale(t.scale),
          rotationOrder(t.rotation_order) {}

    constexpr operator ClayEulerTRS() const noexcept {
        return ClayEulerTRS{position, rotationDeg, scale, rotationOrder};
    }

    static constexpr EulerTRS Identity() noexcept { return {}; }

    inline Quat ToQuat() const noexcept {
        return Quat::FromEulerDeg(rotationDeg,
                                  static_cast<ClayRotationOrder>(rotationOrder));
    }

    inline Transform ToTransform() const noexcept {
        return {position, ToQuat(), scale};
    }

    inline Mat4 ToMat4() const noexcept;

    static inline EulerTRS FromTransform(const Transform& t,
                                         ClayRotationOrder order = CLAY_ROT_XYZ) noexcept {
        return {t.position, t.rotation.ToEulerDeg(order), t.scale, order};
    }
};

constexpr bool operator==(const EulerTRS& a, const EulerTRS& b) noexcept {
    return a.position == b.position && a.rotationDeg == b.rotationDeg &&
           a.scale == b.scale && a.rotationOrder == b.rotationOrder;
}
constexpr bool operator!=(const EulerTRS& a, const EulerTRS& b) noexcept {
    return !(a == b);
}

/* ========================================================================= */
/* BBox3                                                                     */
/* ========================================================================= */

struct BBox3 {
    Vec3 min{std::numeric_limits<float>::max(),
             std::numeric_limits<float>::max(),
             std::numeric_limits<float>::max()};
    Vec3 max{-std::numeric_limits<float>::max(),
             -std::numeric_limits<float>::max(),
             -std::numeric_limits<float>::max()};

    constexpr BBox3() noexcept = default;
    constexpr BBox3(Vec3 min_, Vec3 max_) noexcept : min(min_), max(max_) {}
    constexpr BBox3(ClayBBox3 b) noexcept : min(b.min), max(b.max) {}

    constexpr operator ClayBBox3() const noexcept { return ClayBBox3{min, max}; }

    static constexpr BBox3 Empty() noexcept { return {}; }

    constexpr bool IsValid() const noexcept {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    constexpr BBox3& Expand(Vec3 p) noexcept {
        if (!IsValid()) {
            min = p;
            max = p;
        } else {
            min = Min(min, p);
            max = Max(max, p);
        }
        return *this;
    }

    constexpr BBox3& Expand(const BBox3& other) noexcept {
        if (!other.IsValid()) {
            return *this;
        }
        if (!IsValid()) {
            *this = other;
            return *this;
        }
        min = Min(min, other.min);
        max = Max(max, other.max);
        return *this;
    }

    constexpr Vec3 Center() const noexcept {
        return IsValid() ? (min + max) * 0.5f : Vec3::Zero();
    }

    /** Full box dimensions (max - min) along each axis. */
    constexpr Vec3 Extent() const noexcept {
        return IsValid() ? (max - min) : Vec3::Zero();
    }

    /** Half-extents ((max - min) * 0.5) along each axis. */
    constexpr Vec3 HalfExtent() const noexcept {
        return IsValid() ? (max - min) * 0.5f : Vec3::Zero();
    }

    /** Euclidean length of the box diagonal. */
    inline float Diagonal() const noexcept { return Extent().Length(); }

    constexpr bool Contains(Vec3 p) const noexcept {
        return IsValid() &&
               p.x >= min.x && p.x <= max.x &&
               p.y >= min.y && p.y <= max.y &&
               p.z >= min.z && p.z <= max.z;
    }

    constexpr bool Intersects(const BBox3& other) const noexcept {
        return IsValid() && other.IsValid() &&
               min.x <= other.max.x && max.x >= other.min.x &&
               min.y <= other.max.y && max.y >= other.min.y &&
               min.z <= other.max.z && max.z >= other.min.z;
    }

    inline BBox3 Transformed(const Mat4& m) const noexcept;
};

constexpr bool operator==(const BBox3& a, const BBox3& b) noexcept {
    return a.min == b.min && a.max == b.max;
}
constexpr bool operator!=(const BBox3& a, const BBox3& b) noexcept {
    return !(a == b);
}

/* ========================================================================= */
/* Ray                                                                       */
/* ========================================================================= */

struct Ray {
    Vec3 origin{0.0f, 0.0f, 0.0f};
    Vec3 direction{0.0f, 0.0f, -1.0f};

    constexpr Ray() noexcept = default;
    constexpr Ray(Vec3 origin_, Vec3 direction_) noexcept
        : origin(origin_), direction(direction_) {}
    constexpr Ray(ClayRay3 r) noexcept : origin(r.origin), direction(r.direction) {}

    constexpr operator ClayRay3() const noexcept { return ClayRay3{origin, direction}; }

    constexpr Vec3 PointAt(float t) const noexcept { return origin + direction * t; }

    inline bool IntersectPlane(Vec3 planeOrigin,
                               Vec3 planeNormal,
                               float& outT) const noexcept {
        const float denom = Dot(direction, planeNormal);
        if (std::fabs(denom) < 1e-7f) {
            return false;
        }
        const float t = Dot(planeOrigin - origin, planeNormal) / denom;
        if (t < 0.0f) {
            return false;
        }
        outT = t;
        return true;
    }

    inline bool IntersectSphere(Vec3 center,
                                float radius,
                                float& outT) const noexcept {
        const float a = Dot(direction, direction);
        if (a <= 1e-12f || radius < 0.0f) {
            return false;
        }
        const Vec3 oc = origin - center;
        const float halfB = Dot(oc, direction);
        const float c = Dot(oc, oc) - radius * radius;
        const float disc = halfB * halfB - a * c;
        if (disc < 0.0f) {
            return false;
        }
        const float sqrtD = std::sqrt(disc);
        const float t0 = (-halfB - sqrtD) / a;
        if (t0 >= 0.0f) {
            outT = t0;
            return true;
        }
        const float t1 = (-halfB + sqrtD) / a;
        if (t1 >= 0.0f) {
            outT = t1;
            return true;
        }
        return false;
    }

    inline bool IntersectBBox(const BBox3& box,
                              float& outTMin,
                              float& outTMax) const noexcept {
        if (!box.IsValid()) {
            return false;
        }
        float tmin = -std::numeric_limits<float>::infinity();
        float tmax = std::numeric_limits<float>::infinity();

        auto testAxis = [&](float ro, float rd, float bmin, float bmax) noexcept -> bool {
            if (std::fabs(rd) < 1e-8f) {
                return ro >= bmin && ro <= bmax;
            }
            float t0 = (bmin - ro) / rd;
            float t1 = (bmax - ro) / rd;
            if (t0 > t1) {
                std::swap(t0, t1);
            }
            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);
            return tmin <= tmax;
        };

        if (!testAxis(origin.x, direction.x, box.min.x, box.max.x) ||
            !testAxis(origin.y, direction.y, box.min.y, box.max.y) ||
            !testAxis(origin.z, direction.z, box.min.z, box.max.z)) {
            return false;
        }
        if (tmax < 0.0f) {
            return false;
        }
        outTMin = tmin < 0.0f ? 0.0f : tmin;
        outTMax = tmax;
        return true;
    }

    inline bool IntersectTriangle(Vec3 v0,
                                  Vec3 v1,
                                  Vec3 v2,
                                  float& outT,
                                  float& outU,
                                  float& outV,
                                  bool cullBackface = false) const noexcept {
        const Vec3 e1 = v1 - v0;
        const Vec3 e2 = v2 - v0;
        const Vec3 pvec = Cross(direction, e2);
        const float det = Dot(e1, pvec);
        if (cullBackface) {
            if (det < 1e-7f) {
                return false;
            }
        } else {
            if (std::fabs(det) < 1e-7f) {
                return false;
            }
        }
        const float invDet = 1.0f / det;
        const Vec3 tvec = origin - v0;
        const float u = Dot(tvec, pvec) * invDet;
        if (u < 0.0f || u > 1.0f) {
            return false;
        }
        const Vec3 qvec = Cross(tvec, e1);
        const float v = Dot(direction, qvec) * invDet;
        if (v < 0.0f || u + v > 1.0f) {
            return false;
        }
        const float t = Dot(e2, qvec) * invDet;
        if (t < 0.0f) {
            return false;
        }
        outT = t;
        outU = u;
        outV = v;
        return true;
    }
};

constexpr bool operator==(const Ray& a, const Ray& b) noexcept {
    return a.origin == b.origin && a.direction == b.direction;
}
constexpr bool operator!=(const Ray& a, const Ray& b) noexcept { return !(a == b); }

/* ========================================================================= */
/* Mat4 (Column-Major)                                                       */
/* ========================================================================= */

struct Mat4 {
    float m[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };

    constexpr Mat4() noexcept = default;
    constexpr Mat4(ClayMat4 c) noexcept
        : m{c.m[0], c.m[1], c.m[2], c.m[3],
            c.m[4], c.m[5], c.m[6], c.m[7],
            c.m[8], c.m[9], c.m[10], c.m[11],
            c.m[12], c.m[13], c.m[14], c.m[15]} {}

    constexpr operator ClayMat4() const noexcept {
        return ClayMat4{{
            m[0], m[1], m[2], m[3],
            m[4], m[5], m[6], m[7],
            m[8], m[9], m[10], m[11],
            m[12], m[13], m[14], m[15]
        }};
    }

    static constexpr Mat4 Identity() noexcept { return {}; }

    static constexpr Mat4 Translation(Vec3 t) noexcept {
        Mat4 r;
        r.m[12] = t.x;
        r.m[13] = t.y;
        r.m[14] = t.z;
        return r;
    }

    static constexpr Mat4 Translation(float x, float y, float z) noexcept {
        return Translation(Vec3{x, y, z});
    }

    static constexpr Mat4 Scale(Vec3 s) noexcept {
        Mat4 r;
        r.m[0] = s.x;
        r.m[5] = s.y;
        r.m[10] = s.z;
        return r;
    }

    static constexpr Mat4 Scale(float x, float y, float z) noexcept {
        return Scale(Vec3{x, y, z});
    }

    static constexpr Mat4 Scale(float uniform) noexcept {
        return Scale(Vec3{uniform, uniform, uniform});
    }

    static inline Mat4 Rotation(Quat q) noexcept {
        q = q.Normalized();
        const float xx = q.x * q.x;
        const float yy = q.y * q.y;
        const float zz = q.z * q.z;
        const float xy = q.x * q.y;
        const float xz = q.x * q.z;
        const float yz = q.y * q.z;
        const float wx = q.w * q.x;
        const float wy = q.w * q.y;
        const float wz = q.w * q.z;
        Mat4 r;
        r.m[0] = 1.0f - 2.0f * (yy + zz);
        r.m[1] = 2.0f * (xy + wz);
        r.m[2] = 2.0f * (xz - wy);
        r.m[4] = 2.0f * (xy - wz);
        r.m[5] = 1.0f - 2.0f * (xx + zz);
        r.m[6] = 2.0f * (yz + wx);
        r.m[8] = 2.0f * (xz + wy);
        r.m[9] = 2.0f * (yz - wx);
        r.m[10] = 1.0f - 2.0f * (xx + yy);
        return r;
    }

    static inline Mat4 FromTRS(Vec3 pos, Quat rot, Vec3 scale) noexcept {
        Mat4 r = Rotation(rot);
        r.m[0] *= scale.x; r.m[1] *= scale.x; r.m[2] *= scale.x;
        r.m[4] *= scale.y; r.m[5] *= scale.y; r.m[6] *= scale.y;
        r.m[8] *= scale.z; r.m[9] *= scale.z; r.m[10] *= scale.z;
        r.m[12] = pos.x;
        r.m[13] = pos.y;
        r.m[14] = pos.z;
        return r;
    }

    static inline Mat4 FromTransform(const Transform& t) noexcept {
        return FromTRS(t.position, t.rotation, t.scale);
    }

    static inline Mat4 LookAt(Vec3 eye, Vec3 target, Vec3 up) noexcept {
        const Vec3 f = (target - eye).Normalized(Vec3{0.0f, 0.0f, -1.0f});
        const Vec3 r = Cross(f, up).Normalized(Vec3::UnitX());
        const Vec3 u = Cross(r, f);
        Mat4 out;
        out.m[0] = r.x;  out.m[4] = r.y;  out.m[8] = r.z;
        out.m[1] = u.x;  out.m[5] = u.y;  out.m[9] = u.z;
        out.m[2] = -f.x; out.m[6] = -f.y; out.m[10] = -f.z;
        out.m[12] = -Dot(r, eye);
        out.m[13] = -Dot(u, eye);
        out.m[14] = Dot(f, eye);
        return out;
    }

    static inline Mat4 Perspective(float fovYRadians,
                                   float aspect,
                                   float nearClip,
                                   float farClip) noexcept {
        const float nearP = std::max(nearClip, 1e-4f);
        const float farP = std::max(farClip, nearP + 1e-3f);
        const float safeAspect = std::fabs(aspect) > kEps ? aspect : 1.0f;
        const float f = 1.0f / std::tan(fovYRadians * 0.5f);
        Mat4 r;
        r.m[0] = f / safeAspect;
        r.m[5] = f;
        r.m[10] = (farP + nearP) / (nearP - farP);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * farP * nearP) / (nearP - farP);
        r.m[15] = 0.0f;
        return r;
    }

    static inline Mat4 Ortho(float left,
                             float right,
                             float bottom,
                             float top,
                             float nearClip,
                             float farClip) noexcept {
        const float rl = right - left;
        const float tb = top - bottom;
        const float fn = farClip - nearClip;
        Mat4 r;
        if (std::fabs(rl) <= kEps || std::fabs(tb) <= kEps || std::fabs(fn) <= kEps) {
            return r;
        }
        r.m[0] = 2.0f / rl;
        r.m[5] = 2.0f / tb;
        r.m[10] = -2.0f / fn;
        r.m[12] = -(right + left) / rl;
        r.m[13] = -(top + bottom) / tb;
        r.m[14] = -(farClip + nearClip) / fn;
        return r;
    }

    constexpr Vec3 Col0() const noexcept { return {m[0], m[1], m[2]}; }
    constexpr Vec3 Col1() const noexcept { return {m[4], m[5], m[6]}; }
    constexpr Vec3 Col2() const noexcept { return {m[8], m[9], m[10]}; }
    constexpr Vec3 GetTranslation() const noexcept { return {m[12], m[13], m[14]}; }
    constexpr float& operator[](size_t i) noexcept { return m[i]; }
    constexpr const float& operator[](size_t i) const noexcept { return m[i]; }
    constexpr float* Data() noexcept { return m; }
    constexpr const float* Data() const noexcept { return m; }

    constexpr Mat4 Transpose() const noexcept {
        Mat4 out;
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                out.m[row * 4 + col] = m[col * 4 + row];
            }
        }
        return out;
    }

    constexpr float Determinant() const noexcept {
        const float c0 = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] +
                         m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
        const float c1 = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] -
                         m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
        const float c2 = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] +
                         m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
        const float c3 = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] -
                         m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
        return m[0]*c0 + m[1]*c1 + m[2]*c2 + m[3]*c3;
    }

    inline bool TryInverse(Mat4& out) const noexcept {
        float inv[16];
        inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
        inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
        inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
        inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
        inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
        inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
        inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
        inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
        inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
        inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
        inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
        inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
        inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
        inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
        inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
        inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

        const float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
        if (std::fabs(det) < 1e-10f) {
            return false;
        }
        const float invDet = 1.0f / det;
        for (int i = 0; i < 16; ++i) {
            out.m[i] = inv[i] * invDet;
        }
        return true;
    }

    inline Mat4 Inverse() const noexcept {
        Mat4 out;
        return TryInverse(out) ? out : Identity();
    }

    inline Vec3 TransformPoint(Vec3 p) const noexcept {
        const float rx = m[0]*p.x + m[4]*p.y + m[8]*p.z + m[12];
        const float ry = m[1]*p.x + m[5]*p.y + m[9]*p.z + m[13];
        const float rz = m[2]*p.x + m[6]*p.y + m[10]*p.z + m[14];
        const float rw = m[3]*p.x + m[7]*p.y + m[11]*p.z + m[15];
        if (std::fabs(rw - 1.0f) > 1e-6f && std::fabs(rw) > 1e-10f) {
            const float invW = 1.0f / rw;
            return {rx * invW, ry * invW, rz * invW};
        }
        return {rx, ry, rz};
    }

    constexpr Vec3 TransformVector(Vec3 v) const noexcept {
        return {
            m[0]*v.x + m[4]*v.y + m[8]*v.z,
            m[1]*v.x + m[5]*v.y + m[9]*v.z,
            m[2]*v.x + m[6]*v.y + m[10]*v.z
        };
    }

    /**
     * Projects a world-space point using `*this` as the ViewProjection matrix
     * into viewport pixel coordinates (x, y) and normalized depth z in [0, 1].
     */
    inline Vec3 Project(Vec3 worldPoint, Vec4 viewportRect) const noexcept {
        const float cx = m[0]*worldPoint.x + m[4]*worldPoint.y + m[8]*worldPoint.z + m[12];
        const float cy = m[1]*worldPoint.x + m[5]*worldPoint.y + m[9]*worldPoint.z + m[13];
        const float cz = m[2]*worldPoint.x + m[6]*worldPoint.y + m[10]*worldPoint.z + m[14];
        const float cw = m[3]*worldPoint.x + m[7]*worldPoint.y + m[11]*worldPoint.z + m[15];
        if (std::fabs(cw) < 1e-10f) {
            return Vec3::Zero();
        }
        const float invW = 1.0f / cw;
        const float ndcX = cx * invW;
        const float ndcY = cy * invW;
        const float ndcZ = cz * invW;
        return {
            viewportRect.x + (ndcX + 1.0f) * 0.5f * viewportRect.z,
            viewportRect.y + (1.0f - ndcY) * 0.5f * viewportRect.w,
            (ndcZ + 1.0f) * 0.5f
        };
    }

    inline Vec3 Project(Vec3 worldPoint,
                        const ClayViewportCamera& viewport) const noexcept {
        return Project(worldPoint, Vec4{viewport.viewport_x, viewport.viewport_y,
                                        viewport.viewport_width, viewport.viewport_height});
    }

    /**
     * Unprojects viewport pixel coordinates (screenPos) and depth in [0, 1]
     * using `*this` as the ViewProjection matrix back into world space.
     */
    inline Vec3 Unproject(Vec2 screenPos,
                          float depth,
                          Vec4 viewportRect) const noexcept {
        if (viewportRect.z <= 0.0f || viewportRect.w <= 0.0f) {
            return Vec3::Zero();
        }
        const float ndcX = 2.0f * (screenPos.x - viewportRect.x) / viewportRect.z - 1.0f;
        const float ndcY = 1.0f - 2.0f * (screenPos.y - viewportRect.y) / viewportRect.w;
        const float ndcZ = depth * 2.0f - 1.0f;
        return Inverse().TransformPoint(Vec3{ndcX, ndcY, ndcZ});
    }

    inline Vec3 Unproject(Vec2 screenPos,
                          float depth,
                          const ClayViewportCamera& viewport) const noexcept {
        return Unproject(screenPos, depth,
                         Vec4{viewport.viewport_x, viewport.viewport_y,
                              viewport.viewport_width, viewport.viewport_height});
    }

    /** Projects using viewport.view_projection_matrix directly. */
    static inline Vec3 ProjectPoint(Vec3 worldPoint,
                                    const ClayViewportCamera& viewport) noexcept {
        return Mat4(viewport.view_projection_matrix).Project(worldPoint, viewport);
    }

    /** Unprojects using viewport.inverse_view_projection_matrix directly. */
    static inline Vec3 UnprojectPoint(Vec2 screenPos,
                                      float depth,
                                      const ClayViewportCamera& viewport) noexcept {
        if (viewport.viewport_width <= 0.0f || viewport.viewport_height <= 0.0f) {
            return Vec3::Zero();
        }
        const float ndcX = 2.0f * (screenPos.x - viewport.viewport_x) / viewport.viewport_width - 1.0f;
        const float ndcY = 1.0f - 2.0f * (screenPos.y - viewport.viewport_y) / viewport.viewport_height;
        const float ndcZ = depth * 2.0f - 1.0f;
        return Mat4(viewport.inverse_view_projection_matrix).TransformPoint(Vec3{ndcX, ndcY, ndcZ});
    }

    /** Builds a world-space pick ray from viewport screen coordinates. */
    static inline Ray ScreenPointToRay(Vec2 screenPos,
                                       const ClayViewportCamera& viewport) noexcept {
        const Vec3 nearPt = UnprojectPoint(screenPos, 0.0f, viewport);
        const Vec3 farPt = UnprojectPoint(screenPos, 1.0f, viewport);
        return Ray{nearPt, (farPt - nearPt).Normalized(Vec3{0.0f, 0.0f, -1.0f})};
    }
};

constexpr Mat4 operator*(const Mat4& a, const Mat4& b) noexcept {
    Mat4 out;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            out.m[col * 4 + row] =
                a.m[row] * b.m[col * 4 + 0] +
                a.m[4 + row] * b.m[col * 4 + 1] +
                a.m[8 + row] * b.m[col * 4 + 2] +
                a.m[12 + row] * b.m[col * 4 + 3];
        }
    }
    return out;
}

constexpr Vec4 operator*(const Mat4& a, Vec4 v) noexcept {
    return {
        a.m[0]*v.x + a.m[4]*v.y + a.m[8]*v.z + a.m[12]*v.w,
        a.m[1]*v.x + a.m[5]*v.y + a.m[9]*v.z + a.m[13]*v.w,
        a.m[2]*v.x + a.m[6]*v.y + a.m[10]*v.z + a.m[14]*v.w,
        a.m[3]*v.x + a.m[7]*v.y + a.m[11]*v.z + a.m[15]*v.w
    };
}

constexpr bool operator==(const Mat4& a, const Mat4& b) noexcept {
    for (int i = 0; i < 16; ++i) {
        if (a.m[i] != b.m[i]) {
            return false;
        }
    }
    return true;
}
constexpr bool operator!=(const Mat4& a, const Mat4& b) noexcept { return !(a == b); }

/* ========================================================================= */
/* Deferred Cross-Type Inline Definitions                                    */
/* ========================================================================= */

inline Quat Quat::FromEulerRad(Vec3 radians, ClayRotationOrder order) noexcept {
    const Quat qx = FromAxisAngle(Vec3::UnitX(), radians.x);
    const Quat qy = FromAxisAngle(Vec3::UnitY(), radians.y);
    const Quat qz = FromAxisAngle(Vec3::UnitZ(), radians.z);
    switch (order) {
        case CLAY_ROT_XZY: return ((qy * qz) * qx).Normalized();
        case CLAY_ROT_YXZ: return ((qz * qx) * qy).Normalized();
        case CLAY_ROT_YZX: return ((qx * qz) * qy).Normalized();
        case CLAY_ROT_ZXY: return ((qy * qx) * qz).Normalized();
        case CLAY_ROT_ZYX: return ((qx * qy) * qz).Normalized();
        case CLAY_ROT_XYZ:
        default:           return ((qz * qy) * qx).Normalized();
    }
}

inline Quat Quat::FromEulerDeg(Vec3 degrees, ClayRotationOrder order) noexcept {
    return FromEulerRad(Vec3{DegToRad(degrees.x), DegToRad(degrees.y), DegToRad(degrees.z)},
                        order);
}

inline Quat Quat::FromMat4(const Mat4& matrix) noexcept {
    const Vec3 c0 = matrix.Col0().Normalized(Vec3::UnitX());
    const Vec3 c1 = matrix.Col1().Normalized(Vec3::UnitY());
    const Vec3 c2 = matrix.Col2().Normalized(Vec3::UnitZ());
    const float m00 = c0.x, m10 = c0.y, m20 = c0.z;
    const float m01 = c1.x, m11 = c1.y, m21 = c1.z;
    const float m02 = c2.x, m12 = c2.y, m22 = c2.z;

    const float tr = m00 + m11 + m22;
    Quat q;
    if (tr > 0.0f) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m21 - m12) / s;
        q.y = (m02 - m20) / s;
        q.z = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q.w = (m21 - m12) / s;
        q.x = 0.25f * s;
        q.y = (m10 + m01) / s;
        q.z = (m02 + m20) / s;
    } else if (m11 > m22) {
        const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q.w = (m02 - m20) / s;
        q.x = (m10 + m01) / s;
        q.y = 0.25f * s;
        q.z = (m21 + m12) / s;
    } else {
        const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q.w = (m10 - m01) / s;
        q.x = (m02 + m20) / s;
        q.y = (m21 + m12) / s;
        q.z = 0.25f * s;
    }
    return q.Normalized();
}

inline Mat4 Quat::ToMat4() const noexcept {
    return Mat4::Rotation(*this);
}

inline Vec3 Quat::ToEulerRad(ClayRotationOrder order) const noexcept {
    const Mat4 mat = Mat4::Rotation(*this);
    const float m11 = mat.m[0], m12 = mat.m[4], m13 = mat.m[8];
    const float m21 = mat.m[1], m22 = mat.m[5], m23 = mat.m[9];
    const float m31 = mat.m[2], m32 = mat.m[6], m33 = mat.m[10];
    constexpr float kGimbalEps = 0.9999999f;

    float rx = 0.0f, ry = 0.0f, rz = 0.0f;
    switch (order) {
        case CLAY_ROT_XYZ:
            ry = std::asin(-Clamp(m31, -1.0f, 1.0f));
            if (std::fabs(m31) < kGimbalEps) {
                rz = std::atan2(m21, m11);
                rx = std::atan2(m32, m33);
            } else {
                rz = std::atan2(-m12, m22);
                rx = 0.0f;
            }
            break;
        case CLAY_ROT_XZY:
            rz = std::asin(Clamp(m21, -1.0f, 1.0f));
            if (std::fabs(m21) < kGimbalEps) {
                ry = std::atan2(-m31, m11);
                rx = std::atan2(-m23, m22);
            } else {
                ry = 0.0f;
                rx = std::atan2(m32, m33);
            }
            break;
        case CLAY_ROT_YXZ:
            rx = std::asin(Clamp(m32, -1.0f, 1.0f));
            if (std::fabs(m32) < kGimbalEps) {
                rz = std::atan2(-m12, m22);
                ry = std::atan2(-m31, m33);
            } else {
                rz = 0.0f;
                ry = std::atan2(m13, m11);
            }
            break;
        case CLAY_ROT_YZX:
            rz = std::asin(-Clamp(m12, -1.0f, 1.0f));
            if (std::fabs(m12) < kGimbalEps) {
                rx = std::atan2(m32, m22);
                ry = std::atan2(m13, m11);
            } else {
                rx = std::atan2(-m23, m33);
                ry = 0.0f;
            }
            break;
        case CLAY_ROT_ZXY:
            rx = std::asin(-Clamp(m23, -1.0f, 1.0f));
            if (std::fabs(m23) < kGimbalEps) {
                ry = std::atan2(m13, m33);
                rz = std::atan2(m21, m22);
            } else {
                ry = std::atan2(-m31, m11);
                rz = 0.0f;
            }
            break;
        case CLAY_ROT_ZYX:
            ry = std::asin(Clamp(m13, -1.0f, 1.0f));
            if (std::fabs(m13) < kGimbalEps) {
                rx = std::atan2(-m23, m33);
                rz = std::atan2(-m12, m11);
            } else {
                rx = std::atan2(m32, m22);
                rz = 0.0f;
            }
            break;
    }
    return {rx, ry, rz};
}

inline Vec3 Quat::ToEulerDeg(ClayRotationOrder order) const noexcept {
    const Vec3 rad = ToEulerRad(order);
    return {RadToDeg(rad.x), RadToDeg(rad.y), RadToDeg(rad.z)};
}

inline Mat4 Transform::ToMat4() const noexcept {
    return Mat4::FromTRS(position, rotation, scale);
}

inline Mat4 EulerTRS::ToMat4() const noexcept {
    return Mat4::FromTRS(position, ToQuat(), scale);
}

inline BBox3 BBox3::Transformed(const Mat4& mat) const noexcept {
    if (!IsValid()) {
        return Empty();
    }
    BBox3 out = Empty();
    const Vec3 corners[8] = {
        {min.x, min.y, min.z}, {max.x, min.y, min.z},
        {min.x, max.y, min.z}, {max.x, max.y, min.z},
        {min.x, min.y, max.z}, {max.x, min.y, max.z},
        {min.x, max.y, max.z}, {max.x, max.y, max.z}
    };
    for (const Vec3& c : corners) {
        out.Expand(mat.TransformPoint(c));
    }
    return out;
}

/* ========================================================================= */
/* ABI Binary Layout Compatibility Checks                                    */
/* ========================================================================= */

static_assert(std::is_standard_layout_v<Vec2> && sizeof(Vec2) == sizeof(ClayVec2) && alignof(Vec2) == alignof(ClayVec2));
static_assert(std::is_standard_layout_v<Vec3> && sizeof(Vec3) == sizeof(ClayVec3) && alignof(Vec3) == alignof(ClayVec3));
static_assert(std::is_standard_layout_v<Vec4> && sizeof(Vec4) == sizeof(ClayVec4) && alignof(Vec4) == alignof(ClayVec4));
static_assert(std::is_standard_layout_v<Vec2i> && sizeof(Vec2i) == sizeof(ClayVec2i) && alignof(Vec2i) == alignof(ClayVec2i));
static_assert(std::is_standard_layout_v<Vec3i> && sizeof(Vec3i) == sizeof(ClayVec3i) && alignof(Vec3i) == alignof(ClayVec3i));
static_assert(std::is_standard_layout_v<Vec4i> && sizeof(Vec4i) == sizeof(ClayVec4i) && alignof(Vec4i) == alignof(ClayVec4i));
static_assert(std::is_standard_layout_v<Quat> && sizeof(Quat) == sizeof(ClayQuat) && alignof(Quat) == alignof(ClayQuat));
static_assert(std::is_standard_layout_v<Mat4> && sizeof(Mat4) == sizeof(ClayMat4) && alignof(Mat4) == alignof(ClayMat4));
static_assert(std::is_standard_layout_v<Transform> && sizeof(Transform) == sizeof(ClayTransform) && sizeof(Transform) == 40u && alignof(Transform) == alignof(ClayTransform));
static_assert(std::is_standard_layout_v<EulerTRS> && sizeof(EulerTRS) == sizeof(ClayEulerTRS) && alignof(EulerTRS) == alignof(ClayEulerTRS));
static_assert(std::is_standard_layout_v<BBox3> && sizeof(BBox3) == sizeof(ClayBBox3) && alignof(BBox3) == alignof(ClayBBox3));
static_assert(std::is_standard_layout_v<Ray> && sizeof(Ray) == sizeof(ClayRay3) && alignof(Ray) == alignof(ClayRay3));
static_assert(std::is_standard_layout_v<Color4> && sizeof(Color4) == sizeof(ClayColor4) && alignof(Color4) == alignof(ClayColor4));

} // namespace clay::ext
