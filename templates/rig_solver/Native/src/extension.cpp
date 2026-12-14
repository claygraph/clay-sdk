#include <clay_ext/extension.hpp>
#include <clay_ext/math.hpp>
#include <clay_ext/rig_solver.hpp>

#include <cmath>
#include <string>

namespace {

struct TwistDistributeInput {
    float totalAngleRadians = 0.0f;
    float weight = 1.0f;
};

struct TwistDistributeOutput {
    float appliedAngleRadians = 0.0f;
};

class AcmeRigSolverExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::BehaviorFunctionSpec<TwistDistributeInput, TwistDistributeOutput> fn;
        fn.stableId = "acme.rig-solver.distribute";
        fn.abiVersion = 1u;
        fn.invoke = [](const TwistDistributeInput& in, TwistDistributeOutput& out) {
            out.appliedAngleRadians = in.totalAngleRadians * in.weight;
            return true;
        };
        if (!solvers_.RegisterBehaviorFunction(host, std::move(fn), error))
            return false;

        clay::ext::RigPoseSolverSpec solver;
        solver.solverId = "acme.rig-solver";
        solver.displayName = "Acme Twist Distribute Solver";
        solver.description = "Distributes axial twist evenly down a skeleton joint chain.";
        solver.evaluate = [](clay::ext::RigPoseEvalView& view, std::string&) {
            auto pose = view.LocalPose();
            if (pose.empty())
                return true;
            const float angle = static_cast<float>(view.Param("angleRadians", 0.5)) * view.Weight();
            const float perJoint = angle / static_cast<float>(pose.size());
            const ClayQuat delta = clay::ext::math::FromAxisAngle({0.0f, 1.0f, 0.0f}, perJoint);
            for (auto& xf : pose)
                xf.rotation = clay::ext::math::Normalize(clay::ext::math::Mul(xf.rotation, delta));
            return true;
        };
        if (!solvers_.RegisterPoseSolver(host, std::move(solver), error))
            return false;

        host.LogInfo("Acme Rig Solver initialized.");
        return true;
    }

    void Shutdown() override { solvers_.Clear(); }

private:
    clay::ext::RigSolverRegistryHandle solvers_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeRigSolverExtension)
