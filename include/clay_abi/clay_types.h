/**
 * @file clay_abi/clay_types.h
 * @brief Canonical shared C11 ABI primitives, status codes, enums, handles,
 *        math POD types, and viewport camera snapshot for Clay Graph Host ABI 1.0.
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 * Every Clay Graph C11 ABI header builds directly on this single source of truth.
 */
#ifndef CLAY_ABI_CLAY_TYPES_H
#define CLAY_ABI_CLAY_TYPES_H

#include <stddef.h>
#include <stdint.h>

/* ========================================================================= */
/* Linkage, Export & Calling Convention Macros                               */
/* ========================================================================= */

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

/* ========================================================================= */
/* Thread-Safety Documentation Annotations                                   */
/* ========================================================================= */

/** Function/callback must only be invoked on Clay Graph's main UI/scene thread. */
#define CLAY_THREAD_MAIN_ONLY
/** Function/callback is safe to invoke concurrently from any thread. */
#define CLAY_THREAD_SAFE
/** Function/callback may execute on scene/deformer/job evaluation worker threads. */
#define CLAY_THREAD_EVAL_WORKER

/* ========================================================================= */
/* Canonical Host ABI Version & Invalid Sentinels                            */
/* ========================================================================= */

#define CLAY_ABI_MAJOR 1u
#define CLAY_ABI_MINOR 0u
#define CLAY_ABI_VERSION 1u

/** Canonical invalid sentinel for opaque 64-bit host handles. */
#define CLAY_INVALID_HANDLE ((uint64_t)0u)
/** Canonical invalid sentinel for 32-bit element/component indices. */
#define CLAY_INVALID_INDEX ((uint32_t)0xFFFFFFFFu)
/** Canonical invalid sentinel for 64-bit indices/offsets. */
#define CLAY_INVALID_INDEX64 ((uint64_t)0xFFFFFFFFFFFFFFFFull)

CLAY_ABI_BEGIN_DECLS

/* ========================================================================= */
/* Distinct Status vs. Boolean Types                                         */
/* ========================================================================= */

/**
 * Fixed-width ABI status return type.
 * CLAY_OK (0) indicates success; any non-zero ClayStatusCode indicates failure.
 * Never confuse ClayStatus with ClayBool.
 */
typedef int32_t ClayStatus;

typedef enum ClayStatusCode {
    CLAY_OK = 0,
    CLAY_ERR_UNKNOWN = 1,
    CLAY_ERR_INVALID_ARGUMENT = 2,
    CLAY_ERR_NOT_FOUND = 3,
    CLAY_ERR_ALREADY_EXISTS = 4,
    CLAY_ERR_UNSUPPORTED = 5,
    CLAY_ERR_OUT_OF_RANGE = 6,
    CLAY_ERR_CANCELLED = 7,
    CLAY_ERR_BUSY = 8,
    CLAY_ERR_NEEDS_RESTART = 9,
    CLAY_ERR_OUT_OF_MEMORY = 10,
    CLAY_ERR_IO = 11,
    CLAY_ERR_CRASHED = 100
} ClayStatusCode;

/**
 * Fixed-width ABI boolean type (CLAY_FALSE = 0, CLAY_TRUE = 1).
 * Used for predicates, toggles, and flags; distinct from ClayStatus.
 */
typedef uint8_t ClayBool;
#define CLAY_FALSE ((ClayBool)0u)
#define CLAY_TRUE ((ClayBool)1u)

/* ========================================================================= */
/* Opaque Tokens, Cross-Interface Handles & Buffer Views                     */
/* ========================================================================= */

/** Opaque host-issued token identifying one loaded extension instance. */
typedef const void* ClayOwnerToken;

/** Cross-interface opaque resource handles (CLAY_INVALID_HANDLE / 0 == invalid). */
typedef uint64_t ClayUiTextureHandle;
typedef uint64_t ClayGpuBufferHandle;
typedef uint64_t ClayGpuImageHandle;
typedef uint64_t ClayGpuPipelineHandle;
typedef uint64_t ClayOverlayResourceHandle;
typedef uint32_t ClayHitProxyHandle;

/** Borrowed UTF-8 string view (not guaranteed null-terminated). */
typedef struct ClayStringView {
    const char* data;
    uint64_t size;
} ClayStringView;

/** Borrowed read-only byte span. */
typedef struct ClayByteView {
    const uint8_t* data;
    uint64_t size;
} ClayByteView;

/** Caller-owned streaming byte sink avoiding cross-DLL heap allocations. */
typedef struct ClayByteWriter {
    void* user_data;
    ClayStatus (CLAY_EXT_CALL *write)(void* user_data,
                                      const uint8_t* data,
                                      uint64_t size);
} ClayByteWriter;

/** Caller-owned null-terminated UTF-8 diagnostic buffer. */
typedef struct ClayErrorBuffer {
    char* data;
    uint64_t capacity;
} ClayErrorBuffer;

/* ========================================================================= */
/* Core POD Math Types                                                       */
/* ========================================================================= */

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

typedef struct ClayVec2i {
    int32_t x;
    int32_t y;
} ClayVec2i;

typedef struct ClayVec3i {
    int32_t x;
    int32_t y;
    int32_t z;
} ClayVec3i;

typedef struct ClayVec4i {
    int32_t x;
    int32_t y;
    int32_t z;
    int32_t w;
} ClayVec4i;

typedef struct ClayQuat {
    float x;
    float y;
    float z;
    float w;
} ClayQuat;

/** Column-major 4x4 float matrix matching Clay Graph Mat4 layout (64 bytes). */
typedef struct ClayMat4 {
    float m[16];
} ClayMat4;

/** TRS transform matching Clay Graph clay::Transform binary layout (40 bytes). */
typedef struct ClayTransform {
    ClayVec3 position;
    ClayQuat rotation;
    ClayVec3 scale;
} ClayTransform;

/** Editable Euler TRS with rotation angles in degrees and ClayRotationOrder. */
typedef struct ClayEulerTRS {
    ClayVec3 position;
    ClayVec3 rotation_deg;
    ClayVec3 scale;
    uint32_t rotation_order; /* ClayRotationOrder */
} ClayEulerTRS;

typedef struct ClayBBox3 {
    ClayVec3 min;
    ClayVec3 max;
} ClayBBox3;

typedef struct ClayRay3 {
    ClayVec3 origin;
    ClayVec3 direction;
} ClayRay3;

typedef struct ClayColor4 {
    float r;
    float g;
    float b;
    float a;
} ClayColor4;

/* ========================================================================= */
/* Unified Canonical Shared Enums                                            */
/* ========================================================================= */

typedef enum ClayLogLevel {
    CLAY_LOG_DEBUG = 0,
    CLAY_LOG_INFO = 1,
    CLAY_LOG_WARNING = 2,
    CLAY_LOG_ERROR = 3
} ClayLogLevel;

typedef enum ClayStatusSeverity {
    CLAY_SEVERITY_INFO = 0,
    CLAY_SEVERITY_WARNING = 1,
    CLAY_SEVERITY_ERROR = 2,
    CLAY_SEVERITY_SUCCESS = 3
} ClayStatusSeverity;

typedef enum ClayUpAxis {
    CLAY_UP_AXIS_Y = 0,
    CLAY_UP_AXIS_Z = 1
} ClayUpAxis;

typedef enum ClayRotationOrder {
    CLAY_ROT_XYZ = 0,
    CLAY_ROT_XZY = 1,
    CLAY_ROT_YXZ = 2,
    CLAY_ROT_YZX = 3,
    CLAY_ROT_ZXY = 4,
    CLAY_ROT_ZYX = 5
} ClayRotationOrder;

typedef enum ClayPrimvarDomain {
    CLAY_PRIMVAR_DOMAIN_UNKNOWN = 0,
    CLAY_PRIMVAR_DOMAIN_CONSTANT = 1,
    CLAY_PRIMVAR_DOMAIN_UNIFORM = 2,
    CLAY_PRIMVAR_DOMAIN_VARYING = 3,
    CLAY_PRIMVAR_DOMAIN_VERTEX = 4,
    CLAY_PRIMVAR_DOMAIN_FACE_VARYING = 5
} ClayPrimvarDomain;

typedef enum ClaySelectionMode {
    CLAY_SELECT_OBJECT = 0,
    CLAY_SELECT_VERTEX = 1,
    CLAY_SELECT_EDGE = 2,
    CLAY_SELECT_FACE = 3,
    CLAY_SELECT_CURVE_CV = 4,
    CLAY_SELECT_STRAND = 5,
    CLAY_SELECT_STRAND_CV = 6,
    CLAY_SELECT_CANVAS_2D = 7,
    CLAY_SELECT_UV = 8
} ClaySelectionMode;

/** Unified pixel format encoding across GPU compute, textures, and render AOVs. */
typedef enum ClayPixelFormat {
    CLAY_PIXEL_FMT_UNKNOWN = 0,
    CLAY_PIXEL_FMT_RGBA8_UNORM = 1,
    CLAY_PIXEL_FMT_RGBA16F = 2,
    CLAY_PIXEL_FMT_RGBA32F = 3,
    CLAY_PIXEL_FMT_R8_UNORM = 4,
    CLAY_PIXEL_FMT_R16F = 5,
    CLAY_PIXEL_FMT_R16UI = 6,
    CLAY_PIXEL_FMT_R32F = 7,
    CLAY_PIXEL_FMT_R32I = 8,
    CLAY_PIXEL_FMT_R32UI = 9,
    CLAY_PIXEL_FMT_RG16F = 10,
    CLAY_PIXEL_FMT_RG32F = 11,
    CLAY_PIXEL_FMT_RGB32F = 12,
    CLAY_PIXEL_FMT_D32F = 13,
    CLAY_PIXEL_FMT_R16_UNORM = 14
} ClayPixelFormat;

typedef enum ClayMouseButton {
    CLAY_MOUSE_LEFT = 0,
    CLAY_MOUSE_RIGHT = 1,
    CLAY_MOUSE_MIDDLE = 2,
    CLAY_MOUSE_X1 = 3,
    CLAY_MOUSE_X2 = 4
} ClayMouseButton;

typedef enum ClayKeyMod {
    CLAY_MOD_NONE = 0,
    CLAY_MOD_SHIFT = 1 << 0,
    CLAY_MOD_CTRL = 1 << 1,
    CLAY_MOD_ALT = 1 << 2,
    CLAY_MOD_SUPER = 1 << 3
} ClayKeyMod;

/** Platform- and window-backend-independent canonical key codes. */
typedef enum ClayKeyCode {
    CLAY_KEY_UNKNOWN = 0,

    /* Printable ASCII keys */
    CLAY_KEY_SPACE = 32,
    CLAY_KEY_APOSTROPHE = 39,
    CLAY_KEY_COMMA = 44,
    CLAY_KEY_MINUS = 45,
    CLAY_KEY_PERIOD = 46,
    CLAY_KEY_SLASH = 47,
    CLAY_KEY_0 = 48,
    CLAY_KEY_1 = 49,
    CLAY_KEY_2 = 50,
    CLAY_KEY_3 = 51,
    CLAY_KEY_4 = 52,
    CLAY_KEY_5 = 53,
    CLAY_KEY_6 = 54,
    CLAY_KEY_7 = 55,
    CLAY_KEY_8 = 56,
    CLAY_KEY_9 = 57,
    CLAY_KEY_SEMICOLON = 59,
    CLAY_KEY_EQUAL = 61,
    CLAY_KEY_A = 65,
    CLAY_KEY_B = 66,
    CLAY_KEY_C = 67,
    CLAY_KEY_D = 68,
    CLAY_KEY_E = 69,
    CLAY_KEY_F = 70,
    CLAY_KEY_G = 71,
    CLAY_KEY_H = 72,
    CLAY_KEY_I = 73,
    CLAY_KEY_J = 74,
    CLAY_KEY_K = 75,
    CLAY_KEY_L = 76,
    CLAY_KEY_M = 77,
    CLAY_KEY_N = 78,
    CLAY_KEY_O = 79,
    CLAY_KEY_P = 80,
    CLAY_KEY_Q = 81,
    CLAY_KEY_R = 82,
    CLAY_KEY_S = 83,
    CLAY_KEY_T = 84,
    CLAY_KEY_U = 85,
    CLAY_KEY_V = 86,
    CLAY_KEY_W = 87,
    CLAY_KEY_X = 88,
    CLAY_KEY_Y = 89,
    CLAY_KEY_Z = 90,
    CLAY_KEY_BRACKET_LEFT = 91,
    CLAY_KEY_BACKSLASH = 92,
    CLAY_KEY_BRACKET_RIGHT = 93,
    CLAY_KEY_GRAVE_ACCENT = 96,

    /* Control and navigation keys */
    CLAY_KEY_ESCAPE = 256,
    CLAY_KEY_ENTER = 257,
    CLAY_KEY_TAB = 258,
    CLAY_KEY_BACKSPACE = 259,
    CLAY_KEY_INSERT = 260,
    CLAY_KEY_DELETE = 261,
    CLAY_KEY_RIGHT = 262,
    CLAY_KEY_LEFT = 263,
    CLAY_KEY_DOWN = 264,
    CLAY_KEY_UP = 265,
    CLAY_KEY_PAGE_UP = 266,
    CLAY_KEY_PAGE_DOWN = 267,
    CLAY_KEY_HOME = 268,
    CLAY_KEY_END = 269,

    /* Function keys */
    CLAY_KEY_F1 = 290,
    CLAY_KEY_F2 = 291,
    CLAY_KEY_F3 = 292,
    CLAY_KEY_F4 = 293,
    CLAY_KEY_F5 = 294,
    CLAY_KEY_F6 = 295,
    CLAY_KEY_F7 = 296,
    CLAY_KEY_F8 = 297,
    CLAY_KEY_F9 = 298,
    CLAY_KEY_F10 = 299,
    CLAY_KEY_F11 = 300,
    CLAY_KEY_F12 = 301,

    /* Keypad keys */
    CLAY_KEY_KP_0 = 320,
    CLAY_KEY_KP_1 = 321,
    CLAY_KEY_KP_2 = 322,
    CLAY_KEY_KP_3 = 323,
    CLAY_KEY_KP_4 = 324,
    CLAY_KEY_KP_5 = 325,
    CLAY_KEY_KP_6 = 326,
    CLAY_KEY_KP_7 = 327,
    CLAY_KEY_KP_8 = 328,
    CLAY_KEY_KP_9 = 329,
    CLAY_KEY_KP_DECIMAL = 330,
    CLAY_KEY_KP_DIVIDE = 331,
    CLAY_KEY_KP_MULTIPLY = 332,
    CLAY_KEY_KP_SUBTRACT = 333,
    CLAY_KEY_KP_ADD = 334,
    CLAY_KEY_KP_ENTER = 335,
    CLAY_KEY_KP_EQUAL = 336,

    /* Modifier keys */
    CLAY_KEY_LEFT_SHIFT = 340,
    CLAY_KEY_LEFT_CTRL = 341,
    CLAY_KEY_LEFT_ALT = 342,
    CLAY_KEY_LEFT_SUPER = 343,
    CLAY_KEY_RIGHT_SHIFT = 344,
    CLAY_KEY_RIGHT_CTRL = 345,
    CLAY_KEY_RIGHT_ALT = 346,
    CLAY_KEY_RIGHT_SUPER = 347,
    CLAY_KEY_SHIFT = CLAY_KEY_LEFT_SHIFT,
    CLAY_KEY_CTRL = CLAY_KEY_LEFT_CTRL,
    CLAY_KEY_ALT = CLAY_KEY_LEFT_ALT,
    CLAY_KEY_SUPER = CLAY_KEY_LEFT_SUPER
} ClayKeyCode;

/* ========================================================================= */
/* Typed Variant View                                                        */
/* ========================================================================= */

/**
 * Payload memory layout conventions for ClayVariantView:
 * - CLAY_VAL_BOOL / CLAY_VAL_BOOL_ARRAY:       const uint8_t* (0 or 1 per element)
 * - CLAY_VAL_INT32 / CLAY_VAL_INT32_ARRAY:     const int32_t*
 * - CLAY_VAL_INT64:                            const int64_t*
 * - CLAY_VAL_UINT32:                           const uint32_t*
 * - CLAY_VAL_UINT64_ARRAY:                     const uint64_t*
 * - CLAY_VAL_FLOAT / CLAY_VAL_FLOAT_ARRAY:     const float*
 * - CLAY_VAL_DOUBLE / CLAY_VAL_DOUBLE_ARRAY:   const double*
 * - CLAY_VAL_VEC2F / CLAY_VAL_VEC2F_ARRAY:     const ClayVec2*
 * - CLAY_VAL_VEC3F / CLAY_VAL_VEC3F_ARRAY:     const ClayVec3*
 * - CLAY_VAL_VEC4F / CLAY_VAL_VEC4F_ARRAY:     const ClayVec4*
 * - CLAY_VAL_VEC2I_ARRAY:                      const ClayVec2i*
 * - CLAY_VAL_VEC3I_ARRAY:                      const ClayVec3i*
 * - CLAY_VAL_QUATF:                            const ClayQuat*
 * - CLAY_VAL_MAT4F:                            const ClayMat4*
 * - CLAY_VAL_STRING / TOKEN / ASSET_PATH:      const char* (count = byte length)
 * - CLAY_VAL_STRING_ARRAY / ASSET_PATH_ARRAY:  const char* const* (count C strings)
 */
typedef enum ClayValueType {
    CLAY_VAL_NONE = 0,
    CLAY_VAL_BOOL = 1,
    CLAY_VAL_INT32 = 2,
    CLAY_VAL_INT64 = 3,
    CLAY_VAL_UINT32 = 4,
    CLAY_VAL_FLOAT = 5,
    CLAY_VAL_DOUBLE = 6,
    CLAY_VAL_VEC2F = 7,
    CLAY_VAL_VEC3F = 8,
    CLAY_VAL_VEC4F = 9,
    CLAY_VAL_QUATF = 10,
    CLAY_VAL_MAT4F = 11,
    CLAY_VAL_STRING = 12,
    CLAY_VAL_TOKEN = 13,
    CLAY_VAL_ASSET_PATH = 14,
    CLAY_VAL_FLOAT_ARRAY = 15,
    CLAY_VAL_INT32_ARRAY = 16,
    CLAY_VAL_VEC2F_ARRAY = 17,
    CLAY_VAL_VEC3F_ARRAY = 18,
    CLAY_VAL_VEC4F_ARRAY = 19,
    CLAY_VAL_STRING_ARRAY = 20,
    CLAY_VAL_BOOL_ARRAY = 21,
    CLAY_VAL_UINT64_ARRAY = 22,
    CLAY_VAL_VEC3I_ARRAY = 23,
    CLAY_VAL_ASSET_PATH_ARRAY = 24,
    CLAY_VAL_DOUBLE_ARRAY = 25,
    CLAY_VAL_VEC2I_ARRAY = 26
} ClayValueType;

/** Borrowed zero-copy typed value view valid for the duration of a callback. */
typedef struct ClayVariantView {
    uint32_t type;   /* ClayValueType */
    uint32_t count;  /* 1 for scalars; element count for arrays; byte length for strings */
    const void* data;
} ClayVariantView;

typedef ClayStatus (CLAY_EXT_CALL *ClayVariantVisitorFn)(
    void* user_data,
    const ClayVariantView* value);

/* ========================================================================= */
/* Canonical Viewport & Camera Snapshot                                      */
/* ========================================================================= */

/**
 * Single canonical viewport & camera snapshot shared across tools, selection,
 * overlays, and viewport domains.
 */
typedef struct ClayViewportCamera {
    uint32_t struct_size;
    uint32_t reserved0;
    uint64_t viewport_id;
    float viewport_x;
    float viewport_y;
    float viewport_width;
    float viewport_height;
    float dpi_scale;
    float fov_y_radians;
    float near_clip;
    float far_clip;
    float ortho_height;
    ClayBool is_orthographic;
    uint8_t reserved1[3];
    ClayVec3 camera_position;
    ClayVec3 camera_forward;
    ClayVec3 camera_right;
    ClayVec3 camera_up;
    ClayMat4 view_matrix;
    ClayMat4 projection_matrix;
    ClayMat4 view_projection_matrix;
    ClayMat4 inverse_view_projection_matrix;
} ClayViewportCamera;

/* ========================================================================= */
/* Pure C11 Inline Helpers                                                   */
/* ========================================================================= */

static inline uint64_t clay_cstr_len(const char* s) {
    uint64_t n = 0u;
    if (!s) {
        return 0u;
    }
    while (s[n] != '\0') {
        ++n;
    }
    return n;
}

static inline ClayStringView clay_str(const char* s) {
    ClayStringView view;
    view.data = s;
    view.size = clay_cstr_len(s);
    return view;
}

static inline void clay_write_error(ClayErrorBuffer* err, const char* msg) {
    uint64_t i = 0u;
    if (!err || !err->data || err->capacity == 0u || !msg) {
        return;
    }
    while (msg[i] != '\0' && i + 1u < err->capacity) {
        err->data[i] = msg[i];
        ++i;
    }
    err->data[i] = '\0';
}

static inline ClayStatus clay_write_str(ClayByteWriter* writer,
                                        const char* data,
                                        uint64_t size) {
    if (!writer || !writer->write) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    if (size > 0u && !data) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    return writer->write(writer->user_data, (const uint8_t*)(data ? data : ""), size);
}

static inline ClayStatus clay_write_cstr(ClayByteWriter* writer,
                                         const char* cstr) {
    if (!writer || !writer->write) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    if (!cstr) {
        return clay_write_str(writer, "", 0u);
    }
    return clay_write_str(writer, cstr, clay_cstr_len(cstr));
}

static inline ClayBool clay_key_is_shift(int32_t key) {
    return (key == CLAY_KEY_LEFT_SHIFT || key == CLAY_KEY_RIGHT_SHIFT)
               ? CLAY_TRUE
               : CLAY_FALSE;
}

static inline ClayBool clay_key_is_ctrl(int32_t key) {
    return (key == CLAY_KEY_LEFT_CTRL || key == CLAY_KEY_RIGHT_CTRL)
               ? CLAY_TRUE
               : CLAY_FALSE;
}

static inline ClayBool clay_key_is_alt(int32_t key) {
    return (key == CLAY_KEY_LEFT_ALT || key == CLAY_KEY_RIGHT_ALT)
               ? CLAY_TRUE
               : CLAY_FALSE;
}

static inline ClayBool clay_key_is_super(int32_t key) {
    return (key == CLAY_KEY_LEFT_SUPER || key == CLAY_KEY_RIGHT_SUPER)
               ? CLAY_TRUE
               : CLAY_FALSE;
}

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_TYPES_H */
