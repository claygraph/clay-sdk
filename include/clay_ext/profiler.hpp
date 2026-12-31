/**
 * @file clay_ext/profiler.hpp
 * @brief C++20 RAII profiler scope & counter wrapper over clay_abi/clay_profiler.h
 *        ("clay.profiler", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_profiler.h"
#include "clay_ext/extension.hpp"

#include <cstdint>

namespace clay::ext {

/** Lightweight wrapper over ClayProfilerApi ("clay.profiler"). */
class Profiler {
public:
    Profiler() noexcept = default;
    explicit Profiler(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayProfilerApi>(CLAY_IFACE_PROFILER)) {}

    explicit operator bool() const noexcept { return api_ != nullptr; }
    const ClayProfilerApi* Raw() const noexcept { return api_; }

    ClayProfilerScopeHandle RegisterScope(const char* name, const char* category = "") const noexcept {
        if (!api_ || !api_->register_scope || !name)
            return CLAY_PROFILER_INVALID_HANDLE;
        return api_->register_scope(name, category ? category : "");
    }

    void BeginScope(ClayProfilerScopeHandle handle) const noexcept {
        if (api_ && api_->begin_scope && handle != CLAY_PROFILER_INVALID_HANDLE)
            api_->begin_scope(handle);
    }

    void EndScope(ClayProfilerScopeHandle handle) const noexcept {
        if (api_ && api_->end_scope && handle != CLAY_PROFILER_INVALID_HANDLE)
            api_->end_scope(handle);
    }

    ClayProfilerCounterHandle RegisterCounter(const char* name,
                                              const char* category = "",
                                              const char* groupPath = nullptr) const noexcept {
        if (!api_ || !api_->register_counter || !name)
            return CLAY_PROFILER_INVALID_HANDLE;
        return api_->register_counter(name, category ? category : "", groupPath);
    }

    void AddCounter(ClayProfilerCounterHandle handle, double value) const noexcept {
        if (api_ && api_->add_counter && handle != CLAY_PROFILER_INVALID_HANDLE)
            api_->add_counter(handle, value);
    }

    void SetCounter(ClayProfilerCounterHandle handle, double value) const noexcept {
        if (api_ && api_->set_counter && handle != CLAY_PROFILER_INVALID_HANDLE)
            api_->set_counter(handle, value);
    }

private:
    const ClayProfilerApi* api_ = nullptr;
};

/** RAII guard that begins and ends a registered profiler scope. */
class ScopedProfile {
public:
    ScopedProfile(const Profiler& profiler, ClayProfilerScopeHandle handle) noexcept
        : profiler_(profiler), handle_(handle) {
        profiler_.BeginScope(handle_);
    }

    ~ScopedProfile() {
        profiler_.EndScope(handle_);
    }

    ScopedProfile(const ScopedProfile&) = delete;
    ScopedProfile& operator=(const ScopedProfile&) = delete;

private:
    Profiler profiler_;
    ClayProfilerScopeHandle handle_ = CLAY_PROFILER_INVALID_HANDLE;
};

} // namespace clay::ext
