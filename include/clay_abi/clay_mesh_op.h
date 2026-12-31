/**
 * @file clay_abi/clay_mesh_op.h
 * @brief Canonical C11 ABI for async procedural mesh stack operators with
 *        primvar and revision dependencies ("clay.mesh_op", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_MESH_OP_H
#define CLAY_ABI_CLAY_MESH_OP_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_MESH_OP "clay.mesh_op"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayMeshOpPrimvarValueType {
    CLAY_MESH_OP_PRIMVAR_FLOAT = 0,
    CLAY_MESH_OP_PRIMVAR_INT = 1
} ClayMeshOpPrimvarValueType;

/** Borrowed zero-copy indexed polygon mesh view for MeshOp read callbacks. */
typedef struct ClayMeshOpMeshView {
    uint32_t struct_size;
    uint32_t reserved0;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
} ClayMeshOpMeshView;

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshOpMeshVisitorFn)(
    void* user_data,
    const ClayMeshOpMeshView* mesh);

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshOpStringListVisitorFn)(
    void* user_data,
    const char* const* items,
    uint64_t count);

/** Read-only access to the immutable operator parameter snapshot. */
typedef struct ClayMeshOpParamReader {
    uint32_t struct_size;
    uint32_t reserved0;
    const void* handle;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_string)(
        const void* handle,
        const char* name,
        const char* fallback,
        ClayByteWriter* out_utf8);

    CLAY_THREAD_MAIN_ONLY
    double (CLAY_EXT_CALL *read_number)(
        const void* handle,
        const char* name,
        double fallback);

    CLAY_THREAD_MAIN_ONLY
    int64_t (CLAY_EXT_CALL *read_int)(
        const void* handle,
        const char* name,
        int64_t fallback);

    CLAY_THREAD_MAIN_ONLY
    ClayBool (CLAY_EXT_CALL *read_bool)(
        const void* handle,
        const char* name,
        ClayBool fallback);

    /** Zero-copy typed variant read (scalars & arrays). */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_variant)(
        const void* handle,
        const char* name,
        void* user_data,
        ClayVariantVisitorFn visitor);

    /** Reads ordered target prim paths of a USD relationship on the operator. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_relationship_targets)(
        const void* handle,
        const char* rel_name,
        void* user_data,
        ClayMeshOpStringListVisitorFn visitor);

    /** Returns a stable 64-bit hash of the immutable parameter snapshot for cache keys. */
    CLAY_THREAD_SAFE
    uint64_t (CLAY_EXT_CALL *get_value_signature)(const void* handle);
} ClayMeshOpParamReader;

/** Main-thread preparation context passed to prepare_task and collect_dependencies. */
typedef struct ClayMeshOpBuildContext {
    uint32_t struct_size;
    ClayBool has_time_code;
    uint8_t reserved0[3];
    const void* host_context;
    const char* host_prim_path;
    const char* consumer_path;
    double meters_per_unit;
    double time_seconds;
    ClayMeshOpParamReader params;

    /** Reads another scene mesh's authored source geometry during preparation. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_scene_mesh)(
        const void* host_context,
        const char* prim_path,
        void* user_data,
        ClayMeshOpMeshVisitorFn visitor);

    /** Reads another scene mesh's post-modifier-stack evaluated geometry. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_evaluated_scene_mesh)(
        const void* host_context,
        const char* prim_path,
        void* user_data,
        ClayMeshOpMeshVisitorFn visitor);

    /** Reads any scene prim's world transform matrix during preparation. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_world_transform)(
        const void* host_context,
        const char* prim_path,
        ClayMat4* out_matrix);

    /** Returns the host mesh's active UV set slot index (0 if unavailable). */
    CLAY_THREAD_MAIN_ONLY
    int32_t (CLAY_EXT_CALL *get_host_active_uv_set_index)(const void* host_context);
} ClayMeshOpBuildContext;

/** Sink for registering upstream transform, geometry, primvar, and revision deps. */
typedef struct ClayMeshOpDependencySink {
    uint32_t struct_size;
    uint32_t reserved0;
    void* handle;

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *add_world_transform_dep)(
        void* handle,
        const char* prim_path);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *add_mesh_geometry_dep)(
        void* handle,
        const char* prim_path);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *add_primvar_dep)(
        void* handle,
        const char* prim_path,
        const char* primvar_name);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *add_revision_dep)(
        void* handle,
        const char* dep_key,
        uint64_t revision);
} ClayMeshOpDependencySink;

typedef struct ClayMeshOpUvSetInput {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* name;            /* e.g. "st" or "UVMap" */
    const ClayVec2* values;
    uint64_t value_count;
    const int32_t* loop_indices; /* Parallel to face_vertex_indices, or NULL for 1:1 */
    uint64_t loop_index_count;
} ClayMeshOpUvSetInput;

typedef struct ClayMeshOpPrimvarInput {
    uint32_t struct_size;
    uint32_t domain;          /* ClayPrimvarDomain */
    uint32_t value_type;      /* ClayMeshOpPrimvarValueType */
    uint32_t component_count; /* e.g. 1 scalar, 3 vec3, 4 rgba */
    const char* name;
    const void* values;       /* Contiguous float or int32_t buffer */
    uint64_t element_count;   /* Number of domain elements */
} ClayMeshOpPrimvarInput;

typedef struct ClayMeshOpRichMeshInput {
    uint32_t struct_size;
    ClayBool colors_are_face_varying;
    uint8_t reserved0[3];
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const ClayVec3* corner_normals; /* Optional (length == index_count) */
    uint64_t corner_normal_count;
    const ClayVec4* colors;         /* Optional RGBA vertex or face-varying colors */
    uint64_t color_count;
    const ClayMeshOpUvSetInput* uv_sets;
    uint64_t uv_set_count;
    const ClayMeshOpPrimvarInput* primvars;
    uint64_t primvar_count;
} ClayMeshOpRichMeshInput;

typedef struct ClayMeshOpUvSetView {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* name;
    const ClayVec2* values;
    uint64_t value_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const int32_t* loop_indices;
    uint64_t loop_index_count;
} ClayMeshOpUvSetView;

typedef ClayStatus (CLAY_EXT_CALL *ClayMeshOpUvSetVisitorFn)(
    void* user_data,
    const ClayMeshOpUvSetView* uv_set);

typedef struct ClayMeshOpWeightedSource {
    int32_t source_index;
    float weight;
} ClayMeshOpWeightedSource;

typedef struct ClayMeshOpCorrespondenceMesh {
    uint32_t struct_size;
    ClayBool reset_attributes;
    ClayBool update_normals;
    ClayBool recalculate_smooth_normals;
    uint8_t reserved0;
    float smooth_normal_angle_degrees; /* <= 0 defaults to 180.0f */
    uint32_t reserved1;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const uint32_t* vertex_source_offsets; /* length vertex_count + 1, or NULL */
    const ClayMeshOpWeightedSource* vertex_sources;
    const int32_t* face_sources;           /* length face_count, or NULL */
    const int32_t* corner_sources;         /* length index_count, or NULL (-1 == none) */
    const ClayMat4* face_transforms;       /* length face_count, or NULL */
    const ClayMat4* vertex_transforms;     /* length vertex_count, or NULL */
} ClayMeshOpCorrespondenceMesh;

/** Worker-safe read/write mesh I/O table passed to execute_task. */
typedef struct ClayMeshOpTaskIo {
    uint32_t struct_size;
    uint32_t reserved0;
    void* handle;

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *read_input_mesh)(
        void* handle,
        void* user_data,
        ClayMeshOpMeshVisitorFn visitor);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *set_output_mesh)(
        void* handle,
        const ClayVec3* positions,
        uint64_t vertex_count,
        const uint32_t* face_vertex_counts,
        uint64_t face_count,
        const uint32_t* face_vertex_indices,
        uint64_t index_count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *set_output_mesh_rich)(
        void* handle,
        const ClayMeshOpRichMeshInput* rich_mesh,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_EVAL_WORKER
    void (CLAY_EXT_CALL *clear_output_mesh)(void* handle);

    CLAY_THREAD_EVAL_WORKER
    ClayBool (CLAY_EXT_CALL *is_cancelled)(void* handle);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *read_input_uv_set)(
        void* handle,
        int32_t active_uv_set_index,
        void* user_data,
        ClayMeshOpUvSetVisitorFn visitor);

    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *set_output_mesh_with_correspondence)(
        void* handle,
        const ClayMeshOpCorrespondenceMesh* mesh,
        ClayErrorBuffer* out_error);
} ClayMeshOpTaskIo;

typedef struct ClayMeshOpDesc {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* type_id;           /* e.g. "clay.mesh.subdivide_smooth" */
    const char* schema_identifier; /* Optional USD applied API schema */
    const char* display_name;
    const char* category;
    const char* enabled_property;
    void* user_data;

    /** Main-thread task preparation: pack parameters & scene data into `out_task_data`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *prepare_task)(
        void* user_data,
        const ClayMeshOpBuildContext* build_ctx,
        void** out_task_data,
        ClayErrorBuffer* out_error);

    /** Worker-thread execution: must not touch scene globals or USD. */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *execute_task)(
        void* user_data,
        const void* task_data,
        ClayMeshOpTaskIo* io,
        ClayErrorBuffer* out_error);

    /** Destroys payload returned by `prepare_task`. */
    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *destroy_task)(
        void* user_data,
        void* task_data);

    /** Optional dependency collector for referenced scene prims/primvars/revisions. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *collect_dependencies)(
        void* user_data,
        const ClayMeshOpBuildContext* build_ctx,
        ClayMeshOpDependencySink* dep_sink);

    /** Optional hook invoked when applying the operator's USD schema to a prim. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *on_apply)(
        void* user_data,
        ClayCommandContext* ctx,
        const char* host_prim_path,
        const char* instance_name,
        ClayErrorBuffer* out_error);
} ClayMeshOpDesc;

/**
 * Canonical procedural mesh operator API ("clay.mesh_op", Host ABI 1.0).
 */
typedef struct ClayMeshOpApi {
    uint32_t struct_size;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_mesh_op)(
        ClayOwnerToken owner,
        const ClayMeshOpDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_mesh_op)(
        ClayOwnerToken owner,
        const char* type_id);
} ClayMeshOpApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_MESH_OP_H */
