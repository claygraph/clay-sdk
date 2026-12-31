/**
 * @file clay_abi/clay_assets.h
 * @brief Canonical C11 ABI for project/asset path resolution, typed USD
 *        substage import/export, and generic mesh-cache sample streaming
 *        ("clay.assets", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_ASSETS_H
#define CLAY_ABI_CLAY_ASSETS_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_ASSETS "clay.assets"

CLAY_ABI_BEGIN_DECLS

/** Opaque handle to a bound time-sampled mesh cache (CLAY_INVALID_HANDLE == invalid). */
typedef uint64_t ClayMeshCacheBindingHandle;

typedef enum ClayMeshCacheSampleChannel {
    /** Packed vec4 positions (x, y, z, 1.0) per vertex. */
    CLAY_MESH_CACHE_CHANNEL_POSITIONS_VEC4 = 0,
    /** Packed vec4 normals (nx, ny, nz, 0.0) per triangle corner. */
    CLAY_MESH_CACHE_CHANNEL_NORMALS_VEC4 = 1
} ClayMeshCacheSampleChannel;

/** Strongly typed options for USD substage import (zero JSON strings). */
typedef struct ClayUsdSubstageImportOptions {
    uint32_t struct_size;
    ClayBool auto_match_stage_space;
    ClayBool has_hoist_single_source_root;
    ClayBool hoist_single_source_root;
    ClayBool strip_rig_and_skin;
    const char* parent_path;         /* Optional target parent prim path (NULL -> root) */
    const char* root_name;           /* Optional imported root name (NULL -> file stem) */
    const char* source_subtree_path; /* Optional USD prim path inside file to isolate */
} ClayUsdSubstageImportOptions;

/** Strongly typed options for USD substage export. */
typedef struct ClayUsdSubstageExportOptions {
    uint32_t struct_size;
    ClayBool flatten;
    ClayBool export_binary_usdc;
    ClayBool include_materials;
    uint8_t reserved0;
    const char* source_root_path; /* Optional prim subtree root (NULL -> full stage) */
} ClayUsdSubstageExportOptions;

/** Metadata describing an acquired mesh-cache binding. */
typedef struct ClayMeshCacheBindingInfo {
    uint32_t struct_size;
    uint32_t normal_domain; /* ClayPrimvarDomain */
    ClayBool has_bounds;
    uint8_t reserved0[3];
    ClayBBox3 bounds;
    uint64_t source_identity;
    uint64_t source_revision;
    uint64_t vertex_count;
    uint64_t triangle_corner_count;
    uint64_t sample_count;
} ClayMeshCacheBindingInfo;

/** Selected sample pair and interpolation weight for the current timeline time. */
typedef struct ClayMeshCacheSampleSelection {
    uint32_t struct_size;
    uint32_t reserved0;
    uint64_t first_sample_index;
    uint64_t second_sample_index;
    float blend_alpha;
    uint32_t reserved1;
    uint64_t time_revision;
} ClayMeshCacheSampleSelection;

/**
 * Canonical asset resolution, USD substage I/O, and mesh-cache streaming API
 * ("clay.assets", Host ABI 1.0).
 */
typedef struct ClayAssetsApi {
    uint32_t struct_size;

    /* --- Project & Asset Path Resolution --- */

    /** Resolves an asset/filesystem URI relative to the active project or stage. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *resolve_asset_path)(
        ClayCommandContext* ctx_or_null,
        const char* input_path_utf8,
        ClayBool make_project_relative,
        ClayByteWriter* out_resolved_utf8,
        ClayErrorBuffer* out_error);

    /** Writes the active Clay Graph project root directory (UTF-8). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_project_root)(
        ClayCommandContext* ctx_or_null,
        ClayByteWriter* out_root_utf8);

    /** Writes the directory containing the active USD stage layer (UTF-8). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_stage_directory)(
        ClayCommandContext* ctx_or_null,
        ClayByteWriter* out_dir_utf8);

    /* --- Typed USD Substage Import / Export --- */

    /** Imports a USD file or isolated subtree into the active stage. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *import_usd_substage)(
        ClayCommandContext* ctx_or_null,
        const char* usd_file_path,
        const ClayUsdSubstageImportOptions* options_or_null,
        ClayByteWriter* out_root_prim_path,
        ClayErrorBuffer* out_error);

    /** Exports the active stage or a prim subtree to a USD file. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *export_usd_substage)(
        ClayCommandContext* ctx_or_null,
        const char* usd_file_path,
        const ClayUsdSubstageExportOptions* options_or_null,
        ClayErrorBuffer* out_error);

    /* --- Generic Mesh-Cache Sample Streaming --- */

    /** Registers the host mesh-cache runtime evaluator for `owner`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_mesh_cache_manager)(
        ClayOwnerToken owner,
        ClayErrorBuffer* out_error);

    /** Acquires a validated time-sampled mesh-cache binding for `mesh_prim_path`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *acquire_mesh_cache_binding)(
        ClayOwnerToken owner,
        const char* mesh_prim_path,
        ClayMeshCacheBindingHandle* out_binding,
        ClayMeshCacheBindingInfo* out_info_or_null,
        ClayErrorBuffer* out_error);

    /** Releases a previously acquired mesh-cache binding handle. */
    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *release_mesh_cache_binding)(
        ClayOwnerToken owner,
        ClayMeshCacheBindingHandle binding);

    /** Evaluates sample indices and interpolation alpha at the current timeline time. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *select_mesh_cache_samples)(
        ClayMeshCacheBindingHandle binding,
        double speed,
        double offset,
        ClayBool loop,
        ClayBool held,
        ClayMeshCacheSampleSelection* out_selection);

    /**
     * Reads packed sample data for `sample_index` and `channel`
     * (ClayMeshCacheSampleChannel) into `out_bytes`.
     */
    CLAY_THREAD_EVAL_WORKER
    ClayStatus (CLAY_EXT_CALL *read_mesh_cache_sample)(
        ClayMeshCacheBindingHandle binding,
        uint64_t sample_index,
        uint32_t channel, /* ClayMeshCacheSampleChannel */
        uint64_t expected_bytes,
        ClayByteWriter* out_bytes,
        ClayErrorBuffer* out_error);

    /** Queries the cached spatial bounds of `binding`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_mesh_cache_bounds)(
        ClayMeshCacheBindingHandle binding,
        ClayBBox3* out_bounds,
        ClayBool* out_has_bounds);

    /** Queries the monotonic source revision token of `binding`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_mesh_cache_source_revision)(
        ClayMeshCacheBindingHandle binding,
        uint64_t* out_revision);
} ClayAssetsApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_ASSETS_H */
