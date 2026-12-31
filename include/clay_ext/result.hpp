/**
 * @file clay_ext/result.hpp
 * @brief Standalone C++20 error, Result<T>, ErrorScope, and ClayByteWriter
 *        adapters for Clay Graph extensions (Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace clay::ext {

namespace detail {

inline ClayStringView ToView(std::string_view value) noexcept {
    return ClayStringView{value.data(), static_cast<uint64_t>(value.size())};
}

inline std::string_view FromView(ClayStringView view) noexcept {
    return (view.data && view.size > 0u)
               ? std::string_view(view.data, static_cast<size_t>(view.size))
               : std::string_view{};
}

inline ClayByteView ToByteView(std::span<const uint8_t> value) noexcept {
    return ClayByteView{value.data(), static_cast<uint64_t>(value.size())};
}

inline std::span<const uint8_t> FromByteView(ClayByteView view) noexcept {
    return (view.data && view.size > 0u)
               ? std::span<const uint8_t>(view.data, static_cast<size_t>(view.size))
               : std::span<const uint8_t>{};
}

inline ClayStatus CLAY_EXT_CALL WriteToStringCallback(void* userData,
                                                      const uint8_t* data,
                                                      uint64_t size) {
    auto* target = static_cast<std::string*>(userData);
    if (!target) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    if (data && size > 0u) {
        try {
            target->append(reinterpret_cast<const char*>(data),
                           static_cast<size_t>(size));
        } catch (...) {
            return CLAY_ERR_OUT_OF_MEMORY;
        }
    }
    return CLAY_OK;
}

inline ClayStatus CLAY_EXT_CALL WriteToBytesCallback(void* userData,
                                                     const uint8_t* data,
                                                     uint64_t size) {
    auto* target = static_cast<std::vector<uint8_t>*>(userData);
    if (!target) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    if (data && size > 0u) {
        try {
            target->insert(target->end(), data, data + static_cast<size_t>(size));
        } catch (...) {
            return CLAY_ERR_OUT_OF_MEMORY;
        }
    }
    return CLAY_OK;
}

inline ClayByteWriter StringWriter(std::string& target) noexcept {
    return ClayByteWriter{&target, &WriteToStringCallback};
}

inline ClayByteWriter BytesWriter(std::vector<uint8_t>& target) noexcept {
    return ClayByteWriter{&target, &WriteToBytesCallback};
}

} // namespace detail

/** Structured ABI status and human-readable diagnostic message. */
struct Error {
    ClayStatus status = CLAY_OK;
    std::string message;

    bool Ok() const noexcept { return status == CLAY_OK; }
    bool IsError() const noexcept { return status != CLAY_OK; }
};

/** Value-or-error return type for C++20 Clay Graph extension clients. */
template <typename T>
class Result {
public:
    static Result Success(T value) {
        return Result(std::in_place_index<0>, std::move(value));
    }

    template <typename... Args>
    static Result Emplace(Args&&... args) {
        return Result(std::in_place_index<0>, std::forward<Args>(args)...);
    }

    static Result Fail(ClayStatus status, std::string message = {}) {
        const ClayStatus effective = (status == CLAY_OK) ? CLAY_ERR_UNKNOWN : status;
        return Result(std::in_place_index<1>,
                      clay::ext::Error{effective, std::move(message)});
    }

    static Result Fail(clay::ext::Error err) {
        if (err.status == CLAY_OK) {
            err.status = CLAY_ERR_UNKNOWN;
        }
        return Result(std::in_place_index<1>, std::move(err));
    }

    bool Ok() const noexcept { return storage_.index() == 0; }
    explicit operator bool() const noexcept { return Ok(); }

    T& Value() & { return std::get<0>(storage_); }
    const T& Value() const & { return std::get<0>(storage_); }
    T&& Value() && { return std::get<0>(std::move(storage_)); }
    const T&& Value() const && { return std::get<0>(std::move(storage_)); }

    T& operator*() & { return std::get<0>(storage_); }
    const T& operator*() const & { return std::get<0>(storage_); }
    T&& operator*() && { return std::get<0>(std::move(storage_)); }
    const T&& operator*() const && { return std::get<0>(std::move(storage_)); }

    T* operator->() { return &std::get<0>(storage_); }
    const T* operator->() const { return &std::get<0>(storage_); }

    ClayStatus Status() const noexcept {
        return Ok() ? CLAY_OK : std::get<1>(storage_).status;
    }

    const std::string& Message() const noexcept {
        static const std::string kEmpty;
        return Ok() ? kEmpty : std::get<1>(storage_).message;
    }

    const clay::ext::Error& Error() const noexcept {
        static const clay::ext::Error kOk{CLAY_OK, {}};
        return Ok() ? kOk : std::get<1>(storage_);
    }

    template <typename U>
    T ValueOr(U&& defaultVal) const & {
        return Ok() ? std::get<0>(storage_)
                    : static_cast<T>(std::forward<U>(defaultVal));
    }

    template <typename U>
    T ValueOr(U&& defaultVal) && {
        return Ok() ? std::get<0>(std::move(storage_))
                    : static_cast<T>(std::forward<U>(defaultVal));
    }

private:
    template <size_t I, typename... Args>
    explicit Result(std::in_place_index_t<I> idx, Args&&... args)
        : storage_(idx, std::forward<Args>(args)...) {}

    std::variant<T, clay::ext::Error> storage_;
};

/** Specialization of Result<T> for operations with no return payload. */
template <>
class Result<void> {
public:
    static Result Success() noexcept { return Result{}; }

    static Result Fail(ClayStatus status, std::string message = {}) {
        const ClayStatus effective = (status == CLAY_OK) ? CLAY_ERR_UNKNOWN : status;
        return Result(clay::ext::Error{effective, std::move(message)});
    }

    static Result Fail(clay::ext::Error err) {
        if (err.status == CLAY_OK) {
            err.status = CLAY_ERR_UNKNOWN;
        }
        return Result(std::move(err));
    }

    bool Ok() const noexcept { return error_.status == CLAY_OK; }
    explicit operator bool() const noexcept { return Ok(); }

    ClayStatus Status() const noexcept { return error_.status; }
    const std::string& Message() const noexcept { return error_.message; }
    const clay::ext::Error& Error() const noexcept { return error_; }

private:
    Result() noexcept = default;
    explicit Result(clay::ext::Error err) noexcept : error_(std::move(err)) {}

    clay::ext::Error error_{CLAY_OK, {}};
};

/**
 * Stack-allocated ClayErrorBuffer wrapper eliminating repetitive error-buffer
 * boilerplate across ABI calls.
 */
class ErrorScope {
public:
    static constexpr size_t kBufferSize = 1024;

    ErrorScope() noexcept : view_{buf_, sizeof(buf_)} { buf_[0] = '\0'; }
    ErrorScope(const ErrorScope&) = delete;
    ErrorScope& operator=(const ErrorScope&) = delete;
    ErrorScope(ErrorScope&&) = delete;
    ErrorScope& operator=(ErrorScope&&) = delete;

    ClayErrorBuffer* Raw() noexcept { return &view_; }
    const char* CStr() const noexcept { return buf_; }
    bool Empty() const noexcept { return buf_[0] == '\0'; }
    void Clear() noexcept { buf_[0] = '\0'; }

    std::string Message(std::string_view fallback = {}) const {
        if (buf_[0] != '\0') {
            return std::string(buf_);
        }
        return std::string(fallback);
    }

    void AssignTo(std::string& out, std::string_view fallback = {}) const {
        out = Message(fallback);
    }

    void AssignTo(std::string* out, std::string_view fallback = {}) const {
        if (out) {
            *out = Message(fallback);
        }
    }

    template <typename T = void>
    Result<T> FailResult(ClayStatus status, std::string_view fallback = {}) const {
        return Result<T>::Fail(status, Message(fallback));
    }

private:
    char buf_[kBufferSize]{};
    ClayErrorBuffer view_{};
};

/** Zero-boilerplate ClayByteWriter streaming into a std::string. */
class StringByteWriter {
public:
    StringByteWriter() noexcept
        : target_(&owned_), writer_{target_, &detail::WriteToStringCallback} {}

    explicit StringByteWriter(std::string& externalTarget) noexcept
        : target_(&externalTarget),
          writer_{target_, &detail::WriteToStringCallback} {}

    StringByteWriter(const StringByteWriter&) = delete;
    StringByteWriter& operator=(const StringByteWriter&) = delete;
    StringByteWriter(StringByteWriter&&) = delete;
    StringByteWriter& operator=(StringByteWriter&&) = delete;

    ClayByteWriter* Raw() noexcept { return &writer_; }
    ClayByteWriter View() const noexcept { return writer_; }

    const std::string& Str() const noexcept { return *target_; }
    std::string& Str() noexcept { return *target_; }
    std::string Take() noexcept { return std::move(*target_); }
    void Clear() noexcept { target_->clear(); }

private:
    std::string owned_;
    std::string* target_ = nullptr;
    ClayByteWriter writer_{};
};

/** Zero-boilerplate ClayByteWriter streaming into a std::vector<uint8_t>. */
class BytesByteWriter {
public:
    BytesByteWriter() noexcept
        : target_(&owned_), writer_{target_, &detail::WriteToBytesCallback} {}

    explicit BytesByteWriter(std::vector<uint8_t>& externalTarget) noexcept
        : target_(&externalTarget),
          writer_{target_, &detail::WriteToBytesCallback} {}

    BytesByteWriter(const BytesByteWriter&) = delete;
    BytesByteWriter& operator=(const BytesByteWriter&) = delete;
    BytesByteWriter(BytesByteWriter&&) = delete;
    BytesByteWriter& operator=(BytesByteWriter&&) = delete;

    ClayByteWriter* Raw() noexcept { return &writer_; }
    ClayByteWriter View() const noexcept { return writer_; }

    const std::vector<uint8_t>& Bytes() const noexcept { return *target_; }
    std::vector<uint8_t>& Bytes() noexcept { return *target_; }
    std::vector<uint8_t> Take() noexcept { return std::move(*target_); }
    void Clear() noexcept { target_->clear(); }

private:
    std::vector<uint8_t> owned_;
    std::vector<uint8_t>* target_ = nullptr;
    ClayByteWriter writer_{};
};

} // namespace clay::ext
