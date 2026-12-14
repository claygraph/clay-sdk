/**
 * @file clay_abi/clay_mesh_op.h
 * @brief Procedural mesh operator ABI ("clay.mesh_op.v1", Host ABI v1.1+).
 *
 * Bridges Clay Graph's SchemaConsumerRegistry + worker-safe MeshOperatorTask
 * pipeline so extensions can generate or transform DynamicMesh geometry without
 * linking clay_core or OpenUSD.
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_MESH_OP_H
#define CLAY_ABI_CLAY_MESH_OP_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_mesh.h"

#define CLAY_MESH_OP_INTERFACE_ID "clay.mesh_op.v1"
#define CLAY_MESH_OP_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

/** Read-only access to the immutable SchemaConsumerParameters snapshot. */
typedef struct ClayMeshOpParamReader {
    const void* handle;

    int32_t (CLAY_EXT_CALL *read_string)(
        const void* handle,
        const char* name,
        const char* fallback,
        ClayByteWriter* out_utf8);

    double (CLAY_EXT_CALL *read_number)(
        const void* handle,
        const char* name,
        double fallback);

    int64_t (CLAY_EXT_CALL *read_int)(
        const void* handle,
        const char* name,
        int64_t fallback);

    int32_t (CLAY_EXT_CALL *read_bool)(
        const void* handle,
        const char* name,
        int32_t fallback);
} ClayMeshOpParamReader;

/** Main-thread cold build context passed to prepare_task / collect_dependencies. */
typedef struct ClayMeshOpBuildContext {
    uint32_t struct_size;
    const void* host_context;
    const char* host_prim_path;
    const char* consumer_path;
    double meters_per_unit;
    double time_seconds;
    uint32_t has_time_code;
    ClayMeshOpParamReader params;

    /** Read another scene mesh's source geometry during main-thread preparation. */
    int32_t (CLAY_EXT_CALL *read_scene_mesh)(
        const void* host_context,
        const char* prim_path,
        void* user_data,
        ClayMeshReadVisitorFn visitor);

    /** Read any scene prim's world transform matrix during main-thread preparation. */
    int32_t (CLAY_EXT_CALL *get_world_transform)(
        const void* host_context,
        const char* prim_path,
        ClayMat4* out_matrix);
} ClayMeshOpBuildContext;

typedef struct ClayMeshOpDependencySink {
    void* handle;

    void (CLAY_EXT_CALL *add_world_transform_dep)(
        void* handle,
        const char* prim_path);

    void (CLAY_EXT_CALL *add_mesh_geometry_dep)(
        void* handle,
        const char* prim_path);
} ClayMeshOpDependencySink;

/** Worker-safe read/write mesh I/O handle passed to execute_task. */
typedef struct ClayMeshOpTaskIo {
    uint32_t struct_size;
    void* handle;

    /** Zero-copy callback-scoped read view of the incoming DynamicMesh. */
    int32_t (CLAY_EXT_CALL *read_input_mesh)(
        void* handle,
        void* user_data,
        ClayMeshReadVisitorFn visitor);

    /** Replace the task's DynamicMesh with an indexed polygon mesh. */
    int32_t (CLAY_EXT_CALL *set_output_mesh)(
        void* handle,
        const ClayVec3* positions,
        uint64_t vertex_count,
        const uint32_t* face_vertex_counts,
        uint64_t face_count,
        const uint32_t* face_vertex_indices,
        uint64_t index_count,
        ClayErrorBuffer* out_error);

    /** Clear the task's DynamicMesh to empty geometry. */
    void (CLAY_EXT_CALL *clear_output_mesh)(void* handle);
} ClayMeshOpTaskIo;

typedef struct ClayMeshOpDesc {
    uint32_t struct_size;
    const char* type_id;            /* e.g. "clay.mesh.subdivide_smooth" */
    const char* schema_identifier;  /* Optional USD API schema, e.g. "ClaySubdivideSmoothAPI" */
    const char* display_name;       /* e.g. "Subdivide & Smooth" */
    const char* category;           /* e.g. "Mesh" */
    const char* enabled_property;   /* Optional enabled attribute template */
    void* user_data;

    /**
     * Main-thread preparation: read parameters & scene references into an
     * immutable heap-allocated task payload returned via `out_task_data`.
     */
    int32_t (CLAY_EXT_CALL *prepare_task)(
        void* user_data,
        const ClayMeshOpBuildContext* build_ctx,
        void** out_task_data,
        ClayErrorBuffer* out_error);

    /**
     * Worker-thread execution: transform or generate mesh geometry using only
     * `task_data` and `io`. Must not touch scene globals or USD.
     */
    int32_t (CLAY_EXT_CALL *execute_task)(
        void* user_data,
        const void* task_data,
        ClayMeshOpTaskIo* io,
        ClayErrorBuffer* out_error);

    /** Release payload returned by prepare_task. */
    void (CLAY_EXT_CALL *destroy_task)(
        void* user_data,
        void* task_data);

    /** Optional dependency collector for referenced scene prims. */
    void (CLAY_EXT_CALL *collect_dependencies)(
        void* user_data,
        const ClayMeshOpBuildContext* build_ctx,
        ClayMeshOpDependencySink* dep_sink);
} ClayMeshOpDesc;

typedef struct ClayMeshOpApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_mesh_op)(
        ClayOwnerToken owner,
        const ClayMeshOpDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *unregister_mesh_op)(
        ClayOwnerToken owner,
        const char* type_id);
} ClayMeshOpApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_MESH_OP_H */
