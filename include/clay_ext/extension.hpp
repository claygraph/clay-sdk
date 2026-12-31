/**
 * @file clay_ext/extension.hpp
 * @brief Header-only C++20 core wrapper over clay_abi/clay_abi.h (Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_abi.h"
#include "clay_ext/result.hpp"

#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

/**
 * Lightweight handle to the host ABI table and extension owner token passed
 * into Extension::Initialize().
 */
class HostContext {
public:
    HostContext() noexcept = default;
    HostContext(const ClayHostApi* host, ClayOwnerToken owner) noexcept
        : host_(host), owner_(owner) {}

    bool Valid() const noexcept { return host_ != nullptr; }
    explicit operator bool() const noexcept { return Valid(); }

    const ClayHostApi* RawHost() const noexcept { return host_; }
    ClayOwnerToken Owner() const noexcept { return owner_; }
    uint32_t AbiMajor() const noexcept { return host_ ? host_->abi_major : 0u; }
    uint32_t AbiMinor() const noexcept { return host_ ? host_->abi_minor : 0u; }
    std::string_view HostVersion() const noexcept {
        return (host_ && host_->host_version) ? std::string_view(host_->host_version)
                                              : std::string_view{};
    }

    template <typename TInterface>
    const TInterface* QueryInterface(
        const char* interfaceId,
        uint32_t abiVersion = CLAY_ABI_VERSION) const noexcept {
        if (!host_ || !host_->query_interface || !interfaceId) {
            return nullptr;
        }
        return static_cast<const TInterface*>(
            host_->query_interface(host_, interfaceId, abiVersion));
    }

    void Log(ClayLogLevel level,
             const char* code,
             std::string_view message) const noexcept {
        if (host_ && host_->log) {
            host_->log(owner_, static_cast<int32_t>(level),
                       code ? code : "", detail::ToView(message));
        }
    }

    void LogDebug(std::string_view message,
                  const char* code = "ext.debug") const noexcept {
        Log(CLAY_LOG_DEBUG, code, message);
    }

    void LogInfo(std::string_view message,
                 const char* code = "ext.info") const noexcept {
        Log(CLAY_LOG_INFO, code, message);
    }

    void LogWarning(std::string_view message,
                    const char* code = "ext.warn") const noexcept {
        Log(CLAY_LOG_WARNING, code, message);
    }

    void LogError(std::string_view message,
                  const char* code = "ext.error") const noexcept {
        Log(CLAY_LOG_ERROR, code, message);
    }

    Result<std::string> ResolvePackagePath(std::string_view relativePath) const {
        if (!host_ || !host_->resolve_package_path) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED,
                "Host does not provide resolve_package_path.");
        }
        StringByteWriter writer;
        const ClayStatus status = host_->resolve_package_path(
            owner_, detail::ToView(relativePath), writer.Raw());
        if (status != CLAY_OK) {
            return Result<std::string>::Fail(
                status, "Failed to resolve extension package path.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    bool ResolvePackagePath(std::string_view relativePath,
                            std::string& outUtf8Path) const {
        outUtf8Path.clear();
        auto res = ResolvePackagePath(relativePath);
        if (!res) {
            return false;
        }
        outUtf8Path = std::move(res).Value();
        return true;
    }

private:
    const ClayHostApi* host_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
};

/**
 * Base class for native C++20 Clay Graph extensions.
 * Register your concrete subclass once via CLAY_REGISTER_EXTENSION(MyExtension).
 */
class Extension {
public:
    virtual ~Extension() = default;

    virtual bool Initialize(const HostContext& host, std::string& error) = 0;
    virtual void Shutdown() {}
    virtual void Tick(double /*dtSeconds*/) {}
    virtual bool SerializeHotState(std::vector<uint8_t>& /*outBytes*/) {
        return true;
    }
    virtual bool DeserializeHotState(std::span<const uint8_t> /*bytes*/) {
        return true;
    }
};

namespace detail {

template <typename TExtension>
struct ExtensionHolder {
    HostContext host;
    std::unique_ptr<TExtension> instance;
};

template <typename TExtension>
ClayStatus CLAY_EXT_CALL InitializeTrampoline(void* userData,
                                              const ClayHostApi* /*host*/,
                                              ClayErrorBuffer* outError) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance) {
        clay_write_error(outError, "Extension holder is null.");
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    try {
        std::string error;
        if (!holder->instance->Initialize(holder->host, error)) {
            clay_write_error(
                outError,
                error.empty() ? "Extension Initialize() failed." : error.c_str());
            return CLAY_ERR_UNKNOWN;
        }
        return CLAY_OK;
    } catch (const std::exception& ex) {
        clay_write_error(outError, ex.what());
        return CLAY_ERR_UNKNOWN;
    } catch (...) {
        clay_write_error(outError, "Unknown exception in Extension::Initialize().");
        return CLAY_ERR_UNKNOWN;
    }
}

template <typename TExtension>
void CLAY_EXT_CALL ShutdownTrampoline(void* userData) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder) {
        return;
    }
    try {
        if (holder->instance) {
            holder->instance->Shutdown();
        }
    } catch (const std::exception& ex) {
        const char* what = ex.what();
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.shutdown.exception",
            (what && *what) ? std::string_view(what)
                            : std::string_view("std::exception in Extension::Shutdown()"));
    } catch (...) {
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.shutdown.exception",
            "Unknown C++ exception in Extension::Shutdown()");
    }
    delete holder;
}

template <typename TExtension>
void CLAY_EXT_CALL TickTrampoline(void* userData, double dtSeconds) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance) {
        return;
    }
    try {
        holder->instance->Tick(dtSeconds);
    } catch (const std::exception& ex) {
        const char* what = ex.what();
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.tick.exception",
            (what && *what) ? std::string_view(what)
                            : std::string_view("std::exception in Extension::Tick()"));
    } catch (...) {
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.tick.exception",
            "Unknown C++ exception in Extension::Tick()");
    }
}

template <typename TExtension>
ClayStatus CLAY_EXT_CALL SerializeHotStateTrampoline(void* userData,
                                                     ClayByteWriter* outBytes) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance || !outBytes || !outBytes->write) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    try {
        std::vector<uint8_t> bytes;
        if (!holder->instance->SerializeHotState(bytes)) {
            return CLAY_ERR_UNKNOWN;
        }
        if (bytes.empty()) {
            return CLAY_OK;
        }
        return outBytes->write(outBytes->user_data, bytes.data(),
                               static_cast<uint64_t>(bytes.size()));
    } catch (const std::exception& ex) {
        const char* what = ex.what();
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.hot_state.exception",
            (what && *what) ? std::string_view(what)
                            : std::string_view("std::exception in Extension::SerializeHotState()"));
        return CLAY_ERR_UNKNOWN;
    } catch (...) {
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.hot_state.exception",
            "Unknown C++ exception in Extension::SerializeHotState()");
        return CLAY_ERR_UNKNOWN;
    }
}

template <typename TExtension>
ClayStatus CLAY_EXT_CALL DeserializeHotStateTrampoline(void* userData,
                                                       ClayByteView bytes) {
    auto* holder = static_cast<ExtensionHolder<TExtension>*>(userData);
    if (!holder || !holder->instance) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    try {
        const std::span<const uint8_t> span = FromByteView(bytes);
        return holder->instance->DeserializeHotState(span) ? CLAY_OK
                                                           : CLAY_ERR_UNKNOWN;
    } catch (const std::exception& ex) {
        const char* what = ex.what();
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.hot_state.exception",
            (what && *what) ? std::string_view(what)
                            : std::string_view("std::exception in Extension::DeserializeHotState()"));
        return CLAY_ERR_UNKNOWN;
    } catch (...) {
        holder->host.Log(
            CLAY_LOG_ERROR,
            "ext.hot_state.exception",
            "Unknown C++ exception in Extension::DeserializeHotState()");
        return CLAY_ERR_UNKNOWN;
    }
}

template <typename TExtension>
ClayStatus ExportExtensionInit(const ClayHostApi* host,
                               ClayOwnerToken owner,
                               ClayExtensionEntrypoints* outEntrypoints,
                               ClayErrorBuffer* outError) {
    if (!host || !owner || !outEntrypoints ||
        outEntrypoints->struct_size < sizeof(ClayExtensionEntrypoints)) {
        clay_write_error(outError, "Invalid ClayExtensionInit arguments.");
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    if (host->abi_major != CLAY_ABI_MAJOR) {
        clay_write_error(outError, "Incompatible Clay Graph Host ABI major version.");
        return CLAY_ERR_UNSUPPORTED;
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
        return CLAY_OK;
    } catch (const std::exception& ex) {
        clay_write_error(outError, ex.what());
        return CLAY_ERR_UNKNOWN;
    } catch (...) {
        clay_write_error(outError, "Unknown exception creating extension instance.");
        return CLAY_ERR_UNKNOWN;
    }
}

} // namespace detail
} // namespace clay::ext

#define CLAY_REGISTER_EXTENSION(ExtensionClass)                                  \
    CLAY_EXT_EXPORT ClayStatus CLAY_EXT_CALL ClayExtensionInit(                  \
        const ClayHostApi* host,                                                 \
        ClayOwnerToken owner,                                                    \
        ClayExtensionEntrypoints* out_entrypoints,                               \
        ClayErrorBuffer* out_error) {                                            \
        return ::clay::ext::detail::ExportExtensionInit<ExtensionClass>(         \
            host, owner, out_entrypoints, out_error);                            \
    }
