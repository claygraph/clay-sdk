/**
 * @file clay_abi/clay_prim.h
 * @brief Canonical C11 ABI for custom USD-backed prim types and timeline-aware
 *        scene domain evaluators ("clay.prim", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_PRIM_H
#define CLAY_ABI_CLAY_PRIM_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_PRIM "clay.prim"

CLAY_ABI_BEGIN_DECLS

/** Forward declaration matching clay_abi/clay_overlay.h without header coupling. */
typedef struct ClayOverlayDrawer ClayOverlayDrawer;

typedef enum ClaySceneEvalPhase {
    CLAY_EVAL_PHASE_DOMAIN_PREPARATION = 0,
    CLAY_EVAL_PHASE_SIMULATION = 1,
    CLAY_EVAL_PHASE_POST_ANIMATION_SIMULATION = 2
} ClaySceneEvalPhase;

typedef enum ClayPrimTypeFlags {
    CLAY_PRIM_FLAG_NONE = 0u,
    CLAY_PRIM_FLAG_TRANSFORMABLE = 1u << 0u,
    CLAY_PRIM_FLAG_SUPPORTS_VISIBILITY = 1u << 1u
} ClayPrimTypeFlags;

typedef struct ClayPrimPickHit {
    uint32_t struct_size;
    ClayBool has_normal;
    uint8_t reserved0[3];
    float distance;
    ClayVec3 hit_point;
    ClayVec3 normal;
} ClayPrimPickHit;

typedef struct ClayPrimTypeDesc {
    uint32_t struct_size;
    uint32_t capability_tag_count;
    int32_t inference_priority;
    uint32_t flags; /* ClayPrimTypeFlags bitmask */
    const char* type_id;            /* Stable ID matched across hot-reload */
    const char* display_name;
    const char* category;
    const char* short_type_name;
    const char* usd_type_name;      /* Codeless .usda schema type name */
    const char* icon_name;          /* Optional icon identifier */
    const char* const* capability_tags;
    void* user_data;

    /** Optional callback invoked after defining a USD prim with `usd_type_name`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *on_author_prim)(
        void* user_data,
        ClayCommandContext* ctx,
        const char* prim_path,
        ClayErrorBuffer* out_error);

    /** Optional hook invoked when authored properties on `prim_path` sync to runtime. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *on_sync_prim)(
        void* user_data,
        const char* prim_path);

    /**
     * Optional local-space visual bounds query for `prim_path`.
     * Return CLAY_OK if `out_bounds` was populated, or CLAY_ERR_NOT_FOUND otherwise.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *build_local_bounds)(
        void* user_data,
        const char* prim_path,
        ClayBBox3* out_bounds);

    /**
     * Optional viewport picking callback for `prim_path`.
     * Return CLAY_OK on hit (populating `out_hit`), or CLAY_ERR_NOT_FOUND on miss.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *pick_viewport)(
        void* user_data,
        const char* prim_path,
        ClayRay3 ray,
        ClayPrimPickHit* out_hit);

    /** Optional per-prim viewport overlay draw callback. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *on_draw_overlay)(
        void* user_data,
        const char* prim_path,
        const ClayOverlayDrawer* drawer);
} ClayPrimTypeDesc;

typedef struct ClayDomainEvaluatorDesc {
    uint32_t struct_size;
    uint32_t phase; /* ClaySceneEvalPhase */
    uint32_t stable_order;
    uint32_t reserved0;
    const char* evaluator_id;
    void* user_data;

    /** Allocates per-scene evaluator state (may be called for multiple scenes). */
    CLAY_THREAD_MAIN_ONLY
    void* (CLAY_EXT_CALL *create_scene_state)(void* user_data);

    /** Destroys a state pointer returned by `create_scene_state`. */
    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *destroy_scene_state)(void* user_data, void* state);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *on_scene_reset)(void* user_data, void* state);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *on_geometry_invalidated)(
        void* user_data,
        void* state,
        const char* prim_path);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *on_scene_changed)(
        void* user_data,
        void* state,
        const char* const* changed_paths,
        uint32_t count);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *evaluate)(
        void* user_data,
        void* state,
        double time_code,
        double dt_seconds,
        ClayBool is_playing);
} ClayDomainEvaluatorDesc;

/**
 * Canonical custom prim type & scene domain evaluator API ("clay.prim", Host ABI 1.0).
 */
typedef struct ClayPrimApi {
    uint32_t struct_size;

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_prim_type)(
        ClayOwnerToken owner,
        const ClayPrimTypeDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_prim_type)(
        ClayOwnerToken owner,
        const char* type_id);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_domain_evaluator)(
        ClayOwnerToken owner,
        const ClayDomainEvaluatorDesc* desc,
        ClayErrorBuffer* out_error);

    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_domain_evaluator)(
        ClayOwnerToken owner,
        const char* evaluator_id);

    /** Marks the cached local visual bounds of `prim_path` dirty for recomputation. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *notify_local_bounds_dirty)(
        ClayCommandContext* ctx_or_null,
        const char* prim_path);
} ClayPrimApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_PRIM_H */
