/**
 * @file extension.cpp
 * @brief Acme Viewport Tool — canonical Host ABI 1.0 interactive 3D tool
 *        exercising:
 *   - `clay.tools`: registers a 3D viewport measurement tool (`RegisterTool`)
 *     using `ToolHost::RaycastScene`, live tool options (`collectOptions` /
 *     `onOptionChanged`), and `clay::ext::Json` debug state introspection.
 *   - `clay.overlay`: registers an overlay channel and draws 3D marker spheres,
 *     measurement lines, and distance labels via `OverlayDrawer`.
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`.
 */
#include <clay_ext/clay_ext.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kToolId    = "acme.viewport-tool.measure";
constexpr const char* kChannelId = "acme.viewport-tool.overlay";

struct SharedToolSettings {
    float markerRadius = 0.08f;
    bool showLabel = true;
    bool hasStart = false;
    bool hasEnd = false;
    Vec3 startPos{};
    Vec3 endPos{};
};

struct MeasureToolState {
    SharedToolSettings* shared = nullptr;
};

struct HotState {
    uint32_t magic = 0x56544C31u; // 'VTL1'
    uint32_t version = 1u;
    float markerRadius = 0.08f;
    uint32_t showLabel = 1u;
    uint32_t hasStart = 0u;
    uint32_t hasEnd = 0u;
    Vec3 startPos{};
    Vec3 endPos{};
};

class AcmeViewportToolExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;

        OverlayChannelSpec channel;
        channel.channelId = kChannelId;
        channel.phase = CLAY_OVERLAY_PHASE_OVERLAY;
        channel.depthMode = CLAY_OVERLAY_DEPTH_SCENE;
        channel.hiddenByDefault = false;
        if (!overlays_.RegisterChannel(host, channel, error)) {
            return false;
        }

        ViewportToolSpec<MeasureToolState> tool;
        tool.toolId = kToolId;
        tool.displayName = "Acme Measure Tool";
        tool.category = "Extensions";
        tool.domainId = "scene3d";
        tool.order = 240;
        tool.contextualHelpBody =
            "Left-click in the 3D viewport to place measurement start and end markers.";

        tool.onActivate = [this](MeasureToolState& s, const ToolHost& th) {
            s.shared = &shared_;
            th.SetStatus("Acme Measure Tool active — click two points to measure distance.",
                         CLAY_SEVERITY_INFO);
        };

        tool.onPointerDown = [](MeasureToolState& s,
                                const ClayToolPointerEvent& ev,
                                const ToolHost& th) -> bool {
            if (!s.shared || ev.button != CLAY_MOUSE_LEFT || ev.has_ray == CLAY_FALSE) {
                return false;
            }
            const Ray ray(ev.ray);
            Vec3 hitPoint{};
            ToolRaycastHit hit{};
            if (th.RaycastScene(ray, hit) && hit.hit) {
                hitPoint = hit.point;
            } else {
                float t = 0.0f;
                if (!ray.IntersectPlane(Vec3::Zero(), Vec3::UnitY(), t) || t < 0.0f) {
                    return false;
                }
                hitPoint = ray.PointAt(t);
            }

            if (!s.shared->hasStart || s.shared->hasEnd) {
                s.shared->startPos = hitPoint;
                s.shared->hasStart = true;
                s.shared->hasEnd = false;
                th.SetStatus("Start point placed — click second point to complete measurement.",
                             CLAY_SEVERITY_INFO);
            } else {
                s.shared->endPos = hitPoint;
                s.shared->hasEnd = true;
                const float dist = (s.shared->endPos - s.shared->startPos).Length();
                std::ostringstream msg;
                msg << "Measured distance: " << std::fixed << std::setprecision(3) << dist << " units.";
                th.SetStatus(msg.str().c_str(), CLAY_SEVERITY_INFO);
            }
            return true;
        };

        tool.onDrawOverlay = [](MeasureToolState& s,
                                const ClayViewportCamera&,
                                const OverlayDrawer& drawer,
                                const ToolHost&) {
            if (!s.shared || !s.shared->hasStart || !drawer) {
                return;
            }
            const Color4 markerColor(1.0f, 0.80f, 0.20f, 1.0f);
            const Color4 lineColor(0.24f, 0.88f, 0.96f, 1.0f);
            drawer.Sphere(kChannelId, s.shared->startPos, s.shared->markerRadius, markerColor, 2.0f);

            if (s.shared->hasEnd) {
                drawer.Sphere(kChannelId, s.shared->endPos, s.shared->markerRadius, markerColor, 2.0f);
                drawer.Line(kChannelId, s.shared->startPos, s.shared->endPos, lineColor, 2.5f);
                if (s.shared->showLabel) {
                    const float dist = (s.shared->endPos - s.shared->startPos).Length();
                    std::ostringstream label;
                    label << std::fixed << std::setprecision(3) << dist << " u";
                    const Vec3 midpoint = (s.shared->startPos + s.shared->endPos) * 0.5f;
                    drawer.Text(kChannelId, midpoint, label.str(), Color4::White(), 15.0f, false, true);
                }
            }
        };

        tool.collectOptions = [](const MeasureToolState& s, std::vector<ToolOptionValue>& opts) {
            if (!s.shared) {
                return;
            }
            ToolOptionValue radiusOpt;
            radiusOpt.id = "markerRadius";
            radiusOpt.label = "Marker Radius";
            radiusOpt.kind = CLAY_TOOL_OPT_FLOAT;
            radiusOpt.floatValue = s.shared->markerRadius;
            radiusOpt.minValue = 0.01f;
            radiusOpt.maxValue = 1.0f;
            radiusOpt.defaultValue = 0.08f;
            opts.push_back(std::move(radiusOpt));

            ToolOptionValue labelOpt;
            labelOpt.id = "showLabel";
            labelOpt.label = "Show Distance Label";
            labelOpt.kind = CLAY_TOOL_OPT_TOGGLE;
            labelOpt.boolValue = s.shared->showLabel;
            opts.push_back(std::move(labelOpt));
        };

        tool.onOptionChanged = [](MeasureToolState& s,
                                  const std::string& optId,
                                  const ClayToolOptionDesc& val,
                                  const ToolHost&) {
            if (!s.shared) {
                return;
            }
            if (optId == "markerRadius") {
                s.shared->markerRadius = Clamp(val.float_value, 0.01f, 1.0f);
            } else if (optId == "showLabel") {
                s.shared->showLabel = val.bool_value != CLAY_FALSE;
            }
        };

        tool.queryDebugStateJson = [](const MeasureToolState& s) -> std::string {
            const SharedToolSettings* sh = s.shared;
            const float dist = (sh && sh->hasStart && sh->hasEnd)
                                   ? (sh->endPos - sh->startPos).Length()
                                   : 0.0f;
            return Json::Object({
                {"toolId", kToolId},
                {"hasStart", sh ? sh->hasStart : false},
                {"hasEnd", sh ? sh->hasEnd : false},
                {"distance", static_cast<double>(dist)},
                {"markerRadius", sh ? static_cast<double>(sh->markerRadius) : 0.0}
            }).Dump();
        };

        if (!tools_.RegisterTool<MeasureToolState>(host, std::move(tool), error)) {
            return false;
        }

        host.LogInfo("Acme Viewport Tool registered (3D Measure Tool + Overlay).");
        return true;
    }

    void Shutdown() override {
        tools_.Clear();
        overlays_.Clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotState snapshot{};
        snapshot.markerRadius = shared_.markerRadius;
        snapshot.showLabel = shared_.showLabel ? 1u : 0u;
        snapshot.hasStart = shared_.hasStart ? 1u : 0u;
        snapshot.hasEnd = shared_.hasEnd ? 1u : 0u;
        snapshot.startPos = shared_.startPos;
        snapshot.endPos = shared_.endPos;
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
        if (restored.magic != 0x56544C31u || restored.version != 1u) {
            return false;
        }
        shared_.markerRadius = Clamp(restored.markerRadius, 0.01f, 1.0f);
        shared_.showLabel = restored.showLabel != 0u;
        shared_.hasStart = restored.hasStart != 0u;
        shared_.hasEnd = restored.hasEnd != 0u;
        shared_.startPos = restored.startPos;
        shared_.endPos = restored.endPos;
        return true;
    }

private:
    HostContext host_;
    OverlayRegistry overlays_;
    ToolsRegistry tools_;
    SharedToolSettings shared_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeViewportToolExtension)
