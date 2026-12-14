/**
 * @file clay_abi/clay_schema.h
 * @brief Declarative USD schema consumer and inspector metadata ("clay.schema.v1").
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_SCHEMA_H
#define CLAY_ABI_CLAY_SCHEMA_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_SCHEMA_INTERFACE_ID "clay.schema.v1"
#define CLAY_SCHEMA_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef enum ClaySchemaConsumerKind {
    CLAY_SCHEMA_CONSUMER_MESH = 0,
    CLAY_SCHEMA_CONSUMER_DEFORMER = 1,
    CLAY_SCHEMA_CONSUMER_DATA = 2
} ClaySchemaConsumerKind;

typedef struct ClaySchemaPropertyDesc {
    uint32_t struct_size;
    const char* schema_identifier; /* e.g. "ClayTwistAPI" */
    const char* property_id;       /* e.g. "clay:twist:__INSTANCE_NAME__:angleRadians" */
    const char* display_name;      /* Optional override */
    int32_t display_order;
    uint32_t has_min;
    double min_value;
    uint32_t has_max;
    double max_value;
    uint32_t keyable;
} ClaySchemaPropertyDesc;

typedef struct ClaySchemaConsumerDesc {
    uint32_t struct_size;
    const char* schema_identifier; /* USD applied API name, e.g. "ClayTwistAPI" */
    const char* type_id;           /* Stable consumer id, e.g. "deform.twist" */
    const char* display_name;      /* e.g. "Twist" */
    const char* category;          /* e.g. "Deformer" */
    const char* enabled_property;  /* e.g. "clay:twist:__INSTANCE_NAME__:enabled" */
    uint32_t kind;                 /* ClaySchemaConsumerKind */
    void* user_data;

    /** Optional hook invoked when applying the schema to a prim. */
    int32_t (CLAY_EXT_CALL *on_apply)(
        void* user_data,
        ClayCommandContext* ctx,
        const char* host_prim_path,
        const char* instance_name,
        ClayErrorBuffer* out_error);
} ClaySchemaConsumerDesc;

typedef struct ClaySchemaApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_schema_consumer)(
        ClayOwnerToken owner,
        const ClaySchemaConsumerDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *register_schema_property)(
        ClayOwnerToken owner,
        const ClaySchemaPropertyDesc* desc,
        ClayErrorBuffer* out_error);
} ClaySchemaApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_SCHEMA_H */
