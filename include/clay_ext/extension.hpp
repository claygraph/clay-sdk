/**
 * @file clay_ext/extension.hpp
 * @brief Header-only C++20 core wrapper over clay_abi/clay_abi.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_abi.h"

#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace clay::ext {

namespace detail {

inline ClayStringView ToView(std::string_view value) noexcept {
    return ClayStringView{value.data(), static_cast<uint64_t>(value.size())};
}

inline std::string_view FromView(ClayStringView view) noexcept {
    return (view.data && view.size > 0)
        ? std::string_view(view.data, static_cast<size_t>(view.size))
        : std::string_view{};
}

inline int32_t CLAY_EXT_CALL WriteToString(void* userData,
                                           const uint8_t* data,
                                           uint64_t size) {
    auto* target = static_cast<std::string*>(userData);
    if (!target)
        return CLAY_STATUS_INVALID_ARGUMENT;
    if (data && size > 0) {
        target->append(reinterpret_cast<const char*>(data),
                       static_cast<size_t>(size));
    }
    return CLAY_STATUS_OK;
}

inline int32_t CLAY_EXT_CALL WriteToBytes(void* userData,
                                          const uint8_t* data,
                                          uint64_t size) {
    auto* target = static_cast<std::vector<uint8_t>*>(userData);
    if (!target)
        return CLAY_STATUS_INVALID_ARGUMENT;
    if (data && size > 0) {
        target->insert(target->end(), data, data + static_cast<size_t>(size));
    }
    return CLAY_STATUS_OK;
}

inline ClayByteWriter StringWriter(std::string& target) noexcept {
    return ClayByteWriter{&target, &WriteToString};
}

inline ClayByteWriter BytesWriter(std::vector<uint8_t>& target) noexcept {
    return ClayByteWriter{&target, &WriteToBytes};
}

} // namespace detail

class HostContext {
public:
    HostContext(const ClayHostApi* host, ClayOwnerToken owner) noexcept
        : host_(host), owner_(owner) {}

    const ClayHostApi* RawHost() const noexcept { return host_; }
    ClayOwnerToken Owner() const noexcept { return owner_; }
    uint32_t AbiMajor() const noexcept { return host_ ? host_->abi_major : 0u; }
    uint32_t AbiMinor() const noexcept { return host_ ? host_->abi_minor : 0u; }
    std::string_view HostVersion() const noexcept {
        return (host_ && host_->host_version) ? std::string_view(host_->host_version)
                                              : std::string_view{};
    }

    template <typename TInterface>
    const TInterface* QueryInterface(const char* interfaceId,
                                     uint32_t minVersion = 1u) const noexcept {
        if (!host_ || !host_->query_interface)
            return nullptr;
        return static_cast<const TInterface*>(
            host_->query_interface(host_, interfaceId, minVersion));
    }

    void Log(ClayLogLevel level,
             const char* code,
             std::string_view message) const noexcept {
        if (host_ && host_->log) {
            host_->log(owner_, static_cast<int32_t>(level),
                       code ? code : "", detail::ToView(message));
        }
    }

    void LogInfo(std::string_view message, const char* code = "ext.info") const noexcept {
        Log(CLAY_LOG_INFO, code, message);
    }

    void LogWarning(std::string_view message, const char* code = "ext.warn") const noexcept {
        Log(CLAY_LOG_WARNING, code, message);
    }

    void LogError(std::string_view message, const char* code = "ext.error") const noexcept {
        Log(CLAY_LOG_ERROR, code, message);
    }

    bool ResolvePackagePath(std::string_view relativePath,
                            std::string& outUtf8Path) const {
        outUtf8Path.clear();
        if (!host_ || !host_->resolve_package_path)
            return false;
        ClayByteWriter writer = detail::StringWriter(outUtf8Path);
        return host_->resolve_package_path(
                   owner_, detail::ToView(relativePath), &writer) == CLAY_STATUS_OK;
    }

private:
    const ClayHostApi* host_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
};

class Extension {
public:
    virtual ~Extension() = default;

    virtual bool Initialize(const HostContext& host, std::string& error) = 0;
    virtual void Shutdown() {}
    virtual void Tick(double /*dtSeconds*/) {}
    virtual std::vector<uint8_t> SerializeHotState() { return {}; }
    virtual void DeserializeHotState(std::span<const uint8_t> /*bytes*/) {}
};

namespace detail {

template <typename TExtension>
struct ExtensionHolder {
    HostContext host;
    std::unique_ptr<TExtension> instance;
};

template <typename TExtension>
int32_t CLAY_EXT_CALL InitializeTrampoline(void* userData,
                                           const ClayHostApi* /*host*/,
                                           ClayErrorBuffer* outError) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance) {
        clay_abi_write_error(outError, "Extension holder is null.");
        return CLAY_STATUS_INVALID_ARGUMENT;
    }
    try {
        std::string error;
        if (!holder->instance->Initialize(holder->host, error)) {
            clay_abi_write_error(
                outError, error.empty() ? "Extension Initialize() failed." : error.c_str());
            return CLAY_STATUS_ERROR;
        }
        return CLAY_STATUS_OK;
    } catch (const std::exception& ex) {
        clay_abi_write_error(outError, ex.what());
        return CLAY_STATUS_ERROR;
    } catch (...) {
        clay_abi_write_error(outError, "Unknown exception in Extension::Initialize().");
        return CLAY_STATUS_ERROR;
    }
}

template <typename TExtension>
void CLAY_EXT_CALL ShutdownTrampoline(void* userData) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder)
        return;
    try {
        if (holder->instance)
            holder->instance->Shutdown();
    } catch (...) {
    }
    delete holder;
}

template <typename TExtension>
void CLAY_EXT_CALL TickTrampoline(void* userData, double dtSeconds) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance)
        return;
    try {
        holder->instance->Tick(dtSeconds);
    } catch (...) {
    }
}

template <typename TExtension>
int32_t CLAY_EXT_CALL SerializeHotStateTrampoline(void* userData,
                                                  ClayByteWriter* outBytes) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance || !outBytes || !outBytes->write)
        return CLAY_STATUS_INVALID_ARGUMENT;
    try {
        const std::vector<uint8_t> bytes = holder->instance->SerializeHotState();
        if (bytes.empty())
            return CLAY_STATUS_OK;
        return outBytes->write(outBytes->user_data, bytes.data(),
                               static_cast<uint64_t>(bytes.size()));
    } catch (...) {
        return CLAY_STATUS_ERROR;
    }
}

template <typename TExtension>
int32_t CLAY_EXT_CALL DeserializeHotStateTrampoline(void* userData,
                                                    ClayByteView bytes) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance)
        return CLAY_STATUS_INVALID_ARGUMENT;
    try {
        std::span<const uint8_t> span =
            (bytes.data && bytes.size > 0)
                ? std::span<const uint8_t>(bytes.data, static_cast<size_t>(bytes.size))
                : std::span<const uint8_t>{};
        holder->instance->DeserializeHotState(span);
        return CLAY_STATUS_OK;
    } catch (...) {
        return CLAY_STATUS_ERROR;
    }
}

template <typename TExtension>
int32_t ExportExtensionInit(const ClayHostApi* host,
                            ClayOwnerToken owner,
                            ClayExtensionEntrypoints* outEntrypoints,
                            ClayErrorBuffer* outError) {
    if (!host || !owner || !outEntrypoints ||
        outEntrypoints->struct_size < sizeof(ClayExtensionEntrypoints)) {
        clay_abi_write_error(outError, "Invalid ClayExtensionInit arguments.");
        return CLAY_STATUS_INVALID_ARGUMENT;
    }
    if (host->abi_major != CLAY_HOST_ABI_MAJOR) {
        clay_abi_write_error(outError, "Incompatible Clay Graph host ABI major version.");
        return CLAY_STATUS_UNSUPPORTED;
    }
    try {
        auto holder = std::make_unique<ExtensionHolder<TExtension>>(
            ExtensionHolder<TExtension>{HostContext(host, owner),
                                        std::make_unique<TExtension>()});
        outEntrypoints->user_data = holder.release();
        outEntrypoints->initialize = &InitializeTrampoline<TExtension>;
        outEntrypoints->shutdown = &ShutdownTrampoline<TExtension>;
        outEntrypoints->tick = &TickTrampoline<TExtension>;
        outEntrypoints->serialize_hot_state = &SerializeHotStateTrampoline<TExtension>;
        outEntrypoints->deserialize_hot_state = &DeserializeHotStateTrampoline<TExtension>;
        return CLAY_STATUS_OK;
    } catch (const std::exception& ex) {
        clay_abi_write_error(outError, ex.what());
        return CLAY_STATUS_ERROR;
    } catch (...) {
        clay_abi_write_error(outError, "Unknown exception creating extension instance.");
        return CLAY_STATUS_ERROR;
    }
}

} // namespace detail
} // namespace clay::ext

#define CLAY_REGISTER_EXTENSION(ExtensionClass)                                  \
    CLAY_EXT_EXPORT int32_t CLAY_EXT_CALL ClayExtensionInit(                     \
        const ClayHostApi* host,                                                 \
        ClayOwnerToken owner,                                                    \
        ClayExtensionEntrypoints* out_entrypoints,                               \
        ClayErrorBuffer* out_error) {                                            \
        return ::clay::ext::detail::ExportExtensionInit<ExtensionClass>(         \
            host, owner, out_entrypoints, out_error);                            \
    }
