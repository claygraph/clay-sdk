/**
 * @file clay_ext/commands.hpp
 * @brief C++20 command registration & execution wrapper over clay_abi/clay_commands.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_commands.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct CommandOutcome {
    bool success = true;
    std::string resultJson = "{}";
    std::vector<uint8_t> undoPayload;
    std::string error;

    static CommandOutcome Ok(std::string json = "{}",
                             std::vector<uint8_t> undo = {}) {
        return CommandOutcome{true, std::move(json), std::move(undo), {}};
    }

    static CommandOutcome Fail(std::string message) {
        return CommandOutcome{false, "{}", {}, std::move(message)};
    }
};

struct CommandSpec {
    std::string id;
    std::string name;
    std::string description;
    std::string category = "Extensions";
    ClayCommandKind kind = CLAY_COMMAND_MUTATION;
    bool undoable = false;
    bool repeatable = false;
    std::string inputSchemaJson;
    std::string resultSchemaJson;
    std::string exampleArgsJson;
    std::string exampleResultJson;

    std::function<CommandOutcome(ClayCommandContext*, std::string_view)> execute;
    std::function<bool(ClayCommandContext*, std::span<const uint8_t>, std::string&)> undo;
    std::function<bool(ClayCommandContext*, std::span<const uint8_t>, std::string&)> redo;
};

/** Owns callback storage for registered commands while the extension is alive. */
class CommandRegistryHandle {
public:
    bool Register(const HostContext& host, CommandSpec spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayCommandsApiV1>(
            CLAY_COMMANDS_INTERFACE_ID, CLAY_COMMANDS_INTERFACE_VERSION);
        if (!api || !api->register_command) {
            error = "Host does not provide clay.commands.v1.";
            return false;
        }
        auto entry = std::make_unique<CommandSpec>(std::move(spec));
        ClayCommandDesc desc{};
        desc.struct_size = sizeof(ClayCommandDesc);
        desc.id = entry->id.c_str();
        desc.name = entry->name.c_str();
        desc.description = entry->description.c_str();
        desc.category = entry->category.c_str();
        desc.kind = static_cast<uint32_t>(entry->kind);
        desc.undoable = entry->undoable ? 1u : 0u;
        desc.repeatable = entry->repeatable ? 1u : 0u;
        desc.input_schema_json =
            entry->inputSchemaJson.empty() ? nullptr : entry->inputSchemaJson.c_str();
        desc.result_schema_json =
            entry->resultSchemaJson.empty() ? nullptr : entry->resultSchemaJson.c_str();
        desc.example_args_json =
            entry->exampleArgsJson.empty() ? nullptr : entry->exampleArgsJson.c_str();
        desc.example_result_json =
            entry->exampleResultJson.empty() ? nullptr : entry->exampleResultJson.c_str();
        desc.user_data = entry.get();
        desc.execute = &ExecuteTrampoline;
        desc.undo = entry->undo ? &UndoTrampoline : nullptr;
        desc.redo = entry->redo ? &RedoTrampoline : nullptr;

        char errBuf[1024]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        const int32_t status = api->register_command(host.Owner(), &desc, &err);
        if (status != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register command.";
            return false;
        }
        entries_.push_back(std::move(entry));
        return true;
    }

    void Clear() noexcept { entries_.clear(); }

private:
    static int32_t CLAY_EXT_CALL ExecuteTrampoline(void* userData,
                                                   ClayCommandContext* ctx,
                                                   ClayStringView argsJson,
                                                   ClayByteWriter* outResult,
                                                   ClayByteWriter* outUndo,
                                                   ClayErrorBuffer* outError) {
        auto* entry = static_cast<CommandSpec*>(userData);
        if (!entry || !entry->execute)
            return CLAY_STATUS_INVALID_ARGUMENT;
        try {
            CommandOutcome outcome = entry->execute(ctx, detail::FromView(argsJson));
            if (!outcome.success) {
                clay_abi_write_error(
                    outError, outcome.error.empty() ? "Command failed." : outcome.error.c_str());
                return CLAY_STATUS_ERROR;
            }
            if (outResult && !outcome.resultJson.empty()) {
                clay_abi_write_str(outResult, outcome.resultJson.data(),
                                   static_cast<uint64_t>(outcome.resultJson.size()));
            }
            if (outUndo && outUndo->write && !outcome.undoPayload.empty()) {
                outUndo->write(outUndo->user_data, outcome.undoPayload.data(),
                               static_cast<uint64_t>(outcome.undoPayload.size()));
            }
            return CLAY_STATUS_OK;
        } catch (const std::exception& ex) {
            clay_abi_write_error(outError, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outError, "Unknown exception in extension command.");
            return CLAY_STATUS_ERROR;
        }
    }

    static int32_t CLAY_EXT_CALL UndoTrampoline(void* userData,
                                                ClayCommandContext* ctx,
                                                ClayByteView undoPayload,
                                                ClayErrorBuffer* outError) {
        auto* entry = static_cast<CommandSpec*>(userData);
        if (!entry || !entry->undo)
            return CLAY_STATUS_OK;
        try {
            std::string error;
            std::span<const uint8_t> bytes =
                (undoPayload.data && undoPayload.size > 0)
                    ? std::span<const uint8_t>(undoPayload.data,
                                               static_cast<size_t>(undoPayload.size))
                    : std::span<const uint8_t>{};
            if (!entry->undo(ctx, bytes, error)) {
                clay_abi_write_error(
                    outError, error.empty() ? "Command undo failed." : error.c_str());
                return CLAY_STATUS_ERROR;
            }
            return CLAY_STATUS_OK;
        } catch (const std::exception& ex) {
            clay_abi_write_error(outError, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outError, "Unknown exception in command undo.");
            return CLAY_STATUS_ERROR;
        }
    }

    static int32_t CLAY_EXT_CALL RedoTrampoline(void* userData,
                                                ClayCommandContext* ctx,
                                                ClayByteView undoPayload,
                                                ClayErrorBuffer* outError) {
        auto* entry = static_cast<CommandSpec*>(userData);
        if (!entry || !entry->redo)
            return CLAY_STATUS_OK;
        try {
            std::string error;
            std::span<const uint8_t> bytes =
                (undoPayload.data && undoPayload.size > 0)
                    ? std::span<const uint8_t>(undoPayload.data,
                                               static_cast<size_t>(undoPayload.size))
                    : std::span<const uint8_t>{};
            if (!entry->redo(ctx, bytes, error)) {
                clay_abi_write_error(
                    outError, error.empty() ? "Command redo failed." : error.c_str());
                return CLAY_STATUS_ERROR;
            }
            return CLAY_STATUS_OK;
        } catch (const std::exception& ex) {
            clay_abi_write_error(outError, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outError, "Unknown exception in command redo.");
            return CLAY_STATUS_ERROR;
        }
    }

    std::vector<std::unique_ptr<CommandSpec>> entries_;
};

inline bool ExecuteCommand(const HostContext& host,
                           ClayCommandContext* ctx,
                           const char* commandId,
                           std::string_view argsJson,
                           std::string* outResultJson = nullptr,
                           std::string* outError = nullptr) {
    const auto* api = host.QueryInterface<ClayCommandsApiV1>(
        CLAY_COMMANDS_INTERFACE_ID, CLAY_COMMANDS_INTERFACE_VERSION);
    if (!api || !api->execute_command) {
        if (outError)
            *outError = "Host does not provide clay.commands.v1.";
        return false;
    }
    std::string result;
    ClayByteWriter writer = detail::StringWriter(result);
    char errBuf[1024]{};
    ClayErrorBuffer err{errBuf, sizeof(errBuf)};
    const int32_t status = api->execute_command(
        ctx, commandId, detail::ToView(argsJson),
        outResultJson ? &writer : nullptr, &err);
    if (status != CLAY_STATUS_OK) {
        if (outError)
            *outError = errBuf[0] ? errBuf : "Command execution failed.";
        return false;
    }
    if (outResultJson)
        *outResultJson = std::move(result);
    return true;
}

} // namespace clay::ext
