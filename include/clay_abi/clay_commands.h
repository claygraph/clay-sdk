/**
 * @file clay_abi/clay_commands.h
 * @brief Canonical C11 ABI for exact-contract command registration, dispatch,
 *        and structured undo/redo ("clay.commands", Host ABI 1.0).
 *
 * Pure C11, zero link libraries, zero STL/C++ ABI dependencies.
 * Commands registered here participate automatically in undo/redo history,
 * output-log replay, UI menus/hotkeys, and Clay Graph's MCP automation server.
 *
 * Threading:
 *   - All registration, execution, and undo/redo entrypoints are
 *     CLAY_THREAD_MAIN_ONLY unless explicitly annotated CLAY_THREAD_SAFE.
 */
#ifndef CLAY_ABI_CLAY_COMMANDS_H
#define CLAY_ABI_CLAY_COMMANDS_H

#include "clay_abi/clay_abi.h"

#define CLAY_IFACE_COMMANDS "clay.commands"

CLAY_ABI_BEGIN_DECLS

/** Opaque host command execution context passed to command callbacks. */
typedef struct ClayCommandContext ClayCommandContext;

typedef enum ClayCommandKind {
    CLAY_COMMAND_MUTATION = 0,
    CLAY_COMMAND_QUERY = 1,
    CLAY_COMMAND_HISTORY_CONTROL = 2,
    CLAY_COMMAND_VIEW_CONTROL = 3,
    CLAY_COMMAND_TOOL_CONTROL = 4
} ClayCommandKind;

typedef enum ClayCommandExecutionMode {
    CLAY_COMMAND_EXECUTION_SYNCHRONOUS = 0,
    CLAY_COMMAND_EXECUTION_ASYNCHRONOUS = 1
} ClayCommandExecutionMode;

/**
 * Declares how host-recorded scene history actions and plugin-supplied
 * undo/redo callbacks interact for a command execution.
 */
typedef enum ClayCommandUndoMode {
    /** Host-recorded scene/mesh history actions own full undo/redo. */
    CLAY_CMD_UNDO_HOST_ONLY = 0,
    /** Plugin undo/redo callbacks own rollback; incidental host actions are discarded. */
    CLAY_CMD_UNDO_PLUGIN_ONLY = 1,
    /** Host unwinds recorded actions first, then invokes plugin undo (reverse on redo). */
    CLAY_CMD_UNDO_HOST_THEN_PLUGIN = 2
} ClayCommandUndoMode;

typedef enum ClayCommandIsolationPolicy {
    CLAY_COMMAND_ISOLATION_ALLOWED = 0,
    CLAY_COMMAND_ISOLATION_REQUIRES_WHOLE_MESH = 1,
    CLAY_COMMAND_ISOLATION_ARGUMENT_DEPENDENT = 2,
    CLAY_COMMAND_ISOLATION_REQUIRES_EXIT_ISOLATION = 3
} ClayCommandIsolationPolicy;

typedef enum ClayCommandAudienceFlags {
    CLAY_CMD_AUDIENCE_DEFAULT = 0u,
    CLAY_CMD_AUDIENCE_PUBLIC = 1u << 0u,
    CLAY_CMD_AUDIENCE_AGENT = 1u << 1u,
    CLAY_CMD_AUDIENCE_INTERNAL = 1u << 2u,
    CLAY_CMD_AUDIENCE_INTERACTIVE = 1u << 3u
} ClayCommandAudienceFlags;

typedef struct ClayCommandIsolationSink {
    uint32_t struct_size;
    uint32_t reserved0;
    void* handle;

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *set_policy)(void* handle, uint32_t policy);

    CLAY_THREAD_MAIN_ONLY
    void (CLAY_EXT_CALL *add_target)(
        void* handle,
        const char* prim_path,
        const char* argument_path);
} ClayCommandIsolationSink;

/**
 * Host-owned structured output record passed to ClayCommandDesc::execute.
 * Eliminates magic JSON sentinel keys and payload prefix strings.
 */
typedef struct ClayCommandOutcome {
    uint32_t struct_size;
    uint32_t undo_mode;            /* ClayCommandUndoMode (default HOST_ONLY) */
    uint32_t status_severity;      /* ClayStatusSeverity (default INFO) */
    uint32_t reserved0;
    uint64_t plugin_history_token; /* Optional plugin-chosen history token */

    /** Writes primary JSON object payload returned by the command. */
    ClayByteWriter* data_json;
    /** Optional: writes canonicalized replay/MCP parameter JSON object. */
    ClayByteWriter* canonical_params_json;
    /** Optional: writes user-facing status bar summary text. */
    ClayByteWriter* status_message;
    /** Optional: overrides the undo stack display label for this invocation. */
    ClayByteWriter* undo_label;
    /** Optional: writes opaque binary payload passed back to undo/redo callbacks. */
    ClayByteWriter* undo_payload;
    /** Optional: writes machine-readable error code when returning non-CLAY_OK. */
    ClayByteWriter* error_code;
    /** Optional: writes JSON Pointer path (e.g. "/radius") on validation error. */
    ClayByteWriter* error_path;
} ClayCommandOutcome;

typedef ClayStatus (CLAY_EXT_CALL *ClayCommandUndoFn)(
    void* user_data,
    ClayCommandContext* ctx,
    ClayByteView undo_payload,
    ClayErrorBuffer* out_error);

typedef void (CLAY_EXT_CALL *ClayCommandUserDataDestroyFn)(void* user_data);

typedef struct ClayCommandDesc {
    uint32_t struct_size;
    uint32_t mutation_kind;        /* ClayCommandKind */
    uint32_t isolation_policy;     /* ClayCommandIsolationPolicy */
    uint32_t audience_flags;       /* ClayCommandAudienceFlags bitmask */
    ClayBool is_query;
    ClayBool is_undoable;
    ClayBool is_repeatable;
    ClayBool supports_batch;

    const char* id;
    const char* display_name;
    const char* description;
    const char* category;
    const char* result_summary;               /* Optional concise summary of result shape */
    const char* input_schema_json;            /* Optional JSON Schema object */
    const char* result_schema_json;           /* Optional JSON Schema object */
    const char* sample_input_json;            /* Optional example input JSON object */
    const char* sample_result_json;           /* Optional example result JSON object */
    const char* additional_result_views_json; /* Optional JSON array of alternate result views */
    void* user_data;

    /** Main-thread command execution callback. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *execute)(
        void* user_data,
        ClayCommandContext* ctx,
        ClayStringView args_json,
        ClayCommandOutcome* out_outcome,
        ClayErrorBuffer* out_error);

    /** Optional main-thread undo callback for PLUGIN_ONLY or HOST_THEN_PLUGIN modes. */
    CLAY_THREAD_MAIN_ONLY
    ClayCommandUndoFn undo;

    /** Optional main-thread redo callback for PLUGIN_ONLY or HOST_THEN_PLUGIN modes. */
    CLAY_THREAD_MAIN_ONLY
    ClayCommandUndoFn redo;

    /**
     * Optional argument-dependent isolation resolver (required when
     * isolation_policy == CLAY_COMMAND_ISOLATION_ARGUMENT_DEPENDENT; also
     * invoked for REQUIRES_WHOLE_MESH / REQUIRES_EXIT_ISOLATION when set).
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *resolve_isolation)(
        void* user_data,
        ClayCommandContext* ctx,
        ClayStringView args_json,
        ClayCommandIsolationSink* out_sink,
        ClayErrorBuffer* out_error);

    /* Optional extended command semantics tail (guarded by struct_size). */
    ClayBool is_paginated;          /* Default CLAY_FALSE; maps to CommandMetadata::paginated */
    uint8_t reserved_tail0[3];
    uint32_t execution_mode;        /* ClayCommandExecutionMode (default SYNCHRONOUS) */
} ClayCommandDesc;

/** Worker-thread control table passed to ClayAsyncCommandWorkFn. */
typedef struct ClayAsyncTaskContext {
    uint32_t struct_size;
    uint32_t reserved0;
    void* host_ctx;

    /** Returns CLAY_TRUE if cancellation was requested for this async command. */
    CLAY_THREAD_SAFE
    ClayBool (CLAY_EXT_CALL *is_cancelled)(void* host_ctx);

    /** Reports normalized [0.0, 1.0] progress and an optional status string. */
    CLAY_THREAD_SAFE
    void (CLAY_EXT_CALL *report_progress)(
        void* host_ctx,
        float progress_0_to_1,
        const char* message_utf8);
} ClayAsyncTaskContext;

CLAY_THREAD_EVAL_WORKER
typedef ClayStatus (CLAY_EXT_CALL *ClayAsyncCommandWorkFn)(
    void* user_data,
    const ClayAsyncTaskContext* task_ctx,
    ClayErrorBuffer* out_error);

CLAY_THREAD_MAIN_ONLY
typedef ClayStatus (CLAY_EXT_CALL *ClayAsyncCommandCommitFn)(
    void* user_data,
    ClayCommandContext* ctx,
    ClayCommandOutcome* out_outcome,
    ClayErrorBuffer* out_error);

CLAY_THREAD_MAIN_ONLY
typedef void (CLAY_EXT_CALL *ClayAsyncCommandCancelFn)(void* user_data);

/** Descriptor passed to ClayCommandsApi::submit_async inside execute. */
typedef struct ClayAsyncCommandDesc {
    uint32_t struct_size;
    uint32_t visible_delay_ms;        /* UI progress delay before showing task card */
    ClayBool show_cancel_button;      /* Whether task overlay exposes a cancel button */
    uint8_t reserved0[3];
    uint32_t reserved1;
    const char* task_label_utf8;      /* Human-readable background task label */
    const char* display_name_utf8;    /* History entry label (optional) */
    ClayStringView canonical_params_json; /* Optional canonicalized replay JSON */
    void* user_data;
    CLAY_THREAD_EVAL_WORKER
    ClayAsyncCommandWorkFn work;
    CLAY_THREAD_MAIN_ONLY
    ClayAsyncCommandCommitFn commit;
    CLAY_THREAD_MAIN_ONLY
    ClayAsyncCommandCancelFn on_cancel; /* Optional */
    CLAY_THREAD_SAFE
    ClayCommandUserDataDestroyFn destroy_user_data; /* Optional */
} ClayAsyncCommandDesc;

/** Target prim reference for ClayCommandsApi::check_isolation. */
typedef struct ClayCommandIsolationTarget {
    const char* prim_path;
    const char* argument_path;        /* Optional JSON Pointer (defaults to "/meshId") */
} ClayCommandIsolationTarget;

/** Descriptor for pushing a plugin-owned undo/redo entry onto host history. */
typedef struct ClayHistoryEntryDesc {
    uint32_t struct_size;
    uint32_t reserved0;
    const char* label;
    ClayByteView undo_payload;
    void* user_data;
    CLAY_THREAD_MAIN_ONLY
    ClayCommandUndoFn undo;
    CLAY_THREAD_MAIN_ONLY
    ClayCommandUndoFn redo;
    CLAY_THREAD_MAIN_ONLY
    ClayCommandUserDataDestroyFn destroy_user_data;
} ClayHistoryEntryDesc;

/**
 * Canonical command subsystem API ("clay.commands", Host ABI 1.0).
 */
typedef struct ClayCommandsApi {
    uint32_t struct_size;

    /** Registers a command owned by `owner`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_command)(
        ClayOwnerToken owner,
        const ClayCommandDesc* desc,
        ClayErrorBuffer* out_error);

    /** Unregisters a previously registered command owned by `owner`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *unregister_command)(
        ClayOwnerToken owner,
        const char* id);

    /**
     * Executes any registered Clay Graph command by ID with JSON arguments.
     * Pass active `ctx` when invoked inside a command/apply callback, or NULL
     * on the main thread for top-level execution.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *execute_command)(
        ClayCommandContext* ctx_or_null,
        const char* id,
        ClayStringView args_json,
        ClayByteWriter* out_result_json,
        ClayErrorBuffer* out_error);

    /**
     * Writes the requested semantic result view name for the active command
     * context (e.g. "receipt" or "full"), or "default" when `ctx_or_null` is NULL.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *get_result_view)(
        ClayCommandContext* ctx_or_null,
        ClayByteWriter* out_view_utf8);

    /** Queries whether a command with `id` is currently registered. */
    CLAY_THREAD_SAFE
    ClayStatus (CLAY_EXT_CALL *has_command)(
        const char* id,
        ClayBool* out_exists);

    /**
     * Appends a plugin-owned undo/redo history entry to the active command
     * context (or top-level host undo stack when `ctx_or_null` is NULL).
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *register_history_entry)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx_or_null,
        const ClayHistoryEntryDesc* desc,
        ClayErrorBuffer* out_error);

    /** Removes all undo/redo history entries matching any of `history_ids`. */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *remove_history_actions_by_id)(
        ClayCommandContext* ctx_or_null,
        const char* const* history_ids,
        uint64_t count);

    /**
     * Starts an asynchronous command bound to the active command execution `ctx`,
     * runs `desc->work` on the host background TaskSystem, and executes `desc->commit`
     * on the owner thread via CommandExecutor's async continuation lane.
     *
     * Must be invoked on the main thread inside `ClayCommandDesc::execute`.
     * On success, the caller returns CLAY_OK with its pending outcome and the
     * host attaches the async job handle/ID to the returned CommandResult.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *submit_async)(
        ClayOwnerToken owner,
        ClayCommandContext* ctx,
        const ClayAsyncCommandDesc* desc,
        ClayByteWriter* out_job_id_utf8_or_null,
        ClayErrorBuffer* out_error);

    /**
     * Runs host-authoritative isolation preflight for `policy` and `targets`.
     * Intended for async commit callbacks that must re-verify isolation
     * immediately before mutating scene geometry.
     */
    CLAY_THREAD_MAIN_ONLY
    ClayStatus (CLAY_EXT_CALL *check_isolation)(
        ClayCommandContext* ctx_or_null,
        uint32_t policy, /* ClayCommandIsolationPolicy */
        const ClayCommandIsolationTarget* targets,
        uint64_t target_count,
        ClayErrorBuffer* out_error);
} ClayCommandsApi;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_COMMANDS_H */
