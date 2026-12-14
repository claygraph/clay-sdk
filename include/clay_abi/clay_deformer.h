/**
 * @file clay_abi/clay_deformer.h
 * @brief GPU (Vulkan SPIR-V) and schema-backed deformer ABI ("clay.deformer.v1").
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_DEFORMER_H
#define CLAY_ABI_CLAY_DEFORMER_H

#include "clay_abi/clay_abi.h"

#define CLAY_DEFORMER_INTERFACE_ID "clay.deformer.v1"
#define CLAY_DEFORMER_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef enum ClayDeformationStream {
    CLAY_DEFORM_STREAM_INPUT_POINTS = 0,
    CLAY_DEFORM_STREAM_REST_POINTS = 1,
    CLAY_DEFORM_STREAM_EVALUATED_POINTS = 2,
    CLAY_DEFORM_STREAM_INPUT_NORMALS = 3,
    CLAY_DEFORM_STREAM_REST_NORMALS = 4,
    CLAY_DEFORM_STREAM_EVALUATED_NORMALS = 5,
    CLAY_DEFORM_STREAM_INPUT_TANGENT_FRAMES = 6,
    CLAY_DEFORM_STREAM_REST_TANGENT_FRAMES = 7,
    CLAY_DEFORM_STREAM_EVALUATED_TANGENT_FRAMES = 8,
    CLAY_DEFORM_STREAM_TOPOLOGY = 9,
    CLAY_DEFORM_STREAM_PRIMVAR_BUFFER = 10,
    CLAY_DEFORM_STREAM_COMPONENT_ATTRIBUTE_BUFFER = 11,
    CLAY_DEFORM_STREAM_OBJECT_TRANSFORM_BUFFER = 12,
    CLAY_DEFORM_STREAM_SKELETON_POSE_BUFFER = 13,
    CLAY_DEFORM_STREAM_PARAMETER_BLOCK = 14,
    CLAY_DEFORM_STREAM_JOINT_INDICES = 15,
    CLAY_DEFORM_STREAM_JOINT_WEIGHTS = 16,
    CLAY_DEFORM_STREAM_SKINNING_TRANSFORMS = 17,
    CLAY_DEFORM_STREAM_GEOM_BIND_TRANSFORM = 18,
    CLAY_DEFORM_STREAM_BLENDSHAPE_DELTAS = 19,
    CLAY_DEFORM_STREAM_BLENDSHAPE_WEIGHTS = 20,
    CLAY_DEFORM_STREAM_CUSTOM = 21
} ClayDeformationStream;

typedef enum ClayDeformationSpace {
    CLAY_DEFORM_SPACE_UNKNOWN = 0,
    CLAY_DEFORM_SPACE_MESH_LOCAL = 1,
    CLAY_DEFORM_SPACE_SKELETON_LOCAL = 2,
    CLAY_DEFORM_SPACE_WORLD = 3
} ClayDeformationSpace;

typedef enum ClayDeformationBindingAccess {
    CLAY_DEFORM_ACCESS_READ = 0,
    CLAY_DEFORM_ACCESS_WRITE = 1,
    CLAY_DEFORM_ACCESS_READ_WRITE = 2
} ClayDeformationBindingAccess;

typedef enum ClayDeformationKernelAdapter {
    CLAY_DEFORM_ADAPTER_GENERIC_GPU = 0,
    CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE = 1,
    CLAY_DEFORM_ADAPTER_CPU_REFERENCE = 2
} ClayDeformationKernelAdapter;

typedef enum ClayDeformationDispatchCardinality {
    CLAY_DEFORM_DISPATCH_VERTEX_COUNT = 0,
    CLAY_DEFORM_DISPATCH_FACE_VARYING_COUNT = 1,
    CLAY_DEFORM_DISPATCH_VERTEX_AND_FACE_VARYING_COUNT = 2
} ClayDeformationDispatchCardinality;

typedef enum ClayDeformationResourceCardinality {
    CLAY_DEFORM_CARDINALITY_VERTEX_COUNT = 0,
    CLAY_DEFORM_CARDINALITY_FACE_COUNT = 1,
    CLAY_DEFORM_CARDINALITY_FACE_VARYING_COUNT = 2,
    CLAY_DEFORM_CARDINALITY_JOINT_COUNT = 3,
    CLAY_DEFORM_CARDINALITY_JOINT_PALETTE_COUNT = 4,
    CLAY_DEFORM_CARDINALITY_BLENDSHAPE_TARGET_COUNT = 5,
    CLAY_DEFORM_CARDINALITY_BLENDSHAPE_SUBSHAPE_COUNT = 6,
    CLAY_DEFORM_CARDINALITY_BLENDSHAPE_DELTA_COUNT = 7,
    CLAY_DEFORM_CARDINALITY_FIXED_COUNT = 8
} ClayDeformationResourceCardinality;

typedef enum ClayDeformationResourceRefreshClass {
    CLAY_DEFORM_REFRESH_STATIC = 0,
    CLAY_DEFORM_REFRESH_DYNAMIC = 1
} ClayDeformationResourceRefreshClass;

typedef enum ClayDeformationPrimvarDomain {
    CLAY_DEFORM_PRIMVAR_VERTEX = 0,
    CLAY_DEFORM_PRIMVAR_FACE = 1,
    CLAY_DEFORM_PRIMVAR_FACE_VARYING = 2,
    CLAY_DEFORM_PRIMVAR_UNIFORM = 3,
    CLAY_DEFORM_PRIMVAR_CONSTANT = 4
} ClayDeformationPrimvarDomain;

typedef enum ClayDeformationPrimvarValueType {
    CLAY_DEFORM_VALUE_UNKNOWN = 0,
    CLAY_DEFORM_VALUE_FLOAT = 1,
    CLAY_DEFORM_VALUE_INT = 2,
    CLAY_DEFORM_VALUE_VEC2F = 3,
    CLAY_DEFORM_VALUE_VEC3F = 4,
    CLAY_DEFORM_VALUE_VEC4F = 5,
    CLAY_DEFORM_VALUE_TOKEN = 6
} ClayDeformationPrimvarValueType;

typedef enum ClayDeformationDirtyFlags {
    CLAY_DEFORM_DIRTY_NONE = 0u,
    CLAY_DEFORM_DIRTY_REST_POSITIONS = 1u << 0,
    CLAY_DEFORM_DIRTY_TOPOLOGY = 1u << 1,
    CLAY_DEFORM_DIRTY_WEIGHTS = 1u << 2,
    CLAY_DEFORM_DIRTY_POSE = 1u << 3,
    CLAY_DEFORM_DIRTY_TIME = 1u << 4,
    CLAY_DEFORM_DIRTY_NODE_PARAMETERS = 1u << 5,
    CLAY_DEFORM_DIRTY_BINDING = 1u << 6
} ClayDeformationDirtyFlags;

typedef struct ClayDeformerStreamRef {
    uint32_t stream; /* ClayDeformationStream */
    uint32_t space;  /* ClayDeformationSpace */
    const char* name;
} ClayDeformerStreamRef;

typedef struct ClayDeformerKernelBinding {
    uint32_t stream; /* ClayDeformationStream */
    const char* name;
    const char* shader_input_name; /* Optional; NULL -> empty */
    uint32_t descriptor_set;
    uint32_t descriptor_binding;
    uint32_t access; /* ClayDeformationBindingAccess */
} ClayDeformerKernelBinding;

typedef struct ClayDeformerResourceLayout {
    uint32_t stream;      /* ClayDeformationStream */
    const char* name;
    uint32_t cardinality; /* ClayDeformationResourceCardinality */
    uint64_t fixed_element_count;
    uint32_t element_stride_bytes;
    uint32_t requires_initial_payload;
    uint32_t refresh_class; /* ClayDeformationResourceRefreshClass */
} ClayDeformerResourceLayout;

typedef struct ClayDeformerPrimvarReq {
    const char* name;
    uint32_t domain;       /* ClayDeformationPrimvarDomain */
    uint32_t value_type;   /* ClayDeformationPrimvarValueType */
    uint32_t element_size;
    uint32_t required;
    uint32_t retargetable;
} ClayDeformerPrimvarReq;

typedef struct ClayDeformerKernelDesc {
    uint32_t struct_size;
    uint32_t adapter;                 /* ClayDeformationKernelAdapter */
    const char* shader_spv_path;      /* Absolute or package-relative .spv path */
    const char* entry_point;          /* e.g. "main" */
    uint32_t workgroup_size_x;
    uint32_t dispatch_cardinality;    /* ClayDeformationDispatchCardinality */
    const ClayDeformerKernelBinding* bindings;
    uint64_t binding_count;
} ClayDeformerKernelDesc;

typedef struct ClayDeformerKernelManifestDesc {
    uint32_t struct_size;
    const char* operation_id;         /* e.g. "clay.twist" */
    int32_t operation_version;
    const char* display_name;
    ClayDeformerKernelDesc kernel;
    const ClayDeformerStreamRef* inputs;
    uint64_t input_count;
    const ClayDeformerStreamRef* outputs;
    uint64_t output_count;
    const ClayDeformerPrimvarReq* required_primvars;
    uint64_t required_primvar_count;
    const ClayDeformerResourceLayout* resource_layouts;
    uint64_t resource_layout_count;
    const char* const* feature_flags;
    uint64_t feature_flag_count;
} ClayDeformerKernelManifestDesc;

typedef struct ClayDeformerPayloadQuery {
    uint32_t struct_size;
    uint64_t slot_byte_size;
    const uint8_t* node_parameter_data;
    uint64_t node_parameter_size;
    const char* mesh_prim_path;
} ClayDeformerPayloadQuery;

typedef struct ClayDeformerPayloadProviderDesc {
    uint32_t struct_size;
    const char* operation_id;
    int32_t operation_version;
    uint32_t stream; /* ClayDeformationStream */
    const char* name;
    void* user_data;
    int32_t (CLAY_EXT_CALL *build_payload)(
        void* user_data,
        const ClayDeformerPayloadQuery* query,
        ClayByteWriter* out_bytes,
        ClayErrorBuffer* out_error);
} ClayDeformerPayloadProviderDesc;

typedef struct ClayDeformerBoundsCompileQuery {
    uint32_t struct_size;
    void* host_ctx;
    uint64_t (CLAY_EXT_CALL *find_payload_index)(
        void* host_ctx,
        uint32_t stream,
        const char* name); /* Returns UINT64_MAX if missing */
} ClayDeformerBoundsCompileQuery;

typedef struct ClayDeformerPayloadSlice {
    const uint8_t* data;
    uint64_t size;
} ClayDeformerPayloadSlice;

typedef struct ClayDeformerBoundsCallbacks {
    uint32_t struct_size;
    void* user_data;
    void* (CLAY_EXT_CALL *compile)(
        void* user_data,
        const ClayDeformerBoundsCompileQuery* query);
    /** Returns 1 if out_bounds is finite/valid, 0 if unknown. */
    int32_t (CLAY_EXT_CALL *evaluate)(
        void* evaluator_instance,
        const ClayBBox3* input_bounds,
        const ClayDeformerPayloadSlice* payloads,
        uint64_t payload_count,
        ClayBBox3* out_bounds,
        uint64_t* out_work_items);
    void (CLAY_EXT_CALL *destroy)(void* evaluator_instance);
} ClayDeformerBoundsCallbacks;

typedef struct ClayDeformerParamReader {
    uint32_t struct_size;
    void* host_ctx;
    int32_t (CLAY_EXT_CALL *is_complete)(void* host_ctx);
    int32_t (CLAY_EXT_CALL *find_number)(void* host_ctx, const char* name, double* out_val);
    int32_t (CLAY_EXT_CALL *find_string)(void* host_ctx, const char* name, ClayStringView* out_str);
    int32_t (CLAY_EXT_CALL *find_bool)(void* host_ctx, const char* name, int32_t* out_val);
} ClayDeformerParamReader;

typedef struct ClayDeformerOperationSpec {
    uint32_t struct_size;
    const char* operation_id;
    int32_t operation_version;
    const char* display_name;
    const char* source_suffix;
    const char* source_display_name;
    const char* node_suffix;
    const ClayDeformerStreamRef* inputs;
    uint64_t input_count;
    const ClayDeformerStreamRef* outputs;
    uint64_t output_count;
    const ClayDeformerPrimvarReq* required_primvars;
    uint64_t required_primvar_count;
    const ClayDeformerKernelDesc* kernels;
    uint64_t kernel_count;
    const uint8_t* parameter_data;
    uint64_t parameter_data_size;
    uint32_t dirty_dependencies; /* Bitmask of ClayDeformationDirtyFlags */
    const ClayDeformerBoundsCallbacks* bounds_callbacks; /* Optional */
} ClayDeformerOperationSpec;

typedef struct ClayDeformerOperationSink {
    void* host_ctx;
    int32_t (CLAY_EXT_CALL *set_operation)(
        void* host_ctx,
        const ClayDeformerOperationSpec* spec,
        ClayErrorBuffer* out_error);
} ClayDeformerOperationSink;

typedef struct ClayDeformerOperationBuilderDesc {
    uint32_t struct_size;
    const char* type_id; /* Matches schema consumer type_id, e.g. "deform.twist" */
    void* user_data;
    int32_t (CLAY_EXT_CALL *build_operation)(
        void* user_data,
        const ClayDeformerParamReader* params,
        const ClayDeformerOperationSink* sink,
        ClayErrorBuffer* out_error);
} ClayDeformerOperationBuilderDesc;

typedef struct ClayDeformerApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_kernel)(
        ClayOwnerToken owner,
        const ClayDeformerKernelManifestDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *register_payload_provider)(
        ClayOwnerToken owner,
        const ClayDeformerPayloadProviderDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *register_operation_builder)(
        ClayOwnerToken owner,
        const ClayDeformerOperationBuilderDesc* desc,
        ClayErrorBuffer* out_error);
} ClayDeformerApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_DEFORMER_H */
