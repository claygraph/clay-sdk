/**
 * @file clay_abi/clay_abi.h
 * @brief Core C11 Host ABI entrypoints for Clay Graph native extensions (Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies. Extensions
 * export a single symbol `ClayExtensionInit` and query canonical host service
 * tables via `ClayHostApi::query_interface`.
 */
#ifndef CLAY_ABI_CLAY_ABI_H
#define CLAY_ABI_CLAY_ABI_H

#include "clay_abi/clay_types.h"

CLAY_ABI_BEGIN_DECLS

/**
 * Host API table passed to ClayExtensionInit and initialize().
 * Discover subsystem interfaces via `query_interface`.
 */
typedef struct ClayHostApi {
    uint32_t struct_size;
    uint32_t abi_major;
    uint32_t abi_minor;
    const char* host_version;

    /**
     * Queries a host subsystem API table by canonical interface ID
     * (e.g. "clay.scene", "clay.mesh_edit") and ABI version (CLAY_ABI_VERSION).
     * Returns NULL if the interface or version is unavailable.
     */
    CLAY_THREAD_SAFE
    const void* (CLAY_EXT_CALL *query_interface)(
        const struct ClayHostApi* host,
        const char* interface_id,
        uint32_t abi_version);

    /** Emits a structured log message attributed to `owner`. */
    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *log)(
        ClayOwnerToken owner,
        int32_t level, /* ClayLogLevel */
        const char* code,
        ClayStringView message);

    /**
     * Resolves a package-relative path (e.g. "Shaders/compiled/twist.comp.spv")
     * to a UTF-8 filesystem path. Returns CLAY_OK on success.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *resolve_package_path)(
        ClayOwnerToken owner,
        ClayStringView relative_path,
        ClayByteWriter* out_utf8_path);
} ClayHostApi;

/**
 * Lifecycle callbacks populated by an extension inside ClayExtensionInit.
 * `tick`, `serialize_hot_state`, and `deserialize_hot_state` are optional (NULL).
 */
typedef struct ClayExtensionEntrypoints {
    uint32_t struct_size;
    void* user_data;

    /** Main-thread initialization invoked immediately after ClayExtensionInit. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *initialize)(
        void* user_data,
        const ClayHostApi* host,
        ClayErrorBuffer* out_error);

    /** Main-thread teardown invoked before extension unload or hot-reload. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *shutdown)(void* user_data);

    /** Optional main-thread per-frame tick callback. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *tick)(void* user_data, double dt_seconds);

    /** Optional hot-reload state serialization invoked right before shutdown. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *serialize_hot_state)(
        void* user_data,
        ClayByteWriter* out_bytes);

    /** Optional hot-reload state restoration invoked right after initialize. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *deserialize_hot_state)(
        void* user_data,
        ClayByteView bytes);
} ClayExtensionEntrypoints;

/** Single symbol every native Clay Graph extension must export. */
#define CLAY_EXTENSION_INIT_SYMBOL "ClayExtensionInit"

/** Signature of the exported `ClayExtensionInit` entry symbol. */
CLAY_THREAD_MAIN_ONLY
typedef ClayStatus (CLAY_EXT_CALL *ClayExtensionInitFn)(
    const ClayHostApi* host,
    ClayOwnerToken owner,
    ClayExtensionEntrypoints* out_entrypoints,
    ClayErrorBuffer* out_error);

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_ABI_H */
