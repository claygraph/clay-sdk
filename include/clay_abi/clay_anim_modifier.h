/**
 * @file clay_abi/clay_anim_modifier.h
 * @brief Extensible Animation Mixer modifier ABI ("clay.anim_modifier.v1", Host ABI v1.4+).
 *
 * Registers hot-reloadable custom Mixer modifiers with declarative animated
 * scalar/int/bool/string parameters, optional stateful per-placement instances,
 * and contiguous skeleton/transform pose evaluation spans.
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_ANIM_MODIFIER_H
#define CLAY_ABI_CLAY_ANIM_MODIFIER_H

#include "clay_abi/clay_abi.h"

#define CLAY_ANIM_MODIFIER_INTERFACE_ID "clay.anim_modifier.v1"
#define CLAY_ANIM_MODIFIER_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef enum ClayAnimModifierFieldKind {
    CLAY_ANIM_FIELD_FLOAT = 0,
    CLAY_ANIM_FIELD_INT = 1,
    CLAY_ANIM_FIELD_BOOL = 2,
    CLAY_ANIM_FIELD_STRING = 3
} ClayAnimModifierFieldKind;

typedef struct ClayAnimModifierFieldDesc {
    const char* id;
    const char* display_name;
    uint32_t kind;            /* ClayAnimModifierFieldKind */
    uint32_t animatable;      /* Non-zero for keyable float channels */
    double default_number;
    uint32_t default_bool;
    const char* default_string;
    uint32_t has_min;
    double min_value;
    uint32_t has_max;
    double max_value;
} ClayAnimModifierFieldDesc;

typedef struct ClayAnimModifierParamValue {
    const char* id;
    double number_value;
    uint32_t bool_value;
    uint32_t reserved0;
    const char* string_value;
} ClayAnimModifierParamValue;

typedef struct ClayAnimModifierEvalView {
    uint32_t struct_size;
    double time_seconds;
    double delta_time_seconds;
    double normalized_time;
    float influence;              /* Combined placement/layer/target weight [0, 1] */
    uint32_t reset_state;         /* Non-zero on timeline jump / first sample */

    uint32_t joint_count;
    const char* const* joint_names;          /* Length: joint_count (optional) */
    const int32_t* parent_indices;           /* Length: joint_count (-1 for root) */
    const ClayTransform* rest_local;         /* Length: joint_count */
    ClayTransform* in_out_local;             /* Length: joint_count (read-write) */

    uint32_t has_root_transform;
    uint32_t reserved1;
    ClayTransform* in_out_root_transform;    /* Non-null when has_root_transform != 0 */

    uint32_t param_count;
    const ClayAnimModifierParamValue* params;
} ClayAnimModifierEvalView;

typedef struct ClayAnimModifierDesc {
    uint32_t struct_size;
    const char* schema_name;       /* Durable USD/Mixer identity, e.g. "ClaySpringOverlapModifier" */
    const char* display_name;      /* e.g. "Spring Overlap" */
    const char* category;          /* e.g. "Motion" or "Secondary" */
    uint32_t transition_group;     /* 0 disables transitions */
    uint32_t generates_motion;     /* Non-zero if generates motion without lower clip */
    uint32_t requires_sequential_cache; /* Non-zero for stateful temporal modifiers */
    uint32_t show_in_add_menu;     /* Default 1 */

    const ClayAnimModifierFieldDesc* fields;
    uint64_t field_count;
    void* user_data;

    /** Optional per-placement state constructor for stateful modifiers. */
    void* (CLAY_EXT_CALL *create_instance)(void* user_data);

    /** Optional per-placement state destructor. */
    void (CLAY_EXT_CALL *destroy_instance)(void* user_data, void* instance);

    /** Evaluate modifier in-place on the composed pose / root transform. */
    int32_t (CLAY_EXT_CALL *evaluate)(
        void* user_data,
        void* instance,
        ClayAnimModifierEvalView* view,
        ClayErrorBuffer* out_error);
} ClayAnimModifierDesc;

typedef struct ClayAnimModifierApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_modifier)(
        ClayOwnerToken owner,
        const ClayAnimModifierDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *unregister_modifier)(
        ClayOwnerToken owner,
        const char* schema_name);
} ClayAnimModifierApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_ANIM_MODIFIER_H */
