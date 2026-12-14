#include <clay_ext/extension.hpp>
#include <clay_ext/math.hpp>
#include <clay_ext/sim_solver.hpp>

#include <cmath>
#include <string>

namespace {

struct SimpleSimState {
    uint64_t stepCount = 0;
};

class AcmeSimSolverExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::SimSolverSpec<SimpleSimState> spec;
        spec.solverId = "acme.sim-solver.damped";
        spec.displayName = "Acme Damped Gravity Solver";
        spec.category = "Simulation";
        spec.params = {
            {"damping", "Damping", 0.04, 0.0, 0.9},
        };
        spec.onReset = [](SimpleSimState& st, const ClaySimStepInput& in,
                          ClaySimStepOutput& out, std::string&) {
            st.stepCount = 0;
            for (uint64_t i = 0; i < out.vertex_count; ++i) {
                if (in.rest_positions)
                    out.positions[i] = in.rest_positions[i];
                if (out.velocities)
                    out.velocities[i] = {0.0f, 0.0f, 0.0f};
            }
            return true;
        };
        spec.onSubstep = [](SimpleSimState& st, const ClaySimStepInput& in,
                            ClaySimStepOutput& out, std::string&) {
            const float dt = static_cast<float>(in.delta_time_seconds > 0.0 ? in.delta_time_seconds : (1.0 / 60.0));
            const float damp = 1.0f - static_cast<float>(clay::ext::ReadSimParam(in, "damping", 0.04));
            for (uint64_t i = 0; i < out.vertex_count; ++i) {
                if (in.pinned_mask && in.pinned_mask[i] != 0)
                    continue;
                ClayVec3 v = out.velocities ? out.velocities[i] : ClayVec3{0.0f, 0.0f, 0.0f};
                v = clay::ext::math::Mul(clay::ext::math::Add(v, clay::ext::math::Mul(in.gravity, dt)), damp);
                out.positions[i] = clay::ext::math::Add(out.positions[i], clay::ext::math::Mul(v, dt));
                if (out.velocities)
                    out.velocities[i] = v;
            }
            ++st.stepCount;
            return true;
        };
        return sim_.RegisterSolver(host, std::move(spec), error);
    }

    void Shutdown() override { sim_.Clear(); }

private:
    clay::ext::SimSolverRegistryHandle sim_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeSimSolverExtension)
