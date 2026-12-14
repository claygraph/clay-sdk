/**
 * @file clay_abi/clay_abi.h
 * @brief Core versioned C11 Host ABI for Clay Graph native extensions.
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies. Extensions
 * export a single symbol `ClayExtensionInit` and query versioned host service
 * tables via `ClayHostApi::query_interface`.
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_ABI_H
#define CLAY_ABI_CLAY_ABI_H

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
#define CLAY_ABI_EXTERN_C extern "C"
#define CLAY_ABI_BEGIN_DECLS extern "C" {
#define CLAY_ABI_END_DECLS }
#else
#define CLAY_ABI_EXTERN_C extern
#define CLAY_ABI_BEGIN_DECLS
#define CLAY_ABI_END_DECLS
#endif

#if defined(_WIN32)
#define CLAY_EXT_EXPORT CLAY_ABI_EXTERN_C __declspec(dllexport)
#define CLAY_EXT_CALL __cdecl
#else
#define CLAY_EXT_EXPORT CLAY_ABI_EXTERN_C __attribute__((visibility("default")))
#define CLAY_EXT_CALL
#endif

#define CLAY_HOST_ABI_MAJOR 1u
#define CLAY_HOST_ABI_MINOR 10u

CLAY_ABI_BEGIN_DECLS

typedef enum ClayStatus {
    CLAY_STATUS_OK = 0,
    CLAY_STATUS_ERROR = 1,
    CLAY_STATUS_INVALID_ARGUMENT = 2,
    CLAY_STATUS_NOT_FOUND = 3,
    CLAY_STATUS_ALREADY_EXISTS = 4,
    CLAY_STATUS_UNSUPPORTED = 5,
    CLAY_STATUS_OUT_OF_RANGE = 6,
    CLAY_STATUS_CANCELLED = 7
} ClayStatus;

typedef enum ClayLogLevel {
    CLAY_LOG_DEBUG = 0,
    CLAY_LOG_INFO = 1,
    CLAY_LOG_WARNING = 2,
    CLAY_LOG_ERROR = 3
} ClayLogLevel;

/** Opaque host-issued token identifying one loaded extension instance. */
typedef const void* ClayOwnerToken;

typedef struct ClayStringView {
    const char* data;
    uint64_t size;
} ClayStringView;

typedef struct ClayByteView {
    const uint8_t* data;
    uint64_t size;
} ClayByteView;

/** Caller-owned streaming byte sink avoiding cross-DLL heap allocations. */
typedef struct ClayByteWriter {
    void* user_data;
    int32_t (CLAY_EXT_CALL *write)(void* user_data,
                                   const uint8_t* data,
                                   uint64_t size);
} ClayByteWriter;

typedef struct ClayErrorBuffer {
    char* data;
    uint64_t capacity;
} ClayErrorBuffer;

typedef struct ClayVec2 {
    float x;
    float y;
} ClayVec2;

typedef struct ClayVec3 {
    float x;
    float y;
    float z;
} ClayVec3;

typedef struct ClayVec4 {
    float x;
    float y;
    float z;
    float w;
} ClayVec4;

typedef struct ClayQuat {
    float x;
    float y;
    float z;
    float w;
} ClayQuat;

/** TRS transform matching Clay Graph clay::Transform binary layout (40 bytes). */
typedef struct ClayTransform {
    ClayVec3 position;
    ClayQuat rotation;
    ClayVec3 scale;
} ClayTransform;

/** Column-major 4x4 float matrix matching Clay Graph Mat4 layout. */
typedef struct ClayMat4 {
    float m[16];
} ClayMat4;

typedef struct ClayBBox3 {
    ClayVec3 min;
    ClayVec3 max;
} ClayBBox3;

/**
 * Versioned host API table passed to ClayExtensionInit and initialize().
 * Discover subsystem interfaces via `query_interface`.
 */
typedef struct ClayHostApi {
    uint32_t struct_size;
    uint32_t abi_major;
    uint32_t abi_minor;
    const char* host_version;

    const void* (CLAY_EXT_CALL *query_interface)(
        const struct ClayHostApi* host,
        const char* interface_id,
        uint32_t min_version);

    void (CLAY_EXT_CALL *log)(
        ClayOwnerToken owner,
        int32_t level,
        const char* code,
        ClayStringView message);

    /**
     * Resolves a package-relative path (e.g. "Shaders/compiled/twist.comp.spv")
     * to a UTF-8 filesystem path. Returns CLAY_STATUS_OK on success.
     */
    int32_t (CLAY_EXT_CALL *resolve_package_path)(
        ClayOwnerToken owner,
        ClayStringView relative_path,
        ClayByteWriter* out_utf8_path);
} ClayHostApi;

/**
 * Lifecycle callbacks populated by an extension inside ClayExtensionInit.
 * All callbacks other than `initialize` and `shutdown` are optional (NULL).
 */
typedef struct ClayExtensionEntrypoints {
    uint32_t struct_size;
    void* user_data;

    int32_t (CLAY_EXT_CALL *initialize)(
        void* user_data,
        const ClayHostApi* host,
        ClayErrorBuffer* out_error);

    void (CLAY_EXT_CALL *shutdown)(void* user_data);

    void (CLAY_EXT_CALL *tick)(void* user_data, double dt_seconds);

    /** Optional hot-reload state serialization invoked right before shutdown. */
    int32_t (CLAY_EXT_CALL *serialize_hot_state)(
        void* user_data,
        ClayByteWriter* out_bytes);

    /** Optional hot-reload state restoration invoked right after initialize. */
    int32_t (CLAY_EXT_CALL *deserialize_hot_state)(
        void* user_data,
        ClayByteView bytes);
} ClayExtensionEntrypoints;

/** Single symbol every v2 native Clay Graph extension must export. */
#define CLAY_EXTENSION_INIT_SYMBOL "ClayExtensionInit"

typedef int32_t (CLAY_EXT_CALL *ClayExtensionInitFn)(
    const ClayHostApi* host,
    ClayOwnerToken owner,
    ClayExtensionEntrypoints* out_entrypoints,
    ClayErrorBuffer* out_error);

static inline void clay_abi_write_error(ClayErrorBuffer* err, const char* msg) {
    if (!err || !err->data || err->capacity == 0 || !msg)
        return;
    uint64_t i = 0;
    while (msg[i] != '\0' && i + 1u < err->capacity) {
        err->data[i] = msg[i];
        ++i;
    }
    err->data[i] = '\0';
}

static inline int32_t clay_abi_write_str(ClayByteWriter* writer,
                                         const char* data,
                                         uint64_t size) {
    if (!writer || !writer->write)
        return CLAY_STATUS_INVALID_ARGUMENT;
    return writer->write(writer->user_data, (const uint8_t*)data, size);
}

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_ABI_H */
