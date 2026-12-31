/**
 * @file extension.cpp
 * @brief Acme Retarget Modifier — canonical Host ABI 1.0 template exercising:
 *   - `clay.retarget`: registers a post-solve retarget modifier with typed
 *     `RetargetParamSpec` parameters blending solved joint rotations toward the
 *     target skeleton's rest pose using `Quat::Slerp`.
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`.
 */
#include <clay_ext/clay_ext.hpp>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kModifierId = "acme.retarget-modifier.relax";

struct HotState {
    uint32_t magic = 0x52544731u; // 'RTG1'
    uint32_t version = 1u;
    float defaultRelaxWeight = 0.25f;
    uint32_t evalCount = 0u;
};

class AcmeRetargetModifierExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        retarget_ = RetargetRegistry(host);
        if (!retarget_) {
            error = "Host does not provide clay.retarget.";
            return false;
        }

        StatelessRetargetModifierSpec spec;
        spec.id = kModifierId;
        spec.displayName = "Acme Post-Solve Relax";
        spec.description = "Blends solved target skeleton rotations smoothly toward rest pose.";
        spec.priority = 120;
        spec.stageMode = CLAY_RETARGET_STAGE_POST_SOLVE_TAIL;

        RetargetParamSpec relaxParam;
        relaxParam.id = "relaxWeight";
        relaxParam.label = "Relax Weight";
        relaxParam.units = "";
        relaxParam.kind = CLAY_RETARGET_PARAM_FLOAT;
        relaxParam.valueType = CLAY_VAL_DOUBLE;
        relaxParam.defaultValue = static_cast<double>(state_.defaultRelaxWeight);
        relaxParam.minValue = 0.0;
        relaxParam.maxValue = 1.0;
        spec.params.push_back(std::move(relaxParam));

        spec.evaluate = [this](RetargetEvalView& view, std::string&) -> bool {
            auto targetPose = view.TargetPoseLocal();
            auto targetRest = view.TargetRestLocal();
            if (targetPose.empty() || targetPose.size() != targetRest.size()) {
                return true;
            }

            const float relax = Clamp(
                static_cast<float>(view.Param("relaxWeight", state_.defaultRelaxWeight)),
                0.0f, 1.0f);
            const float weight = Clamp(relax * view.Strength(), 0.0f, 1.0f);
            if (weight <= 1e-5f) {
                return true;
            }

            const auto ignored = view.TargetIgnored();
            for (size_t i = 0u; i < targetPose.size(); ++i) {
                if (i < ignored.size() && ignored[i] != CLAY_FALSE) {
                    continue;
                }
                Transform cur(targetPose[i]);
                const Transform rest(targetRest[i]);
                cur.rotation = Quat::Slerp(cur.rotation, rest.rotation, weight);
                targetPose[i] = cur;
            }

            evalCount_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        };

        if (!retarget_.Register(std::move(spec), error)) {
            return false;
        }

        host.LogInfo("Acme Retarget Modifier registered (Post-Solve Relax).");
        return true;
    }

    void Shutdown() override {
        retarget_.Clear();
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
    RetargetRegistry retarget_;
    HotState state_{};
    std::atomic<uint32_t> evalCount_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeRetargetModifierExtension)
