/**
 * @file clay_abi/clay_curves.h
 * @brief Canonical C11 ABI for UsdGeomBasisCurves authoring, live curve edit
 *        sessions, curve rail sampling, and curve BVH / groom brush queries
 *        ("clay.curves", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_CURVES_H
#define CLAY_ABI_CLAY_CURVES_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_CURVES "clay.curves"

CLAY_ABI_BEGIN_DECLS

/** Opaque live curve edit session handle. */
typedef struct ClayCurveEditSession ClayCurveEditSession;

/** Opaque curve BVH acceleration handle (CLAY_INVALID_HANDLE == invalid). */
typedef uint64_t ClayCurveBvhHandle;

typedef enum ClayCurveType {
    CLAY_CURVE_TYPE_LINEAR = 0,
    CLAY_CURVE_TYPE_CUBIC = 1
} ClayCurveType;

typedef enum ClayCurveBasis {
    CLAY_CURVE_BASIS_BEZIER = 0,
    CLAY_CURVE_BASIS_BSPLINE = 1,
    CLAY_CURVE_BASIS_CATMULL_ROM = 2
} ClayCurveBasis;

typedef enum ClayCurveWrap {
    CLAY_CURVE_WRAP_NONPERIODIC = 0,
    CLAY_CURVE_WRAP_PERIODIC = 1,
    CLAY_CURVE_WRAP_PINNED = 2
} ClayCurveWrap;

typedef enum ClayCurveRailInterpolation {
    CLAY_CURVE_INTERP_LINEAR = 0,
    CLAY_CURVE_INTERP_CATMULL_ROM = 1,
    CLAY_CURVE_INTERP_BEZIER = 2
} ClayCurveRailInterpolation;

typedef enum ClayCurveRailSamplingMode {
    CLAY_CURVE_SAMPLE_CONTROL_POINTS = 0,
    CLAY_CURVE_SAMPLE_UNIFORM_COUNT = 1,
    CLAY_CURVE_SAMPLE_MAX_SEGMENT_LENGTH = 2
} ClayCurveRailSamplingMode;

typedef struct ClayBasisCurvesView {
    uint32_t struct_size;
    uint32_t curve_count;
    uint32_t point_count;
    uint32_t width_count;
    uint32_t normal_count;
    uint32_t curve_type; /* ClayCurveType */
    uint32_t basis;      /* ClayCurveBasis (used when curve_type == CUBIC) */
    uint32_t wrap;       /* ClayCurveWrap */
    const int32_t* curve_vertex_counts;
    const ClayVec3* points;
    const float* widths;     /* Optional (NULL if absent) */
    const ClayVec3* normals; /* Optional (NULL if absent) */
} ClayBasisCurvesView;

typedef ClayStatus (CLAY_EXT_CALL *ClayBasisCurvesVisitorFn)(
    void* user_data,
    const ClayBasisCurvesView* curves);

typedef struct ClayCurveRailReferenceFrame {
    ClayVec3 origin;
    ClayVec3 x_axis;
    ClayVec3 y_axis;
    ClayVec3 z_axis;
} ClayCurveRailReferenceFrame;

/** Read-only view of a resolved host CurveRail payload. */
typedef struct ClayCurveRailView {
    uint32_t struct_size;
    uint32_t interpolation; /* ClayCurveRailInterpolation */
    ClayBool closed;
    ClayBool has_reference_frame;
    uint8_t reserved0[2];
    const ClayVec3* control_points;
    uint64_t control_point_count;
    ClayCurveRailReferenceFrame reference_frame;
    const char* value_hash_utf8;
} ClayCurveRailView;

typedef ClayStatus (CLAY_EXT_CALL *ClayCurveRailVisitorFn)(
    void* user_data,
    const ClayCurveRailView* rail);

/** Curve rail input referencing either a scene curve prim or inline points. */
typedef struct ClayCurveRailInput {
    uint32_t struct_size;
    uint32_t interpolation; /* ClayCurveRailInterpolation */
    ClayBool closed;
    ClayBool has_reference_frame;
    uint8_t reserved0[2];
    const char* prim_path;         /* Optional scene CurveObject prim path */
    const ClayVec3* inline_points; /* Used when prim_path is NULL/empty */
    uint64_t inline_point_count;
    ClayCurveRailReferenceFrame reference_frame;
} ClayCurveRailInput;

typedef struct ClayCurveRailSampling {
    uint32_t struct_size;
    uint32_t mode; /* ClayCurveRailSamplingMode */
    uint64_t count;
    float max_segment_length;
    uint32_t max_samples; /* 0 uses host default cap */
} ClayCurveRailSampling;

typedef struct ClayCurveSampleView {
    uint32_t struct_size;
    float total_length;
    uint64_t count;
    const ClayVec3* points;
    const ClayVec3* tangents;
    const ClayVec3* normals;   /* Optional parallel transport normals (NULL if unavailable) */
    const ClayVec3* binormals; /* Optional binormals (NULL if unavailable) */
    const float* parameters;   /* Normalized [0, 1] curve parameter */
    const float* distances;    /* Cumulative arc length */
} ClayCurveSampleView;

typedef ClayStatus (CLAY_EXT_CALL *ClayCurveSamplesVisitorFn)(
    void* user_data,
    const ClayCurveSampleView* samples);

typedef struct ClayCurveHit {
    uint32_t struct_size;
    ClayBool hit;
    uint8_t reserved0[3];
    uint32_t curve_index;
    uint32_t segment_index;
    float parameter_t;
    float distance;
    ClayVec3 point;
    ClayVec3 tangent;
} ClayCurveHit;

typedef struct ClayCurveCvHit {
    uint32_t curve_index;
    uint32_t cv_index;
    uint32_t flat_point_index;
    float distance;
    ClayVec3 position;
} ClayCurveCvHit;

typedef ClayStatus (CLAY_EXT_CALL *ClayCurveCvListVisitorFn)(
    void* user_data,
    const ClayCurveCvHit* hits,
    uint64_t count);

/**
 * Canonical curves authoring, sampling, and grooming BVH API
 * ("clay.curves", Host ABI 1.0).
 */
typedef struct ClayCurvesApi {
    uint32_t struct_size;

    /* --- UsdGeomBasisCurves Read / Write / Primvars / Preview --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_basis_curves)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool has_time,
        double time_code,
        void* user_data,
        ClayBasisCurvesVisitorFn visitor,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_basis_curves)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClayBasisCurvesView* curves,
        ClayBool has_time,
        double time_code,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *read_curve_primvar)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* primvar_name,
        ClayBool has_time,
        double time_code,
        void* user_data,
        ClayVariantVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *write_curve_primvar)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* primvar_name,
        uint32_t domain,       /* ClayPrimvarDomain */
        uint32_t element_size, /* >= 1 */
        const ClayVariantView* value,
        ClayErrorBuffer* out_error);

    /** Publishes a non-authoring transient curve preview on `prim_path`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *preview_basis_curves)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const ClayBasisCurvesView* curves,
        ClayErrorBuffer* out_error);

    /** Clears transient curve preview on `prim_path` (or all for `owner` if NULL). */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_basis_curves_preview)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx_or_null,
        const char* prim_path_or_null);

    /* --- Live Editable Curve Session (Undo-Tracked) --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *begin_edit_session)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        const char* edit_name,
        ClayCurveEditSession** out_session,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *commit_edit_session)(
        ClayCurveEditSession* session,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *cancel_edit_session)(
        ClayCurveEditSession* session);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_read_curves)(
        ClayCurveEditSession* session,
        void* user_data,
        ClayBasisCurvesVisitorFn visitor);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_set_points_sparse)(
        ClayCurveEditSession* session,
        const uint32_t* flat_point_indices,
        const ClayVec3* positions,
        uint64_t count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_insert_cv)(
        ClayCurveEditSession* session,
        uint32_t curve_index,
        uint32_t segment_index,
        float parameter_t,
        ClayVec3 position,
        uint32_t* out_flat_point_index,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_delete_cvs)(
        ClayCurveEditSession* session,
        const uint32_t* flat_point_indices,
        uint64_t count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_add_curve)(
        ClayCurveEditSession* session,
        const ClayVec3* points,
        uint32_t point_count,
        const float* widths_or_null,
        uint32_t* out_curve_index,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_remove_curves)(
        ClayCurveEditSession* session,
        const uint32_t* curve_indices,
        uint32_t count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_resample_curve)(
        ClayCurveEditSession* session,
        uint32_t curve_index,
        uint32_t target_cv_count,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_reverse_curve)(
        ClayCurveEditSession* session,
        uint32_t curve_index,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_split_curve)(
        ClayCurveEditSession* session,
        uint32_t curve_index,
        uint32_t split_cv_index,
        uint32_t* out_new_curve_index,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *session_join_curves)(
        ClayCurveEditSession* session,
        uint32_t curve_a,
        uint32_t curve_b,
        uint32_t* out_joined_curve_index,
        ClayErrorBuffer* out_error);

    /* --- Curve Rail Arc-Length / Parameter Sampling --- */

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *sample_curve_rail)(
        ClayCommandContext* ctx_or_null,
        const ClayCurveRailInput* rail,
        const ClayCurveRailSampling* sampling,
        void* user_data,
        ClayCurveSamplesVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /**
     * Resolves a host-owned CurveRailCommandPayload from CommandPayloadStore
     * by its opaque `payload_ref` string into a zero-JSON binary view.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *read_payload_rail)(
        ClayCommandContext* ctx_or_null,
        const char* payload_ref,
        void* user_data,
        ClayCurveRailVisitorFn visitor,
        ClayErrorBuffer* out_error);

    /* --- Curve BVH & Groom Brush Spatial Queries --- */

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *acquire_curve_bvh)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx_or_null,
        const char* prim_path,
        ClayBool world_space,
        ClayCurveBvhHandle* out_bvh,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *release_curve_bvh)(
        ClayOwnerToken owner,
        ClayCurveBvhHandle bvh);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *bvh_closest_point)(
        ClayCurveBvhHandle bvh,
        ClayVec3 query_point,
        float max_distance,
        ClayCurveHit* out_hit);

    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *bvh_raycast)(
        ClayCurveBvhHandle bvh,
        ClayRay3 ray,
        float tube_radius,
        ClayCurveHit* out_hit);

    /** Returns all curve CVs within `radius` of `center` for grooming brushes. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *bvh_query_cvs_in_sphere)(
        ClayCurveBvhHandle bvh,
        ClayVec3 center,
        float radius,
        void* user_data,
        ClayCurveCvListVisitorFn visitor);
} ClayCurvesApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_CURVES_H */
