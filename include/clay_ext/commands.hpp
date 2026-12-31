/**
 * @file clay_ext/commands.hpp
 * @brief C++20 RAII command registration and dispatch wrapper over
 *        clay_abi/clay_commands.h ("clay.commands", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_commands.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/json.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct CommandOutcome {
    bool success = true;
    std::string dataJson = "{}";
    std::string canonicalParamsJson;
    std::string statusMessage;
    ClayStatusSeverity statusSeverity = CLAY_SEVERITY_INFO;
    ClayCommandUndoMode undoMode = CLAY_CMD_UNDO_HOST_ONLY;
    std::string undoLabel;
    uint64_t pluginHistoryToken = 0u;
    std::vector<uint8_t> undoPayload;
    std::string error;
    std::string errorCode;
    std::string errorPath;

    static CommandOutcome Ok(std::string json = "{}",
                             std::vector<uint8_t> undo = {},
                             ClayCommandUndoMode mode = CLAY_CMD_UNDO_HOST_ONLY) {
        CommandOutcome out;
        out.success = true;
        out.dataJson = std::move(json);
        out.undoPayload = std::move(undo);
        out.undoMode = mode;
        return out;
    }

    static CommandOutcome OkJson(const Json& data,
                                 std::vector<uint8_t> undo = {},
                                 ClayCommandUndoMode mode = CLAY_CMD_UNDO_HOST_ONLY) {
        return Ok(data.Dump(), std::move(undo), mode);
    }

    static CommandOutcome Fail(std::string message,
                               std::string code = {},
                               std::string path = {}) {
        CommandOutcome out;
        out.success = false;
        out.error = std::move(message);
        out.errorCode = std::move(code);
        out.errorPath = std::move(path);
        return out;
    }
};

struct CommandSpec {
    std::string id;
    std::string displayName;
    std::string description;
    std::string category = "Extensions";
    std::string resultSummary;
    ClayCommandKind mutationKind = CLAY_COMMAND_MUTATION;
    bool isQuery = false;
    bool isUndoable = false;
    bool isRepeatable = false;
    bool supportsBatch = false;
    bool isPaginated = false;
    ClayCommandExecutionMode executionMode = CLAY_COMMAND_EXECUTION_SYNCHRONOUS;
    std::string inputSchemaJson;
    std::string resultSchemaJson;
    std::string sampleInputJson;
    std::string sampleResultJson;
    std::string additionalResultViewsJson;
    uint32_t isolationPolicy = CLAY_COMMAND_ISOLATION_ALLOWED;
    uint32_t audienceFlags = CLAY_CMD_AUDIENCE_DEFAULT;

    std::function<CommandOutcome(ClayCommandContext*, std::string_view)> execute;
    std::function<Result<void>(ClayCommandContext*, std::span<const uint8_t>)> undo;
    std::function<Result<void>(ClayCommandContext*, std::span<const uint8_t>)> redo;
    std::function<Result<void>(ClayCommandContext*, std::string_view, ClayCommandIsolationSink&)>
        resolveIsolation;
};

/** Precision-preserving 3D vector default value for declarative CmdParams::Vec3(). */
struct CmdVec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    constexpr CmdVec3() noexcept = default;
    constexpr CmdVec3(double x_, double y_, double z_) noexcept
        : x(x_), y(y_), z(z_) {}
    constexpr CmdVec3(clay::ext::Vec3 v) noexcept
        : x(static_cast<double>(v.x)),
          y(static_cast<double>(v.y)),
          z(static_cast<double>(v.z)) {}

    constexpr clay::ext::Vec3 ToVec3() const noexcept {
        return clay::ext::Vec3{
            static_cast<float>(x),
            static_cast<float>(y),
            static_cast<float>(z)
        };
    }
};

class CmdParams;

/** Validated, default-populated command arguments produced by CmdParams::Parse(). */
class ParsedCmdArgs {
public:
    bool Has(std::string_view name) const noexcept {
        const auto it = present_.find(name);
        return it != present_.end() && it->second;
    }

    std::string String(std::string_view name, std::string_view fallback = {}) const {
        const Json* v = values_.Get(name);
        return (v && v->IsString()) ? v->AsString() : std::string(fallback);
    }

    float Float(std::string_view name, float fallback = 0.0f) const noexcept {
        const Json* v = values_.Get(name);
        return (v && v->IsNumber()) ? static_cast<float>(v->AsDouble()) : fallback;
    }

    double Double(std::string_view name, double fallback = 0.0) const noexcept {
        const Json* v = values_.Get(name);
        return (v && v->IsNumber()) ? v->AsDouble() : fallback;
    }

    int64_t Int(std::string_view name, int64_t fallback = 0) const noexcept {
        const Json* v = values_.Get(name);
        return (v && v->IsNumber()) ? v->AsInt(fallback) : fallback;
    }

    bool Bool(std::string_view name, bool fallback = false) const noexcept {
        const Json* v = values_.Get(name);
        return (v && v->IsBool()) ? v->AsBool() : fallback;
    }

    clay::ext::Vec3 Vec3(std::string_view name,
                         clay::ext::Vec3 fallback = {}) const noexcept {
        return values_.Vec3(name, fallback);
    }

    const Json& ValuesJson() const noexcept { return values_; }
    const Json& RawJson() const noexcept { return raw_; }

private:
    friend class CmdParams;
    Json values_ = Json::Object();
    Json raw_ = Json::Object();
    std::map<std::string, bool, std::less<>> present_;
};

/**
 * Single-source-of-truth declarative command parameter specification.
 *
 * Defines strict Draft-07 input schema (`additionalProperties: false`,
 * integer/number bounds, enums, 3-element vectors), matching sample input JSON,
 * and runtime type/range/enum validation in one fluent declaration.
 */
class CmdParams {
public:
    using ParsedArgs = ParsedCmdArgs;

    CmdParams& String(std::string name,
                      std::string defaultValue = {},
                      bool required = false,
                      std::string description = {},
                      int64_t minLength = -1,
                      int64_t maxLength = -1) {
        ParamDef def;
        def.name = std::move(name);
        def.kind = ParamKind::String;
        def.required = required;
        def.description = std::move(description);
        def.defaultString = std::move(defaultValue);
        def.minLength = minLength;
        def.maxLength = maxLength;
        UpsertParam(std::move(def));
        return *this;
    }

    CmdParams& PrimPath(std::string name,
                        std::string defaultValue = "/World",
                        bool required = true,
                        std::string description = "Absolute USD prim path.") {
        ParamDef def;
        def.name = std::move(name);
        def.kind = ParamKind::PrimPath;
        def.required = required;
        def.description = std::move(description);
        def.defaultString = std::move(defaultValue);
        def.minLength = 1;
        UpsertParam(std::move(def));
        return *this;
    }

    CmdParams& Float(std::string name,
                     double defaultValue = 0.0,
                     std::optional<double> minVal = std::nullopt,
                     std::optional<double> maxVal = std::nullopt,
                     bool required = false,
                     std::string description = {}) {
        ParamDef def;
        def.name = std::move(name);
        def.kind = ParamKind::Float;
        def.required = required;
        def.description = std::move(description);
        def.defaultFloat = defaultValue;
        def.floatMin = minVal;
        def.floatMax = maxVal;
        UpsertParam(std::move(def));
        return *this;
    }

    CmdParams& Int(std::string name,
                   int64_t defaultValue = 0,
                   int64_t minVal = schema::kJsonSafeIntMin,
                   int64_t maxVal = schema::kJsonSafeIntMax,
                   bool required = false,
                   std::string description = {}) {
        ParamDef def;
        def.name = std::move(name);
        def.kind = ParamKind::Int;
        def.required = required;
        def.description = std::move(description);
        def.defaultInt = defaultValue;
        def.intMin = minVal;
        def.intMax = maxVal;
        UpsertParam(std::move(def));
        return *this;
    }

    CmdParams& Bool(std::string name,
                    bool defaultValue = false,
                    bool required = false,
                    std::string description = {}) {
        ParamDef def;
        def.name = std::move(name);
        def.kind = ParamKind::Bool;
        def.required = required;
        def.description = std::move(description);
        def.defaultBool = defaultValue;
        UpsertParam(std::move(def));
        return *this;
    }

    CmdParams& Vec3(std::string name,
                    CmdVec3 defaultValue = {},
                    bool required = false,
                    std::string description = {}) {
        ParamDef def;
        def.name = std::move(name);
        def.kind = ParamKind::Vec3;
        def.required = required;
        def.description = std::move(description);
        def.defaultVec3 = defaultValue;
        UpsertParam(std::move(def));
        return *this;
    }

    CmdParams& Enum(std::string name,
                    std::vector<std::string> allowedValues,
                    std::string defaultValue = {},
                    bool required = false,
                    std::string description = {}) {
        ParamDef def;
        def.name = std::move(name);
        def.kind = ParamKind::Enum;
        def.required = required;
        def.description = std::move(description);
        def.allowedValues = std::move(allowedValues);
        if (defaultValue.empty() && !def.allowedValues.empty()) {
            def.defaultString = def.allowedValues.front();
        } else {
            def.defaultString = std::move(defaultValue);
        }
        UpsertParam(std::move(def));
        return *this;
    }

    Json Schema() const {
        Json props = Json::Object();
        Json reqArr = Json::Array();
        for (const ParamDef& p : params_) {
            Json prop;
            switch (p.kind) {
                case ParamKind::String:
                    prop = schema::String(p.description, p.minLength, p.maxLength);
                    break;
                case ParamKind::PrimPath:
                    prop = schema::PrimPath(p.description);
                    break;
                case ParamKind::Float:
                    prop = schema::Number(p.floatMin, p.floatMax, p.description);
                    break;
                case ParamKind::Int:
                    prop = schema::Int(p.intMin, p.intMax, p.description);
                    break;
                case ParamKind::Bool:
                    prop = schema::Bool(p.description);
                    break;
                case ParamKind::Vec3:
                    prop = schema::Vec3(p.description);
                    break;
                case ParamKind::Enum: {
                    prop = Json::Object({{"type", "string"}});
                    Json enumArr = Json::Array();
                    for (const std::string& v : p.allowedValues) {
                        enumArr.Push(v);
                    }
                    prop.Set("enum", std::move(enumArr));
                    if (!p.description.empty()) {
                        prop.Set("description", p.description);
                    }
                    break;
                }
            }
            props.Set(p.name, std::move(prop));
            if (p.required) {
                reqArr.Push(p.name);
            }
        }
        return Json::Object({
            {"type", "object"},
            {"properties", std::move(props)},
            {"required", std::move(reqArr)},
            {"additionalProperties", false}
        });
    }

    std::string SchemaJson() const { return Schema().Dump(); }

    Json Sample() const {
        Json sample = Json::Object();
        for (const ParamDef& p : params_) {
            sample.Set(p.name, DefaultValueJson(p));
        }
        return sample;
    }

    std::string SampleJson() const { return Sample().Dump(); }

    void ApplyTo(CommandSpec& spec) const {
        spec.inputSchemaJson = SchemaJson();
        spec.sampleInputJson = SampleJson();
    }

    bool Parse(std::string_view argsJson,
               ParsedArgs& out,
               std::string* outError = nullptr,
               std::string* outErrorPath = nullptr) const {
        out = ParsedArgs{};
        if (outError) {
            outError->clear();
        }
        if (outErrorPath) {
            outErrorPath->clear();
        }

        auto fail = [&](std::string msg, std::string path = {}) -> bool {
            if (outError) {
                *outError = std::move(msg);
            }
            if (outErrorPath) {
                *outErrorPath = std::move(path);
            }
            return false;
        };

        const bool blank =
            std::all_of(argsJson.begin(), argsJson.end(), [](char c) {
                const unsigned char ch = static_cast<unsigned char>(c);
                return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
            });

        Json root = Json::Object();
        if (!blank) {
            std::string parseErr;
            if (!Json::Parse(argsJson, root, &parseErr)) {
                return fail("Invalid JSON arguments: " + parseErr);
            }
            if (!root.IsObject()) {
                return fail("Command arguments must be a JSON object.");
            }
        }

        // Enforce strict additionalProperties: false.
        for (const auto& [key, unusedVal] : root.AsObject()) {
            (void)unusedVal;
            const bool known = std::any_of(
                params_.begin(), params_.end(),
                [&](const ParamDef& p) { return p.name == key; });
            if (!known) {
                return fail("Unknown argument: '" + key + "'.", "/" + key);
            }
        }

        Json values = Json::Object();
        std::map<std::string, bool, std::less<>> present;
        for (const ParamDef& p : params_) {
            const Json* val = root.Get(p.name);
            if (!val || val->IsNull()) {
                if (p.required) {
                    return fail("Missing required argument: '" + p.name + "'.",
                                "/" + p.name);
                }
                values.Set(p.name, DefaultValueJson(p));
                present.emplace(p.name, false);
                continue;
            }

            const std::string fieldPath = "/" + p.name;
            switch (p.kind) {
                case ParamKind::String:
                case ParamKind::PrimPath: {
                    if (!val->IsString()) {
                        return fail("Argument '" + p.name + "' must be a string.", fieldPath);
                    }
                    const std::string s = val->AsString();
                    const int64_t len = static_cast<int64_t>(s.size());
                    if (p.minLength >= 0 && len < p.minLength) {
                        return fail("Argument '" + p.name + "' is shorter than minLength.", fieldPath);
                    }
                    if (p.maxLength >= 0 && len > p.maxLength) {
                        return fail("Argument '" + p.name + "' exceeds maxLength.", fieldPath);
                    }
                    if (p.kind == ParamKind::PrimPath && (s.empty() || s[0] != '/')) {
                        return fail("Argument '" + p.name + "' must be an absolute USD prim path starting with '/'.",
                                    fieldPath);
                    }
                    values.Set(p.name, Json(s));
                    break;
                }
                case ParamKind::Float: {
                    if (!val->IsNumber()) {
                        return fail("Argument '" + p.name + "' must be a number.", fieldPath);
                    }
                    const double d = val->AsDouble();
                    if (!std::isfinite(d)) {
                        return fail("Argument '" + p.name + "' must be a finite number.", fieldPath);
                    }
                    if (p.floatMin.has_value() && d < *p.floatMin) {
                        return fail("Argument '" + p.name + "' is below minimum value.", fieldPath);
                    }
                    if (p.floatMax.has_value() && d > *p.floatMax) {
                        return fail("Argument '" + p.name + "' exceeds maximum value.", fieldPath);
                    }
                    values.Set(p.name, Json(d));
                    break;
                }
                case ParamKind::Int: {
                    int64_t iv = 0;
                    if (val->IsInt()) {
                        iv = val->AsInt();
                    } else if (val->IsDouble()) {
                        const double d = val->AsDouble();
                        if (!std::isfinite(d) || std::trunc(d) != d ||
                            d < static_cast<double>((std::numeric_limits<int64_t>::min)()) ||
                            d >= 9223372036854775808.0) {
                            return fail("Argument '" + p.name + "' must be an integer.", fieldPath);
                        }
                        iv = static_cast<int64_t>(d);
                    } else {
                        return fail("Argument '" + p.name + "' must be an integer.", fieldPath);
                    }
                    if (iv < p.intMin || iv > p.intMax) {
                        return fail("Argument '" + p.name + "' is out of allowed integer range.", fieldPath);
                    }
                    values.Set(p.name, Json(iv));
                    break;
                }
                case ParamKind::Bool: {
                    if (!val->IsBool()) {
                        return fail("Argument '" + p.name + "' must be a boolean.", fieldPath);
                    }
                    values.Set(p.name, Json(val->AsBool()));
                    break;
                }
                case ParamKind::Vec3: {
                    if (!val->IsArray()) {
                        return fail("Argument '" + p.name + "' must be a 3-element number array.", fieldPath);
                    }
                    const Json::ArrayType& arr = val->AsArray();
                    if (arr.size() != 3u) {
                        return fail("Argument '" + p.name + "' must contain exactly 3 numbers.", fieldPath);
                    }
                    Json vecArr = Json::Array();
                    for (size_t i = 0u; i < 3u; ++i) {
                        if (!arr[i].IsNumber() || !std::isfinite(arr[i].AsDouble())) {
                            return fail("Argument '" + p.name + "' elements must be finite numbers.",
                                        fieldPath + "/" + std::to_string(i));
                        }
                        vecArr.Push(Json(arr[i].AsDouble()));
                    }
                    values.Set(p.name, std::move(vecArr));
                    break;
                }
                case ParamKind::Enum: {
                    if (!val->IsString()) {
                        return fail("Argument '" + p.name + "' must be a string enum value.", fieldPath);
                    }
                    const std::string s = val->AsString();
                    if (std::find(p.allowedValues.begin(), p.allowedValues.end(), s) ==
                        p.allowedValues.end()) {
                        return fail("Argument '" + p.name + "' has invalid enum value '" + s + "'.",
                                    fieldPath);
                    }
                    values.Set(p.name, Json(s));
                    break;
                }
            }
            present.emplace(p.name, true);
        }

        out.values_ = std::move(values);
        out.raw_ = std::move(root);
        out.present_ = std::move(present);
        return true;
    }

private:
    enum class ParamKind {
        String,
        PrimPath,
        Float,
        Int,
        Bool,
        Vec3,
        Enum
    };

    struct ParamDef {
        std::string name;
        ParamKind kind = ParamKind::String;
        bool required = false;
        std::string description;
        std::string defaultString;
        double defaultFloat = 0.0;
        std::optional<double> floatMin;
        std::optional<double> floatMax;
        int64_t defaultInt = 0;
        int64_t intMin = schema::kJsonSafeIntMin;
        int64_t intMax = schema::kJsonSafeIntMax;
        bool defaultBool = false;
        CmdVec3 defaultVec3{};
        int64_t minLength = -1;
        int64_t maxLength = -1;
        std::vector<std::string> allowedValues;
    };

    static Json DefaultValueJson(const ParamDef& p) {
        switch (p.kind) {
            case ParamKind::String:
            case ParamKind::PrimPath:
            case ParamKind::Enum:
                return Json(p.defaultString);
            case ParamKind::Float:
                return Json(p.defaultFloat);
            case ParamKind::Int:
                return Json(p.defaultInt);
            case ParamKind::Bool:
                return Json(p.defaultBool);
            case ParamKind::Vec3:
                return Json::Array({
                    Json(p.defaultVec3.x),
                    Json(p.defaultVec3.y),
                    Json(p.defaultVec3.z)
                });
        }
        return Json::Null();
    }

    void UpsertParam(ParamDef def) {
        for (ParamDef& existing : params_) {
            if (existing.name == def.name) {
                existing = std::move(def);
                return;
            }
        }
        params_.push_back(std::move(def));
    }

    std::vector<ParamDef> params_;
};

/** Borrowed view of ClayAsyncTaskContext passed to an async command's worker callback. */
class AsyncTaskContext {
public:
    explicit AsyncTaskContext(const ClayAsyncTaskContext* raw) noexcept : raw_(raw) {}

    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayAsyncTaskContext);
    }

    bool IsCancelled() const noexcept {
        return Valid() && raw_->is_cancelled &&
               raw_->is_cancelled(raw_->host_ctx) != CLAY_FALSE;
    }

    void ReportProgress(float progress0To1,
                        const char* messageUtf8 = "") const noexcept {
        if (Valid() && raw_->report_progress) {
            raw_->report_progress(
                raw_->host_ctx, progress0To1, messageUtf8 ? messageUtf8 : "");
        }
    }

private:
    const ClayAsyncTaskContext* raw_ = nullptr;
};

/** Declarative specification for Commands::SubmitAsync(). */
struct AsyncCommandSpec {
    std::string taskLabel;
    std::string displayName;
    std::string canonicalParamsJson;
    uint32_t visibleDelayMs = 0u;
    bool showCancelButton = true;
    std::function<Result<void>(const AsyncTaskContext&)> work;
    std::function<CommandOutcome(ClayCommandContext*)> commit;
    std::function<void()> onCancel;
};

/** Explicit target prim identity for Commands::CheckIsolation(). */
struct CommandIsolationTarget {
    std::string primPath;
    std::string argumentPath = "/meshId";
};

namespace detail {

inline ClayStatus WriteCommandOutcomeToAbi(const CommandOutcome& outcome,
                                           ClayCommandOutcome* outOutcome,
                                           ClayErrorBuffer* outError) {
    if (!outOutcome) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    outOutcome->undo_mode = static_cast<uint32_t>(outcome.undoMode);
    outOutcome->status_severity = static_cast<uint32_t>(outcome.statusSeverity);
    outOutcome->plugin_history_token = outcome.pluginHistoryToken;

    if (!outcome.success) {
        if (outOutcome->error_code && !outcome.errorCode.empty()) {
            (void)clay_write_str(outOutcome->error_code,
                                 outcome.errorCode.data(),
                                 static_cast<uint64_t>(outcome.errorCode.size()));
        }
        if (outOutcome->error_path && !outcome.errorPath.empty()) {
            (void)clay_write_str(outOutcome->error_path,
                                 outcome.errorPath.data(),
                                 static_cast<uint64_t>(outcome.errorPath.size()));
        }
        clay_write_error(
            outError,
            outcome.error.empty() ? "Command failed." : outcome.error.c_str());
        return CLAY_ERR_UNKNOWN;
    }

    if (outOutcome->data_json && !outcome.dataJson.empty()) {
        const ClayStatus st = clay_write_str(
            outOutcome->data_json, outcome.dataJson.data(),
            static_cast<uint64_t>(outcome.dataJson.size()));
        if (st != CLAY_OK) {
            return st;
        }
    }
    if (outOutcome->canonical_params_json && !outcome.canonicalParamsJson.empty()) {
        const ClayStatus st = clay_write_str(
            outOutcome->canonical_params_json,
            outcome.canonicalParamsJson.data(),
            static_cast<uint64_t>(outcome.canonicalParamsJson.size()));
        if (st != CLAY_OK) {
            return st;
        }
    }
    if (outOutcome->status_message && !outcome.statusMessage.empty()) {
        const ClayStatus st = clay_write_str(
            outOutcome->status_message,
            outcome.statusMessage.data(),
            static_cast<uint64_t>(outcome.statusMessage.size()));
        if (st != CLAY_OK) {
            return st;
        }
    }
    if (outOutcome->undo_label && !outcome.undoLabel.empty()) {
        const ClayStatus st = clay_write_str(
            outOutcome->undo_label,
            outcome.undoLabel.data(),
            static_cast<uint64_t>(outcome.undoLabel.size()));
        if (st != CLAY_OK) {
            return st;
        }
    }
    if (outOutcome->undo_payload && outOutcome->undo_payload->write &&
        !outcome.undoPayload.empty()) {
        const ClayStatus st = outOutcome->undo_payload->write(
            outOutcome->undo_payload->user_data,
            outcome.undoPayload.data(),
            static_cast<uint64_t>(outcome.undoPayload.size()));
        if (st != CLAY_OK) {
            return st;
        }
    }
    return CLAY_OK;
}

} // namespace detail

/** Stateless client over ClayCommandsApi ("clay.commands"). */
class Commands {
public:
    Commands() noexcept = default;
    explicit Commands(const HostContext& host) noexcept
        : owner_(host.Owner()),
          api_(host.QueryInterface<ClayCommandsApi>(CLAY_IFACE_COMMANDS)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayCommandsApi* Raw() const noexcept { return api_; }

    Result<std::string> Execute(ClayCommandContext* ctx,
                                const char* commandId,
                                std::string_view argsJson = "{}") const {
        if (!api_ || !api_->execute_command) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.commands.");
        }
        if (!commandId || !*commandId) {
            return Result<std::string>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Command ID must be non-empty.");
        }
        StringByteWriter resultWriter;
        ErrorScope err;
        const ClayStatus st = api_->execute_command(
            ctx, commandId, detail::ToView(argsJson), resultWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Command execution failed.");
        }
        return Result<std::string>::Success(resultWriter.Take());
    }

    Result<std::string> ExecuteJson(ClayCommandContext* ctx,
                                    const char* commandId,
                                    const Json& args) const {
        const std::string dumped = args.Dump();
        return Execute(ctx, commandId, std::string_view(dumped));
    }

    std::string GetResultView(ClayCommandContext* ctx) const {
        if (!api_ || !api_->get_result_view) {
            return "default";
        }
        StringByteWriter writer;
        if (api_->get_result_view(ctx, writer.Raw()) != CLAY_OK ||
            writer.Str().empty()) {
            return "default";
        }
        return writer.Take();
    }

    bool HasCommand(const char* commandId) const noexcept {
        if (!api_ || !api_->has_command || !commandId || !*commandId) {
            return false;
        }
        ClayBool exists = CLAY_FALSE;
        return api_->has_command(commandId, &exists) == CLAY_OK &&
               exists != CLAY_FALSE;
    }

    Result<void> RegisterHistoryEntry(
        ClayCommandContext* ctx,
        const char* label,
        std::span<const uint8_t> undoPayload,
        std::function<Result<void>(ClayCommandContext*, std::span<const uint8_t>)> undoFn,
        std::function<Result<void>(ClayCommandContext*, std::span<const uint8_t>)> redoFn) const {
        if (!api_ || !api_->register_history_entry || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide register_history_entry.");
        }
        struct Holder {
            std::function<Result<void>(ClayCommandContext*, std::span<const uint8_t>)> undo;
            std::function<Result<void>(ClayCommandContext*, std::span<const uint8_t>)> redo;
        };
        auto holder = std::make_unique<Holder>(Holder{std::move(undoFn), std::move(redoFn)});
        ClayHistoryEntryDesc desc{};
        desc.struct_size = sizeof(ClayHistoryEntryDesc);
        desc.label = label ? label : "Plugin Action";
        desc.undo_payload = detail::ToByteView(undoPayload);
        desc.user_data = holder.get();
        desc.undo = holder->undo ? +[](void* ud,
                                       ClayCommandContext* c,
                                       ClayByteView payload,
                                       ClayErrorBuffer* err) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !h->undo) {
                return CLAY_OK;
            }
            try {
                auto r = h->undo(c, detail::FromByteView(payload));
                if (!r) {
                    clay_write_error(err, r.Message().empty() ? "Undo failed." : r.Message().c_str());
                    return r.Status();
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(err, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(err, "Unknown exception in history undo.");
                return CLAY_ERR_UNKNOWN;
            }
        } : nullptr;
        desc.redo = holder->redo ? +[](void* ud,
                                       ClayCommandContext* c,
                                       ClayByteView payload,
                                       ClayErrorBuffer* err) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !h->redo) {
                return CLAY_OK;
            }
            try {
                auto r = h->redo(c, detail::FromByteView(payload));
                if (!r) {
                    clay_write_error(err, r.Message().empty() ? "Redo failed." : r.Message().c_str());
                    return r.Status();
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(err, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(err, "Unknown exception in history redo.");
                return CLAY_ERR_UNKNOWN;
            }
        } : nullptr;
        desc.destroy_user_data = +[](void* ud) {
            delete static_cast<Holder*>(ud);
        };

        ErrorScope err;
        const ClayStatus st = api_->register_history_entry(owner_, ctx, &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register history entry.");
        }
        (void)holder.release();
        return Result<void>::Success();
    }

    Result<void> RemoveHistoryActionsById(
        std::span<const char* const> historyIds,
        ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->remove_history_actions_by_id) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.commands.");
        }
        if (historyIds.empty()) {
            return Result<void>::Success();
        }
        const ClayStatus st = api_->remove_history_actions_by_id(
            ctx, historyIds.data(), static_cast<uint64_t>(historyIds.size()));
        if (st != CLAY_OK) {
            return Result<void>::Fail(st, "Failed to remove history actions by ID.");
        }
        return Result<void>::Success();
    }

    Result<std::string> SubmitAsync(ClayCommandContext* ctx,
                                    AsyncCommandSpec spec) const {
        constexpr size_t kReqSize =
            offsetof(ClayCommandsApi, submit_async) + sizeof(api_->submit_async);
        if (!api_ || api_->struct_size < kReqSize || !api_->submit_async || !owner_) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.commands::submit_async.");
        }
        if (!ctx || !spec.work || !spec.commit) {
            return Result<std::string>::Fail(
                CLAY_ERR_INVALID_ARGUMENT,
                "SubmitAsync requires active ClayCommandContext, work callback, and commit callback.");
        }
        struct Holder {
            std::function<Result<void>(const AsyncTaskContext&)> work;
            std::function<CommandOutcome(ClayCommandContext*)> commit;
            std::function<void()> onCancel;
        };
        auto holder = std::make_unique<Holder>(Holder{
            std::move(spec.work),
            std::move(spec.commit),
            std::move(spec.onCancel),
        });

        ClayAsyncCommandDesc desc{};
        desc.struct_size = sizeof(ClayAsyncCommandDesc);
        desc.visible_delay_ms = spec.visibleDelayMs;
        desc.show_cancel_button = spec.showCancelButton ? CLAY_TRUE : CLAY_FALSE;
        desc.task_label_utf8 = spec.taskLabel.empty() ? nullptr : spec.taskLabel.c_str();
        desc.display_name_utf8 = spec.displayName.empty() ? nullptr : spec.displayName.c_str();
        desc.canonical_params_json = detail::ToView(spec.canonicalParamsJson);
        desc.user_data = holder.get();
        desc.work = +[](void* ud,
                        const ClayAsyncTaskContext* taskCtx,
                        ClayErrorBuffer* err) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !h->work || !taskCtx) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                auto r = h->work(AsyncTaskContext(taskCtx));
                if (!r) {
                    clay_write_error(
                        err, r.Message().empty() ? "Async command work failed." : r.Message().c_str());
                    return r.Status();
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(err, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(err, "Unknown exception in async command work.");
                return CLAY_ERR_UNKNOWN;
            }
        };
        desc.commit = +[](void* ud,
                          ClayCommandContext* commitCtx,
                          ClayCommandOutcome* outOutcome,
                          ClayErrorBuffer* err) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !h->commit || !outOutcome) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                CommandOutcome outcome = h->commit(commitCtx);
                return detail::WriteCommandOutcomeToAbi(outcome, outOutcome, err);
            } catch (const std::exception& ex) {
                clay_write_error(err, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(err, "Unknown exception in async command commit.");
                return CLAY_ERR_UNKNOWN;
            }
        };
        desc.on_cancel = holder->onCancel ? +[](void* ud) {
            auto* h = static_cast<Holder*>(ud);
            if (h && h->onCancel) {
                try {
                    h->onCancel();
                } catch (...) {
                }
            }
        } : nullptr;
        desc.destroy_user_data = +[](void* ud) {
            delete static_cast<Holder*>(ud);
        };

        StringByteWriter jobIdWriter;
        ErrorScope err;
        const ClayStatus st = api_->submit_async(
            owner_, ctx, &desc, jobIdWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Failed to submit asynchronous command.");
        }
        (void)holder.release();
        return Result<std::string>::Success(jobIdWriter.Take());
    }

    Result<void> CheckIsolation(ClayCommandContext* ctx,
                                ClayCommandIsolationPolicy policy,
                                std::span<const CommandIsolationTarget> targets = {}) const {
        constexpr size_t kReqSize =
            offsetof(ClayCommandsApi, check_isolation) + sizeof(api_->check_isolation);
        if (!api_ || api_->struct_size < kReqSize || !api_->check_isolation) {
            return Result<void>::Success();
        }
        std::vector<ClayCommandIsolationTarget> abiTargets;
        abiTargets.reserve(targets.size());
        for (const auto& t : targets) {
            if (!t.primPath.empty()) {
                abiTargets.push_back(ClayCommandIsolationTarget{
                    t.primPath.c_str(),
                    t.argumentPath.empty() ? "/meshId" : t.argumentPath.c_str(),
                });
            }
        }
        ErrorScope err;
        const ClayStatus st = api_->check_isolation(
            ctx,
            static_cast<uint32_t>(policy),
            abiTargets.empty() ? nullptr : abiTargets.data(),
            static_cast<uint64_t>(abiTargets.size()),
            err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Command isolation check failed.");
        }
        return Result<void>::Success();
    }

private:
    ClayOwnerToken owner_ = nullptr;
    const ClayCommandsApi* api_ = nullptr;
};

/**
 * Movable, destructor-safe RAII registry owning registered extension commands.
 * Automatically unregisters every command on destruction or Clear().
 */
class CommandRegistry {
public:
    CommandRegistry() noexcept = default;
    ~CommandRegistry() { Clear(); }

    CommandRegistry(const CommandRegistry&) = delete;
    CommandRegistry& operator=(const CommandRegistry&) = delete;

    CommandRegistry(CommandRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          entries_(std::move(other.entries_)) {}

    CommandRegistry& operator=(CommandRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            entries_ = std::move(other.entries_);
        }
        return *this;
    }

    Result<void> Register(const HostContext& host, CommandSpec spec) {
        const auto* api = host.QueryInterface<ClayCommandsApi>(CLAY_IFACE_COMMANDS);
        if (!api || !api->register_command) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.commands.");
        }
        auto entry = std::make_unique<CommandSpec>(std::move(spec));
        ClayCommandDesc desc{};
        desc.struct_size = sizeof(ClayCommandDesc);
        desc.mutation_kind = static_cast<uint32_t>(entry->mutationKind);
        desc.isolation_policy = entry->isolationPolicy;
        desc.audience_flags = entry->audienceFlags;
        desc.is_query = (entry->isQuery || entry->mutationKind == CLAY_COMMAND_QUERY)
                            ? CLAY_TRUE
                            : CLAY_FALSE;
        desc.is_undoable = entry->isUndoable ? CLAY_TRUE : CLAY_FALSE;
        desc.is_repeatable = entry->isRepeatable ? CLAY_TRUE : CLAY_FALSE;
        desc.supports_batch = entry->supportsBatch ? CLAY_TRUE : CLAY_FALSE;
        desc.id = entry->id.c_str();
        desc.display_name = entry->displayName.empty()
                                ? entry->id.c_str()
                                : entry->displayName.c_str();
        desc.description = entry->description.c_str();
        desc.category = entry->category.c_str();
        desc.result_summary = entry->resultSummary.empty()
                                  ? nullptr
                                  : entry->resultSummary.c_str();
        desc.input_schema_json = entry->inputSchemaJson.empty()
                                     ? nullptr
                                     : entry->inputSchemaJson.c_str();
        desc.result_schema_json = entry->resultSchemaJson.empty()
                                      ? nullptr
                                      : entry->resultSchemaJson.c_str();
        desc.sample_input_json = entry->sampleInputJson.empty()
                                     ? nullptr
                                     : entry->sampleInputJson.c_str();
        desc.sample_result_json = entry->sampleResultJson.empty()
                                      ? nullptr
                                      : entry->sampleResultJson.c_str();
        desc.additional_result_views_json =
            entry->additionalResultViewsJson.empty()
                ? nullptr
                : entry->additionalResultViewsJson.c_str();
        desc.user_data = entry.get();
        desc.execute = &ExecuteTrampoline;
        desc.undo = entry->undo ? &UndoTrampoline : nullptr;
        desc.redo = entry->redo ? &RedoTrampoline : nullptr;
        desc.resolve_isolation = entry->resolveIsolation ? &ResolveIsolationTrampoline : nullptr;
        desc.is_paginated = entry->isPaginated ? CLAY_TRUE : CLAY_FALSE;
        desc.execution_mode = static_cast<uint32_t>(entry->executionMode);

        ErrorScope err;
        const ClayStatus st = api->register_command(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register command.");
        }
        api_ = api;
        owner_ = host.Owner();
        const std::string id = entry->id;
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const auto& e) { return e && e->id == id; }),
            entries_.end());
        entries_.push_back(std::move(entry));
        return Result<void>::Success();
    }

    Result<void> Unregister(std::string_view commandId) {
        if (!api_ || !api_->unregister_command || !owner_) {
            return Result<void>::Fail(CLAY_ERR_NOT_FOUND, "Command registry is empty.");
        }
        const std::string id(commandId);
        const ClayStatus st = api_->unregister_command(owner_, id.c_str());
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const auto& e) { return e && e->id == id; }),
            entries_.end());
        if (st != CLAY_OK) {
            return Result<void>::Fail(st, "Failed to unregister command.");
        }
        return Result<void>::Success();
    }

    void Clear() noexcept {
        if (api_ && api_->unregister_command && owner_) {
            for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
                if (*it && !(*it)->id.empty()) {
                    (void)api_->unregister_command(owner_, (*it)->id.c_str());
                }
            }
        }
        entries_.clear();
        api_ = nullptr;
        owner_ = nullptr;
    }

    size_t Count() const noexcept { return entries_.size(); }

private:
    static ClayStatus CLAY_EXT_CALL ExecuteTrampoline(void* userData,
                                                      ClayCommandContext* ctx,
                                                      ClayStringView argsJson,
                                                      ClayCommandOutcome* outOutcome,
                                                      ClayErrorBuffer* outError) {
        auto* entry = static_cast<CommandSpec*>(userData);
        if (!entry || !entry->execute || !outOutcome) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            CommandOutcome outcome = entry->execute(ctx, detail::FromView(argsJson));
            return detail::WriteCommandOutcomeToAbi(outcome, outOutcome, outError);
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in extension command.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL ResolveIsolationTrampoline(
        void* userData,
        ClayCommandContext* ctx,
        ClayStringView argsJson,
        ClayCommandIsolationSink* outSink,
        ClayErrorBuffer* outError) {
        auto* entry = static_cast<CommandSpec*>(userData);
        if (!entry || !entry->resolveIsolation || !outSink) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            auto res = entry->resolveIsolation(ctx, detail::FromView(argsJson), *outSink);
            if (!res) {
                clay_write_error(
                    outError,
                    res.Message().empty() ? "Command isolation resolution failed."
                                          : res.Message().c_str());
                return res.Status();
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in command isolation resolver.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL UndoTrampoline(void* userData,
                                                   ClayCommandContext* ctx,
                                                   ClayByteView undoPayload,
                                                   ClayErrorBuffer* outError) {
        auto* entry = static_cast<CommandSpec*>(userData);
        if (!entry || !entry->undo) {
            return CLAY_OK;
        }
        try {
            auto res = entry->undo(ctx, detail::FromByteView(undoPayload));
            if (!res) {
                clay_write_error(
                    outError,
                    res.Message().empty() ? "Command undo failed." : res.Message().c_str());
                return res.Status();
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in command undo.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL RedoTrampoline(void* userData,
                                                   ClayCommandContext* ctx,
                                                   ClayByteView undoPayload,
                                                   ClayErrorBuffer* outError) {
        auto* entry = static_cast<CommandSpec*>(userData);
        if (!entry || !entry->redo) {
            return CLAY_OK;
        }
        try {
            auto res = entry->redo(ctx, detail::FromByteView(undoPayload));
            if (!res) {
                clay_write_error(
                    outError,
                    res.Message().empty() ? "Command redo failed." : res.Message().c_str());
                return res.Status();
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in command redo.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    const ClayCommandsApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<CommandSpec>> entries_;
};

} // namespace clay::ext
