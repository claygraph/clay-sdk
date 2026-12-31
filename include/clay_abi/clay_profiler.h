/**
 * @file clay_abi/clay_profiler.h
 * @brief Canonical C11 ABI for host profiler scopes and performance counters
 *        ("clay.profiler", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_PROFILER_H
#define CLAY_ABI_CLAY_PROFILER_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_PROFILER "clay.profiler"

CLAY_ABI_BEGIN_DECLS

/** Opaque handle referencing a registered profiler timing scope. */
typedef uint32_t ClayProfilerScopeHandle;

/** Opaque handle referencing a registered profiler numeric counter. */
typedef uint32_t ClayProfilerCounterHandle;

#define CLAY_PROFILER_INVALID_HANDLE 0xFFFFFFFFu

/** Canonical Host ABI 1.0 profiler instrumentation interface ("clay.profiler"). */
typedef struct ClayProfilerApi {
    uint32_t struct_size;

    /** Registers (or looks up) a named timing scope under `category_utf8`. */
    CLAY_THREAD_MAIN_ONLY
    ClayProfilerScopeHandle (CLAY_EXT_CALL *register_scope)(
        const char* name_utf8,
        const char* category_utf8);

    /** Begins timing for a previously registered scope handle. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *begin_scope)(ClayProfilerScopeHandle handle);

    /** Ends timing for a previously registered scope handle. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *end_scope)(ClayProfilerScopeHandle handle);

    /** Registers (or looks up) a named numeric counter under `category_utf8`. */
    CLAY_THREAD_MAIN_ONLY
    ClayProfilerCounterHandle (CLAY_EXT_CALL *register_counter)(
        const char* name_utf8,
        const char* category_utf8,
        const char* group_path_utf8_or_null);

    /** Adds `value` to the current frame's counter accumulation. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *add_counter)(
        ClayProfilerCounterHandle handle,
        double value);

    /** Sets the current frame's counter value directly. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_counter)(
        ClayProfilerCounterHandle handle,
        double value);
} ClayProfilerApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_PROFILER_H */
