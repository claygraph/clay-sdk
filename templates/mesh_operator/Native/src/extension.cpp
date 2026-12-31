/**
 * @file extension.cpp
 * @brief Acme Mesh Operator — canonical Host ABI 1.0 procedural mesh modifier
 *        exercising `clay.mesh_op` (`MeshOpRegistry`, `MeshOpSpec`),
 *        `clay.schema` (`SchemaRegistry`), `clay.commands` (`CmdParams`),
 *        `clay::ext::math` (`Vec3`), and hot-reload state preservation.
 */
#include <clay_ext/clay_ext.hpp>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kOpTypeId   = "acme.mesh-operator.push";
constexpr const char* kApplyCmdId = "acme.mesh-operator.apply";
constexpr const char* kSchemaId   = "AcmeMeshPushAPI";
constexpr const char* kAttrEnable = "acme:meshPush:enabled";
constexpr const char* kAttrAmount = "acme:meshPush:amount";

struct PushTask {
    float amount = 0.05f;
};

struct HotState {
    uint32_t magic = 0x4D4F5031u; // 'MOP1'
    uint32_t version = 1u;
    float defaultAmount = 0.05f;
    uint32_t evalCount = 0u;
};

class AcmeMeshOperatorExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;

        MeshOpSpec<PushTask> spec;
        spec.typeId = kOpTypeId;
        spec.schemaIdentifier = kSchemaId;
        spec.displayName = "Acme Normal Push";
        spec.category = "Extensions";
        spec.enabledProperty = kAttrEnable;

        spec.onApply = [this](ClayCommandContext* ctx,
                              std::string_view primPath,
                              std::string_view) -> Result<void> {
            return ApplyPushAttributes(ctx, std::string(primPath), state_.defaultAmount, true);
        };

        spec.prepare = [this](const MeshOpBuildView& view, PushTask& task) -> Result<void> {
            task.amount = static_cast<float>(
                view.Params().Number(kAttrAmount, static_cast<double>(state_.defaultAmount)));
            return Result<void>::Success();
        };

        spec.execute = [this](const PushTask& task, const MeshOpTaskIo& io) -> Result<void> {
            auto inRes = io.ReadInput();
            if (!inRes) {
                return Result<void>::Fail(inRes.Status(), inRes.Message());
            }
            MeshOpBuffer mesh = std::move(inRes.Value());
            if (mesh.Empty() || std::fabs(task.amount) <= 1e-7f) {
                return io.SetOutput(mesh);
            }

            // Accumulate area-weighted face normals at each vertex.
            std::vector<Vec3> normals(mesh.positions.size(), Vec3::Zero());
            size_t cursor = 0u;
            for (uint32_t count : mesh.faceVertexCounts) {
                if (io.IsCancelled()) {
                    return Result<void>::Fail(CLAY_ERR_CANCELLED, "Mesh push cancelled.");
                }
                if (count >= 3u && cursor + count <= mesh.faceVertexIndices.size()) {
                    const uint32_t i0 = mesh.faceVertexIndices[cursor + 0u];
                    const uint32_t i1 = mesh.faceVertexIndices[cursor + 1u];
                    const uint32_t i2 = mesh.faceVertexIndices[cursor + 2u];
                    if (i0 < mesh.positions.size() && i1 < mesh.positions.size() && i2 < mesh.positions.size()) {
                        const Vec3 fn = Cross(mesh.positions[i1] - mesh.positions[i0],
                                              mesh.positions[i2] - mesh.positions[i0]);
                        for (uint32_t k = 0u; k < count; ++k) {
                            const uint32_t vi = mesh.faceVertexIndices[cursor + k];
                            if (vi < normals.size()) {
                                normals[vi] += fn;
                            }
                        }
                    }
                }
                cursor += count;
            }

            for (size_t i = 0u; i < mesh.positions.size(); ++i) {
                const float lenSq = normals[i].LengthSq();
                if (lenSq > 1e-12f) {
                    mesh.positions[i] += normals[i] * (task.amount / std::sqrt(lenSq));
                }
            }

            evalCount_.fetch_add(1u, std::memory_order_relaxed);
            return io.SetOutput(mesh);
        };

        if (auto res = meshOps_.Register<PushTask>(host, std::move(spec)); !res) {
            error = res.Message();
            return false;
        }

        SchemaPropertySpec amountProp;
        amountProp.schemaIdentifier = kSchemaId;
        amountProp.propertyId = kAttrAmount;
        amountProp.displayName = "Push Amount";
        amountProp.section = "Acme Push";
        amountProp.displayOrder = 10;
        amountProp.widgetHint = CLAY_WIDGET_FLOAT_DRAG;
        amountProp.minValue = -2.0;
        amountProp.maxValue = 2.0;
        amountProp.dragSpeed = 0.01;
        amountProp.keyable = true;
        if (auto res = schemas_.RegisterProperty(host, amountProp); !res) {
            error = res.Message();
            return false;
        }

        if (!RegisterApplyCommand(host, error)) {
            return false;
        }

        host.LogInfo("Acme Mesh Operator registered (Normal Push).");
        return true;
    }

    void Shutdown() override {
        commands_.Clear();
        schemas_.Clear();
        meshOps_.Clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotState snapshot = state_;
        snapshot.evalCount = evalCount_.load(std::memory_order_relaxed);
        outBytes.resize(sizeof(HotState));
        std::memcpy(outBytes.data(), &snapshot, sizeof(HotState));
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
        evalCount_.store(restored.evalCount, std::memory_order_relaxed);
        return true;
    }

private:
    Result<void> ApplyPushAttributes(ClayCommandContext* ctx,
                                     const std::string& path,
                                     float amount,
                                     bool enabled) const {
        Scene scene(host_);
        if (!scene) {
            return Result<void>::Fail(CLAY_ERR_UNSUPPORTED, "clay.scene unavailable.");
        }
        if (auto r = scene.WriteAttribute(ctx, path.c_str(), kAttrEnable, VariantValue::Bool(enabled)); !r) {
            return r;
        }
        return scene.WriteAttribute(ctx, path.c_str(), kAttrAmount, VariantValue::Float(amount));
    }

    bool RegisterApplyCommand(const HostContext& host, std::string& error) {
        const auto applyParams = CmdParams()
            .PrimPath("primPath", "/World/Mesh", true, "Target USD Mesh prim path.")
            .Float("amount", 0.05, -2.0, 2.0, false, "Normal push displacement amount.")
            .Bool("enabled", true, false, "Enable or disable the normal push modifier.");

        CommandSpec cmd;
        cmd.id = kApplyCmdId;
        cmd.displayName = "Apply Acme Normal Push";
        cmd.description = "Authors Acme Normal Push modifier attributes onto a USD mesh prim.";
        cmd.category = "Mesh";
        cmd.mutationKind = CLAY_COMMAND_MUTATION;
        cmd.isRepeatable = true;
        applyParams.ApplyTo(cmd);
        cmd.resultSchemaJson = schema::Object({
            {"primPath", schema::String()},
            {"amount", schema::Number(-2.0, 2.0)},
            {"enabled", schema::Bool()}
        }, {"primPath", "amount", "enabled"}).Dump();
        cmd.sampleResultJson = Json::Object({
            {"primPath", "/World/Mesh"},
            {"amount", 0.05},
            {"enabled", true}
        }).Dump();

        cmd.execute = [this, applyParams](ClayCommandContext* ctx, std::string_view argsJson) -> CommandOutcome {
            ParsedCmdArgs args;
            std::string parseErr;
            std::string errPath;
            if (!applyParams.Parse(argsJson, args, &parseErr, &errPath)) {
                return CommandOutcome::Fail(parseErr, "invalid_argument", errPath);
            }
            const std::string primPath = args.String("primPath");
            const float amount = args.Has("amount") ? args.Float("amount") : state_.defaultAmount;
            const bool enabled = args.Bool("enabled", true);
            if (auto r = ApplyPushAttributes(ctx, primPath, amount, enabled); !r) {
                return CommandOutcome::Fail(r.Message(), "scene_write_failed");
            }
            state_.defaultAmount = amount;
            return CommandOutcome::OkJson(Json::Object({
                {"primPath", primPath},
                {"amount", static_cast<double>(amount)},
                {"enabled", enabled}
            }));
        };

        auto res = commands_.Register(host, std::move(cmd));
        if (!res) {
            error = res.Message();
            return false;
        }
        return true;
    }

    HostContext host_;
    MeshOpRegistry meshOps_;
    SchemaRegistry schemas_;
    CommandRegistry commands_;
    HotState state_{};
    std::atomic<uint32_t> evalCount_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeMeshOperatorExtension)
