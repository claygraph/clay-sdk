/**
 * @file clay_abi/clay_schema.h
 * @brief Canonical C11 ABI for codeless USD schema consumers, USD binding
 *        consumers, inspector property metadata, property policies, schema
 *        categories, and applied API schema authoring ("clay.schema", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_SCHEMA_H
#define CLAY_ABI_CLAY_SCHEMA_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_SCHEMA "clay.schema"

CLAY_ABI_BEGIN_DECLS

typedef enum ClaySchemaConsumerKind {
    CLAY_SCHEMA_CONSUMER_MESH = 0,
    CLAY_SCHEMA_CONSUMER_DEFORMER = 1,
    CLAY_SCHEMA_CONSUMER_DATA = 2,
    CLAY_SCHEMA_CONSUMER_BEHAVIOR = 3,
    CLAY_SCHEMA_CONSUMER_PHYSICS = 4,
    CLAY_SCHEMA_CONSUMER_MODIFIER = 5
} ClaySchemaConsumerKind;

typedef enum ClaySchemaStatusLevel {
    CLAY_SCHEMA_STATUS_DISABLED = 0,
    CLAY_SCHEMA_STATUS_WARNING = 1,
    CLAY_SCHEMA_STATUS_RUNNING = 2
} ClaySchemaStatusLevel;

typedef enum ClaySchemaDeformationSource {
    CLAY_SCHEMA_SOURCE_REST_MESH = 0,
    CLAY_SCHEMA_SOURCE_SCHEMA_DEFORMER = 1,
    CLAY_SCHEMA_SOURCE_USD_SKEL_BINDING_API = 2,
    CLAY_SCHEMA_SOURCE_USD_BLEND_SHAPE = 3
} ClaySchemaDeformationSource;

typedef enum ClayPropertyWidgetHint {
    CLAY_WIDGET_DEFAULT = 0,
    CLAY_WIDGET_BOOL = 1,
    CLAY_WIDGET_FLOAT_DRAG = 2,
    CLAY_WIDGET_INT_DRAG = 3,
    CLAY_WIDGET_COMBO = 4,
    CLAY_WIDGET_COLOR3 = 5,
    CLAY_WIDGET_COLOR4 = 6,
    CLAY_WIDGET_VEC3 = 7,
    CLAY_WIDGET_TEXT = 8,
    CLAY_WIDGET_TEXTURE = 9,
    CLAY_WIDGET_FONT = 10,
    CLAY_WIDGET_OBJECT_REF = 11,
    CLAY_WIDGET_FILE_PATH = 12
} ClayPropertyWidgetHint;

typedef enum ClayPropertyValueRole {
    CLAY_VALUE_ROLE_NONE = 0,
    CLAY_VALUE_ROLE_VISIBILITY = 1,
    CLAY_VALUE_ROLE_COLOR = 2,
    CLAY_VALUE_ROLE_DISTANCE = 3,
    CLAY_VALUE_ROLE_ANGLE = 4,
    CLAY_VALUE_ROLE_FACTOR = 5
} ClayPropertyValueRole;

typedef enum ClayDynamicParamType {
    CLAY_DYNAMIC_PARAM_BOOL = 0,
    CLAY_DYNAMIC_PARAM_INT = 1,
    CLAY_DYNAMIC_PARAM_FLOAT = 2,
    CLAY_DYNAMIC_PARAM_DOUBLE = 3,
    CLAY_DYNAMIC_PARAM_VEC3 = 4,
    CLAY_DYNAMIC_PARAM_COLOR3 = 5,
    CLAY_DYNAMIC_PARAM_STRING = 6,
    CLAY_DYNAMIC_PARAM_ENUM = 7,
    CLAY_DYNAMIC_PARAM_WEIGHT_MAP = 8,
    CLAY_DYNAMIC_PARAM_PRIM_REF = 9,
    CLAY_DYNAMIC_PARAM_COLLIDER_REF = 10,
    CLAY_DYNAMIC_PARAM_TRANSFORM_REF = 11,
    CLAY_DYNAMIC_PARAM_FLOAT_ARRAY = 12,
    CLAY_DYNAMIC_PARAM_INT_ARRAY = 13,
    CLAY_DYNAMIC_PARAM_STRING_ARRAY = 14
} ClayDynamicParamType;

typedef ClayStatus (CLAY_EXT_CALL *ClaySchemaStringListVisitorFn)(
    void* user_data,
    const char* const* strings,
    uint32_t count);

typedef struct ClaySchemaConsumerDesc {
    uint32_t struct_size;
    uint32_t kind; /* ClaySchemaConsumerKind */
    uint32_t consumed_property_count;
    ClayBool suppress_during_take_playback;
    uint8_t reserved0[3];
    const char* schema_identifier;   /* USD applied API name, e.g. "ClayTwistAPI" */
    const char* type_id;             /* Stable consumer ID, e.g. "deform.twist" */
    const char* display_name;        /* e.g. "Twist" */
    const char* category;            /* e.g. "Deformer" */
    const char* enabled_property;    /* e.g. "clay:twist:__INSTANCE_NAME__:enabled" */
    const char* const* consumed_properties;
    void* user_data;

    /** Optional hook invoked when applying the schema to a prim. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *on_apply)(
        void* user_data,
        ClayCommandContext* ctx,
        const char* host_prim_path,
        const char* instance_name,
        ClayErrorBuffer* out_error);

    /** Optional notification invoked when a schema instance's inputs change. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *on_changed)(
        void* user_data,
        const char* identity_path);

    /** Optional cold status query for inspector badges. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_status)(
        void* user_data,
        const char* host_prim_path,
        const char* identity_path,
        uint32_t* out_level, /* ClaySchemaStatusLevel */
        ClayByteWriter* out_message);
} ClaySchemaConsumerDesc;

typedef struct ClayUsdBindingConsumerDesc {
    uint32_t struct_size;
    uint32_t deformation_source; /* ClaySchemaDeformationSource */
    int32_t order;               /* Lower runs first */
    uint32_t owned_property_count;
    uint32_t owned_schema_count;
    uint32_t reserved0;
    const char* schema_identifier; /* Built-in USD applied API, e.g. "SkelBindingAPI" */
    const char* type_id;           /* Stable consumer ID, e.g. "usd.skel.skin" */
    const char* display_name;      /* e.g. "Skin" */
    const char* enabled_property;  /* e.g. "clay:deformation:skinEnabled" */
    const char* const* owned_properties;
    const char* const* owned_schemas;
    void* user_data;

    /**
     * Cold discovery callback identifying whether this binding applies to `host_prim_path`.
     * Write the USD identity SdfPath to `out_identity_path` and return CLAY_OK if present,
     * or return CLAY_ERR_NOT_FOUND if absent.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *identify)(
        void* user_data,
        const char* host_prim_path,
        ClayByteWriter* out_identity_path);

    /** Optional cold status callback for inspector diagnostics. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_status)(
        void* user_data,
        const char* host_prim_path,
        const char* identity_path,
        uint32_t* out_level, /* ClaySchemaStatusLevel */
        ClayByteWriter* out_message);
} ClayUsdBindingConsumerDesc;

typedef struct ClaySchemaPropertyDesc {
    uint32_t struct_size;
    int32_t display_order;
    uint32_t widget_hint; /* ClayPropertyWidgetHint */
    uint32_t value_role;  /* ClayPropertyValueRole */
    ClayBool has_min;
    ClayBool has_max;
    ClayBool has_drag_speed;
    ClayBool keyable;
    ClayBool stepped;
    ClayBool editable;
    ClayBool visible;
    uint8_t reserved0;
    double min_value;
    double max_value;
    double drag_speed;
    const char* schema_identifier;
    const char* property_id;
    const char* display_name; /* Optional override */
    const char* section;      /* Optional inspector section */
    const char* tooltip;      /* Optional tooltip text */
    const char* format;       /* Optional printf format override */
    const char* const* enum_labels;
    uint32_t enum_label_count;
    uint32_t enum_value_count;
    const char* const* enum_values;
} ClaySchemaPropertyDesc;

typedef struct ClaySchemaCategoryDesc {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* schema_identifier;
    const char* category;
    const char* display_name;
} ClaySchemaCategoryDesc;

typedef struct ClayUsdPropertyPolicyDesc {
    uint32_t struct_size;
    uint32_t property_count;
    const char* schema_identifier; /* Typed or AppliedAPI schema name */
    const char* const* properties; /* Exact property names or "ns:*" selectors */
    const char* guidance;          /* Read-only lock guidance message */
} ClayUsdPropertyPolicyDesc;

typedef struct ClayRelationshipSlotSyncDesc {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* schema_identifier;
    const char* relationship_name;    /* Exact name or "ns:*" selector */
    const char* slots_attribute_name; /* Matching exact name or "ns:*" selector */
} ClayRelationshipSlotSyncDesc;

typedef struct ClayDynamicParamDesc {
    uint32_t struct_size;
    uint32_t param_type;  /* ClayDynamicParamType */
    int32_t display_order;
    uint32_t widget_hint; /* ClayPropertyWidgetHint */
    uint32_t value_role;  /* ClayPropertyValueRole */
    ClayBool has_min;
    ClayBool has_max;
    ClayBool has_drag_speed;
    ClayBool keyable;
    ClayBool stepped;
    ClayBool editable;
    ClayBool visible;
    ClayBool default_bool;
    uint8_t reserved0[4];
    double min_value;
    double max_value;
    double drag_speed;
    int64_t default_int;
    double default_double;
    double default_vec3[3];
    const char* name;           /* Short parameter ID, e.g. "amplitude" */
    const char* display_name;   /* Optional inspector label */
    const char* section;        /* Optional inspector section */
    const char* tooltip;        /* Optional tooltip text */
    const char* format;         /* Optional printf format override */
    const char* default_string; /* Optional default string, enum token, or weight map */
    const char* const* enum_values;
    uint32_t enum_value_count;
    uint32_t enum_label_count;
    const char* const* enum_labels;
} ClayDynamicParamDesc;

typedef struct ClayDynamicSchemaDesc {
    uint32_t struct_size;
    uint32_t kind; /* ClaySchemaConsumerKind */
    ClayBool multi_apply;
    ClayBool suppress_during_take_playback;
    uint8_t reserved0[6];
    uint32_t can_only_apply_to_count;
    uint32_t param_count;
    const char* schema_identifier;  /* USD applied API name, e.g. "ClayWaveDeformerAPI" */
    const char* type_id;            /* Stable consumer ID, e.g. "deform.wave" */
    const char* display_name;       /* e.g. "Wave Deformer" */
    const char* category;           /* e.g. "Deformer" */
    const char* property_namespace; /* Optional, e.g. "clay:wave" */
    const char* const* can_only_apply_to;
    const ClayDynamicParamDesc* params;
    void* user_data;

    /** Optional hook invoked when applying the schema to a prim. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *on_apply)(
        void* user_data,
        ClayCommandContext* ctx,
        const char* host_prim_path,
        const char* instance_name,
        ClayErrorBuffer* out_error);

    /** Optional notification invoked when a schema instance's inputs change. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *on_changed)(
        void* user_data,
        const char* identity_path);

    /** Optional cold status query for inspector badges. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_status)(
        void* user_data,
        const char* host_prim_path,
        const char* identity_path,
        uint32_t* out_level, /* ClaySchemaStatusLevel */
        ClayByteWriter* out_message);
} ClayDynamicSchemaDesc;

/**
 * Canonical USD schema registration & policy API ("clay.schema", Host ABI 1.0).
 */
typedef struct ClaySchemaApi {
    uint32_t struct_size;

    /* --- Schema Consumers & USD Binding Consumers --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_schema_consumer)(
        ClayOwnerToken owner,
        const ClaySchemaConsumerDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_schema_consumer)(
        ClayOwnerToken owner,
        const char* type_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_usd_binding_consumer)(
        ClayOwnerToken owner,
        const ClayUsdBindingConsumerDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_usd_binding_consumer)(
        ClayOwnerToken owner,
        const char* type_id);

    /* --- Property Metadata, Categories, Policies & Slot Sync --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_schema_property)(
        ClayOwnerToken owner,
        const ClaySchemaPropertyDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_schema_property)(
        ClayOwnerToken owner,
        const char* schema_identifier,
        const char* property_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_schema_category)(
        ClayOwnerToken owner,
        const ClaySchemaCategoryDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_schema_category)(
        ClayOwnerToken owner,
        const char* schema_identifier);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_usd_property_policy)(
        ClayOwnerToken owner,
        const ClayUsdPropertyPolicyDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_usd_property_policy)(
        ClayOwnerToken owner,
        const char* schema_identifier);

    /**
     * Queries whether generic USD property authoring is permitted on `prim_path`.
     * Sets `*out_allowed` to CLAY_TRUE if allowed, or CLAY_FALSE if locked by policy
     * (writing guidance into `out_reason_utf8_or_null` when provided).
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *can_author_usd_property)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* property_name,
        ClayBool* out_allowed,
        ClayByteWriter* out_reason_utf8_or_null);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_relationship_slot_sync)(
        ClayOwnerToken owner,
        const ClayRelationshipSlotSyncDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_relationship_slot_sync)(
        ClayOwnerToken owner,
        const char* schema_identifier);

    /* --- Applied API Schema Authoring & Queries --- */

    /** Attaches a single- or multi-apply USD API schema to `prim_path`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *attach_applied_schema)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* schema_identifier,
        const char* instance_name_or_null,
        ClayErrorBuffer* out_error);

    /** Detaches an applied USD API schema from `prim_path`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *detach_applied_schema)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* schema_identifier,
        const char* instance_name_or_null,
        ClayErrorBuffer* out_error);

    /** Queries whether `prim_path` has `schema_identifier` (and optional instance) applied. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *has_applied_schema)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* schema_identifier,
        const char* instance_name_or_null,
        ClayBool* out_has_schema);

    /** Lists all applied API schema tokens currently on `prim_path`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *list_applied_schemas)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        void* user_data,
        ClaySchemaStringListVisitorFn visitor);

    /* --- Zero-Restart Dynamic USD Schemas --- */

    /**
     * Registers a runtime-defined USD applied API schema with typed parameters
     * and relationships (no .usda, no plugInfo.json, zero restart).
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_dynamic_schema)(
        ClayOwnerToken owner,
        const ClayDynamicSchemaDesc* desc,
        ClayErrorBuffer* out_error);

    /** Unregisters a previously registered dynamic USD API schema by identifier. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_dynamic_schema)(
        ClayOwnerToken owner,
        const char* schema_identifier);
} ClaySchemaApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_SCHEMA_H */
