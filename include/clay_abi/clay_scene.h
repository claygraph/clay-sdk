/**
 * @file clay_abi/clay_scene.h
 * @brief Canonical C11 ABI for USD-backed scene hierarchy, transforms, bounds,
 *        attributes, primvars, relationships, materials, mesh snapshots, and
 *        undo transactions ("clay.scene", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 * Curves live in clay_curves.h, timeline lives in clay_timeline.h, and USD
 * substage I/O lives in clay_assets.h.
 */
#ifndef CLAY_ABI_CLAY_SCENE_H
#define CLAY_ABI_CLAY_SCENE_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_SCENE "clay.scene"

CLAY_ABI_BEGIN_DECLS

typedef struct ClayPrimHandle {
    uint32_t index;
    uint32_t generation;
} ClayPrimHandle;

typedef enum ClayReparentPolicy {
    CLAY_REPARENT_EXACT_VISIBLE_TRS = 0,
    CLAY_REPARENT_APPROXIMATE = 1,
    CLAY_REPARENT_COMPENSATE = 2
} ClayReparentPolicy;

typedef enum ClayMaterialBindStrength {
    CLAY_MAT_STRENGTH_FALLBACK = 0,
    CLAY_MAT_STRENGTH_WEAKER = 1,
    CLAY_MAT_STRENGTH_STRONGER = 2
} ClayMaterialBindStrength;

typedef ClayStatus (CLAY_EXT_CALL *ClayStringListVisitorFn)(
    void* user_data,
    const char* const* strings,
    uint32_t count);

typedef struct ClayPrimvarMeta {
    uint32_t struct_size;
    uint32_t domain;       /* ClayPrimvarDomain */
    uint32_t value_type;   /* ClayValueType */
    uint32_t element_size; /* >= 1 */
    ClayBool is_indexed;
    uint8_t reserved0[3];
    const char* name;      /* Base primvar name without "primvars:" prefix */
} ClayPrimvarMeta;

typedef ClayStatus (CLAY_EXT_CALL *ClayPrimvarMetaVisitorFn)(
    void* user_data,
    const ClayPrimvarMeta* primvars,
    uint32_t count);

typedef struct ClayStageSettings {
    uint32_t struct_size;
    uint32_t up_axis;          /* ClayUpAxis */
    double meters_per_unit;
    uint64_t stage_revision;
} ClayStageSettings;

typedef struct ClayPrimRevisionSnapshot {
    uint32_t struct_size;
    ClayBool is_mesh;
    ClayBool is_editable;
    uint8_t reserved0[2];
    uint64_t identity;
    uint64_t world_transform;
    uint64_t animation_eval;
    uint64_t mesh_topology;
    uint64_t mesh_positions;
    uint64_t mesh_attributes;
} ClayPrimRevisionSnapshot;

typedef struct ClaySkeletonPoseView {
    uint32_t struct_size;
    uint32_t joint_count;
    uint32_t blendshape_weight_count;
    uint32_t reserved0;
    uint64_t identity;
    uint64_t generation;
    uint64_t pose_revision;
    const ClayMat4* skinning_matrices; /* joint_count column-major matrices */
    const float* blendshape_weights;   /* Optional blendshape weights */
} ClaySkeletonPoseView;

typedef ClayStatus (CLAY_EXT_CALL *ClaySkeletonPoseVisitorFn)(
    void* user_data,
    const ClaySkeletonPoseView* pose);

/** Borrowed mesh geometry snapshot for read/write via ClaySceneApi. */
typedef struct ClaySceneMeshSnapshotView {
    uint32_t struct_size;
    uint32_t display_color_domain; /* ClayPrimvarDomain */
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const ClayVec3* corner_normals; /* Optional (NULL or length == index_count) */
    uint64_t corner_normal_count;
    const ClayVec2* uvs;            /* Optional primary UV coordinates */
    uint64_t uv_count;
    const ClayVec3* display_colors; /* Optional displayColor values */
    uint64_t display_color_count;
} ClaySceneMeshSnapshotView;

typedef ClayStatus (CLAY_EXT_CALL *ClaySceneMeshSnapshotVisitorFn)(
    void* user_data,
    const ClaySceneMeshSnapshotView* snapshot);

/**
 * Canonical USD-backed scene query & authoring API ("clay.scene", Host ABI 1.0).
 */
typedef struct ClaySceneApi {
    uint32_t struct_size;

    /* --- Prim Lifecycle & Hierarchy --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *find_prim_by_path)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayPrimHandle* out_handle);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_prim_path)(
        ClayCommandContext* ctx_or_null,
        ClayPrimHandle handle,
        ClayByteWriter* out_utf8_path);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_prim_type_id)(
        ClayCommandContext* ctx_or_null,
        ClayPrimHandle handle,
        ClayByteWriter* out_utf8_type_id);

    /** Writes `prim.GetTypeName()` (e.g. "Mesh", "Xform", "ClayRetopoDefinition"). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_prim_usd_type_name)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayByteWriter* out_utf8_type_name);

    /** Lists direct children of `parent_path_or_null` (NULL/""/"/"/"/World" lists roots). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *list_children)(
        ClayCommandContext* ctx_or_null,
        const char* parent_path_or_null,
        void* user_data,
        ClayStringListVisitorFn visitor);

    /** Lists all prims matching `registry_type_id_or_null` (NULL/"" lists all prims). */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *list_prims_of_type)(
        ClayCommandContext* ctx_or_null,
        const char* registry_type_id_or_null,
        void* user_data,
        ClayStringListVisitorFn visitor);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_parent)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayByteWriter* out_utf8_parent_path);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *create_prim)(
        ClayCommandContext* ctx_or_null,
        const char* type_id,
        const char* parent_path_or_null,
        const char* base_name_or_null,
        ClayByteWriter* out_utf8_path,
        ClayErrorBuffer* out_error);

    /** Defines a USD prim at exact `prim_path` with `usd_type_name` and syncs the scene. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *define_typed_prim)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* usd_type_name,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *delete_prims)(
        ClayCommandContext* ctx_or_null,
        const char* const* prim_paths,
        uint32_t count,
        ClayBool force_non_editable,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *duplicate_prim)(
        ClayCommandContext* ctx_or_null,
        const char* source_prim_path,
        const char* parent_path_or_null,
        const char* new_name_or_null,
        ClayByteWriter* out_utf8_path,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *rename_prim)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* new_name,
        ClayByteWriter* out_utf8_new_path,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *reparent_prim)(
        ClayCommandContext* ctx_or_null,
        const char* child_path,
        const char* new_parent_path_or_null,
        uint32_t reparent_policy, /* ClayReparentPolicy */
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_visibility)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool visible,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *is_visible_in_hierarchy)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool* out_visible);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *is_prim_visible_in_isolation)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool* out_visible);

    /** Sets `*out_has_mesh` to CLAY_TRUE if `prim_path` has source DynamicMesh geometry. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *has_source_mesh)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool* out_has_mesh);

    /* --- Stage Settings, Editability & Revisions --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_stage_settings)(
        ClayCommandContext* ctx_or_null,
        ClayStageSettings* out_settings);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *is_edit_target_writable)(
        ClayCommandContext* ctx_or_null,
        ClayBool* out_writable,
        ClayByteWriter* out_reason_utf8_or_null);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *can_create_child_under_prim)(
        ClayCommandContext* ctx_or_null,
        const char* parent_path_or_null,
        ClayBool* out_allowed,
        ClayByteWriter* out_reason_utf8_or_null);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *can_edit_prim_path)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool* out_editable,
        ClayByteWriter* out_reason_utf8_or_null);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_prim_revision)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayPrimRevisionSnapshot* out_rev);

    /* --- Transforms & Bounds --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_local_trs)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayEulerTRS* out_trs);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_local_trs)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClayEulerTRS* trs,
        ClayBool has_time,
        double time_code,
        ClayErrorBuffer* out_error);

    /** Queries rest (`evaluated == CLAY_FALSE`) or evaluated (`CLAY_TRUE`) local matrix. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_local_matrix)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool evaluated,
        ClayMat4* out_matrix);

    /** Queries rest (`evaluated == CLAY_FALSE`) or evaluated (`CLAY_TRUE`) world matrix. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_world_matrix)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool evaluated,
        ClayMat4* out_matrix);

    /** Queries local (`world_space == CLAY_FALSE`) or world (`CLAY_TRUE`) AABB bounds. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_bounds)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool world_space,
        ClayBool include_hierarchy,
        ClayBBox3* out_bounds);

    /* --- Typed USD Attributes, Relationships, Metadata & Primvars --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_attribute)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* attr_name,
        ClayBool has_time,
        double time_code,
        void* user_data,
        ClayVariantVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_attribute)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* attr_name,
        const char* usd_type_name_or_null,
        const ClayVariantView* value,
        ClayBool has_time,
        double time_code,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *has_authored_attribute)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* attr_name,
        ClayBool* out_authored);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_attribute_opinion)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* attr_name,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_relationship_targets)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* rel_name,
        void* user_data,
        ClayStringListVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_relationship_targets)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* rel_name,
        const char* const* target_paths,
        uint32_t count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_prim_metadata)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* key,
        void* user_data,
        ClayVariantVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_prim_metadata)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* key,
        const ClayVariantView* value,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *list_primvars)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        void* user_data,
        ClayPrimvarMetaVisitorFn visitor);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_primvar)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* primvar_name,
        ClayBool has_time,
        double time_code,
        void* user_data,
        ClayVariantVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_primvar)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* primvar_name,
        uint32_t domain,       /* ClayPrimvarDomain */
        uint32_t element_size, /* >= 1 */
        const ClayVariantView* value,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *delete_primvar)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* primvar_name,
        ClayErrorBuffer* out_error);

    /* --- OpenPBR Materials --- */

    /** Creates an OpenPBR UsdShadeMaterial prim at `prim_path`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *create_material)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* display_name_or_null,
        ClayErrorBuffer* out_error);

    /** Binds `material_path_or_null` to `prim_path` (NULL/"" unbinds direct binding). */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *bind_material)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* material_path_or_null,
        const char* purpose_or_null,
        uint32_t strength, /* ClayMaterialBindStrength */
        ClayErrorBuffer* out_error);

    /** Queries the resolved material prim path bound to `prim_path`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_bound_material)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* purpose_or_null,
        ClayByteWriter* out_utf8_material_path);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_openpbr_input)(
        ClayCommandContext* ctx_or_null,
        const char* material_path,
        const char* input_name,
        ClayBool has_time,
        double time_code,
        void* user_data,
        ClayVariantVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_openpbr_input)(
        ClayCommandContext* ctx_or_null,
        const char* material_path,
        const char* input_name,
        const ClayVariantView* value,
        ClayBool has_time,
        double time_code,
        ClayErrorBuffer* out_error);

    /* --- Mesh Snapshots & Skeleton Pose --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_mesh_snapshot)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool evaluated,
        void* user_data,
        ClaySceneMeshSnapshotVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_mesh_snapshot)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClaySceneMeshSnapshotView* snapshot,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_skeleton_pose)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        void* user_data,
        ClaySkeletonPoseVisitorFn visitor);

    /* --- Undo Transaction Groups --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *begin_undo_group)(
        ClayCommandContext* ctx_or_null,
        const char* label,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *end_undo_group)(
        ClayCommandContext* ctx_or_null,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *cancel_undo_group)(
        ClayCommandContext* ctx_or_null,
        ClayErrorBuffer* out_error);

    /* --- Stage Root Parent Classification --- */

    /**
     * Returns CLAY_TRUE in `*out_is_root` when `prim_path` names the active USD
     * stage's root prim (e.g. "/World" or the stage's defaultPrimPath) rather
     * than a PrimObject child, and that prim exists and is active/editable as a
     * root parent container.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *is_stage_root_parent)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool* out_is_root);
} ClaySceneApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_SCENE_H */
