/**
 * @file clay_abi/clay_rig_solver.h
 * @brief Native rig pose solver & behavior-function ABI ("clay.rig_solver.v1", Host ABI v1.2+).
 *
 * Bridges Clay Graph's CSharpBehaviorFunctionRegistry (callable from C#
 * ClayBehavior/ClayScript) and native RigPoseSolverRegistry (hot-reloadable
 * C++20 skeleton pose solvers).
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_RIG_SOLVER_H
#define CLAY_ABI_CLAY_RIG_SOLVER_H

#include "clay_abi/clay_abi.h"

#define CLAY_RIG_SOLVER_INTERFACE_ID "clay.rig_solver.v1"
#define CLAY_RIG_SOLVER_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef struct ClayBehaviorFunctionDesc {
    uint32_t struct_size;
    const char* stable_id;      /* e.g. "acme.rig.my_ik.solve" */
    uint32_t abi_version;
    uint32_t input_bytes;
    uint32_t output_bytes;
    void* user_data;

    /** Returns non-zero on success, 0 on failure. */
    int32_t (CLAY_EXT_CALL *invoke)(
        void* user_data,
        const void* input,
        uint32_t input_bytes,
        void* output,
        uint32_t output_bytes);

    /** Optional post-invocation cleanup callback. */
    void (CLAY_EXT_CALL *complete)(
        void* user_data,
        uint32_t invocation_index,
        int32_t success);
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

    int32_t (CLAY_EXT_CALL *evaluate)(
        void* user_data,
        ClayRigPoseEvalView* view,
        ClayErrorBuffer* out_error);
} ClayRigPoseSolverDesc;

typedef struct ClayRigSolverApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_behavior_function)(
        ClayOwnerToken owner,
        const ClayBehaviorFunctionDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *unregister_behavior_function)(
        ClayOwnerToken owner,
        const char* stable_id);

    int32_t (CLAY_EXT_CALL *register_pose_solver)(
        ClayOwnerToken owner,
        const ClayRigPoseSolverDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *unregister_pose_solver)(
        ClayOwnerToken owner,
        const char* solver_id);
} ClayRigSolverApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_RIG_SOLVER_H */
