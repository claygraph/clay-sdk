/**
 * @file clay_abi/clay_commands.h
 * @brief Command registration and invocation interface ("clay.commands.v1").
 *
 * Commands registered here participate automatically in undo/redo history,
 * output-log replay, UI menus/hotkeys, and Clay Graph's MCP automation server.
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_COMMANDS_H
#define CLAY_ABI_CLAY_COMMANDS_H

#include "clay_abi/clay_abi.h"

#define CLAY_COMMANDS_INTERFACE_ID "clay.commands.v1"
#define CLAY_COMMANDS_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef struct ClayCommandContext ClayCommandContext;

typedef enum ClayCommandKind {
    CLAY_COMMAND_MUTATION = 0,
    CLAY_COMMAND_QUERY = 1
} ClayCommandKind;

typedef struct ClayCommandDesc {
    uint32_t struct_size;
    const char* id;
    const char* name;
    const char* description;
    const char* category;
    uint32_t kind;
    uint32_t undoable;
    uint32_t repeatable;
    const char* input_schema_json;   /* Optional JSON schema object; NULL -> empty object */
    const char* result_schema_json;  /* Optional JSON schema object; NULL -> open object */
    const char* example_args_json;   /* Optional JSON object */
    const char* example_result_json; /* Optional JSON object */
    void* user_data;

    int32_t (CLAY_EXT_CALL *execute)(
        void* user_data,
        ClayCommandContext* ctx,
        ClayStringView args_json,
        ClayByteWriter* out_result_json,
        ClayByteWriter* out_undo_payload,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *undo)(
        void* user_data,
        ClayCommandContext* ctx,
        ClayByteView undo_payload,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *redo)(
        void* user_data,
        ClayCommandContext* ctx,
        ClayByteView undo_payload,
        ClayErrorBuffer* out_error);
} ClayCommandDesc;

typedef struct ClayCommandsApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_command)(
        ClayOwnerToken owner,
        const ClayCommandDesc* desc,
        ClayErrorBuffer* out_error);

    int32_t (CLAY_EXT_CALL *unregister_command)(
        ClayOwnerToken owner,
        const char* id);

    /**
     * Executes any registered Clay Graph command by ID with JSON arguments.
     * Pass active `ctx` when invoked inside a command/apply callback, or NULL
     * on the main thread when running top-level host execution.
     */
    int32_t (CLAY_EXT_CALL *execute_command)(
        ClayCommandContext* ctx_or_null,
        const char* id,
        ClayStringView args_json,
        ClayByteWriter* out_result_json,
        ClayErrorBuffer* out_error);
} ClayCommandsApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_COMMANDS_H */
