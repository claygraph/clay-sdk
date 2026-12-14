/**
 * @file clay_abi/clay_scene.h
 * @brief Scene query and USD-backed authoring interface ("clay.scene.v1").
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_SCENE_H
#define CLAY_ABI_CLAY_SCENE_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_SCENE_INTERFACE_ID "clay.scene.v1"
#define CLAY_SCENE_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef struct ClayPrimHandle {
    uint32_t index;
    uint32_t generation;
} ClayPrimHandle;

typedef struct ClaySceneApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *find_prim_by_path)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayPrimHandle* out_handle);

    int32_t (CLAY_EXT_CALL *get_prim_path)(
        ClayCommandContext* ctx_or_null,
        ClayPrimHandle handle,
        ClayByteWriter* out_utf8_path);

    int32_t (CLAY_EXT_CALL *get_prim_type_id)(
        ClayCommandContext* ctx_or_null,
        ClayPrimHandle handle,
        ClayByteWriter* out_utf8_type_id);

    int32_t (CLAY_EXT_CALL *get_selected_prims)(
        ClayCommandContext* ctx_or_null,
        ClayPrimHandle* out_handles,
        uint64_t capacity,
        uint64_t* out_count);

    /** Returns 1 if `prim_path` is a mesh with source DynamicMesh geometry, 0 otherwise. */
    int32_t (CLAY_EXT_CALL *prim_has_source_mesh)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path);

    /** Returns 1 if the mesh at `prim_path` already owns vertex primvar `primvar_name`. */
    int32_t (CLAY_EXT_CALL *prim_has_vertex_primvar)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* primvar_name);

    int32_t (CLAY_EXT_CALL *get_local_translation)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayVec3* out_translation);

    int32_t (CLAY_EXT_CALL *set_local_translation)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayVec3 translation,
        ClayErrorBuffer* out_error);
} ClaySceneApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_SCENE_H */
