#include <clay_ext/extension.hpp>
#include <clay_ext/math.hpp>
#include <clay_ext/tools.hpp>

#include <string>
#include <vector>

namespace {

struct ToolState {
    float radius = 0.25f;
    bool hasHoverHit = false;
    ClayVec3 hoverPoint{0.0f, 0.0f, 0.0f};
    ClayVec3 hoverNormal{0.0f, 1.0f, 0.0f};
};

class AcmeViewportToolExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::ViewportToolSpec<ToolState> spec;
        spec.toolId = "acme.viewport-tool";
        spec.displayName = "Acme Probe Tool";
        spec.category = "Extensions";
        spec.onPointerMove = [](ToolState& st,
                                const ClayToolPointerEvent& ev,
                                const clay::ext::ToolHostContext& toolHost) {
            if (!ev.has_ray)
                return false;
            ClayToolRaycastHit hit{};
            st.hasHoverHit = toolHost.RaycastScene(ev.ray_origin, ev.ray_direction, hit);
            if (st.hasHoverHit) {
                st.hoverPoint = hit.point;
                st.hoverNormal = hit.has_normal ? hit.normal : ClayVec3{0.0f, 1.0f, 0.0f};
            }
            return false;
        };
        spec.onDrawOverlay = [](ToolState& st, const clay::ext::OverlayDrawer& draw) {
            if (!st.hasHoverHit)
                return;
            draw.Sphere(st.hoverPoint, st.radius, {0.2f, 0.85f, 1.0f, 1.0f}, 2.0f);
            const ClayVec3 tip = clay::ext::math::Add(
                st.hoverPoint, clay::ext::math::Mul(st.hoverNormal, st.radius * 1.5f));
            draw.Line(st.hoverPoint, tip, {1.0f, 0.85f, 0.2f, 1.0f}, 2.0f);
        };
        spec.collectOptions = [](const ToolState& st, std::vector<clay::ext::ToolOptionValue>& out) {
            clay::ext::ToolOptionValue opt;
            opt.id = "radius";
            opt.label = "Probe Radius";
            opt.kind = CLAY_TOOL_OPT_FLOAT;
            opt.floatValue = st.radius;
            opt.minValue = 0.01f;
            opt.maxValue = 5.0f;
            out.push_back(opt);
        };
        spec.onOptionChanged = [](ToolState& st, const std::string& id,
                                  const ClayToolOptionDesc& val, const clay::ext::ToolHostContext&) {
            if (id == "radius")
                st.radius = val.float_value;
        };

        if (!tools_.Register(host, std::move(spec), error))
            return false;
        host.LogInfo("Loaded acme.viewport-tool.");
        return true;
    }

    void Shutdown() override { tools_.Clear(); }

private:
    clay::ext::ToolsRegistryHandle tools_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeViewportToolExtension)
