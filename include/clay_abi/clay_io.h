/**
 * @file clay_abi/clay_io.h
 * @brief Canonical C11 ABI for custom file format importers/exporters, studio
 *        asset URI resolvers, and pipeline lifecycle/QC hooks — "clay.io"
 *        (Host ABI 1.0).
 *
 * Pure C11, zero STL/OpenUSD headers. Supports options schemas, progress
 * callbacks, corner/indexed normals, multi-UVs, arbitrary primvars, curves,
 * textures, materials, URI resolution, and pipeline QC hooks.
 */
#ifndef CLAY_ABI_CLAY_IO_H
#define CLAY_ABI_CLAY_IO_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_IO "clay.io"

CLAY_ABI_BEGIN_DECLS

typedef enum ClayIoCapabilityFlags {
    CLAY_IO_CAP_MESHES = 1u << 0,
    CLAY_IO_CAP_CURVES = 1u << 1,
    CLAY_IO_CAP_MATERIALS = 1u << 2,
    CLAY_IO_CAP_TEXTURES = 1u << 3,
    CLAY_IO_CAP_HIERARCHY = 1u << 4,
    CLAY_IO_CAP_SKELETONS = 1u << 5,
    CLAY_IO_CAP_ANIMATIONS = 1u << 6,
    CLAY_IO_CAP_CAMERAS = 1u << 7,
    CLAY_IO_CAP_LIGHTS = 1u << 8,
    CLAY_IO_CAP_COLORS = 1u << 9,
    CLAY_IO_CAP_MULTI_UV = 1u << 10,
    CLAY_IO_CAP_CORNER_NORMALS = 1u << 11
} ClayIoCapabilityFlags;

typedef enum ClayIoPrimvarValueType {
    CLAY_IO_PRIMVAR_FLOAT = 0,
    CLAY_IO_PRIMVAR_INT = 1
} ClayIoPrimvarValueType;

typedef enum ClayIoPrimvarRole {
    CLAY_IO_PRIMVAR_ROLE_GENERIC = 0,
    CLAY_IO_PRIMVAR_ROLE_TEXCOORD = 1,
    CLAY_IO_PRIMVAR_ROLE_NORMAL = 2,
    CLAY_IO_PRIMVAR_ROLE_COLOR = 3
} ClayIoPrimvarRole;

typedef enum ClayIoMaterialModel {
    CLAY_IO_MATERIAL_MODEL_PBR = 0,
    CLAY_IO_MATERIAL_MODEL_PHONG = 1,
    CLAY_IO_MATERIAL_MODEL_LAMBERT = 2,
    CLAY_IO_MATERIAL_MODEL_UNLIT = 3,
    CLAY_IO_MATERIAL_MODEL_SPECULAR_GLOSSINESS = 4
} ClayIoMaterialModel;

typedef void (CLAY_EXT_CALL *ClayIoProgressFn)(
    void* host_ctx,
    float progress,
    const char* status_utf8);

/* ========================================================================= */
/* Geometry, Texture, Material & Scene Views                                 */
/* ========================================================================= */

typedef struct ClayIoUvSetView {
    uint32_t struct_size;
    const char* name;
    const ClayVec2* values;
    uint64_t value_count;
    const int32_t* loop_indices; /* Parallel to face_vertex_indices; NULL == 1:1 per corner */
    uint64_t loop_index_count;
} ClayIoUvSetView;

typedef struct ClayIoPrimvarView {
    uint32_t struct_size;
    const char* name;
    uint32_t domain;             /* ClayPrimvarDomain */
    uint32_t value_type;         /* ClayIoPrimvarValueType */
    uint32_t role;               /* ClayIoPrimvarRole */
    uint32_t component_count;    /* e.g. 1, 2, 3, 4 */
    uint64_t element_count;      /* Number of domain elements */
    const ClayBool* assigned;    /* Optional (length == element_count); NULL means all assigned */
    const float* float_values;   /* Length == element_count * component_count when FLOAT */
    const int32_t* int_values;   /* Length == element_count * component_count when INT */
} ClayIoPrimvarView;

typedef struct ClayIoMeshView {
    uint32_t struct_size;
    const char* name;
    const char* source_object_id;
    ClayMat4 world_transform;

    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;

    /* Optional face-varying corner normals (length == index_count) */
    const ClayVec3* corner_normals;
    uint64_t corner_normal_count;

    /* Optional per-vertex normals (length == vertex_count) */
    const ClayVec3* vertex_normals;
    uint64_t vertex_normal_count;

    /* Optional multi-UV sets */
    const ClayIoUvSetView* uv_sets;
    uint64_t uv_set_count;

    /* Optional vertex or face-varying RGBA colors */
    const ClayVec4* colors;
    uint64_t color_count;
    ClayBool colors_are_face_varying;
    uint8_t reserved0[3];
    int32_t default_material_index;

    const char* default_material_name;

    /* Optional indexed corner normal pool preserving authored normal indices */
    const ClayVec3* corner_normal_values;
    uint64_t corner_normal_value_count;
    const int32_t* corner_normal_loop_indices; /* Parallel to face_vertex_indices */
    uint64_t corner_normal_loop_index_count;

    /* Optional per-face material indices (length == face_count; -1 = default/none) */
    const int32_t* face_material_indices;
    uint64_t face_material_index_count;

    /* Optional dense unique edge pairs (2 * edge_count vertex indices) */
    const uint32_t* edge_vertex_indices;
    uint64_t edge_count;

    /* Optional arbitrary float/int primvars */
    const ClayIoPrimvarView* primvars;
    uint64_t primvar_count;
} ClayIoMeshView;

typedef struct ClayIoCurveView {
    uint32_t struct_size;
    const char* name;
    const char* source_object_id;
    ClayMat4 world_transform;

    const ClayVec3* points;
    uint64_t point_count;
    const uint32_t* curve_vertex_counts;
    uint64_t curve_count;
    ClayBool closed;
    ClayBool has_display_color;
    uint8_t reserved0[2];
    ClayVec4 display_color;
} ClayIoCurveView;

typedef struct ClayIoTextureView {
    uint32_t struct_size;
    const char* name;
    const char* source_uri;
    const char* resolved_uri;
    const uint8_t* embedded_data;
    uint64_t embedded_size;
    const char* mime_type;
} ClayIoTextureView;

typedef struct ClayIoMaterialView {
    uint32_t struct_size;
    const char* name;
    const char* source_object_id;
    ClayVec4 base_color_rgba;
    float metallic;
    float roughness;
    const char* albedo_texture_path;

    uint32_t material_model;        /* ClayIoMaterialModel */
    ClayBool has_specular_color;
    uint8_t reserved0[3];
    ClayVec3 emissive_rgb;
    float emissive_strength;
    ClayVec3 specular_rgb;
    float shininess;
    float ior;
    const char* normal_texture_path;
    const char* emissive_texture_path;
    const char* roughness_texture_path;
    const char* metallic_texture_path;
    int32_t albedo_tex_index;       /* Import sink texture index, or -1 */
    int32_t normal_tex_index;
    int32_t emissive_tex_index;
    int32_t roughness_tex_index;
    int32_t metallic_tex_index;
} ClayIoMaterialView;

typedef struct ClayIoSceneView {
    uint32_t struct_size;
    uint32_t up_axis;               /* ClayUpAxis */
    double meters_per_unit;

    const ClayIoMeshView* meshes;
    uint64_t mesh_count;
    const ClayIoCurveView* curves;
    uint64_t curve_count;
    const ClayIoMaterialView* materials;
    uint64_t material_count;
} ClayIoSceneView;

typedef struct ClayIoImportSink {
    uint32_t struct_size;
    void* ctx;

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *add_mesh)(
        void* ctx,
        const ClayIoMeshView* mesh,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *report_progress)(
        void* ctx,
        float progress,
        const char* status_utf8);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *add_texture)(
        void* ctx,
        const ClayIoTextureView* texture,
        int32_t* out_texture_index,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *add_material)(
        void* ctx,
        const ClayIoMaterialView* material,
        int32_t* out_material_index,
        ClayErrorBuffer* out_error);
} ClayIoImportSink;

typedef ClayStatus (CLAY_EXT_CALL *ClayIoImportFn)(
    void* user_data,
    const char* file_path_utf8,
    const char* options_json_utf8,
    const ClayIoImportSink* sink,
    ClayErrorBuffer* out_error);

typedef ClayStatus (CLAY_EXT_CALL *ClayIoExportSceneFn)(
    void* user_data,
    const char* file_path_utf8,
    const char* options_json_utf8,
    const ClayIoSceneView* scene_view,
    void* progress_ctx,
    ClayIoProgressFn progress_cb,
    ClayErrorBuffer* out_error);

typedef struct ClayIoFormatDesc {
    uint32_t struct_size;
    const char* format_id;
    const char* display_name;
    const char* picker_label;
    const char* filter_description;
    const char* options_heading;

    const char* const* import_extensions;  /* Lowercase without dot, e.g. "obj" */
    uint32_t import_extension_count;
    const char* const* export_extensions;
    uint32_t export_extension_count;
    const char* const* sidecar_extensions;
    uint32_t sidecar_extension_count;

    /**
     * Optional JSON array describing format-specific export/import options, e.g.:
     * [{"id":"binary","label":"Binary","kind":"bool","default":true,"section":"file"}]
     */
    const char* options_schema_json;
    /**
     * Optional JSON object providing extended descriptor metadata such as
     * previewLayout, targetSpacePolicy, capabilities, and resourceTextureSlots.
     */
    const char* metadata_json;
    uint32_t capabilities_flags;  /* Bitmask of ClayIoCapabilityFlags */
    uint32_t default_up_axis;     /* ClayUpAxis */
    double default_meters_per_unit;
    ClayBool worker_safe;         /* CLAY_TRUE if safe to run on background workers */
    uint8_t reserved0[7];

    void* user_data;
    CLAY_THREAD_SAFE
    ClayIoImportFn import_file;         /* Optional */
    CLAY_THREAD_SAFE
    ClayIoExportSceneFn export_scene;   /* Optional */
} ClayIoFormatDesc;

/* ========================================================================= */
/* Custom Studio Asset URI Resolvers (e.g. studio://, p4://, sg://)          */
/* ========================================================================= */

typedef ClayStatus (CLAY_EXT_CALL *ClayIoResolveUriFn)(
    void* user_data,
    const char* uri_utf8,
    const char* anchor_path_utf8,
    ClayByteWriter* out_resolved_path_utf8,
    ClayErrorBuffer* out_error);

typedef struct ClayIoUriResolverDesc {
    uint32_t struct_size;
    const char* resolver_id;
    const char* scheme;        /* Lowercase scheme without "://", e.g. "studio" */
    int32_t priority;          /* Lower runs first; default 100 */
    void* user_data;
    CLAY_THREAD_SAFE
    ClayIoResolveUriFn resolve;
} ClayIoUriResolverDesc;

/* ========================================================================= */
/* Pipeline Lifecycle & Studio QC Hooks                                      */
/* ========================================================================= */

typedef enum ClayPipelineEventKind {
    CLAY_PIPELINE_PRE_OPEN = 0,
    CLAY_PIPELINE_POST_OPEN = 1,
    CLAY_PIPELINE_PRE_SAVE = 2,
    CLAY_PIPELINE_POST_SAVE = 3,
    CLAY_PIPELINE_PRE_IMPORT = 4,
    CLAY_PIPELINE_POST_IMPORT = 5,
    CLAY_PIPELINE_PRE_EXPORT = 6,
    CLAY_PIPELINE_POST_EXPORT = 7
} ClayPipelineEventKind;

typedef enum ClayPipelineDiagnosticSeverity {
    CLAY_QC_INFO = 0,
    CLAY_QC_WARNING = 1,
    CLAY_QC_ERROR = 2
} ClayPipelineDiagnosticSeverity;

typedef struct ClayPipelineEventView {
    uint32_t struct_size;
    uint32_t event_kind;        /* ClayPipelineEventKind */
    const char* file_path_utf8; /* Target path being opened/saved/imported/exported */
    const char* format_ext;     /* Lowercase extension without dot, if any */
    uint64_t mesh_count;        /* For export/import events when known */
} ClayPipelineEventView;

typedef struct ClayPipelineHookResponse {
    uint32_t struct_size;
    void* ctx;

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *add_diagnostic)(
        void* ctx,
        uint32_t severity,      /* ClayPipelineDiagnosticSeverity */
        const char* rule_id,
        const char* prim_path,
        const char* message);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *veto)(
        void* ctx,
        const char* reason_utf8);
} ClayPipelineHookResponse;

typedef ClayStatus (CLAY_EXT_CALL *ClayPipelineHookFn)(
    void* user_data,
    const ClayPipelineEventView* event_view,
    const ClayPipelineHookResponse* response);

typedef struct ClayPipelineHookDesc {
    uint32_t struct_size;
    const char* hook_id;
    const char* display_name;
    uint32_t event_mask;        /* Bitmask of (1u << ClayPipelineEventKind) */
    int32_t priority;           /* Lower runs first; default 100 */
    void* user_data;
    CLAY_THREAD_MAIN_ONLY
    ClayPipelineHookFn on_event;
} ClayPipelineHookDesc;

/* ========================================================================= */
/* Canonical IO Service Table                                                */
/* ========================================================================= */

/**
 * Host ABI 1.0 IO service table ("clay.io").
 * Thread-safety: registration and unregistration calls are CLAY_THREAD_MAIN_ONLY.
 */
typedef struct ClayIoApi {
    uint32_t struct_size;
    uint32_t abi_version;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_format)(
        ClayOwnerToken owner,
        const ClayIoFormatDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_format)(
        ClayOwnerToken owner,
        const char* format_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_uri_resolver)(
        ClayOwnerToken owner,
        const ClayIoUriResolverDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_uri_resolver)(
        ClayOwnerToken owner,
        const char* resolver_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_pipeline_hook)(
        ClayOwnerToken owner,
        const ClayPipelineHookDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_pipeline_hook)(
        ClayOwnerToken owner,
        const char* hook_id);
} ClayIoApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_IO_H */
