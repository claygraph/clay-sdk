/**
 * @file clay_jobs.h
 * @brief Public C11 ABI for background worker jobs, cancellation, progress
 *        reporting, and safe main-thread handoff — clay.jobs.v1 (ABI 1.10).
 *
 * Enables mocap Live-Link streamers, external engine sync (Unreal/Unity/Godot),
 * and local ML/ONNX inference workers without blocking Clay Graph's UI/viewport.
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_JOBS_H
#define CLAY_ABI_CLAY_JOBS_H

#include "clay_abi/clay_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CLAY_IFACE_JOBS_V1 "clay.jobs.v1"
#define CLAY_IFACE_JOBS_V1_VERSION 1u

typedef uint64_t ClayJobHandle;

typedef enum ClayJobState {
    CLAY_JOB_UNKNOWN = 0,
    CLAY_JOB_QUEUED = 1,
    CLAY_JOB_RUNNING = 2,
    CLAY_JOB_COMPLETED = 3,
    CLAY_JOB_CANCELLED = 4,
    CLAY_JOB_FAILED = 5
} ClayJobState;

typedef void (CLAY_EXT_CALL* ClayMainThreadCallbackFn)(void* user_data);

typedef void (CLAY_EXT_CALL* ClayJobCleanupFn)(void* user_data);

typedef struct ClayJobContext {
    uint32_t struct_size;
    ClayJobHandle job_handle;
    void* host_ctx;

    int32_t (CLAY_EXT_CALL* is_cancelled)(void* host_ctx);
    void (CLAY_EXT_CALL* report_progress)(void* host_ctx, float progress_0_to_1, const char* message_utf8);
    int32_t (CLAY_EXT_CALL* post_main_thread)(void* host_ctx,
                                              ClayMainThreadCallbackFn fn,
                                              void* user_data,
                                              ClayJobCleanupFn cleanup);
} ClayJobContext;

typedef int32_t (CLAY_EXT_CALL* ClayJobWorkFn)(
    void* user_data,
    const ClayJobContext* job_ctx,
    ClayErrorBuffer* out_error);

typedef struct ClayJobSubmitDesc {
    uint32_t struct_size;
    const char* name_utf8;
    void* user_data;
    ClayJobWorkFn work;
    ClayJobCleanupFn cleanup; /* optional: invoked after work finishes or on discard */
} ClayJobSubmitDesc;

typedef struct ClayJobStatusView {
    uint32_t struct_size;
    ClayJobHandle handle;
    int32_t state;   /* ClayJobState */
    float progress;  /* 0.0 .. 1.0 */
    char message[256];
} ClayJobStatusView;

typedef struct ClayJobsApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL* submit_job)(
        ClayOwnerToken owner,
        const ClayJobSubmitDesc* desc,
        ClayJobHandle* out_handle,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL* cancel_job)(
        ClayOwnerToken owner,
        ClayJobHandle handle);

    int32_t (CLAY_EXT_CALL* query_job)(
        ClayOwnerToken owner,
        ClayJobHandle handle,
        ClayJobStatusView* out_status);

    int32_t (CLAY_EXT_CALL* post_main_thread)(
        ClayOwnerToken owner,
        ClayMainThreadCallbackFn fn,
        void* user_data,
        ClayJobCleanupFn cleanup);
} ClayJobsApiV1;

#ifdef __cplusplus
}
#endif

#endif /* CLAY_ABI_CLAY_JOBS_H */
