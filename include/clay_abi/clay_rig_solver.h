/**
 * @file clay_abi/clay_rig_solver.h
 * @brief Canonical C11 ABI for stateful rig pose solvers and behavior functions
 *        — "clay.rig_solver" (Host ABI 1.0).
 *
 * Bridges Clay Graph's native behavior-function registry (callable from
 * ClayBehavior / ClayScript) and stateful hot-reloadable skeleton pose solvers
 * with explicit per-rig runtime instances.
 */
#ifndef CLAY_ABI_CLAY_RIG_SOLVER_H
#define CLAY_ABI_CLAY_RIG_SOLVER_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_RIG_SOLVER "clay.rig_solver"

CLAY_ABI_BEGIN_DECLS

/** Opaque per-rig stateful pose solver instance handle (CLAY_INVALID_HANDLE == invalid). */
typedef uint64_t ClayRigSolverInstanceHandle;

typedef struct ClayBehaviorFunctionDesc {
    uint32_t struct_size;
    const char* stable_id;      /* e.g. "acme.rig.my_ik.solve" */
    uint32_t abi_version;
    uint32_t input_bytes;
    uint32_t output_bytes;
    void* user_data;

    /** Returns CLAY_TRUE on success, CLAY_FALSE on failure. */
    CLAY_THREAD_EVAL_WORKER
    ClayBool (CLAY_EXT_CALL *invoke)(
        void* user_data,
        const void* input,
        uint32_t input_bytes,
        void* output,
        uint32_t output_bytes);

    /** Optional post-invocation cleanup callback. */
    CLAY_THREAD_EVAL_WORKER
    void (CLAY_EXT_CALL *complete)(
        void* user_data,
        uint32_t invocation_index,
        ClayBool success);
} ClayBehaviorFunctionDesc;

typedef struct ClayRigPoseEvalView {
    uint32_t struct_size;
    uint32_t joint_count;
    const char* const* joint_names;          /* Length: joint_count (optional) */
    const int32_t* parent_indices;           /* Length: joint_count (-1 for root) */
    const ClayTransform* rest_local;         /* Length: joint_count */
    ClayTransform* in_out_local;             /* Length: joint_count (read-write) */
    uint32_t param_count;
    const char* const* param_names;          /* Length: param_count */
    const double* param_values;              /* Length: param_count */
    double time_seconds;
    double delta_time_seconds;
    float weight;                            /* Blend weight [0, 1] */
    float reserved0;
} ClayRigPoseEvalView;

typedef struct ClayRigPoseSolverDesc {
    uint32_t struct_size;
    const char* solver_id;      /* e.g. "clay.rig.rbf_pose_driver" */
    const char* display_name;   /* e.g. "RBF Pose Driver" */
    const char* description;
    void* user_data;

    /** Optional stateful per-rig instance lifecycle hooks. */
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
        ClayRigPoseEvalView* view,
        ClayBool is_reset,
        ClayErrorBuffer* out_error);
} ClayRigPoseSolverDesc;

/**
 * Host ABI 1.0 rig solver service table ("clay.rig_solver").
 * Thread-safety: registration/unregistration are CLAY_THREAD_MAIN_ONLY;
 * per-rig instance creation, reset, evaluation, and destruction are
 * CLAY_THREAD_EVAL_WORKER / CLAY_THREAD_SAFE for distinct instance handles.
 */
typedef struct ClayRigSolverApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_behavior_function)(
        ClayOwnerToken owner,
        const ClayBehaviorFunctionDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_behavior_function)(
        ClayOwnerToken owner,
        const char* stable_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_pose_solver)(
        ClayOwnerToken owner,
        const ClayRigPoseSolverDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_pose_solver)(
        ClayOwnerToken owner,
        const char* solver_id);

    /** Resets the default shared runtime instance for `solver_id`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *reset_pose_solver_state)(
        ClayOwnerToken owner,
        const char* solver_id);

    /** Explicit per-rig instance management for stateful pose solvers. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *create_solver_instance)(
        ClayOwnerToken owner,
        const char* solver_id,
        ClayRigSolverInstanceHandle* out_instance,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *destroy_solver_instance)(
        ClayOwnerToken owner,
        ClayRigSolverInstanceHandle instance);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *reset_solver_instance)(
        ClayOwnerToken owner,
        ClayRigSolverInstanceHandle instance);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *evaluate_solver_instance)(
        ClayOwnerToken owner,
        ClayRigSolverInstanceHandle instance,
        ClayRigPoseEvalView* view,
        ClayBool is_reset,
        ClayErrorBuffer* out_error);
} ClayRigSolverApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_RIG_SOLVER_H */
