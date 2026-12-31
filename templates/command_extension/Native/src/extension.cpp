/**
 * @file extension.cpp
 * @brief Acme Command Extension — canonical Host ABI 1.0 template exercising:
 *   - `clay.commands`: registers both a stateful hot-reload-preserving command
 *     (`acme.command-extension.ping`, returning `{ "calls": N }`) and an
 *     undoable scene-authoring command (`acme.command-extension.stamp`) with
 *     exact JSON Schema contracts via `clay::ext::schema` and `clay::ext::Json`.
 *   - `clay.scene`: reads and authors USD attributes via `Scene::ReadAttribute`
 *     and `Scene::WriteAttribute`.
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`.
 */
#include <clay_ext/clay_ext.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kPingCommandId  = "acme.command-extension.ping";
constexpr const char* kStampCommandId = "acme.command-extension.stamp";
constexpr const char* kStampAttr      = "acme:note";

struct HotState {
    uint32_t magic = 0x434D4431u; // 'CMD1'
    uint32_t version = 1u;
    uint64_t callCount = 0u;
    uint64_t stampCount = 0u;
};

class AcmeCommandExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;

        // 1. Stateful ping command demonstrating hot-reload state preservation.
        CommandSpec pingSpec;
        pingSpec.id = kPingCommandId;
        pingSpec.displayName = "Acme Ping";
        pingSpec.description = "Increments a hot-reload-persistent counter and returns the call count.";
        pingSpec.category = "Extensions";
        pingSpec.mutationKind = CLAY_COMMAND_MUTATION;
        pingSpec.isUndoable = true;
        pingSpec.isRepeatable = true;
        pingSpec.inputSchemaJson = schema::Object({}, {}).Dump();
        pingSpec.resultSchemaJson = schema::Object({
            {"calls", schema::Int(0, schema::kJsonSafeIntMax, "Cumulative invocations preserved across hot-reload.")}
        }, {"calls"}).Dump();
        pingSpec.sampleInputJson = "{}";
        pingSpec.sampleResultJson = Json::Object({{"calls", 1}}).Dump();

        pingSpec.execute = [this](ClayCommandContext*, std::string_view) -> CommandOutcome {
            const uint64_t prev = state_.callCount;
            ++state_.callCount;
            const std::string undoJson = Json::Object({{"prevCalls", prev}}).Dump();
            std::vector<uint8_t> undoBytes(undoJson.begin(), undoJson.end());
            auto outcome = CommandOutcome::OkJson(
                Json::Object({{"calls", state_.callCount}}),
                std::move(undoBytes),
                CLAY_CMD_UNDO_PLUGIN_ONLY);
            outcome.undoLabel = "Acme Ping";
            return outcome;
        };

        pingSpec.undo = [this](ClayCommandContext*, std::span<const uint8_t> payload) -> Result<void> {
            Json doc;
            if (Json::Parse(std::string_view(reinterpret_cast<const char*>(payload.data()),
                                             payload.size()),
                            doc)) {
                state_.callCount = static_cast<uint64_t>(doc.Int("prevCalls", 0));
            }
            return Result<void>::Success();
        };

        pingSpec.redo = [this](ClayCommandContext*, std::span<const uint8_t> payload) -> Result<void> {
            Json doc;
            if (Json::Parse(std::string_view(reinterpret_cast<const char*>(payload.data()),
                                             payload.size()),
                            doc)) {
                state_.callCount = static_cast<uint64_t>(doc.Int("prevCalls", 0)) + 1u;
            }
            return Result<void>::Success();
        };

        if (auto res = commands_.Register(host, std::move(pingSpec)); !res) {
            error = res.Message();
            return false;
        }

        // 2. Undoable USD scene-authoring command via clay.scene.
        CommandSpec stampSpec;
        stampSpec.id = kStampCommandId;
        stampSpec.displayName = "Stamp Prim Note";
        stampSpec.description = "Authors an acme:note string attribute on a USD prim with full Undo/Redo support.";
        stampSpec.category = "Extensions";
        stampSpec.mutationKind = CLAY_COMMAND_MUTATION;
        stampSpec.isUndoable = true;
        stampSpec.isRepeatable = true;
        stampSpec.inputSchemaJson = schema::Object({
            {"primPath", schema::PrimPath("Target USD prim path.")},
            {"note", schema::String("UTF-8 note value to stamp on the prim.", 0, 1024)}
        }, {"primPath"}).Dump();
        stampSpec.resultSchemaJson = schema::Object({
            {"primPath", schema::String()},
            {"note", schema::String()},
            {"stampCount", schema::Int(0)}
        }, {"primPath", "note", "stampCount"}).Dump();
        stampSpec.sampleInputJson = Json::Object({
            {"primPath", "/World"},
            {"note", "Reviewed by Acme Command Extension"}
        }).Dump();
        stampSpec.sampleResultJson = Json::Object({
            {"primPath", "/World"},
            {"note", "Reviewed by Acme Command Extension"},
            {"stampCount", 1}
        }).Dump();

        stampSpec.execute = [this](ClayCommandContext* ctx, std::string_view argsJson) -> CommandOutcome {
            Json args;
            std::string parseErr;
            if (!Json::Parse(argsJson, args, &parseErr) || !args.IsObject()) {
                return CommandOutcome::Fail("Invalid JSON arguments: " + parseErr, "invalid_json");
            }
            const std::string primPath = args.String("primPath", "/World");
            const std::string note = args.String("note", "Stamped by Acme Command Extension");
            if (primPath.empty() || primPath[0] != '/') {
                return CommandOutcome::Fail("primPath must start with '/'.",
                                            "invalid_argument", "/primPath");
            }

            Scene scene(host_);
            if (!scene) {
                return CommandOutcome::Fail("Host does not provide clay.scene.", "unsupported");
            }

            std::string previousNote;
            if (auto prev = scene.ReadAttribute(ctx, primPath.c_str(), kStampAttr); prev) {
                if (const auto* s = prev.Value().TryAs<std::string>()) {
                    previousNote = *s;
                }
            }

            if (auto writeRes = scene.WriteAttribute(
                    ctx, primPath.c_str(), kStampAttr, VariantValue::String(note));
                !writeRes) {
                return CommandOutcome::Fail(writeRes.Message(), "scene_write_failed");
            }

            ++state_.stampCount;

            const std::string undoJson = Json::Object({
                {"primPath", primPath},
                {"previousNote", previousNote},
                {"newNote", note}
            }).Dump();
            std::vector<uint8_t> undoBytes(undoJson.begin(), undoJson.end());

            auto outcome = CommandOutcome::OkJson(
                Json::Object({
                    {"primPath", primPath},
                    {"note", note},
                    {"stampCount", state_.stampCount}
                }),
                std::move(undoBytes),
                CLAY_CMD_UNDO_PLUGIN_ONLY);
            outcome.undoLabel = "Stamp Prim Note";
            return outcome;
        };

        stampSpec.undo = [this](ClayCommandContext* ctx, std::span<const uint8_t> payload) -> Result<void> {
            Json doc;
            if (!Json::Parse(std::string_view(reinterpret_cast<const char*>(payload.data()),
                                              payload.size()),
                             doc)) {
                return Result<void>::Fail(CLAY_ERR_INVALID_ARGUMENT, "Invalid undo payload.");
            }
            Scene scene(host_);
            if (!scene) {
                return Result<void>::Fail(CLAY_ERR_UNSUPPORTED, "clay.scene unavailable.");
            }
            const std::string primPath = doc.String("primPath");
            const std::string previousNote = doc.String("previousNote");
            return scene.WriteAttribute(
                ctx, primPath.c_str(), kStampAttr, VariantValue::String(previousNote));
        };

        stampSpec.redo = [this](ClayCommandContext* ctx, std::span<const uint8_t> payload) -> Result<void> {
            Json doc;
            if (!Json::Parse(std::string_view(reinterpret_cast<const char*>(payload.data()),
                                              payload.size()),
                             doc)) {
                return Result<void>::Fail(CLAY_ERR_INVALID_ARGUMENT, "Invalid redo payload.");
            }
            Scene scene(host_);
            if (!scene) {
                return Result<void>::Fail(CLAY_ERR_UNSUPPORTED, "clay.scene unavailable.");
            }
            const std::string primPath = doc.String("primPath");
            const std::string newNote = doc.String("newNote");
            return scene.WriteAttribute(
                ctx, primPath.c_str(), kStampAttr, VariantValue::String(newNote));
        };

        if (auto res = commands_.Register(host, std::move(stampSpec)); !res) {
            error = res.Message();
            return false;
        }

        host.LogInfo("Acme Command Extension registered undoable commands.");
        return true;
    }

    void Shutdown() override {
        commands_.Clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        outBytes.resize(sizeof(HotState));
        std::memcpy(outBytes.data(), &state_, sizeof(HotState));
        return true;
    }

    bool DeserializeHotState(std::span<const uint8_t> bytes) override {
        if (bytes.size() != sizeof(HotState)) {
            return false;
        }
        HotState restored{};
        std::memcpy(&restored, bytes.data(), sizeof(HotState));
        if (restored.magic != state_.magic || restored.version != state_.version) {
            return false;
        }
        state_ = restored;
        return true;
    }

private:
    HostContext host_;
    CommandRegistry commands_;
    HotState state_{};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeCommandExtension)
