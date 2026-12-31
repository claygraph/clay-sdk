/**
 * @file clay_abi/clay_jobs.h
 * @brief Canonical C11 ABI for background worker jobs, cancellation, progress
 *        reporting, and main-thread handoff ("clay.jobs", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 * All ClayJobsApi functions are CLAY_THREAD_SAFE unless noted otherwise.
 */
#ifndef CLAY_ABI_CLAY_JOBS_H
#define CLAY_ABI_CLAY_JOBS_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_JOBS "clay.jobs"

CLAY_ABI_BEGIN_DECLS

/** Opaque handle referencing a submitted background job (CLAY_INVALID_HANDLE == invalid). */
typedef uint64_t ClayJobHandle;

typedef enum ClayJobState {
    CLAY_JOB_UNKNOWN = 0,
    CLAY_JOB_QUEUED = 1,
    CLAY_JOB_RUNNING = 2,
    CLAY_JOB_COMPLETED = 3,
    CLAY_JOB_CANCELLED = 4,
    CLAY_JOB_FAILED = 5
} ClayJobState;

CLAY_THREAD_MAIN_ONLY
typedef void (CLAY_EXT_CALL *ClayMainThreadCallbackFn)(void* user_data);

CLAY_THREAD_SAFE
typedef void (CLAY_EXT_CALL *ClayJobCleanupFn)(void* user_data);

/** Per-job execution context passed to ClayJobWorkFn on a worker thread. */
typedef struct ClayJobContext {
    uint32_t struct_size;
    uint32_t reserved0;
    ClayJobHandle job_handle;
    void* host_ctx;

    /** Returns CLAY_TRUE if cancellation has been requested for this job. */
    CLAY_THREAD_SAFE
    ClayBool (CLAY_EXT_CALL *is_cancelled)(void* host_ctx);

    /** Reports normalized [0.0, 1.0] progress and an optional status string. */
    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *report_progress)(
        void* host_ctx,
        float progress_0_to_1,
        const char* message_utf8);

    /** Schedules a callback onto Clay Graph's main UI/scene thread. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *post_main_thread)(
        void* host_ctx,
        ClayMainThreadCallbackFn fn,
        void* user_data,
        ClayJobCleanupFn cleanup);
} ClayJobContext;

CLAY_THREAD_EVAL_WORKER
typedef ClayStatus (CLAY_EXT_CALL *ClayJobWorkFn)(
    void* user_data,
    const ClayJobContext* job_ctx,
    ClayErrorBuffer* out_error);

typedef struct ClayJobSubmitDesc {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* name_utf8;
    void* user_data;
    CLAY_THREAD_EVAL_WORKER
    ClayJobWorkFn work;
    /** Optional cleanup invoked after work finishes or if the job is discarded. */
    CLAY_THREAD_SAFE
    ClayJobCleanupFn cleanup;
} ClayJobSubmitDesc;

typedef struct ClayJobStatusView {
    uint32_t struct_size;
    uint32_t state;   /* ClayJobState */
    ClayJobHandle handle;
    float progress;   /* [0.0, 1.0] */
    uint32_t reserved0;
} ClayJobStatusView;

/**
 * Canonical background job subsystem API ("clay.jobs", Host ABI 1.0).
 */
typedef struct ClayJobsApi {
    uint32_t struct_size;

    /** Submits a new worker-pool job owned by `owner`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *submit)(
        ClayOwnerToken owner,
        const ClayJobSubmitDesc* desc,
        ClayJobHandle* out_handle,
        ClayErrorBuffer* out_error);

    /** Requests cooperative cancellation of a submitted job. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *cancel)(
        ClayOwnerToken owner,
        ClayJobHandle handle);

    /** Queries current job state, progress, and optional status message. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *query_status)(
        ClayOwnerToken owner,
        ClayJobHandle handle,
        ClayJobStatusView* out_status,
        ClayByteWriter* out_message_utf8_or_null);

    /** Queries whether cancellation has been requested for `handle`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *is_cancelled)(
        ClayOwnerToken owner,
        ClayJobHandle handle,
        ClayBool* out_cancelled);

    /** Updates progress and status text for `handle`. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *report_progress)(
        ClayOwnerToken owner,
        ClayJobHandle handle,
        float progress_0_to_1,
        const char* message_utf8);

    /** Enqueues a callback to execute on Clay Graph's main UI/scene thread. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *post_main_thread)(
        ClayOwnerToken owner,
        ClayMainThreadCallbackFn fn,
        void* user_data,
        ClayJobCleanupFn cleanup);

    /**
     * Blocks the calling thread until `handle` completes or `timeout_ms` elapses
     * (`timeout_ms == 0xFFFFFFFFu` waits indefinitely). Sets `*out_finished`
     * to CLAY_TRUE if the job reached a terminal state before timing out.
     */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *wait)(
        ClayOwnerToken owner,
        ClayJobHandle handle,
        uint32_t timeout_ms,
        ClayBool* out_finished);
} ClayJobsApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_JOBS_H */
