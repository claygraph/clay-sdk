/**
 * @file extension.cpp
 * @brief Acme 2D Viewport Domain — canonical Host ABI 1.0 template exercising:
 *   - `clay.viewport_domain`: custom `CLAY_COORD_SPACE_CANVAS_2D` domain and
 *     dockable canvas panel using built-in `ClayCanvas2DCamera`
 *     (`CanvasToScreen`, `ScreenToCanvas`, `HandlePanZoomInput`),
 *     `Draw2DGizmo`, and `Snap2DPoint` (grid + candidate vertex snapping).
 *   - `clay.overlay`: registers a domain-scoped overlay channel and renders
 *     2D filled polygons (`PolygonFilled2D`), smooth cubic Bezier splines
 *     (`BezierCubic2D`), control handles (`Circle2D`), and HUD labels (`Text`).
 *   - `clay.tools`: registers a domain-scoped 2D pattern-editing tool with
 *     `clay::ext::Json`-serialized debug state and hot-reload state preservation.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kDomainId  = "acme.viewport-domain-2d.canvas";
constexpr const char* kPanelId   = "acme.viewport-domain-2d.panel";
constexpr const char* kChannelId = "acme.viewport-domain-2d.overlay";
constexpr const char* kToolId    = "acme.viewport-domain-2d.tool";

struct PatternPoint2D {
    float x = 0.0f;
    float y = 0.0f;
};

struct SharedCanvasState {
    ClayCanvas2DCamera camera{};
    std::vector<PatternPoint2D> points = {
        {-1.5f, -1.0f},
        { 1.5f, -1.0f},
        { 1.8f,  1.2f},
        {-1.2f,  1.4f}
    };
    int32_t selectedIndex = 0;
    int32_t dragIndex = -1;
    bool snapToGrid = true;
    float gridSpacing = 0.25f;
    bool showBezierHull = true;
    uint32_t lastSnapFlag = CLAY_SNAP_2D_NONE;

    SharedCanvasState() {
        camera.struct_size = sizeof(ClayCanvas2DCamera);
        camera.pan_x = 0.0f;
        camera.pan_y = 0.0f;
        camera.zoom = 110.0f;
        camera.viewport_width = 640.0f;
        camera.viewport_height = 480.0f;
        camera.min_zoom = 16.0f;
        camera.max_zoom = 640.0f;
    }
};

struct HotStateHeader {
    uint32_t magic = 0x56443231u; // 'VD21'
    uint32_t version = 1u;
    float panX = 0.0f;
    float panY = 0.0f;
    float zoom = 110.0f;
    int32_t selectedIndex = 0;
    uint32_t snapToGrid = 1u;
    float gridSpacing = 0.25f;
    uint32_t showBezierHull = 1u;
    uint32_t pointCount = 0u;
};

struct Tool2DState {
    SharedCanvasState* shared = nullptr;
};

class AcmeViewportDomain2DExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;

        // 1. Register custom 2D viewport domain.
        ViewportDomainSpec domain;
        domain.domainId = kDomainId;
        domain.displayName = "Acme 2D Pattern Canvas";
        domain.coordinateSpace = CLAY_COORD_SPACE_CANVAS_2D;
        if (!viewportDomains_.RegisterDomain(host, domain, error)) {
            return false;
        }

        // 2. Register 2D overlay channel.
        OverlayChannelSpec channel;
        channel.channelId = kChannelId;
        channel.phase = CLAY_OVERLAY_PHASE_OVERLAY;
        channel.depthMode = CLAY_OVERLAY_DEPTH_ALWAYS;
        channel.hiddenByDefault = false;
        if (!overlays_.RegisterChannel(host, channel, error)) {
            return false;
        }

        // 3. Register dockable 2D canvas panel using built-in ClayCanvas2DCamera,
        //    Draw2DGizmo, Snap2DPoint, PolygonFilled2D, and BezierCubic2D.
        CanvasViewportPanelSpec panel;
        panel.panelId = kPanelId;
        panel.displayName = "Acme 2D Pattern Editor";
        panel.domainId = kDomainId;
        panel.windowMenuSection = "Extensions";
        panel.dockPreference = CLAY_UI_DOCK_RIGHT;
        panel.visibleByDefault = false;
        panel.useBuiltin2DCamera = true;
        panel.clearColor = Color4(0.11f, 0.12f, 0.145f, 1.0f);

        panel.drawToolbar = [this](const UiBuilder& ui) {
            if (ui.Button("Reset View")) {
                shared_.camera.pan_x = 0.0f;
                shared_.camera.pan_y = 0.0f;
                shared_.camera.zoom = 110.0f;
            }
            ui.SameLine();
            (void)ui.Checkbox("Snap Grid", shared_.snapToGrid);
            ui.SameLine();
            (void)ui.Checkbox("Bezier Curve", shared_.showBezierHull);
            ui.SameLine();
            if (ui.Button("Add Control Point")) {
                shared_.points.push_back({0.0f, 0.0f});
                shared_.selectedIndex = static_cast<int32_t>(shared_.points.size()) - 1;
            }
            ui.SameLine();
            const std::string zoomLabel =
                "Zoom: " + std::to_string(static_cast<int>(shared_.camera.zoom)) + " px/u";
            ui.Text(zoomLabel.c_str());
        };

        panel.onPanZoom = [this](Vec2 panDeltaPx, float zoomFactor, Vec2 cursorPx) {
            bool changed = false;
            if (!ViewportDomainRegistry::HandlePanZoomInput(
                    host_, shared_.camera, panDeltaPx, zoomFactor, cursorPx, &changed)) {
                shared_.camera.pan_x += panDeltaPx.x / std::max(shared_.camera.zoom, 1.0f);
                shared_.camera.pan_y += panDeltaPx.y / std::max(shared_.camera.zoom, 1.0f);
                shared_.camera.zoom = Clamp(shared_.camera.zoom * zoomFactor, 16.0f, 640.0f);
            }
        };

        panel.buildOverlayFrame = [this](const ClayCanvasFrameInfo& frame,
                                         const OverlayDrawer& drawer) {
            // Sync host-managed viewport dimensions into our camera struct.
            shared_.camera.viewport_width = std::max(frame.width, 1.0f);
            shared_.camera.viewport_height = std::max(frame.height, 1.0f);
            if (frame.camera_2d.struct_size >= sizeof(ClayCanvas2DCamera) &&
                frame.camera_2d.zoom > 0.0f) {
                shared_.camera = frame.camera_2d;
            }

            // Convert canvas coordinates to screen-space points via host camera API.
            std::vector<ClayVec2> screenPolygon;
            screenPolygon.reserve(shared_.points.size());
            for (const PatternPoint2D& pt : shared_.points) {
                Vec2 screenPt{};
                if (!ViewportDomainRegistry::CanvasToScreen(
                        host_, shared_.camera, Vec2(pt.x, pt.y), screenPt)) {
                    screenPt = Vec2(
                        frame.width * 0.5f + (pt.x + shared_.camera.pan_x) * shared_.camera.zoom,
                        frame.height * 0.5f - (pt.y + shared_.camera.pan_y) * shared_.camera.zoom);
                }
                screenPolygon.push_back(screenPt);
            }

            // 1. Filled 2D polygon interior
            if (screenPolygon.size() >= 3u) {
                drawer.PolygonFilled2D(
                    kChannelId, screenPolygon,
                    Color4(0.20f, 0.58f, 0.92f, 0.22f),
                    "acme.pattern.fill");
            }

            // 2. Closed control polygon outline + smooth cubic Bezier segments
            const size_t n = screenPolygon.size();
            for (size_t i = 0u; i < n; ++i) {
                const Vec2 a = screenPolygon[i];
                const Vec2 b = screenPolygon[(i + 1u) % n];
                drawer.Line(
                    kChannelId, Vec3(a.x, a.y, 0.0f), Vec3(b.x, b.y, 0.0f),
                    Color4(0.32f, 0.78f, 0.98f, 0.85f), 2.0f, "acme.pattern.edge");

                if (shared_.showBezierHull && n >= 3u) {
                    const Vec2 prev = screenPolygon[(i + n - 1u) % n];
                    const Vec2 next = screenPolygon[(i + 2u) % n];
                    const Vec2 c1 = a + (b - prev) * 0.18f;
                    const Vec2 c2 = b - (next - a) * 0.18f;
                    drawer.BezierCubic2D(
                        kChannelId, a, c1, c2, b,
                        Color4(0.98f, 0.80f, 0.24f, 0.95f), 2.5f, 24u, "acme.pattern.bezier");
                }
            }

            // 3. Control vertices
            for (size_t i = 0u; i < n; ++i) {
                const bool selected = (static_cast<int32_t>(i) == shared_.selectedIndex);
                drawer.Circle2D(
                    kChannelId, screenPolygon[i],
                    selected ? 7.0f : 5.0f,
                    selected ? Color4(1.0f, 0.82f, 0.25f, 1.0f)
                             : Color4(0.92f, 0.95f, 1.0f, 1.0f),
                    2.0f, true, 16u, "acme.pattern.point");
            }

            // 4. Interactive 2D translate gizmo on the selected point
            if (shared_.selectedIndex >= 0 &&
                static_cast<size_t>(shared_.selectedIndex) < shared_.points.size()) {
                PatternPoint2D& sel = shared_.points[static_cast<size_t>(shared_.selectedIndex)];
                ClayGizmo2DDesc gizmoDesc{};
                gizmoDesc.struct_size = sizeof(ClayGizmo2DDesc);
                gizmoDesc.mode = CLAY_GIZMO_2D_TRANSLATE;
                gizmoDesc.pivot_canvas = ClayVec2{sel.x, sel.y};
                gizmoDesc.rotation_radians = 0.0f;
                gizmoDesc.handle_size_px = 42.0f;
                gizmoDesc.enabled = CLAY_TRUE;
                gizmoDesc.channel = kChannelId;
                gizmoDesc.owner_id = "acme.pattern.gizmo";

                ClayGizmo2DResult gizmoResult{};
                if (ViewportDomainRegistry::Draw2DGizmo(
                        host_, drawer, shared_.camera, frame, gizmoDesc, gizmoResult) &&
                    gizmoResult.changed != CLAY_FALSE) {
                    Vec2 candidate(sel.x + gizmoResult.delta_translation.x,
                                   sel.y + gizmoResult.delta_translation.y);
                    candidate = ApplySnap2D(candidate, shared_.selectedIndex);
                    sel.x = candidate.x;
                    sel.y = candidate.y;
                }
            }
        };

        if (!viewportDomains_.RegisterCanvasViewportPanel(host, std::move(panel), error)) {
            return false;
        }

        // 4. Register domain-scoped 2D interactive pattern tool.
        ViewportToolSpec<Tool2DState> tool;
        tool.toolId = kToolId;
        tool.displayName = "Acme 2D Pattern Edit";
        tool.category = "Extensions";
        tool.domainId = kDomainId;
        tool.order = 260;

        tool.onActivate = [this](Tool2DState& s, const ToolHost& th) {
            s.shared = &shared_;
            th.SetStatus("Acme 2D Pattern Edit active — drag vertices with grid/point snapping.",
                         CLAY_SEVERITY_INFO);
        };

        tool.onPointerDown = [this](Tool2DState& s,
                                    const ClayToolPointerEvent& ev,
                                    const ToolHost&) -> bool {
            if (!s.shared || ev.button != CLAY_MOUSE_LEFT) {
                return false;
            }
            const Vec2 canvasPos = ScreenToCanvasOrFallback(ev.viewport_pos);
            float bestDistSq = 0.16f;
            int32_t bestIdx = -1;
            for (size_t i = 0u; i < s.shared->points.size(); ++i) {
                const Vec2 pt(s.shared->points[i].x, s.shared->points[i].y);
                const float d2 = (canvasPos - pt).LengthSq();
                if (d2 < bestDistSq) {
                    bestDistSq = d2;
                    bestIdx = static_cast<int32_t>(i);
                }
            }
            if (bestIdx >= 0) {
                s.shared->selectedIndex = bestIdx;
                s.shared->dragIndex = bestIdx;
                return true;
            }
            return false;
        };

        tool.onPointerMove = [this](Tool2DState& s,
                                    const ClayToolPointerEvent& ev,
                                    const ToolHost&) -> bool {
            if (!s.shared || s.shared->dragIndex < 0 ||
                static_cast<size_t>(s.shared->dragIndex) >= s.shared->points.size()) {
                return false;
            }
            const Vec2 rawCanvas = ScreenToCanvasOrFallback(ev.viewport_pos);
            const Vec2 snapped = ApplySnap2D(rawCanvas, s.shared->dragIndex);
            s.shared->points[static_cast<size_t>(s.shared->dragIndex)] = {snapped.x, snapped.y};
            return true;
        };

        tool.onPointerUp = [](Tool2DState& s,
                              const ClayToolPointerEvent&,
                              const ToolHost&) -> bool {
            if (!s.shared || s.shared->dragIndex < 0) {
                return false;
            }
            s.shared->dragIndex = -1;
            return true;
        };

        tool.queryDebugStateJson = [](const Tool2DState& s) -> std::string {
            const SharedCanvasState* sh = s.shared;
            return Json::Object({
                {"domainId", kDomainId},
                {"pointCount", sh ? static_cast<int64_t>(sh->points.size()) : 0},
                {"selectedIndex", sh ? static_cast<int64_t>(sh->selectedIndex) : -1},
                {"snapToGrid", sh ? sh->snapToGrid : false},
                {"zoom", sh ? static_cast<double>(sh->camera.zoom) : 0.0}
            }).Dump();
        };

        if (!tools_.RegisterTool<Tool2DState>(host, std::move(tool), error)) {
            return false;
        }

        host.LogInfo(
                 "Acme 2D Viewport Domain ready (ClayCanvas2DCamera, 2D gizmo, snapping, Bezier/polygon overlays).");
        return true;
    }

    void Shutdown() override {
        tools_.Clear();
        viewportDomains_.Clear();
        overlays_.Clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotStateHeader hdr{};
        hdr.panX = shared_.camera.pan_x;
        hdr.panY = shared_.camera.pan_y;
        hdr.zoom = shared_.camera.zoom;
        hdr.selectedIndex = shared_.selectedIndex;
        hdr.snapToGrid = shared_.snapToGrid ? 1u : 0u;
        hdr.gridSpacing = shared_.gridSpacing;
        hdr.showBezierHull = shared_.showBezierHull ? 1u : 0u;
        hdr.pointCount = static_cast<uint32_t>(shared_.points.size());

        const size_t pointsBytes = shared_.points.size() * sizeof(PatternPoint2D);
        outBytes.resize(sizeof(HotStateHeader) + pointsBytes);
        std::memcpy(outBytes.data(), &hdr, sizeof(HotStateHeader));
        if (pointsBytes > 0u) {
            std::memcpy(outBytes.data() + sizeof(HotStateHeader),
                        shared_.points.data(),
                        pointsBytes);
        }
        return true;
    }

    bool DeserializeHotState(std::span<const uint8_t> bytes) override {
        if (bytes.size() < sizeof(HotStateHeader)) {
            return false;
        }
        HotStateHeader hdr{};
        std::memcpy(&hdr, bytes.data(), sizeof(HotStateHeader));
        if (hdr.magic != 0x56443231u || hdr.version != 1u) {
            return false;
        }
        const size_t expectedSize =
            sizeof(HotStateHeader) + static_cast<size_t>(hdr.pointCount) * sizeof(PatternPoint2D);
        if (bytes.size() != expectedSize || hdr.pointCount > 4096u) {
            return false;
        }
        shared_.camera.pan_x = hdr.panX;
        shared_.camera.pan_y = hdr.panY;
        shared_.camera.zoom = Clamp(hdr.zoom, 16.0f, 640.0f);
        shared_.selectedIndex = hdr.selectedIndex;
        shared_.snapToGrid = hdr.snapToGrid != 0u;
        shared_.gridSpacing = std::max(hdr.gridSpacing, 0.05f);
        shared_.showBezierHull = hdr.showBezierHull != 0u;
        shared_.points.resize(hdr.pointCount);
        if (hdr.pointCount > 0u) {
            std::memcpy(shared_.points.data(),
                        bytes.data() + sizeof(HotStateHeader),
                        static_cast<size_t>(hdr.pointCount) * sizeof(PatternPoint2D));
        }
        return true;
    }

private:
    Vec2 ScreenToCanvasOrFallback(Vec2 screenPos) const noexcept {
        Vec2 out{};
        if (ViewportDomainRegistry::ScreenToCanvas(host_, shared_.camera, screenPos, out)) {
            return out;
        }
        const float zoom = std::max(shared_.camera.zoom, 1.0f);
        return Vec2(
            (screenPos.x - shared_.camera.viewport_width * 0.5f) / zoom - shared_.camera.pan_x,
            -(screenPos.y - shared_.camera.viewport_height * 0.5f) / zoom - shared_.camera.pan_y);
    }

    Vec2 ApplySnap2D(Vec2 queryCanvas, int32_t excludeIndex) {
        if (!shared_.snapToGrid) {
            shared_.lastSnapFlag = CLAY_SNAP_2D_NONE;
            return queryCanvas;
        }
        std::vector<ClayVec2> candidates;
        candidates.reserve(shared_.points.size());
        for (size_t i = 0u; i < shared_.points.size(); ++i) {
            if (static_cast<int32_t>(i) == excludeIndex) {
                continue;
            }
            candidates.push_back(ClayVec2{shared_.points[i].x, shared_.points[i].y});
        }

        ClaySnap2DRequest req{};
        req.struct_size = sizeof(ClaySnap2DRequest);
        req.snap_flags = CLAY_SNAP_2D_GRID | CLAY_SNAP_2D_POINT;
        req.query_canvas = queryCanvas;
        req.snap_radius_px = 12.0f;
        req.grid_spacing_canvas = shared_.gridSpacing;
        req.candidate_points = candidates.empty() ? nullptr : candidates.data();
        req.candidate_point_count = static_cast<uint32_t>(candidates.size());

        ClaySnap2DResult res{};
        if (ViewportDomainRegistry::Snap2DPoint(host_, shared_.camera, req, res)) {
            shared_.lastSnapFlag = res.matched_flag;
            return Vec2(res.snapped_canvas);
        }
        const float step = std::max(shared_.gridSpacing, 0.05f);
        shared_.lastSnapFlag = CLAY_SNAP_2D_GRID;
        return Vec2(std::round(queryCanvas.x / step) * step,
                    std::round(queryCanvas.y / step) * step);
    }

    HostContext host_;
    ViewportDomainRegistry viewportDomains_;
    OverlayRegistry overlays_;
    ToolsRegistry tools_;
    SharedCanvasState shared_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeViewportDomain2DExtension)
