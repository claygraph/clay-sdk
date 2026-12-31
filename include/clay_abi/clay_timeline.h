/**
 * @file clay_abi/clay_timeline.h
 * @brief Canonical C11 ABI for timeline playback, scrubbing, simulation
 *        substepping/discontinuity queries, and cache-bar reporting
 *        ("clay.timeline", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 */
#ifndef CLAY_ABI_CLAY_TIMELINE_H
#define CLAY_ABI_CLAY_TIMELINE_H

#include "clay_abi/clay_abi.h"
#include "clay_abi/clay_commands.h"

#define CLAY_IFACE_TIMELINE "clay.timeline"

CLAY_ABI_BEGIN_DECLS

/** Complete timeline and simulation stepping snapshot. */
typedef struct ClayTimelineState {
    uint32_t struct_size;
    uint32_t substep_index;
    uint32_t substep_count;
    ClayBool is_playing;
    ClayBool is_scrubbing;
    ClayBool is_discontinuity;
    ClayBool is_offline_render;
    double current_frame;
    double current_time_seconds;
    double start_frame;
    double end_frame;
    double fps;
    double time_codes_per_second;
    double delta_time_seconds;
    uint64_t timeline_revision;
} ClayTimelineState;

/** Inclusive frame interval for sparse cache validity reporting. */
typedef struct ClayTimelineFrameRange {
    int32_t start_frame;
    int32_t end_frame;
} ClayTimelineFrameRange;

/**
 * Describes a simulation or cache validity range displayed in the Timeline UI.
 * Callers may supply `valid_ranges`, `valid_frame_bitmap`, or neither (meaning
 * the entire `[start_frame, end_frame]` span is valid).
 */
typedef struct ClayTimelineCacheRangeDesc {
    uint32_t struct_size;
    uint32_t valid_range_count;
    const char* cache_id;     /* Stable identifier, e.g. "fluid.flip_0" */
    const char* display_name; /* Human-readable label shown on hover */
    int32_t start_frame;
    int32_t end_frame;
    const ClayTimelineFrameRange* valid_ranges; /* Optional contiguous valid intervals */
    const uint8_t* valid_frame_bitmap;          /* Optional bitset over [start_frame, end_frame] */
    uint64_t valid_frame_bitmap_bytes;
    ClayColor4 bar_color;                       /* Alpha == 0 uses host default theme color */
} ClayTimelineCacheRangeDesc;

/**
 * Canonical timeline subsystem API ("clay.timeline", Host ABI 1.0).
 */
typedef struct ClayTimelineApi {
    uint32_t struct_size;

    /** Queries the current timeline playback, range, and simulation step state. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *get_state)(
        ClayCommandContext* ctx_or_null,
        ClayTimelineState* out_state);

    /** Seeks the active timeline playhead to `frame`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_frame)(
        ClayCommandContext* ctx_or_null,
        double frame);

    /** Sets the active timeline playback frame range `[start_frame, end_frame]`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_range)(
        ClayCommandContext* ctx_or_null,
        double start_frame,
        double end_frame);

    /** Sets the active stage/timeline frame rate (frames per second). */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_fps)(
        ClayCommandContext* ctx_or_null,
        double fps);

    /** Starts or pauses timeline playback. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *set_playing)(
        ClayCommandContext* ctx_or_null,
        ClayBool playing);

    /** Advances or rewinds the timeline playhead by `delta_frames`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *step_frames)(
        ClayCommandContext* ctx_or_null,
        double delta_frames);

    /** Publishes or updates a simulation cache validity bar in the Timeline UI. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *report_cache_range)(
        ClayOwnerToken owner,
        const ClayTimelineCacheRangeDesc* desc,
        ClayErrorBuffer* out_error);

    /** Clears one cache bar by `cache_id_or_null` (or all bars owned by `owner` if NULL). */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *clear_cache_range)(
        ClayOwnerToken owner,
        const char* cache_id_or_null);
} ClayTimelineApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_TIMELINE_H */
