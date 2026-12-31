/**
 * @file extension.cpp
 * @brief Acme Rig Solver — canonical Host ABI 1.0 template exercising:
 *   - `clay.rig_solver`: registers a stateful procedural rig pose solver
 *     (`RigPoseSolverSpec<SpringChainState>`) adding smooth secondary follow-
 *     through to non-root joints via `Transform::Blend`, plus a typed behavior
 *     function (`RegisterBehaviorFunction`).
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

constexpr const char* kSolverId   = "acme.rig-solver.secondary_sway";
constexpr const char* kBehaviorId = "acme.rig-solver.spring_scalar";

struct SpringChainState {
    std::vector<Quat> smoothedRot;
    bool initialized = false;
};

struct SpringBehaviorIn {
    float target = 0.0f;
    float current = 0.0f;
    float stiffness = 0.25f;
};

struct SpringBehaviorOut {
    float nextValue = 0.0f;
};

struct HotState {
    uint32_t magic = 0x52494731u; // 'RIG1'
    uint32_t version = 1u;
    float defaultLag = 0.30f;
    uint32_t solveCount = 0u;
};

class AcmeRigSolverExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        solvers_ = RigSolverRegistry(host);
        if (!solvers_) {
            error = "Host does not provide clay.rig_solver.";
            return false;
        }

        // 1. Register stateful rig pose solver.
        RigPoseSolverSpec<SpringChainState> solver;
        solver.solverId = kSolverId;
        solver.displayName = "Acme Secondary Sway Solver";
        solver.description = "Applies smooth frame-rate-independent rotational follow-through on child joints.";
        solver.resetState = [](SpringChainState& s) {
            s.smoothedRot.clear();
            s.initialized = false;
        };
        solver.evaluate = [this](SpringChainState& s,
                                 RigPoseEvalView& view,
                                 bool isReset,
                                 std::string&) -> bool {
            auto pose = view.LocalPose();
            auto parents = view.ParentIndices();
            if (pose.empty()) {
                return true;
            }
            if (isReset || !s.initialized || s.smoothedRot.size() != pose.size()) {
                s.smoothedRot.resize(pose.size());
                for (size_t i = 0u; i < pose.size(); ++i) {
                    s.smoothedRot[i] = Quat(pose[i].rotation).Normalized();
                }
                s.initialized = true;
                return true;
            }

            const float lag = Clamp(
                static_cast<float>(view.Param("lag", state_.defaultLag)), 0.0f, 0.95f);
            const float weight = Clamp(view.Weight(), 0.0f, 1.0f);
            const float dt = std::max(static_cast<float>(view.DeltaTimeSeconds()), 1.0f / 240.0f);
            const float alpha = (lag <= 1e-4f) ? 1.0f : (1.0f - std::pow(lag, dt * 60.0f));

            for (size_t i = 0u; i < pose.size(); ++i) {
                const Quat targetQ = Quat(pose[i].rotation).Normalized();
                if (i < parents.size() && parents[i] < 0) {
                    // Keep root joint exact.
                    s.smoothedRot[i] = targetQ;
                    continue;
                }
                const Quat damped = Quat::Slerp(s.smoothedRot[i], targetQ, alpha);
                s.smoothedRot[i] = damped;
                pose[i].rotation = Quat::Slerp(targetQ, damped, weight);
            }

            solveCount_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        };

        if (!solvers_.RegisterPoseSolver<SpringChainState>(std::move(solver), error)) {
            return false;
        }

        // 2. Register typed behavior function.
        BehaviorFunctionSpec<SpringBehaviorIn, SpringBehaviorOut> behavior;
        behavior.stableId = kBehaviorId;
        behavior.invoke = [](const SpringBehaviorIn& in, SpringBehaviorOut& out) -> bool {
            const float k = Clamp(in.stiffness, 0.0f, 1.0f);
            out.nextValue = Lerp(in.current, in.target, k);
            return true;
        };
        if (!solvers_.RegisterBehaviorFunction(std::move(behavior), error)) {
            return false;
        }

        host.LogInfo("Acme Rig Solver registered (pose solver + behavior function).");
        return true;
    }

    void Shutdown() override {
        solvers_.Clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotState snapshot = state_;
        snapshot.solveCount = solveCount_.load(std::memory_order_relaxed);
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
        solveCount_.store(restored.solveCount, std::memory_order_relaxed);
        return true;
    }

private:
    HostContext host_;
    RigSolverRegistry solvers_;
    HotState state_{};
    std::atomic<uint32_t> solveCount_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeRigSolverExtension)
