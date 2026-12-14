/**
 * @file clay_abi/clay_mesh.h
 * @brief Zero-copy callback-scoped mesh inspection and authoring ("clay.mesh.v1").
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_MESH_H
#define CLAY_ABI_CLAY_MESH_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_MESH_INTERFACE_ID "clay.mesh.v1"
#define CLAY_MESH_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef struct ClayMeshReadView {
    uint32_t struct_size;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
} ClayMeshReadView;

typedef int32_t (CLAY_EXT_CALL *ClayMeshReadVisitorFn)(
    void* user_data,
    const ClayMeshReadView* view);

typedef struct ClayMeshApiV1 {
    uint32_t struct_size;
    uint32_t version;

    /**
     * Borrows an immutable read view of the source mesh at `prim_path` for the
     * duration of `visitor`. Pointers inside `ClayMeshReadView` must never be
     * retained past callback return.
     */
    int32_t (CLAY_EXT_CALL *read_source_mesh)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        void* user_data,
        ClayMeshReadVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /**
     * Replaces source mesh vertex positions (same vertex count) and flushes to USD.
     */
    int32_t (CLAY_EXT_CALL *set_source_mesh_positions)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClayVec3* positions,
        uint64_t vertex_count,
        ClayErrorBuffer* out_error);
} ClayMeshApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_MESH_H */
