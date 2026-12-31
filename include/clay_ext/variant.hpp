/**
 * @file clay_ext/variant.hpp
 * @brief Compact std::variant-backed typed value container and zero-copy
 *        ClayVariantView bridge for Clay Graph Host ABI 1.0.
 */
#pragma once

#include "clay_abi/clay_types.h"
#include "clay_ext/math.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace clay::ext {

namespace detail {

/** Small copyable heap box keeping VariantValue compact when holding Mat4 (64B). */
struct BoxedMat4 {
    std::unique_ptr<clay::ext::Mat4> ptr;

    BoxedMat4() : ptr(std::make_unique<clay::ext::Mat4>()) {}
    explicit BoxedMat4(const clay::ext::Mat4& m)
        : ptr(std::make_unique<clay::ext::Mat4>(m)) {}

    BoxedMat4(const BoxedMat4& other)
        : ptr(other.ptr ? std::make_unique<clay::ext::Mat4>(*other.ptr)
                        : std::make_unique<clay::ext::Mat4>()) {}

    BoxedMat4& operator=(const BoxedMat4& other) {
        if (this != &other) {
            ptr = other.ptr ? std::make_unique<clay::ext::Mat4>(*other.ptr)
                            : std::make_unique<clay::ext::Mat4>();
        }
        return *this;
    }

    BoxedMat4(BoxedMat4&&) noexcept = default;
    BoxedMat4& operator=(BoxedMat4&&) noexcept = default;

    const clay::ext::Mat4& Get() const noexcept {
        static const clay::ext::Mat4 kIdentity = clay::ext::Mat4::Identity();
        return ptr ? *ptr : kIdentity;
    }

    friend bool operator==(const BoxedMat4& a, const BoxedMat4& b) noexcept {
        return a.Get() == b.Get();
    }
};

} // namespace detail

/**
 * Compact std::variant-backed owned value covering all ClayValueType scalars
 * and arrays while preserving exact USD token/string/asset-path tags.
 */
class VariantValue {
public:
    using Storage = std::variant<
        std::monostate,
        bool,
        int32_t,
        int64_t,
        uint32_t,
        float,
        double,
        clay::ext::Vec2,
        clay::ext::Vec3,
        clay::ext::Vec4,
        clay::ext::Quat,
        detail::BoxedMat4,
        std::string,
        std::vector<float>,
        std::vector<int32_t>,
        std::vector<clay::ext::Vec2>,
        std::vector<clay::ext::Vec3>,
        std::vector<clay::ext::Vec4>,
        std::vector<std::string>,
        std::vector<uint8_t>,
        std::vector<uint64_t>,
        std::vector<clay::ext::Vec3i>,
        std::vector<double>,
        std::vector<clay::ext::Vec2i>>;

    VariantValue() noexcept = default;

    /* ---- Typed Factories ---- */

    static VariantValue None() noexcept { return VariantValue{}; }
    static VariantValue Bool(bool v) { return VariantValue(CLAY_VAL_BOOL, v); }
    static VariantValue Int32(int32_t v) { return VariantValue(CLAY_VAL_INT32, v); }
    static VariantValue Int64(int64_t v) { return VariantValue(CLAY_VAL_INT64, v); }
    static VariantValue UInt32(uint32_t v) { return VariantValue(CLAY_VAL_UINT32, v); }
    static VariantValue Float(float v) { return VariantValue(CLAY_VAL_FLOAT, v); }
    static VariantValue Double(double v) { return VariantValue(CLAY_VAL_DOUBLE, v); }
    static VariantValue Vec2(clay::ext::Vec2 v) { return VariantValue(CLAY_VAL_VEC2F, v); }
    static VariantValue Vec3(clay::ext::Vec3 v) { return VariantValue(CLAY_VAL_VEC3F, v); }
    static VariantValue Vec4(clay::ext::Vec4 v) { return VariantValue(CLAY_VAL_VEC4F, v); }
    static VariantValue Quat(clay::ext::Quat v) { return VariantValue(CLAY_VAL_QUATF, v); }
    static VariantValue Mat4(const clay::ext::Mat4& v) {
        return VariantValue(CLAY_VAL_MAT4F, detail::BoxedMat4(v));
    }
    static VariantValue String(std::string v) {
        return VariantValue(CLAY_VAL_STRING, std::move(v));
    }
    static VariantValue Token(std::string v) {
        return VariantValue(CLAY_VAL_TOKEN, std::move(v));
    }
    static VariantValue AssetPath(std::string v) {
        return VariantValue(CLAY_VAL_ASSET_PATH, std::move(v));
    }
    static VariantValue FloatArray(std::vector<float> v) {
        return VariantValue(CLAY_VAL_FLOAT_ARRAY, std::move(v));
    }
    static VariantValue Int32Array(std::vector<int32_t> v) {
        return VariantValue(CLAY_VAL_INT32_ARRAY, std::move(v));
    }
    static VariantValue Vec2Array(std::vector<clay::ext::Vec2> v) {
        return VariantValue(CLAY_VAL_VEC2F_ARRAY, std::move(v));
    }
    static VariantValue Vec3Array(std::vector<clay::ext::Vec3> v) {
        return VariantValue(CLAY_VAL_VEC3F_ARRAY, std::move(v));
    }
    static VariantValue Vec4Array(std::vector<clay::ext::Vec4> v) {
        return VariantValue(CLAY_VAL_VEC4F_ARRAY, std::move(v));
    }
    static VariantValue StringArray(std::vector<std::string> v) {
        return VariantValue(CLAY_VAL_STRING_ARRAY, std::move(v));
    }
    static VariantValue BoolArray(std::vector<uint8_t> v) {
        return VariantValue(CLAY_VAL_BOOL_ARRAY, std::move(v));
    }
    static VariantValue UInt64Array(std::vector<uint64_t> v) {
        return VariantValue(CLAY_VAL_UINT64_ARRAY, std::move(v));
    }
    static VariantValue Vec3iArray(std::vector<clay::ext::Vec3i> v) {
        return VariantValue(CLAY_VAL_VEC3I_ARRAY, std::move(v));
    }
    static VariantValue Vec2iArray(std::vector<clay::ext::Vec2i> v) {
        return VariantValue(CLAY_VAL_VEC2I_ARRAY, std::move(v));
    }
    static VariantValue AssetPathArray(std::vector<std::string> v) {
        return VariantValue(CLAY_VAL_ASSET_PATH_ARRAY, std::move(v));
    }
    static VariantValue DoubleArray(std::vector<double> v) {
        return VariantValue(CLAY_VAL_DOUBLE_ARRAY, std::move(v));
    }

    /* ---- C11 ABI View Interop ---- */

    static VariantValue FromView(const ClayVariantView& view) {
        const auto type = static_cast<ClayValueType>(view.type);
        if (type == CLAY_VAL_NONE) {
            return None();
        }
        switch (type) {
            case CLAY_VAL_BOOL:
                return Bool(view.data ? (*static_cast<const uint8_t*>(view.data) != 0u) : false);
            case CLAY_VAL_INT32:
                return Int32(view.data ? *static_cast<const int32_t*>(view.data) : 0);
            case CLAY_VAL_INT64:
                return Int64(view.data ? *static_cast<const int64_t*>(view.data) : 0);
            case CLAY_VAL_UINT32:
                return UInt32(view.data ? *static_cast<const uint32_t*>(view.data) : 0u);
            case CLAY_VAL_FLOAT:
                return Float(view.data ? *static_cast<const float*>(view.data) : 0.0f);
            case CLAY_VAL_DOUBLE:
                return Double(view.data ? *static_cast<const double*>(view.data) : 0.0);
            case CLAY_VAL_VEC2F:
                return Vec2(view.data ? clay::ext::Vec2(*static_cast<const ClayVec2*>(view.data))
                                      : clay::ext::Vec2{});
            case CLAY_VAL_VEC3F:
                return Vec3(view.data ? clay::ext::Vec3(*static_cast<const ClayVec3*>(view.data))
                                      : clay::ext::Vec3{});
            case CLAY_VAL_VEC4F:
                return Vec4(view.data ? clay::ext::Vec4(*static_cast<const ClayVec4*>(view.data))
                                      : clay::ext::Vec4{});
            case CLAY_VAL_QUATF:
                return Quat(view.data ? clay::ext::Quat(*static_cast<const ClayQuat*>(view.data))
                                      : clay::ext::Quat::Identity());
            case CLAY_VAL_MAT4F:
                return Mat4(view.data ? clay::ext::Mat4(*static_cast<const ClayMat4*>(view.data))
                                      : clay::ext::Mat4::Identity());
            case CLAY_VAL_STRING:
            case CLAY_VAL_TOKEN:
            case CLAY_VAL_ASSET_PATH: {
                std::string s;
                if (view.data && view.count > 0u) {
                    s.assign(static_cast<const char*>(view.data),
                             static_cast<size_t>(view.count));
                }
                return VariantValue(type, std::move(s));
            }
            case CLAY_VAL_FLOAT_ARRAY: {
                std::vector<float> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const float*>(view.data);
                    arr.assign(p, p + view.count);
                }
                return FloatArray(std::move(arr));
            }
            case CLAY_VAL_INT32_ARRAY: {
                std::vector<int32_t> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const int32_t*>(view.data);
                    arr.assign(p, p + view.count);
                }
                return Int32Array(std::move(arr));
            }
            case CLAY_VAL_VEC2F_ARRAY: {
                std::vector<clay::ext::Vec2> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const ClayVec2*>(view.data);
                    arr.reserve(view.count);
                    for (uint32_t i = 0; i < view.count; ++i) {
                        arr.emplace_back(p[i]);
                    }
                }
                return Vec2Array(std::move(arr));
            }
            case CLAY_VAL_VEC3F_ARRAY: {
                std::vector<clay::ext::Vec3> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const ClayVec3*>(view.data);
                    arr.reserve(view.count);
                    for (uint32_t i = 0; i < view.count; ++i) {
                        arr.emplace_back(p[i]);
                    }
                }
                return Vec3Array(std::move(arr));
            }
            case CLAY_VAL_VEC4F_ARRAY: {
                std::vector<clay::ext::Vec4> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const ClayVec4*>(view.data);
                    arr.reserve(view.count);
                    for (uint32_t i = 0; i < view.count; ++i) {
                        arr.emplace_back(p[i]);
                    }
                }
                return Vec4Array(std::move(arr));
            }
            case CLAY_VAL_STRING_ARRAY:
            case CLAY_VAL_ASSET_PATH_ARRAY: {
                std::vector<std::string> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const char* const*>(view.data);
                    arr.reserve(view.count);
                    for (uint32_t i = 0; i < view.count; ++i) {
                        arr.emplace_back(p[i] ? p[i] : "");
                    }
                }
                return VariantValue(type, std::move(arr));
            }
            case CLAY_VAL_BOOL_ARRAY: {
                std::vector<uint8_t> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const uint8_t*>(view.data);
                    arr.assign(p, p + view.count);
                }
                return BoolArray(std::move(arr));
            }
            case CLAY_VAL_UINT64_ARRAY: {
                std::vector<uint64_t> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const uint64_t*>(view.data);
                    arr.assign(p, p + view.count);
                }
                return UInt64Array(std::move(arr));
            }
            case CLAY_VAL_VEC3I_ARRAY: {
                std::vector<clay::ext::Vec3i> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const ClayVec3i*>(view.data);
                    arr.reserve(view.count);
                    for (uint32_t i = 0; i < view.count; ++i) {
                        arr.emplace_back(p[i]);
                    }
                }
                return Vec3iArray(std::move(arr));
            }
            case CLAY_VAL_VEC2I_ARRAY: {
                std::vector<clay::ext::Vec2i> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const ClayVec2i*>(view.data);
                    arr.reserve(view.count);
                    for (uint32_t i = 0; i < view.count; ++i) {
                        arr.emplace_back(p[i]);
                    }
                }
                return Vec2iArray(std::move(arr));
            }
            case CLAY_VAL_DOUBLE_ARRAY: {
                std::vector<double> arr;
                if (view.data && view.count > 0u) {
                    const auto* p = static_cast<const double*>(view.data);
                    arr.assign(p, p + view.count);
                }
                return DoubleArray(std::move(arr));
            }
            case CLAY_VAL_NONE:
            default:
                return None();
        }
    }

    /**
     * Materializes a borrowed zero-copy ClayVariantView for the duration of
     * `fn(const ClayVariantView&)`. Allocates temporary pointer storage only
     * when holding a string or asset-path array.
     */
    template <typename Fn>
    decltype(auto) WithView(Fn&& fn) const {
        ClayVariantView view{};
        view.type = static_cast<uint32_t>(tag_);
        uint8_t boolScratch = 0u;
        std::vector<const char*> strPtrs;

        switch (tag_) {
            case CLAY_VAL_BOOL:
                boolScratch = std::get<bool>(value_) ? 1u : 0u;
                view.count = 1u;
                view.data = &boolScratch;
                break;
            case CLAY_VAL_INT32:
                view.count = 1u;
                view.data = &std::get<int32_t>(value_);
                break;
            case CLAY_VAL_INT64:
                view.count = 1u;
                view.data = &std::get<int64_t>(value_);
                break;
            case CLAY_VAL_UINT32:
                view.count = 1u;
                view.data = &std::get<uint32_t>(value_);
                break;
            case CLAY_VAL_FLOAT:
                view.count = 1u;
                view.data = &std::get<float>(value_);
                break;
            case CLAY_VAL_DOUBLE:
                view.count = 1u;
                view.data = &std::get<double>(value_);
                break;
            case CLAY_VAL_VEC2F:
                view.count = 1u;
                view.data = &std::get<clay::ext::Vec2>(value_);
                break;
            case CLAY_VAL_VEC3F:
                view.count = 1u;
                view.data = &std::get<clay::ext::Vec3>(value_);
                break;
            case CLAY_VAL_VEC4F:
                view.count = 1u;
                view.data = &std::get<clay::ext::Vec4>(value_);
                break;
            case CLAY_VAL_QUATF:
                view.count = 1u;
                view.data = &std::get<clay::ext::Quat>(value_);
                break;
            case CLAY_VAL_MAT4F:
                view.count = 1u;
                view.data = &std::get<detail::BoxedMat4>(value_).Get();
                break;
            case CLAY_VAL_STRING:
            case CLAY_VAL_TOKEN:
            case CLAY_VAL_ASSET_PATH: {
                const auto& s = std::get<std::string>(value_);
                view.count = static_cast<uint32_t>(s.size());
                view.data = s.data();
                break;
            }
            case CLAY_VAL_FLOAT_ARRAY: {
                const auto& a = std::get<std::vector<float>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_INT32_ARRAY: {
                const auto& a = std::get<std::vector<int32_t>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_VEC2F_ARRAY: {
                const auto& a = std::get<std::vector<clay::ext::Vec2>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_VEC3F_ARRAY: {
                const auto& a = std::get<std::vector<clay::ext::Vec3>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_VEC4F_ARRAY: {
                const auto& a = std::get<std::vector<clay::ext::Vec4>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_STRING_ARRAY:
            case CLAY_VAL_ASSET_PATH_ARRAY: {
                const auto& a = std::get<std::vector<std::string>>(value_);
                strPtrs.reserve(a.size());
                for (const std::string& item : a) {
                    strPtrs.push_back(item.c_str());
                }
                view.count = static_cast<uint32_t>(strPtrs.size());
                view.data = strPtrs.data();
                break;
            }
            case CLAY_VAL_BOOL_ARRAY: {
                const auto& a = std::get<std::vector<uint8_t>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_UINT64_ARRAY: {
                const auto& a = std::get<std::vector<uint64_t>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_VEC3I_ARRAY: {
                const auto& a = std::get<std::vector<clay::ext::Vec3i>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_VEC2I_ARRAY: {
                const auto& a = std::get<std::vector<clay::ext::Vec2i>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_DOUBLE_ARRAY: {
                const auto& a = std::get<std::vector<double>>(value_);
                view.count = static_cast<uint32_t>(a.size());
                view.data = a.data();
                break;
            }
            case CLAY_VAL_NONE:
            default:
                break;
        }
        return std::forward<Fn>(fn)(view);
    }

    /* ---- Introspection & Typed Accessors ---- */

    ClayValueType Type() const noexcept { return tag_; }
    bool IsEmpty() const noexcept { return tag_ == CLAY_VAL_NONE; }
    explicit operator bool() const noexcept { return !IsEmpty(); }

    template <typename T>
    const T* TryAs() const noexcept {
        if constexpr (std::is_same_v<T, clay::ext::Mat4>) {
            const auto* boxed = std::get_if<detail::BoxedMat4>(&value_);
            return boxed ? &boxed->Get() : nullptr;
        } else {
            return std::get_if<T>(&value_);
        }
    }

    template <typename T>
    const T& As() const {
        if constexpr (std::is_same_v<T, clay::ext::Mat4>) {
            return std::get<detail::BoxedMat4>(value_).Get();
        } else {
            return std::get<T>(value_);
        }
    }

    double AsDouble(double defaultVal = 0.0) const noexcept {
        switch (tag_) {
            case CLAY_VAL_DOUBLE: return std::get<double>(value_);
            case CLAY_VAL_FLOAT:  return static_cast<double>(std::get<float>(value_));
            case CLAY_VAL_INT32:  return static_cast<double>(std::get<int32_t>(value_));
            case CLAY_VAL_INT64:  return static_cast<double>(std::get<int64_t>(value_));
            case CLAY_VAL_UINT32: return static_cast<double>(std::get<uint32_t>(value_));
            case CLAY_VAL_BOOL:   return std::get<bool>(value_) ? 1.0 : 0.0;
            default:              return defaultVal;
        }
    }

    float AsFloat(float defaultVal = 0.0f) const noexcept {
        return static_cast<float>(AsDouble(static_cast<double>(defaultVal)));
    }

    int64_t AsInt64(int64_t defaultVal = 0) const noexcept {
        switch (tag_) {
            case CLAY_VAL_INT64:  return std::get<int64_t>(value_);
            case CLAY_VAL_INT32:  return static_cast<int64_t>(std::get<int32_t>(value_));
            case CLAY_VAL_UINT32: return static_cast<int64_t>(std::get<uint32_t>(value_));
            case CLAY_VAL_BOOL:   return std::get<bool>(value_) ? 1 : 0;
            case CLAY_VAL_FLOAT:  return static_cast<int64_t>(std::get<float>(value_));
            case CLAY_VAL_DOUBLE: return static_cast<int64_t>(std::get<double>(value_));
            default:              return defaultVal;
        }
    }

    bool AsBool(bool defaultVal = false) const noexcept {
        switch (tag_) {
            case CLAY_VAL_BOOL:   return std::get<bool>(value_);
            case CLAY_VAL_INT32:  return std::get<int32_t>(value_) != 0;
            case CLAY_VAL_INT64:  return std::get<int64_t>(value_) != 0;
            case CLAY_VAL_UINT32: return std::get<uint32_t>(value_) != 0u;
            case CLAY_VAL_FLOAT:  return std::get<float>(value_) != 0.0f;
            case CLAY_VAL_DOUBLE: return std::get<double>(value_) != 0.0;
            default:              return defaultVal;
        }
    }

    std::string AsString(std::string_view defaultVal = {}) const {
        if (const auto* s = std::get_if<std::string>(&value_)) {
            return *s;
        }
        return std::string(defaultVal);
    }

    friend bool operator==(const VariantValue& a, const VariantValue& b) noexcept {
        return a.tag_ == b.tag_ && a.value_ == b.value_;
    }

    friend bool operator!=(const VariantValue& a, const VariantValue& b) noexcept {
        return !(a == b);
    }

private:
    template <typename T>
    VariantValue(ClayValueType tag, T&& val)
        : tag_(tag), value_(std::forward<T>(val)) {}

    ClayValueType tag_ = CLAY_VAL_NONE;
    Storage value_{std::monostate{}};
};

} // namespace clay::ext
