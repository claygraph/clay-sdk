/**
 * @file clay_abi/clay_io.h
 * @brief Public C11 ABI for custom file format importers/exporters, studio
 *        asset URI resolvers, and pipeline lifecycle/QC hooks ("clay.io.v1").
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_IO_H
#define CLAY_ABI_CLAY_IO_H

#include "clay_abi/clay_abi.h"

CLAY_ABI_BEGIN_DECLS

#define CLAY_IO_INTERFACE_ID "clay.io.v1"
#define CLAY_IO_INTERFACE_VERSION 1u

typedef struct ClayIoMeshView {
    uint32_t struct_size;
    const char* name;
    const ClayVec3* positions;
    uint64_t vertex_count;
    const uint32_t* face_vertex_counts;
    uint64_t face_count;
    const uint32_t* face_vertex_indices;
    uint64_t index_count;
    const ClayVec3* normals;      /* Optional, vertex_count or 0 */
    uint64_t normal_count;
    const ClayVec2* uvs;          /* Optional, vertex_count or 0 */
    uint64_t uv_count;
} ClayIoMeshView;

typedef struct ClayIoImportSink {
    void* ctx;
    int32_t (CLAY_EXT_CALL *add_mesh)(
        void* ctx,
        const ClayIoMeshView* mesh,
        ClayErrorBuffer* out_error);
} ClayIoImportSink;

typedef int32_t (CLAY_EXT_CALL *ClayIoImportFn)(
    void* user_data,
    const char* file_path_utf8,
    const ClayIoImportSink* sink,
    ClayErrorBuffer* out_error);

typedef int32_t (CLAY_EXT_CALL *ClayIoExportMeshesFn)(
    void* user_data,
    const char* file_path_utf8,
    const ClayIoMeshView* meshes,
    uint64_t mesh_count,
    ClayErrorBuffer* out_error);

typedef struct ClayIoFormatDesc {
    uint32_t struct_size;
    const char* format_id;          /* Stable id, e.g. "clay.io.ascii_mesh" */
    const char* display_name;       /* e.g. "Clay ASCII Mesh (.claymesh)" */
    const char* const* import_extensions; /* Lowercase without dot, e.g. "claymesh" */
    uint32_t import_extension_count;
    const char* const* export_extensions;
    uint32_t export_extension_count;
    void* user_data;
    ClayIoImportFn import_file;          /* Optional */
    ClayIoExportMeshesFn export_meshes;  /* Optional */
} ClayIoFormatDesc;

/* --- Custom Studio Asset URI Resolvers (e.g. studio://, p4://, sg://) --- */

typedef int32_t (CLAY_EXT_CALL *ClayIoResolveUriFn)(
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
    ClayIoResolveUriFn resolve;
} ClayIoUriResolverDesc;

/* --- Pipeline Lifecycle & Studio QC Hooks --- */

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
    void* ctx;
    void (CLAY_EXT_CALL *add_diagnostic)(
        void* ctx,
        uint32_t severity,      /* ClayPipelineDiagnosticSeverity */
        const char* rule_id,
        const char* prim_path,
        const char* message);
    void (CLAY_EXT_CALL *veto)(
        void* ctx,
        const char* reason_utf8);
} ClayPipelineHookResponse;

typedef int32_t (CLAY_EXT_CALL *ClayPipelineHookFn)(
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
    ClayPipelineHookFn on_event;
} ClayPipelineHookDesc;

typedef struct ClayIoApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_format)(
        ClayOwnerToken owner,
        const ClayIoFormatDesc* desc,
        ClayErrorBuffer* out_error);
    int32_t (CLAY_EXT_CALL *unregister_format)(
        ClayOwnerToken owner,
        const char* format_id);

    int32_t (CLAY_EXT_CALL *register_uri_resolver)(
        ClayOwnerToken owner,
        const ClayIoUriResolverDesc* desc,
        ClayErrorBuffer* out_error);
    int32_t (CLAY_EXT_CALL *unregister_uri_resolver)(
        ClayOwnerToken owner,
        const char* resolver_id);

    int32_t (CLAY_EXT_CALL *register_pipeline_hook)(
        ClayOwnerToken owner,
        const ClayPipelineHookDesc* desc,
        ClayErrorBuffer* out_error);
    int32_t (CLAY_EXT_CALL *unregister_pipeline_hook)(
        ClayOwnerToken owner,
        const char* hook_id);
} ClayIoApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_IO_H */
