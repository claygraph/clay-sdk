#include <clay_ext/anim_modifier.hpp>
#include <clay_ext/extension.hpp>
#include <clay_ext/math.hpp>

#include <algorithm>
#include <string>

namespace {

struct DampingState {
    bool initialized = false;
};

class AcmeAnimModifierExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::AnimModifierSpec<DampingState> spec;
        spec.schemaName = "AcmeAnimModifier";
        spec.displayName = "Acme Pose Scale Modifier";
        spec.category = "Motion";
        spec.fields.push_back(clay::ext::AnimModifierFieldSpec{
            "blendToRest", "Blend To Rest", CLAY_ANIM_FIELD_FLOAT, true, 0.25,
            false, {}, true, 0.0, true, 1.0});
        spec.evaluate = [](DampingState& state,
                           clay::ext::AnimModifierEvalView& view,
                           std::string&) {
            state.initialized = true;
            auto pose = view.LocalPose();
            const auto rest = view.RestLocal();
            if (pose.empty() || rest.size() != pose.size())
                return true;
            const float amount =
                std::clamp(static_cast<float>(view.Number("blendToRest", 0.25)), 0.0f, 1.0f) *
                std::clamp(view.Influence(), 0.0f, 1.0f);
            for (size_t i = 0; i < pose.size(); ++i)
                pose[i] = clay::ext::math::Blend(pose[i], rest[i], amount);
            return true;
        };
        if (!anim_.Register(host, std::move(spec), error))
            return false;

        host.LogInfo("Acme Animation Modifier initialized.");
        return true;
    }

    void Shutdown() override { anim_.Clear(); }

private:
    clay::ext::AnimModifierRegistryHandle anim_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeAnimModifierExtension)
