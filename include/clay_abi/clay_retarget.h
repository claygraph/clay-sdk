/**
 * @file clay_abi/clay_retarget.h
 * @brief Extensible retarget post-solve modifier ABI ("clay.retarget.v1", Host ABI v1.3+).
 *
 * Enables hot-reloadable C++20 retarget modifiers receiving calibrated source
 * and target joint rest/live transforms, hierarchy parent indices, unit scales,
 * and declarative parameters.
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_RETARGET_H
#define CLAY_ABI_CLAY_RETARGET_H

#include "clay_abi/clay_abi.h"

#define CLAY_RETARGET_INTERFACE_ID "clay.retarget.v1"
#define CLAY_RETARGET_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef enum ClayRetargetParamKind {
    CLAY_RETARGET_PARAM_FLOAT = 0,
    CLAY_RETARGET_PARAM_INT = 1,
    CLAY_RETARGET_PARAM_BOOL = 2
} ClayRetargetParamKind;

typedef struct ClayRetargetParamDesc {
    const char* id;
    const char* label;
    const char* units;
    uint32_t kind;          /* ClayRetargetParamKind */
    double default_value;
    double min_value;
    double max_value;
} ClayRetargetParamDesc;

typedef struct ClayRetargetEvalView {
    uint32_t struct_size;
    double time_seconds;
    double delta_time_seconds;
    float strength;         /* [0, 1] */
    float reserved0;

    uint32_t source_joint_count;
    const char* const* source_joint_names;
    const int32_t* source_parent_indices;
    const ClayTransform* source_rest_local;
    const ClayTransform* source_pose_local;
    double source_meters_per_unit;

    uint32_t target_joint_count;
    const char* const* target_joint_names;
    const int32_t* target_parent_indices;
    const ClayTransform* target_rest_local;
    ClayTransform* target_pose_local;       /* Read-write */
    double target_meters_per_unit;

    uint32_t param_count;
    const char* const* param_names;
    const double* param_values;
} ClayRetargetEvalView;

typedef struct ClayRetargetModifierDesc {
    uint32_t struct_size;
    const char* id;             /* e.g. "clay.retarget.ik_contact" */
    const char* display_name;   /* e.g. "IK Contact Preservation" */
    const char* description;
    int32_t priority;           /* Ascending execution order (default 100) */
    const ClayRetargetParamDesc* params;
    uint64_t param_count;
    void* user_data;

    int32_t (CLAY_EXT_CALL *evaluate)(
        void* user_data,
        ClayRetargetEvalView* view,
        ClayErrorBuffer* out_error);
} ClayRetargetModifierDesc;

typedef struct ClayRetargetApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_modifier)(
        ClayOwnerToken owner,
        const ClayRetargetModifierDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *unregister_modifier)(
        ClayOwnerToken owner,
        const char* id);
} ClayRetargetApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_RETARGET_H */
