/**
 * @file clay_abi/clay_anim_modifier.h
 * @brief Canonical C11 ABI for Animation Mixer modifiers —
 *        "clay.anim_modifier" (Host ABI 1.0).
 *
 * Registers hot-reloadable custom Mixer modifiers with declarative animated
 * parameters, full output modes, time remapping / history sampling, cache
 * preparation & event bindings, world pose access, and root motion support.
 */
#ifndef CLAY_ABI_CLAY_ANIM_MODIFIER_H
#define CLAY_ABI_CLAY_ANIM_MODIFIER_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_ANIM_MODIFIER "clay.anim_modifier"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayAnimModifierFieldKind {
    CLAY_ANIM_FIELD_FLOAT = 0,
    CLAY_ANIM_FIELD_INT = 1,
    CLAY_ANIM_FIELD_BOOL = 2,
    CLAY_ANIM_FIELD_STRING = 3
} ClayAnimModifierFieldKind;

typedef enum ClayAnimModifierOutputMode {
    CLAY_ANIM_OUTPUT_PHYSICAL_SAMPLE = 0,
    CLAY_ANIM_OUTPUT_POSE_DELTA = 1,
    CLAY_ANIM_OUTPUT_COMPOSED_POSE = 2,
    CLAY_ANIM_OUTPUT_RIGID_CORRECTION = 3
} ClayAnimModifierOutputMode;

typedef struct ClayAnimModifierFieldDesc {
    uint32_t struct_size;
    const char* id;
    const char* display_name;
    uint32_t kind;            /* ClayAnimModifierFieldKind */
    ClayBool animatable;      /* CLAY_TRUE for keyable float channels */
    ClayBool default_bool;
    ClayBool has_min;
    ClayBool has_max;
    double default_number;
    const char* default_string;
    double min_value;
    double max_value;
} ClayAnimModifierFieldDesc;

typedef struct ClayAnimModifierParamValue {
    uint32_t struct_size;
    const char* id;
    double number_value;
    ClayBool bool_value;
    uint8_t reserved0[7];
    const char* string_value;
} ClayAnimModifierParamValue;

typedef ClayStatus (CLAY_EXT_CALL *ClayAnimModifierSampleVisitorFn)(
    void* user_data,
    const ClayTransform* local_pose,
    uint32_t joint_count,
    const ClayTransform* root_transform_or_null);

typedef struct ClayAnimModifierCacheEventSink {
    uint32_t struct_size;
    void* handle;
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *add_event)(void* handle, double time_code);
} ClayAnimModifierCacheEventSink;

typedef struct ClayAnimModifierEvalView {
    uint32_t struct_size;
    double time_seconds;
    double delta_time_seconds;
    double normalized_time;
    double composition_time_code;
    double start_time_code;
    double end_time_code;
    double time_codes_per_second;
    float influence;              /* Combined placement/layer/target weight [0, 1] */
    ClayBool reset_state;         /* CLAY_TRUE on timeline jump / first sample */
    ClayBool has_root_transform;
    ClayBool root_transform_modified; /* Extension sets CLAY_TRUE if it edited in_out_root_transform */
    uint8_t reserved0;

    uint32_t joint_count;
    const char* const* joint_names;          /* Length: joint_count (optional) */
    const int32_t* parent_indices;           /* Length: joint_count (-1 for root) */
    const ClayTransform* rest_local;         /* Length: joint_count */
    ClayTransform* in_out_local;             /* Length: joint_count (read-write) */

    ClayTransform* in_out_root_transform;    /* Non-NULL when has_root_transform == CLAY_TRUE */

    uint32_t param_count;
    uint32_t reserved1;
    const ClayAnimModifierParamValue* params;

    void* host_ctx;

    /**
     * Sample composed upstream pose at `time_code`. Pointers passed to `visitor`
     * are strictly borrowed for the duration of the callback.
     */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *sample_input_at)(
        void* host_ctx,
        double time_code,
        void* user_data,
        ClayAnimModifierSampleVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /**
     * Sample composed upstream pose at `time_code` and apply it directly to the
     * outgoing composed stream (ideal for time-remapping / stop-motion modifiers).
     */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *apply_input_sample)(
        void* host_ctx,
        double time_code,
        ClayErrorBuffer* out_error);

    /** Sample upstream layer prefix at `time_code`. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *sample_upstream)(
        void* host_ctx,
        double time_code,
        void* user_data,
        ClayAnimModifierSampleVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /** Read world transform of a prim/joint on this target (requires uses_pose_access). */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *read_world_pose)(
        void* host_ctx,
        const char* prim_path,
        const char* joint_name,
        ClayTransform* out_world);

    /** Write world-space rotation of a prim/joint through Mixer pose access. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *set_world_rotation)(
        void* host_ctx,
        const char* prim_path,
        const char* joint_name,
        ClayQuat world_rotation);

    /** Read a bound external world reference by index. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *read_world_reference)(
        void* host_ctx,
        int32_t ref_index,
        ClayTransform* out_world);
} ClayAnimModifierEvalView;

typedef struct ClayAnimModifierPrepareView {
    uint32_t struct_size;
    uint32_t reserved0;
    double frames_per_second;
    double start_time_code;
    double end_time_code;
    double time_codes_per_second;
    uint32_t param_count;
    uint32_t reserved1;
    const ClayAnimModifierParamValue* params;
} ClayAnimModifierPrepareView;

typedef struct ClayAnimModifierDesc {
    uint32_t struct_size;
    const char* schema_name;        /* Durable USD/Mixer identity, e.g. "ClaySpringOverlapModifier" */
    const char* display_name;       /* e.g. "Spring Overlap" */
    const char* category;           /* e.g. "Motion" or "Secondary" */
    uint32_t output_mode;           /* ClayAnimModifierOutputMode */
    uint32_t transition_group;      /* 0 disables transitions */
    ClayBool generates_motion;      /* CLAY_TRUE if generates motion without lower clip */
    ClayBool requires_sequential_cache; /* CLAY_TRUE for stateful temporal modifiers */
    ClayBool uses_history;          /* CLAY_TRUE if calls sample_input_at / apply_input_sample */
    ClayBool uses_pose_access;      /* CLAY_TRUE if uses world pose read/write */
    ClayBool samples_parameters;    /* CLAY_TRUE if placement has animated spline parameter curves */
    ClayBool supports_transitions;
    ClayBool smooth_cached_skeleton; /* Default CLAY_TRUE (CLAY_FALSE for stepped modifiers) */
    ClayBool show_in_add_menu;      /* Default CLAY_TRUE */

    const ClayAnimModifierFieldDesc* fields;
    uint64_t field_count;
    void* user_data;

    CLAY_THREAD_SAFE
    void* (CLAY_EXT_CALL *create_instance)(void* user_data);

    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *destroy_instance)(void* user_data, void* instance);

    /** Optional worker-thread Freeze() hook invoked before background cache generation. */
    CLAY_THREAD_EVAL_WORKER
    void (CLAY_EXT_CALL *freeze)(void* user_data, void* instance);

    /** Optional discrete/remapped cache lookup time mapping. */
    CLAY_THREAD_EVAL_WORKER
    double (CLAY_EXT_CALL *cache_sample_time)(
        void* user_data,
        void* instance,
        double start_time_code,
        double end_time_code,
        double time_codes_per_second,
        double composition_time_code,
        const ClayAnimModifierParamValue* params,
        uint32_t param_count);

    /** Optional cache event emitter (e.g. stepped hold timestamps). */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *append_cache_events)(
        void* user_data,
        void* instance,
        double start_time_code,
        double end_time_code,
        double time_codes_per_second,
        const ClayAnimModifierParamValue* params,
        uint32_t param_count,
        const ClayAnimModifierCacheEventSink* sink,
        ClayErrorBuffer* out_error);

    /** Optional upstream-to-output cache event projector for time processors. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *append_input_cache_events)(
        void* user_data,
        void* instance,
        double start_time_code,
        double end_time_code,
        double time_codes_per_second,
        const ClayAnimModifierParamValue* params,
        uint32_t param_count,
        const double* input_events,
        uint64_t input_event_count,
        const ClayAnimModifierCacheEventSink* sink,
        ClayErrorBuffer* out_error);

    /** Evaluate modifier on the composed pose / root transform. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *evaluate)(
        void* user_data,
        void* instance,
        ClayAnimModifierEvalView* view,
        ClayErrorBuffer* out_error);

    /**
     * Optional cold preparation and parameter/clock validation hook invoked
     * when a Mixer plan binds this placement.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *prepare)(
        void* user_data,
        void* instance,
        const ClayAnimModifierPrepareView* view,
        ClayByteWriter* out_cache_binding,
        ClayErrorBuffer* out_error);

    /**
     * Optional cold cache-binding emitter invoked when building the placement
     * cache key.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *append_cache_bindings)(
        void* user_data,
        void* instance,
        ClayByteWriter* out_binding);
} ClayAnimModifierDesc;

/**
 * Host ABI 1.0 Animation Mixer modifier service table ("clay.anim_modifier").
 * Thread-safety: registration and unregistration are CLAY_THREAD_MAIN_ONLY.
 */
typedef struct ClayAnimModifierApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_modifier)(
        ClayOwnerToken owner,
        const ClayAnimModifierDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_modifier)(
        ClayOwnerToken owner,
        const char* schema_name);
} ClayAnimModifierApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_ANIM_MODIFIER_H */
