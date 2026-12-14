#include <clay_ext/extension.hpp>
#include <clay_ext/math.hpp>
#include <clay_ext/retarget.hpp>

#include <algorithm>
#include <string>

namespace {

class AcmeRetargetModifierExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::RetargetModifierSpec spec;
        spec.id = "acme.retarget-modifier";
        spec.displayName = "Acme Ground Clamp Retarget";
        spec.description = "Clamps target root height above a minimum ground plane.";
        spec.priority = 100;
        spec.params.push_back(clay::ext::RetargetParamSpec{
            "groundHeight", "Ground Height", "m", CLAY_RETARGET_PARAM_FLOAT, 0.0, -100.0, 100.0});
        spec.evaluate = [](clay::ext::RetargetEvalView& view, std::string&) {
            auto target = view.TargetPoseLocal();
            const auto parents = view.TargetParents();
            if (target.empty() || view.Strength() <= 0.0f)
                return true;
            const float floorY = static_cast<float>(view.Param("groundHeight", 0.0));
            const float s = std::clamp(view.Strength(), 0.0f, 1.0f);
            for (size_t i = 0; i < target.size(); ++i) {
                const bool isRoot = parents.empty() ? (i == 0) : (parents[i] < 0);
                if (isRoot && target[i].position.y < floorY) {
                    target[i].position.y =
                        target[i].position.y + (floorY - target[i].position.y) * s;
                }
            }
            return true;
        };
        if (!retarget_.Register(host, std::move(spec), error))
            return false;

        host.LogInfo("Acme Retarget Modifier initialized.");
        return true;
    }

    void Shutdown() override { retarget_.Clear(); }

private:
    clay::ext::RetargetRegistryHandle retarget_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeRetargetModifierExtension)
