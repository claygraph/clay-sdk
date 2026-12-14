/**
 * @file clay_sim_solver.h
 * @brief Public C11 ABI for stateful frame-stepped simulation solvers
 *        (cloth, hair/groom, softbody, dynamics) — clay.sim_solver.v1 (ABI 1.8).
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_SIM_SOLVER_H
#define CLAY_ABI_CLAY_SIM_SOLVER_H

#include "clay_abi/clay_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CLAY_IFACE_SIM_SOLVER_V1 "clay.sim_solver.v1"
#define CLAY_IFACE_SIM_SOLVER_V1_VERSION 1u

typedef enum ClaySimColliderKind {
    CLAY_SIM_COLLIDER_PLANE = 0,
    CLAY_SIM_COLLIDER_SPHERE = 1,
    CLAY_SIM_COLLIDER_CAPSULE = 2,
    CLAY_SIM_COLLIDER_BOX = 3
} ClaySimColliderKind;

typedef struct ClaySimColliderView {
    uint32_t struct_size;
    int32_t kind;          /* ClaySimColliderKind */
    ClayVec3 center;       /* world-space center or plane point */
    ClayQuat orientation;  /* world-space orientation */
    ClayVec3 half_extents; /* box half-extents or plane normal */
    float radius;          /* sphere / capsule radius */
    float half_height;     /* capsule half-length */
    float friction;
    float restitution;
} ClaySimColliderView;

typedef struct ClaySimParamKV {
    const char* key_utf8;
    double number_value;
} ClaySimParamKV;

typedef struct ClaySimStepInput {
    uint32_t struct_size;
    double time_seconds;
    double delta_time_seconds;
    uint32_t substeps;
    uint32_t reset_state;
    ClayVec3 gravity;
    const ClayVec3* rest_positions;
    const uint8_t* pinned_mask;      /* optional: 1 = pinned, 0 = dynamic */
    const uint32_t* edge_indices;    /* optional: 2 * edge_count vertex pairs */
    uint64_t vertex_count;
    uint64_t edge_count;
    const ClaySimColliderView* colliders;
    uint64_t collider_count;
    const ClaySimParamKV* params;
    uint64_t param_count;
} ClaySimStepInput;

typedef struct ClaySimStepOutput {
    uint32_t struct_size;
    ClayVec3* positions;   /* in/out vertex positions (vertex_count) */
    ClayVec3* velocities;  /* optional in/out vertex velocities (vertex_count) */
    uint64_t vertex_count;
} ClaySimStepOutput;

typedef struct ClaySimSolverParamDesc {
    uint32_t struct_size;
    const char* id_utf8;
    const char* label_utf8;
    double default_value;
    double min_value;
    double max_value;
} ClaySimSolverParamDesc;

typedef void* (CLAY_EXT_CALL* ClaySimSolverCreateFn)(void* user_data);
typedef void (CLAY_EXT_CALL* ClaySimSolverDestroyFn)(void* user_data, void* instance);
typedef int32_t (CLAY_EXT_CALL* ClaySimSolverResetFn)(
    void* user_data,
    void* instance,
    const ClaySimStepInput* input,
    ClaySimStepOutput* output,
    ClayErrorBuffer* out_error);
typedef int32_t (CLAY_EXT_CALL* ClaySimSolverSubstepFn)(
    void* user_data,
    void* instance,
    const ClaySimStepInput* input,
    ClaySimStepOutput* output,
    ClayErrorBuffer* out_error);

typedef struct ClaySimSolverDesc {
    uint32_t struct_size;
    const char* solver_id_utf8;
    const char* display_name_utf8;
    const char* category_utf8; /* e.g. "Cloth", "Hair", "Softbody" */
    const ClaySimSolverParamDesc* params;
    uint64_t param_count;
    uint32_t participates_in_transient_bake;
    void* user_data;
    ClaySimSolverCreateFn create_instance;
    ClaySimSolverDestroyFn destroy_instance;
    ClaySimSolverResetFn reset;
    ClaySimSolverSubstepFn substep;
} ClaySimSolverDesc;

typedef struct ClaySimSolverApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL* register_solver)(
        ClayOwnerToken owner,
        const ClaySimSolverDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL* unregister_solver)(
        ClayOwnerToken owner,
        const char* solver_id_utf8);
} ClaySimSolverApiV1;

#ifdef __cplusplus
}
#endif

#endif /* CLAY_ABI_CLAY_SIM_SOLVER_H */
