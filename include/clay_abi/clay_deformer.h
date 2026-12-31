/**
 * @file clay_abi/clay_deformer.h
 * @brief Canonical C11 ABI for stateful GPU/CPU deformer kernels, payload
 *        providers, bounds evaluators, arbitrary constraint-buffer dispatch,
 *        multi-prim collider DAG inputs, and multi-pass substep scheduling
 *        ("clay.deformer", Host ABI 1.0).
 *
 * Also defines clean, explicit-context optional host USD data provider sub-APIs
 * ("clay.deformer.skel_data" and "clay.deformer.blendshape_data") with zero
 * ambient thread-local state and zero UI/schema leakage.
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_DEFORMER_H
#define CLAY_ABI_CLAY_DEFORMER_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_DEFORMER                 "clay.deformer"
#define CLAY_IFACE_DEFORMER_SKEL_DATA       "clay.deformer.skel_data"
#define CLAY_IFACE_DEFORMER_BLENDSHAPE_DATA "clay.deformer.blendshape_data"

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
    CLAY_DEFORM_STREAM_COLLIDER_POINTS = 21,
    CLAY_DEFORM_STREAM_COLLIDER_NORMALS = 22,
    CLAY_DEFORM_STREAM_COLLIDER_TOPOLOGY = 23,
    CLAY_DEFORM_STREAM_CUSTOM = 24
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

/**
 * Dispatch cardinality for a deformer kernel pass, supporting standard mesh
 * domains as well as arbitrary constraint buffers and GPU indirect dispatch.
 */
typedef enum ClayDeformerDispatchMode {
    CLAY_DEFORM_DISPATCH_VERTEX_COUNT = 0,
    CLAY_DEFORM_DISPATCH_CORNER_COUNT = 1,
    CLAY_DEFORM_DISPATCH_VERTEX_AND_CORNER = 2,
    CLAY_DEFORM_DISPATCH_CUSTOM_WORK_ITEMS = 3,
    CLAY_DEFORM_DISPATCH_INDIRECT_BUFFER = 4
} ClayDeformerDispatchMode;

typedef enum ClayDeformationResourceCardinality {
    CLAY_DEFORM_CARDINALITY_VERTEX_COUNT = 0,
    CLAY_DEFORM_CARDINALITY_FACE_COUNT = 1,
    CLAY_DEFORM_CARDINALITY_FACE_VARYING_COUNT = 2,
    CLAY_DEFORM_CARDINALITY_JOINT_COUNT = 3,
    CLAY_DEFORM_CARDINALITY_JOINT_PALETTE_COUNT = 4,
    CLAY_DEFORM_CARDINALITY_BLENDSHAPE_TARGET_COUNT = 5,
    CLAY_DEFORM_CARDINALITY_BLENDSHAPE_SUBSHAPE_COUNT = 6,
    CLAY_DEFORM_CARDINALITY_BLENDSHAPE_DELTA_COUNT = 7,
    CLAY_DEFORM_CARDINALITY_FIXED_COUNT = 8,
    CLAY_DEFORM_CARDINALITY_CUSTOM_COUNT = 9
} ClayDeformationResourceCardinality;

typedef enum ClayDeformationResourceRefreshClass {
    CLAY_DEFORM_REFRESH_STATIC = 0,
    CLAY_DEFORM_REFRESH_DYNAMIC = 1,
    CLAY_DEFORM_REFRESH_POSE_ONLY = 2,
    CLAY_DEFORM_REFRESH_PERSISTENT_STATE = 3
} ClayDeformationResourceRefreshClass;

typedef enum ClayDeformationResourceShareScope {
    CLAY_DEFORM_SHARE_LOCAL = 0,
    CLAY_DEFORM_SHARE_SKELETON = 1
} ClayDeformationResourceShareScope;

typedef enum ClayDeformationUsdSource {
    CLAY_DEFORM_USD_SOURCE_SKEL_BINDING_API = 0,
    CLAY_DEFORM_USD_SOURCE_BLENDSHAPE = 1
} ClayDeformationUsdSource;

typedef enum ClayDeformationRefreshKind {
    CLAY_DEFORM_REFRESH_KIND_POSE_ONLY = 0,
    CLAY_DEFORM_REFRESH_KIND_DYNAMIC_INPUTS = 1,
    CLAY_DEFORM_REFRESH_KIND_FULL_GRAPH = 2
} ClayDeformationRefreshKind;

typedef enum ClayDeformationSourceType {
    CLAY_DEFORM_SOURCE_SCHEMA_DEFORMER = 0,
    CLAY_DEFORM_SOURCE_USD_SKEL_BINDING_API = 1,
    CLAY_DEFORM_SOURCE_USD_BLENDSHAPE = 2
} ClayDeformationSourceType;

typedef enum ClayDeformationRuntimePacketKind {
    CLAY_DEFORM_PACKET_CUSTOM = 0,
    CLAY_DEFORM_PACKET_USD_SKEL_SKINNING = 1,
    CLAY_DEFORM_PACKET_USD_BLENDSHAPE = 2
} ClayDeformationRuntimePacketKind;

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
    CLAY_DEFORM_DIRTY_BINDING = 1u << 6,
    CLAY_DEFORM_DIRTY_COLLIDERS = 1u << 7
} ClayDeformationDirtyFlags;

typedef enum ClayDeformerColliderFlags {
    CLAY_DEFORM_COLLIDER_POSITIONS = 1u << 0,
    CLAY_DEFORM_COLLIDER_NORMALS   = 1u << 1,
    CLAY_DEFORM_COLLIDER_TOPOLOGY  = 1u << 2,
    CLAY_DEFORM_COLLIDER_PREV_POS  = 1u << 3
} ClayDeformerColliderFlags;

typedef enum ClaySkeletonRevisionAspect {
    CLAY_SKEL_REV_STRUCTURE = 0,
    CLAY_SKEL_REV_BIND_POSE = 1,
    CLAY_SKEL_REV_REST_POSE = 2,
    CLAY_SKEL_REV_CURRENT_POSE = 3,
    CLAY_SKEL_REV_WORLD_POSE = 4,
    CLAY_SKEL_REV_POSE_SOURCE = 5
} ClaySkeletonRevisionAspect;

typedef enum ClaySkeletonPoseSourceKind {
    CLAY_SKEL_POSE_SOURCE_ANIMATION = 0,
    CLAY_SKEL_POSE_SOURCE_REST = 1,
    CLAY_SKEL_POSE_SOURCE_LIVE = 2
} ClaySkeletonPoseSourceKind;

typedef enum ClayDeformerBindingStatusLevel {
    CLAY_DEFORM_BINDING_DISABLED = 0,
    CLAY_DEFORM_BINDING_WARNING = 1,
    CLAY_DEFORM_BINDING_RUNNING = 2
} ClayDeformerBindingStatusLevel;

#define CLAY_BLENDSHAPE_QUERY_NONE      0u
#define CLAY_BLENDSHAPE_QUERY_SIGNATURE (1u << 0)
#define CLAY_BLENDSHAPE_QUERY_INSPECTOR (1u << 1)

/* ---- Core Deformer Descriptors ---- */

typedef struct ClayDeformerStreamRef {
    uint32_t struct_size;
    uint32_t stream; /* ClayDeformationStream */
    uint32_t space;  /* ClayDeformationSpace */
    const char* name;
} ClayDeformerStreamRef;

typedef struct ClayDeformerKernelBinding {
    uint32_t struct_size;
    uint32_t stream; /* ClayDeformationStream */
    const char* name;
    const char* shader_input_name; /* Optional; NULL -> empty */
    uint32_t descriptor_set;
    uint32_t descriptor_binding;
    uint32_t access; /* ClayDeformationBindingAccess */
} ClayDeformerKernelBinding;

typedef struct ClayDeformerResourceLayout {
    uint32_t struct_size;
    uint32_t stream;       /* ClayDeformationStream */
    const char* name;
    uint32_t cardinality;  /* ClayDeformationResourceCardinality */
    uint32_t element_stride_bytes;
    uint64_t fixed_element_count;
    ClayBool requires_initial_payload;
    ClayBool transient;
    ClayBool readable;
    uint8_t reserved0;
    uint32_t refresh_class; /* ClayDeformationResourceRefreshClass */
    uint32_t share_scope;   /* ClayDeformationResourceShareScope */
} ClayDeformerResourceLayout;

typedef struct ClayDeformerPrimvarReq {
    uint32_t struct_size;
    const char* name;
    uint32_t domain;       /* Canonical ClayPrimvarDomain */
    uint32_t value_type;   /* ClayDeformationPrimvarValueType */
    uint32_t element_size;
    ClayBool required;
    ClayBool retargetable;
    uint8_t reserved0[2];
} ClayDeformerPrimvarReq;

/** Declares an animated scene collider prim as a DAG input to a deformer. */
typedef struct ClayDeformerColliderInput {
    uint32_t struct_size;
    const char* collider_prim_path;
    const char* stream_prefix; /* e.g. "collider0" */
    uint32_t flags;            /* Bitmask of ClayDeformerColliderFlags */
    uint32_t space;            /* ClayDeformationSpace */
} ClayDeformerColliderInput;

/** Per-substep / per-pass timing & index context passed to stateful & CPU deformers. */
typedef struct ClayDeformerStepInfo {
    uint32_t struct_size;
    ClayBool is_reset;
    uint8_t reserved0[3];
    double time_code;
    double frame_dt_seconds;
    double substep_dt_seconds;
    uint32_t substep_count;
    uint32_t substep_index;
    uint32_t pass_count;
    uint32_t pass_index;
} ClayDeformerStepInfo;

/** Read/write view of a single bound stream buffer during CPU deformer evaluation. */
typedef struct ClayDeformerCpuBufferView {
    uint32_t struct_size;
    uint32_t stream; /* ClayDeformationStream */
    uint32_t access; /* ClayDeformationBindingAccess */
    uint32_t reserved0;
    const char* name;
    uint8_t* data;
    uint64_t byte_size;
} ClayDeformerCpuBufferView;

/** Per-dispatch mesh & parameter view passed to CLAY_DEFORM_ADAPTER_CPU_REFERENCE kernels. */
typedef struct ClayDeformerCpuEvalView {
    uint32_t struct_size;
    uint32_t vertex_count;
    uint32_t corner_count;
    uint32_t bound_buffer_count;
    const char* prim_path;
    const char* consumer_path;
    const float* in_points_vec4;       /* vertex_count * 4 floats (x,y,z,1) */
    const float* rest_points_vec4;     /* Optional; vertex_count * 4 floats */
    float* out_points_vec4;            /* vertex_count * 4 floats (pre-copied from in_points_vec4) */
    const float* in_normals_vec4;      /* Optional; corner_count * 4 floats */
    float* out_normals_vec4;           /* Optional; corner_count * 4 floats */
    const float* in_tangents_vec4;     /* Optional; corner_count * 4 floats */
    float* out_tangents_vec4;          /* Optional; corner_count * 4 floats */
    const uint32_t* topology_corners;  /* Optional; corner_count uint32 vertex indices */
    const float* weights;              /* Optional; vertex_count floats */
    const uint8_t* parameter_bytes;
    uint64_t parameter_byte_size;
    const uint8_t* push_constant_data;
    uint32_t push_constant_size;
    ClayBool wrote_normals;            /* Set CLAY_TRUE if callback wrote out_normals_vec4 */
    ClayBool wrote_tangents;           /* Set CLAY_TRUE if callback wrote out_tangents_vec4 */
    uint8_t reserved0[2];
    ClayDeformerStepInfo step;
    const ClayDeformerCpuBufferView* bound_buffers;
} ClayDeformerCpuEvalView;

typedef ClayStatus (CLAY_EXT_CALL *ClayDeformerCpuEvalFn)(
    void* user_data,
    ClayDeformerCpuEvalView* eval_view,
    ClayErrorBuffer* out_error);

typedef struct ClayDeformerKernelDesc {
    uint32_t struct_size;
    uint32_t adapter;                  /* ClayDeformationKernelAdapter */
    const char* shader_spv_path;       /* Absolute, shadow, or package-relative .spv path */
    const char* entry_point;           /* e.g. "main" */
    uint32_t workgroup_size_x;
    uint32_t workgroup_size_y;
    uint32_t workgroup_size_z;
    uint32_t dispatch_mode;            /* ClayDeformerDispatchMode */
    uint64_t custom_work_item_count;   /* Used when dispatch_mode == CUSTOM_WORK_ITEMS */
    const char* indirect_buffer_stream;/* Used when dispatch_mode == INDIRECT_BUFFER */
    uint64_t indirect_buffer_offset_bytes;
    ClayBool allow_in_place;
    ClayBool prepend_counts_to_push_constants; /* Writes [vertexCount, cornerCount] at bytes 0..8 */
    ClayBool run_per_substep;          /* CLAY_TRUE runs this pass inside every substep loop */
    uint8_t reserved0;
    uint32_t push_constant_size;       /* 0 = canonical 8B counts; 8..128 custom block */
    const uint8_t* push_constant_data; /* Optional initial bytes (length == push_constant_size) */
    const ClayDeformerKernelBinding* bindings;
    uint64_t binding_count;
    const char* inline_glsl_utf8;      /* Optional inline GLSL compute source (supports #include "clay_deformer.glsl") */
    const uint32_t* inline_spirv_words;/* Optional precompiled SPIR-V words */
    uint64_t inline_spirv_word_count;
    void* cpu_user_data;               /* Opaque context passed to cpu_eval / cpu_destroy */
    ClayDeformerCpuEvalFn cpu_eval;    /* Used when adapter == CLAY_DEFORM_ADAPTER_CPU_REFERENCE */
    /** Optional cleanup invoked when the host destroys this kernel instance. */
    void (CLAY_EXT_CALL *cpu_destroy)(void* user_data);
} ClayDeformerKernelDesc;

typedef struct ClayDeformerKernelManifestDesc {
    uint32_t struct_size;
    const char* operation_id;
    int32_t operation_version;
    ClayBool allow_missing_shader_path;
    uint8_t reserved0[3];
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

typedef struct ClayDeformerSharedBufferView {
    uint32_t struct_size;
    const uint8_t* data;            /* Immutable host memory (or NULL if gpu_buffer is used) */
    uint64_t byte_size;
    uint64_t identity;              /* Non-zero logical identity */
    uint64_t generation;            /* Non-zero content generation */
    void* lease_user_data;          /* Optional retention token passed to release_lease */
    void (CLAY_EXT_CALL *release_lease)(void* lease_user_data);
    ClayGpuBufferHandle gpu_buffer; /* Optional zero-copy GPU buffer handle (0 if host memory) */
} ClayDeformerSharedBufferView;

typedef struct ClayDeformerPayloadQuery {
    uint32_t struct_size;
    uint32_t slot_element_stride_bytes;
    uint64_t slot_byte_size;
    uint64_t slot_element_count;
    uint32_t refresh_kind;       /* ClayDeformationRefreshKind */
    ClayBool has_blendshape_normal_offsets;
    ClayBool has_packet;
    uint8_t reserved0[2];
    uint64_t refresh_serial;
    const uint8_t* node_parameter_data;
    uint64_t node_parameter_size;
    const char* mesh_prim_path;
    const char* consumer_path;
    const char* skeleton_path;
    int32_t influence_count;
    int32_t joint_count;
    int32_t blendshape_target_count;
    int32_t blendshape_subshape_count;
    uint64_t vertex_count;
    uint64_t face_varying_count;
    uint64_t blendshape_delta_count;
    void* cache_instance;        /* Instance returned by create_cache, or NULL */
    const void* host_eval_ctx;   /* Explicit opaque host evaluation context (zero TLS) */
} ClayDeformerPayloadQuery;

typedef struct ClayDeformerDependencyStampSink {
    uint32_t struct_size;
    void* host_ctx;
    void (CLAY_EXT_CALL *add_supplemental)(void* host_ctx, uint64_t value);
    void (CLAY_EXT_CALL *add_mesh_topology_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_mesh_positions_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_mesh_attributes_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_mesh_world_transform_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_mesh_skinning_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_mesh_authored_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_skeleton_pose_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_skeleton_aspect_rev)(void* host_ctx, uint32_t skeleton_aspect);
    void (CLAY_EXT_CALL *add_blendshape_weights_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_time_rev)(void* host_ctx);
    void (CLAY_EXT_CALL *add_collider_rev)(void* host_ctx, const char* collider_prim_path);
} ClayDeformerDependencyStampSink;

typedef struct ClayDeformerPayloadProviderDesc {
    uint32_t struct_size;
    const char* operation_id;    /* Optional wildcard if NULL or "" */
    int32_t operation_version;
    ClayBool adapter_specific;
    ClayBool requires_source_snapshot;
    uint8_t reserved0[2];
    uint32_t adapter;            /* ClayDeformationKernelAdapter */
    uint32_t stream;             /* ClayDeformationStream */
    const char* name;
    const char* cache_scope_id;  /* Optional shared cache scope key */
    void* user_data;

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *build_payload)(
        void* user_data,
        const ClayDeformerPayloadQuery* query,
        ClayByteWriter* out_bytes,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *build_shared_buffer)(
        void* user_data,
        const ClayDeformerPayloadQuery* query,
        ClayDeformerSharedBufferView* out_buffer,
        ClayErrorBuffer* out_error);

    /** Returns CLAY_TRUE if a valid dependency stamp was populated. */
    CLAY_THREAD_EVAL_WORKER
    ClayBool (CLAY_EXT_CALL *build_dependency_stamp)(
        void* user_data,
        const ClayDeformerPayloadQuery* query,
        const ClayDeformerDependencyStampSink* sink);

    void* (CLAY_EXT_CALL *create_cache)(void* user_data);
    void  (CLAY_EXT_CALL *destroy_cache)(void* user_data, void* cache_instance);
} ClayDeformerPayloadProviderDesc;

typedef struct ClayDeformerPayloadSlice {
    const uint8_t* data;
    uint64_t size;
} ClayDeformerPayloadSlice;

typedef struct ClayDeformerBoundsCompileQuery {
    uint32_t struct_size;
    ClayBool source_input;       /* CLAY_TRUE if input points are source/rest positions */
    uint8_t reserved0[3];
    void* host_ctx;
    /** Borrowed float3 rest vertex positions (3 * source_vertex_count floats). */
    const float* source_positions;
    uint64_t source_vertex_count;
    /** Borrowed read-only byte slices of all static/initial payloads at compile time. */
    const ClayDeformerPayloadSlice* payloads;
    uint64_t payload_count;

    uint64_t (CLAY_EXT_CALL *find_payload_index)(
        void* host_ctx,
        uint32_t stream,
        const char* name);       /* Returns CLAY_INVALID_INDEX64 if missing */
    void (CLAY_EXT_CALL *add_static_work)(
        void* host_ctx,
        uint64_t work_items);
} ClayDeformerBoundsCompileQuery;

typedef struct ClayDeformerBoundsCallbacks {
    uint32_t struct_size;
    void* user_data;
    void* (CLAY_EXT_CALL *compile)(
        void* user_data,
        const ClayDeformerBoundsCompileQuery* query);
    /** Returns CLAY_TRUE if out_bounds is finite/valid, CLAY_FALSE if unknown. */
    ClayBool (CLAY_EXT_CALL *evaluate)(
        void* evaluator_instance,
        const ClayBBox3* input_bounds,
        const ClayDeformerPayloadSlice* payloads,
        uint64_t payload_count,
        ClayBBox3* out_bounds,
        uint64_t* out_work_items);
    void (CLAY_EXT_CALL *destroy)(void* evaluator_instance);
    /** Optional cleanup invoked when the host destroys this operation's bounds factory. */
    void (CLAY_EXT_CALL *destroy_factory)(void* user_data);
} ClayDeformerBoundsCallbacks;

typedef struct ClayDeformerStatefulCallbacks {
    uint32_t struct_size;
    uint32_t substep_count;      /* Default 1 */
    void* user_data;
    void (CLAY_EXT_CALL *on_reset_state)(
        void* user_data,
        const char* prim_path,
        const char* consumer_path);
    void (CLAY_EXT_CALL *on_timeline_step)(
        void* user_data,
        const ClayDeformerStepInfo* step,
        uint8_t* in_out_push_constants,
        uint32_t push_constant_size);
    /** Optional cleanup invoked when the host destroys this operation instance. */
    void (CLAY_EXT_CALL *on_destroy)(void* user_data);
} ClayDeformerStatefulCallbacks;

typedef ClayStatus (CLAY_EXT_CALL *ClayDeformerStringListVisitorFn)(
    void* user_data,
    const char* const* strings,
    uint32_t count);

typedef struct ClayDeformerParamReader {
    uint32_t struct_size;
    void* host_ctx;
    ClayBool (CLAY_EXT_CALL *is_complete)(void* host_ctx);
    ClayBool (CLAY_EXT_CALL *find_number)(void* host_ctx, const char* name, double* out_val);
    ClayBool (CLAY_EXT_CALL *find_string)(void* host_ctx, const char* name, ClayStringView* out_str);
    ClayBool (CLAY_EXT_CALL *find_bool)(void* host_ctx, const char* name, ClayBool* out_val);
    ClayBool (CLAY_EXT_CALL *find_vec3)(void* host_ctx, const char* name, ClayVec3* out_val);
    ClayBool (CLAY_EXT_CALL *find_relationship_targets)(
        void* host_ctx,
        const char* name,
        void* user_data,
        ClayDeformerStringListVisitorFn visitor);
} ClayDeformerParamReader;

typedef struct ClayDeformerBuildContext {
    uint32_t struct_size;
    int32_t stack_index;
    const char* host_prim_path;
    const char* consumer_path;
    uint64_t host_revision;
    uint64_t parameter_revision;
    const void* host_eval_ctx;   /* Explicit opaque host build context (zero TLS) */
} ClayDeformerBuildContext;

typedef struct ClayDeformerOperationSpec {
    uint32_t struct_size;
    int32_t operation_version;
    const char* operation_id;
    const char* display_name;
    uint32_t source_type;         /* ClayDeformationSourceType */
    uint32_t runtime_packet_kind; /* ClayDeformationRuntimePacketKind */
    const char* source_suffix;
    const char* source_display_name;
    const char* node_suffix;
    const ClayDeformerStreamRef* inputs;
    uint64_t input_count;
    const ClayDeformerStreamRef* outputs;
    uint64_t output_count;
    const ClayDeformerPrimvarReq* required_primvars;
    uint64_t required_primvar_count;
    const ClayDeformerColliderInput* collider_inputs;
    uint64_t collider_input_count;
    /** Ordered pass list evaluated sequentially (and across substeps when run_per_substep is set). */
    const ClayDeformerKernelDesc* kernels;
    uint64_t kernel_count;
    const uint8_t* parameter_data;
    uint64_t parameter_data_size;
    uint32_t dirty_dependencies;  /* Bitmask of ClayDeformationDirtyFlags */
    uint32_t reserved0;
    uint64_t content_signature;   /* Optional structural content signature */
    const ClayDeformerBoundsCallbacks* bounds_callbacks;     /* Optional */
    const ClayDeformerStatefulCallbacks* stateful_callbacks; /* Optional */
} ClayDeformerOperationSpec;

typedef struct ClayDeformerOperationSink {
    uint32_t struct_size;
    void* host_ctx;
    ClayStatus (CLAY_EXT_CALL *set_operation)(
        void* host_ctx,
        const ClayDeformerOperationSpec* spec,
        ClayErrorBuffer* out_error);
} ClayDeformerOperationSink;

typedef struct ClayDeformerOperationBuilderDesc {
    uint32_t struct_size;
    const char* type_id;
    void* user_data;
    ClayStatus (CLAY_EXT_CALL *build_operation)(
        void* user_data,
        const ClayDeformerParamReader* params,
        const ClayDeformerBuildContext* build_ctx,
        const ClayDeformerOperationSink* sink,
        ClayErrorBuffer* out_error);
} ClayDeformerOperationBuilderDesc;

typedef struct ClayDeformerUsdOperationBuilderDesc {
    uint32_t struct_size;
    uint32_t usd_source; /* ClayDeformationUsdSource */
    void* user_data;
    ClayStatus (CLAY_EXT_CALL *build_operation)(
        void* user_data,
        const ClayDeformerBuildContext* build_ctx,
        const ClayDeformerOperationSink* sink,
        ClayErrorBuffer* out_error);
} ClayDeformerUsdOperationBuilderDesc;

/**
 * Core Host ABI 1.0 deformer registration & runtime table ("clay.deformer").
 * Strictly free of UsdSkel, Blendshape, UI inspector, and duplicate schema hacks.
 */
CLAY_THREAD_MAIN_ONLY
typedef struct ClayDeformerApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_kernel)(
        ClayOwnerToken owner,
        const ClayDeformerKernelManifestDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_kernel)(
        ClayOwnerToken owner,
        const char* operation_id,
        int32_t operation_version,
        uint32_t adapter);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_payload_provider)(
        ClayOwnerToken owner,
        const ClayDeformerPayloadProviderDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_payload_provider)(
        ClayOwnerToken owner,
        const char* operation_id,
        int32_t operation_version,
        ClayBool adapter_specific,
        uint32_t adapter,
        uint32_t stream,
        const char* name);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_operation_builder)(
        ClayOwnerToken owner,
        const ClayDeformerOperationBuilderDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_operation_builder)(
        ClayOwnerToken owner,
        const char* type_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_usd_operation_builder)(
        ClayOwnerToken owner,
        const ClayDeformerUsdOperationBuilderDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_usd_operation_builder)(
        ClayOwnerToken owner,
        uint32_t usd_source);

    /** Signals persistent-state deformer buffers to reset (NULL = all prims). */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *request_persistent_state_reset)(
        ClayOwnerToken owner,
        const char* prim_path_or_null);

    /** Declares or updates multi-prim collider DAG inputs for a live deformer instance. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *declare_collider_inputs)(
        ClayOwnerToken owner,
        const char* host_prim_path,
        const char* consumer_path,
        const ClayDeformerColliderInput* colliders,
        uint64_t collider_count,
        ClayErrorBuffer* out_error);
} ClayDeformerApi;

/* ========================================================================= */
/* Explicit-Context Optional Host USD Skin Data Provider                     */
/* ("clay.deformer.skel_data" — zero ambient TLS!)                           */
/* ========================================================================= */

typedef struct ClaySkelDataQuery {
    uint32_t struct_size;
    ClayCommandContext* cmd_ctx;    /* Optional active command context */
    const void* host_eval_ctx;      /* Explicit build_ctx->host_eval_ctx or query->host_eval_ctx */
    const char* host_prim_path;     /* Explicit mesh prim path */
} ClaySkelDataQuery;

/** Borrowed view delivered via ClaySkelSkinInfoVisitorFn (zero fixed-buffer bloat). */
typedef struct ClayUsdSkelSkinInfo {
    uint32_t struct_size;
    ClayBool prim_exists;
    ClayBool is_mesh;
    ClayBool execution_enabled;
    ClayBool has_skin_layer_stack;
    ClayBool skin_enabled;
    ClayBool has_skel_binding_api;
    ClayBool skeleton_exists;
    ClayBool skeleton_is_usd_skel;
    ClayBool has_joint_indices;
    ClayBool has_joint_weights;
    ClayBool has_geom_bind_transform;
    ClayBool shared_skel_root;
    int32_t joint_indices_element_size;
    int32_t joint_weights_element_size;
    uint32_t status_level;          /* ClayDeformerBindingStatusLevel */
    uint32_t reserved0;
    uint64_t vertex_count;
    uint64_t geom_bind_signature;
    ClayMat4 geom_bind_transform;
    const char* skeleton_path;
    const char* mesh_skel_root_path;
    const char* skeleton_skel_root_path;
    const char* joint_weights_attr_path;
    const char* skinning_method;
    const char* status_message;
    const int32_t* locked_joint_indices;
    uint32_t locked_joint_count;
} ClayUsdSkelSkinInfo;

typedef ClayStatus (CLAY_EXT_CALL *ClaySkelSkinInfoVisitorFn)(
    void* user_data,
    const ClayUsdSkelSkinInfo* info);

typedef struct ClaySkelPoseMeta {
    uint32_t struct_size;
    ClayBool valid;
    uint8_t reserved0[3];
    uint32_t pose_source_kind;      /* ClaySkeletonPoseSourceKind */
    uint64_t identity;
    uint64_t structure_revision;
    uint64_t bind_revision;
    uint64_t pose_revision;
    uint64_t generation;
    uint64_t joint_count;
} ClaySkelPoseMeta;

typedef struct ClaySkelPacketInfo {
    uint32_t struct_size;
    ClayBool has_packet;
    uint8_t reserved0[3];
    int32_t influence_count;
    int32_t resolved_influence_count;
    uint32_t primvar_count;
    int32_t joint_indices_element_size; /* -1 if absent */
    int32_t joint_weights_element_size; /* -1 if absent */
    uint32_t joint_palette_count;
} ClaySkelPacketInfo;

CLAY_THREAD_EVAL_WORKER
typedef struct ClayDeformerSkelDataApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *query_skin_info)(
        const ClaySkelDataQuery* query,
        void* user_data,
        ClaySkelSkinInfoVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_skin_skeleton)(
        ClayCommandContext* cmd_ctx,
        const char* host_prim_path,
        const char* skeleton_path_or_null,
        ClayBool* out_changed,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *acquire_skin_pose_buffer)(
        const ClaySkelDataQuery* query,
        ClayDeformerSharedBufferView* out_buffer,
        ClaySkelPoseMeta* out_meta_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *query_skin_pose_meta)(
        const ClaySkelDataQuery* query,
        ClaySkelPoseMeta* out_meta);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *query_skin_mesh_from_skeleton)(
        const ClaySkelDataQuery* query,
        ClayMat4* out_matrix_or_null,
        uint64_t* out_stamp_supplemental_or_null,
        ClayBool* out_has_supplemental_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *query_skin_packet)(
        const ClaySkelDataQuery* query,
        ClaySkelPacketInfo* out_info,
        int32_t* out_joint_palette_or_null,
        uint32_t palette_capacity);
} ClayDeformerSkelDataApi;

/* ========================================================================= */
/* Explicit-Context Optional Host USD Blendshape Data Provider               */
/* ("clay.deformer.blendshape_data" — zero ambient TLS!)                     */
/* ========================================================================= */

typedef struct ClayBlendshapeDataQuery {
    uint32_t struct_size;
    uint32_t query_flags;           /* CLAY_BLENDSHAPE_QUERY_* */
    ClayCommandContext* cmd_ctx;    /* Optional active command context */
    const void* host_eval_ctx;      /* Explicit build_ctx->host_eval_ctx or query->host_eval_ctx */
    const char* host_prim_path;     /* Explicit mesh prim path */
} ClayBlendshapeDataQuery;

/** Borrowed view delivered via ClayBlendshapeInfoVisitorFn (zero fixed-buffer bloat). */
typedef struct ClayUsdBlendshapeInfo {
    uint32_t struct_size;
    ClayBool prim_exists;
    ClayBool is_mesh;
    ClayBool has_targets;
    ClayBool valid_counts;
    ClayBool time_dependent;
    ClayBool follows_skeleton;
    ClayBool applied_take;
    ClayBool writable;
    ClayBool active_clip;
    ClayBool composed_playback;
    ClayBool can_bind;
    ClayBool can_key;
    uint32_t name_count;
    uint32_t target_path_count;
    uint32_t status_level;          /* ClayDeformerBindingStatusLevel */
    uint32_t evaluated_weight_count;
    uint64_t target_content_signature;
    const char* targets_rel_path;
    const char* skeleton_path;
    const char* skeleton_name;
    const char* animation_path;
    const char* animation_name;
    const char* status_message;
    const char* const* blendshape_names;
    const float* evaluated_weights;
} ClayUsdBlendshapeInfo;

typedef ClayStatus (CLAY_EXT_CALL *ClayBlendshapeInfoVisitorFn)(
    void* user_data,
    const ClayUsdBlendshapeInfo* info);

CLAY_THREAD_EVAL_WORKER
typedef struct ClayDeformerBlendshapeDataApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *query_blendshape_info)(
        const ClayBlendshapeDataQuery* query,
        void* user_data,
        ClayBlendshapeInfoVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *pack_blendshape_deltas)(
        const ClayBlendshapeDataQuery* query,
        uint64_t vertex_count,
        ClayByteWriter* out_ranges_u32x2,
        ClayByteWriter* out_point_deltas_f32x4,
        ClayByteWriter* out_normal_deltas_f32x4,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *query_target_cache_key)(
        const ClayBlendshapeDataQuery* query,
        uint64_t* out_authored_revision,
        uint64_t* out_target_signature);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *stamp_targets)(
        const ClayBlendshapeDataQuery* query,
        const ClayDeformerDependencyStampSink* sink);

    CLAY_THREAD_SAFE
    void* (CLAY_EXT_CALL *create_weight_cache)(void);

    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *destroy_weight_cache)(void* cache);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *evaluate_weights)(
        const ClayBlendshapeDataQuery* query,
        void* cache,
        ClayByteWriter* out_weights_f32,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *stamp_weights)(
        const ClayBlendshapeDataQuery* query,
        void* cache,
        const ClayDeformerDependencyStampSink* sink);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *edit_clip)(
        const char* clip_path,
        const char* skeleton_path);
} ClayDeformerBlendshapeDataApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_DEFORMER_H */
