/**
 * @file extension.cpp
 * @brief Acme Animation Modifier — canonical Host ABI 1.0 template exercising:
 *   - `clay.anim_modifier`: stateful Animation Mixer modifier blending each
 *     joint's local transform toward its previous frame via `Transform::Blend`
 *     with frame-rate-independent damping and cache-binding support.
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`.
 */
#include <clay_ext/clay_ext.hpp>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kSchemaName = "acme.anim-modifier.damping";

struct DampingState {
    std::vector<Transform> prevLocal;
    bool initialized = false;
};

struct HotState {
    uint32_t magic = 0x414E4D31u; // 'ANM1'
    uint32_t version = 1u;
    float defaultSmoothing = 0.35f;
    uint32_t evalCount = 0u;
};

class AcmeAnimModifierExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        registry_ = AnimModifierRegistry(host);
        if (!registry_) {
            error = "Host does not provide clay.anim_modifier.";
            return false;
        }

        AnimModifierSpec<DampingState> spec;
        spec.schemaName = kSchemaName;
        spec.displayName = "Acme Pose Damping";
        spec.category = "Motion";
        spec.outputMode = CLAY_ANIM_OUTPUT_POSE_DELTA;
        spec.requiresSequentialCache = true;
        spec.usesHistory = true;
        spec.usesPoseAccess = true;
        spec.samplesParameters = true;
        spec.showInAddMenu = true;

        AnimModifierFieldSpec smoothField;
        smoothField.id = "smoothing";
        smoothField.displayName = "Smoothing";
        smoothField.kind = CLAY_ANIM_FIELD_FLOAT;
        smoothField.animatable = true;
        smoothField.defaultNumber = static_cast<double>(state_.defaultSmoothing);
        smoothField.hasMin = true;
        smoothField.minValue = 0.0;
        smoothField.hasMax = true;
        smoothField.maxValue = 0.95;
        spec.fields.push_back(std::move(smoothField));

        spec.appendCacheBindings = [](const DampingState&, std::string& outBindings) {
            AppendCacheBindingText(outBindings, kSchemaName);
        };

        spec.evaluate = [this](DampingState& state,
                               AnimModifierEvalView& view,
                               std::string&) -> bool {
            auto pose = view.LocalPose();
            if (pose.empty()) {
                return true;
            }

            if (view.ResetState() || !state.initialized || state.prevLocal.size() != pose.size()) {
                state.prevLocal.resize(pose.size());
                for (size_t i = 0u; i < pose.size(); ++i) {
                    state.prevLocal[i] = Transform(pose[i]);
                }
                state.initialized = true;
                return true;
            }

            const float smoothing = Clamp(
                static_cast<float>(view.Number("smoothing", state_.defaultSmoothing)),
                0.0f, 0.95f);
            const float influence = Clamp(view.Influence(), 0.0f, 1.0f);
            const float dt = std::max(static_cast<float>(view.DeltaTimeSeconds()), 1.0f / 240.0f);

            // Frame-rate-independent exponential smoothing factor toward incoming pose.
            const float alpha = (smoothing <= 1e-4f)
                                    ? 1.0f
                                    : (1.0f - std::pow(smoothing, dt * 60.0f));
            const float effective = Lerp(1.0f, alpha, influence);

            for (size_t i = 0u; i < pose.size(); ++i) {
                const Transform incoming(pose[i]);
                const Transform smoothed = Transform::Blend(state.prevLocal[i], incoming, effective);
                state.prevLocal[i] = smoothed;
                pose[i] = smoothed;
            }

            evalCount_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        };

        if (!registry_.Register<DampingState>(std::move(spec), error)) {
            return false;
        }

        host.LogInfo("Acme Animation Modifier registered (Pose Damping).");
        return true;
    }

    void Shutdown() override {
        registry_.Clear();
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
    HostContext host_;
    AnimModifierRegistry registry_;
    HotState state_{};
    std::atomic<uint32_t> evalCount_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeAnimModifierExtension)
