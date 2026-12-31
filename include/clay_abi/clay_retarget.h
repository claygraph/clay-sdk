/**
 * @file clay_abi/clay_retarget.h
 * @brief Canonical C11 ABI for staged and stateful retarget modifiers —
 *        "clay.retarget" (Host ABI 1.0).
 *
 * Enables hot-reloadable C++20 retarget modifiers with in-plan or post-solve
 * execution, per-session stateful instances, zero-alloc flat spans, rich
 * ClayVariantView settings, upstream evaluation, and host IK helpers.
 */
#ifndef CLAY_ABI_CLAY_RETARGET_H
#define CLAY_ABI_CLAY_RETARGET_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_RETARGET "clay.retarget"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayRetargetStageMode {
    CLAY_RETARGET_STAGE_POST_SOLVE_TAIL = 0,
    CLAY_RETARGET_STAGE_IN_PLAN = 1
} ClayRetargetStageMode;

typedef enum ClayRetargetParamKind {
    CLAY_RETARGET_PARAM_FLOAT = 0,
    CLAY_RETARGET_PARAM_INT = 1,
    CLAY_RETARGET_PARAM_BOOL = 2,
    CLAY_RETARGET_PARAM_STRING = 3,
    CLAY_RETARGET_PARAM_ENUM = 4,
    CLAY_RETARGET_PARAM_VEC3 = 5,
    CLAY_RETARGET_PARAM_VARIANT = 6
} ClayRetargetParamKind;

typedef struct ClayRetargetParamDesc {
    uint32_t struct_size;
    const char* id;
    const char* label;
    const char* units;
    uint32_t kind;          /* ClayRetargetParamKind */
    uint32_t value_type;    /* ClayValueType hint */
    double default_value;
    double min_value;
    double max_value;
    const char* default_string;
    const char* const* enum_labels;
    uint32_t enum_label_count;
} ClayRetargetParamDesc;

typedef struct ClayRetargetSettingEntry {
    uint32_t struct_size;
    const char* id;
    ClayVariantView value;
} ClayRetargetSettingEntry;

typedef struct ClayRetargetEvalView {
    uint32_t struct_size;
    double time_seconds;
    double delta_time_seconds;
    float strength;         /* [0, 1] */
    ClayBool reset_state;   /* CLAY_TRUE on Prepare, first sample, or timeline discontinuity */
    uint8_t reserved0[3];
    uint32_t stage_mode;    /* ClayRetargetStageMode */
    uint32_t reserved1;

    uint32_t source_joint_count;
    const char* const* source_joint_names;
    const int32_t* source_parent_indices;
    const ClayTransform* source_rest_local;
    const ClayTransform* source_pose_local;
    double source_meters_per_unit;
    const char* const* source_joint_tags; /* Optional, length source_joint_count or NULL */

    uint32_t target_joint_count;
    const char* const* target_joint_names;
    const int32_t* target_parent_indices;
    const ClayTransform* target_rest_local;
    ClayTransform* target_pose_local;     /* Read-write */
    double target_meters_per_unit;
    const char* const* target_joint_tags; /* Optional, length target_joint_count or NULL */

    uint32_t limb_joint_count;
    const int32_t* limb_joint_indices;
    uint32_t bend_axis_count;
    const ClayVec3* bend_axes;

    uint32_t param_count;
    const char* const* param_names;
    const double* param_values;

    uint32_t setting_count;
    const ClayRetargetSettingEntry* settings;

    /* Plan-stage bound chain mappings */
    const int32_t* bound_source_indices;
    uint32_t bound_source_count;
    uint32_t bound_reserved0;
    const int32_t* bound_target_indices;
    uint32_t bound_target_count;
    uint32_t bound_reserved1;

    /* Optional rest transforms in the common calibration frame (NULL if omitted). */
    const ClayTransform* source_rest_world;
    const ClayTransform* target_rest_world;

    /* Calibration common-frame orientation, up vectors, and scale factors. */
    ClayQuat source_common_rotation;
    ClayQuat target_common_rotation;
    ClayVec3 source_up;
    ClayVec3 target_up;
    float source_scale;
    float target_scale;

    /* Opaque host callback context and plan-stage helper callbacks. */
    void* host_ctx;

    /**
     * Evaluates upstream animation / plan prefix at an arbitrary clip time (seconds).
     * - If out_target_pose is non-NULL (and target_count > 0), evaluates all upstream
     *   plan modifiers preceding this stage at time_seconds into out_target_pose (and
     *   optionally writes the sampled source pose into out_source_pose if non-NULL).
     * - If out_target_pose is NULL and out_source_pose is non-NULL, samples only the
     *   source animation clip at time_seconds without re-evaluating upstream modifiers.
     */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *evaluate_upstream_at)(
        void* host_ctx,
        double time_seconds,
        ClayTransform* out_source_pose,
        uint32_t source_count,
        ClayTransform* out_target_pose,
        uint32_t target_count);

    /** Invokes the host's analytic / multi-segment limb IK solver on a compact chain. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *solve_limb_ik)(
        void* host_ctx,
        const ClayTransform* root_world,
        const ClayTransform* target_world,
        const ClayTransform* rest_local,
        const ClayVec3* bend_axes,
        const float* lengths,
        uint32_t joint_count,
        float soft_ik,
        float stretch,
        ClayTransform* out_local,
        ClayTransform* out_world);

    /** Invokes the host's dense XPBD chain IK solver on a compact chain. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *solve_dense_chain_ik)(
        void* host_ctx,
        const ClayTransform* root_world,
        const ClayTransform* target_world,
        const ClayTransform* rest_local,
        const ClayVec3* bend_axes,
        const float* lengths,
        uint32_t joint_count,
        float soft_ik,
        float stretch,
        float bend_stiffness,
        uint32_t iterations,
        ClayTransform* out_local,
        ClayTransform* out_world);

    /* Source animation clip metadata for temporal contact/history modifiers. */
    double animation_duration_seconds;
    double animation_fps;
    ClayBool animation_has_samples;
    ClayBool animation_loop;
    uint8_t reserved2[6];
    double animation_start_seconds;

    /* Optional per-joint ignored-joint masks (CLAY_TRUE == ignored; NULL if none). */
    const ClayBool* source_ignored;
    const ClayBool* target_ignored;
} ClayRetargetEvalView;

typedef struct ClayRetargetModifierDesc {
    uint32_t struct_size;
    const char* id;             /* e.g. "clay.retarget.ik_contact" */
    const char* display_name;   /* e.g. "IK Contact Preservation" */
    const char* description;
    int32_t priority;           /* Ascending execution order (default 100) */
    uint32_t stage_mode;        /* ClayRetargetStageMode */
    const ClayRetargetParamDesc* params;
    uint64_t param_count;
    void* user_data;

    /** Optional per-session state lifecycle hooks for temporal solvers (e.g. foot-lock). */
    CLAY_THREAD_SAFE
    void* (CLAY_EXT_CALL *create_instance)(void* user_data);

    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *destroy_instance)(void* user_data, void* instance);

    CLAY_THREAD_EVAL_WORKER
    void (CLAY_EXT_CALL *reset_state)(void* user_data, void* instance);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *evaluate)(
        void* user_data,
        void* instance,
        ClayRetargetEvalView* view,
        ClayErrorBuffer* out_error);
} ClayRetargetModifierDesc;

/**
 * Host ABI 1.0 retarget modifier service table ("clay.retarget").
 * Thread-safety: registration and unregistration are CLAY_THREAD_MAIN_ONLY.
 */
typedef struct ClayRetargetApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_modifier)(
        ClayOwnerToken owner,
        const ClayRetargetModifierDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_modifier)(
        ClayOwnerToken owner,
        const char* id);
} ClayRetargetApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_RETARGET_H */
