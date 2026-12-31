/**
 * @file clay_ext/viewport_domain.hpp
 * @brief Canonical C++20 RAII wrappers over clay_abi/clay_viewport_domain.h
 *        ("clay.viewport_domain", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_viewport_domain.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/overlay.hpp"
#include "clay_ext/ui.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct ViewportDomainSpec {
    std::string domainId;
    std::string displayName;
    ClayCoordinateSpace coordinateSpace = CLAY_COORD_SPACE_CANVAS_2D;
};

struct CanvasViewportPanelSpec {
    std::string panelId;
    std::string displayName;
    std::string domainId;
    std::string windowMenuSection = "Extensions";
    int32_t menuOrder = 260;
    ClayUiDockPreference dockPreference = CLAY_UI_DOCK_RIGHT;
    bool visibleByDefault = false;
    bool useBuiltin2DCamera = true;
    Color4 clearColor{0.14f, 0.145f, 0.165f, 1.0f};
    std::function<void(const UiBuilder&)> drawToolbar;
    std::function<void(const ClayCanvasFrameInfo&, const OverlayDrawer&)> buildOverlayFrame;
    std::function<void(Vec2 panDeltaPx, float zoomFactor, Vec2 cursorPx)> onPanZoom;
};

/**
 * Movable RAII lease for a non-authoring transient mesh presentation override.
 */
class TransientMeshOverride {
public:
    TransientMeshOverride() noexcept = default;
    TransientMeshOverride(const ClayViewportDomainApi* api,
                          ClayOwnerToken owner,
                          ClayTransientOverrideHandle handle) noexcept
        : api_(api), owner_(owner), handle_(handle) {}

    ~TransientMeshOverride() { Reset(); }

    TransientMeshOverride(const TransientMeshOverride&) = delete;
    TransientMeshOverride& operator=(const TransientMeshOverride&) = delete;

    TransientMeshOverride(TransientMeshOverride&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    TransientMeshOverride& operator=(TransientMeshOverride&& other) noexcept {
        if (this != &other) {
            Reset();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept { return api_ != nullptr && handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayTransientOverrideHandle Handle() const noexcept { return handle_; }

    ClayTransientOverrideHandle Release() noexcept {
        api_ = nullptr;
        owner_ = nullptr;
        return std::exchange(handle_, CLAY_INVALID_HANDLE);
    }

    void Reset() noexcept {
        if (api_ && owner_ && handle_ != CLAY_INVALID_HANDLE &&
            api_->clear_transient_mesh_override) {
            (void)api_->clear_transient_mesh_override(owner_, handle_);
        }
        api_ = nullptr;
        owner_ = nullptr;
        handle_ = CLAY_INVALID_HANDLE;
    }

private:
    const ClayViewportDomainApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClayTransientOverrideHandle handle_ = CLAY_INVALID_HANDLE;
};

/**
 * Movable, destructor-safe RAII registry & client over `ClayViewportDomainApi`
 * ("clay.viewport_domain").
 */
struct MeshPreviewTextureChannel {
    std::string channelName;
    std::string expectedTargetKey;
    int32_t targetUvSetIndex = 0;
    bool isSrgb = false;
    uint32_t width = 0u;
    uint32_t height = 0u;
    std::vector<uint8_t> rgba8Pixels;
};

struct MeshRenderPreviewDesc {
    std::string primPath;
    std::string previewOwnerId;
    std::vector<Vec3> positions;
    std::vector<Vec4> vertexColors;
    std::string materialPrimPath;
    std::vector<MeshPreviewTextureChannel> previewTextures;
};

class ViewportDomainRegistry {
public:
    ViewportDomainRegistry() noexcept = default;
    ~ViewportDomainRegistry() { Clear(); }

    ViewportDomainRegistry(const ViewportDomainRegistry&) = delete;
    ViewportDomainRegistry& operator=(const ViewportDomainRegistry&) = delete;

    ViewportDomainRegistry(ViewportDomainRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          domains_(std::move(other.domains_)),
          panels_(std::move(other.panels_)) {}

    ViewportDomainRegistry& operator=(ViewportDomainRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            domains_ = std::move(other.domains_);
            panels_ = std::move(other.panels_);
        }
        return *this;
    }

    /* ---- Domains & Hosted Canvas Panels ---- */

    bool RegisterDomain(const HostContext& host,
                        const ViewportDomainSpec& spec,
                        std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_domain) return false;

        ClayViewportDomainDesc desc{};
        desc.struct_size = sizeof(ClayViewportDomainDesc);
        desc.domain_id = spec.domainId.c_str();
        desc.display_name = spec.displayName.c_str();
        desc.coordinate_space = static_cast<uint32_t>(spec.coordinateSpace);

        ErrorScope err;
        if (api->register_domain(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_domain failed.");
            return false;
        }
        domains_.push_back(spec.domainId);
        return true;
    }

    bool UnregisterDomain(std::string_view domainId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_domain || domainId.empty()) return false;
        const std::string idStr(domainId);
        domains_.erase(std::remove(domains_.begin(), domains_.end(), idStr), domains_.end());
        return api_->unregister_domain(owner_, idStr.c_str()) == CLAY_OK;
    }

    bool RegisterCanvasViewportPanel(const HostContext& host,
                                     CanvasViewportPanelSpec spec,
                                     std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_canvas_viewport_panel) return false;

        auto entry = std::make_unique<PanelEntry>();
        entry->spec = std::move(spec);

        ClayCanvasViewportPanelDesc desc{};
        desc.struct_size = sizeof(ClayCanvasViewportPanelDesc);
        desc.panel_id = entry->spec.panelId.c_str();
        desc.display_name = entry->spec.displayName.c_str();
        desc.domain_id = entry->spec.domainId.c_str();
        desc.window_menu_section = entry->spec.windowMenuSection.c_str();
        desc.menu_order = entry->spec.menuOrder;
        desc.dock_preference = static_cast<uint32_t>(entry->spec.dockPreference);
        desc.visible_by_default = entry->spec.visibleByDefault ? CLAY_TRUE : CLAY_FALSE;
        desc.use_builtin_2d_camera = entry->spec.useBuiltin2DCamera ? CLAY_TRUE : CLAY_FALSE;
        desc.clear_color = entry->spec.clearColor;
        desc.user_data = entry.get();
        desc.draw_toolbar = entry->spec.drawToolbar ? &DrawToolbarTrampoline : nullptr;
        desc.build_overlay_frame = entry->spec.buildOverlayFrame ? &BuildOverlayTrampoline : nullptr;
        desc.on_pan_zoom = entry->spec.onPanZoom ? &PanZoomTrampoline : nullptr;

        ErrorScope err;
        if (api->register_canvas_viewport_panel(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_canvas_viewport_panel failed.");
            return false;
        }
        panels_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterCanvasViewportPanel(std::string_view panelId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_canvas_viewport_panel || panelId.empty()) {
            return false;
        }
        const std::string idStr(panelId);
        const ClayStatus st = api_->unregister_canvas_viewport_panel(owner_, idStr.c_str());
        panels_.erase(
            std::remove_if(panels_.begin(), panels_.end(),
                           [&](const std::unique_ptr<PanelEntry>& e) {
                               return e && e->spec.panelId == idStr;
                           }),
            panels_.end());
        return st == CLAY_OK;
    }

    bool SetPanelVisible(const HostContext& host,
                         const char* panelId,
                         bool visible) const noexcept {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        return api && api->set_panel_visible &&
               api->set_panel_visible(panelId, visible ? CLAY_TRUE : CLAY_FALSE) == CLAY_OK;
    }

    /* ---- 2D Camera Transforms, Gizmos & Snapping ---- */

    static bool CanvasToScreen(const HostContext& host,
                               const ClayCanvas2DCamera& camera,
                               Vec2 canvasPos,
                               Vec2& outScreenPos) noexcept {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->canvas_to_screen) return false;
        ClayVec2 out{};
        if (api->canvas_to_screen(&camera, canvasPos, &out) != CLAY_OK) return false;
        outScreenPos = out;
        return true;
    }

    static bool ScreenToCanvas(const HostContext& host,
                               const ClayCanvas2DCamera& camera,
                               Vec2 screenPos,
                               Vec2& outCanvasPos) noexcept {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->screen_to_canvas) return false;
        ClayVec2 out{};
        if (api->screen_to_canvas(&camera, screenPos, &out) != CLAY_OK) return false;
        outCanvasPos = out;
        return true;
    }

    static bool HandlePanZoomInput(const HostContext& host,
                                   ClayCanvas2DCamera& inOutCamera,
                                   Vec2 panDeltaPx,
                                   float zoomFactor,
                                   Vec2 cursorScreenPx,
                                   bool* outChanged = nullptr) noexcept {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->handle_pan_zoom_input) return false;
        if (inOutCamera.struct_size == 0u) {
            inOutCamera.struct_size = sizeof(ClayCanvas2DCamera);
        }
        ClayBool changed = CLAY_FALSE;
        const ClayStatus st = api->handle_pan_zoom_input(
            &inOutCamera, panDeltaPx, zoomFactor, cursorScreenPx,
            outChanged ? &changed : nullptr);
        if (outChanged) *outChanged = changed != CLAY_FALSE;
        return st == CLAY_OK;
    }

    static bool Draw2DGizmo(const HostContext& host,
                            const OverlayDrawer& drawer,
                            const ClayCanvas2DCamera& camera,
                            const ClayCanvasFrameInfo& frame,
                            const ClayGizmo2DDesc& desc,
                            ClayGizmo2DResult& outResult) noexcept {
        outResult = {};
        outResult.struct_size = sizeof(ClayGizmo2DResult);
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->draw_2d_gizmo || !drawer.Valid()) return false;
        ClayGizmo2DDesc copy = desc;
        if (copy.struct_size == 0u) copy.struct_size = sizeof(ClayGizmo2DDesc);
        return api->draw_2d_gizmo(drawer.Raw(), &camera, &frame, &copy, &outResult) == CLAY_OK;
    }

    static bool Snap2DPoint(const HostContext& host,
                            const ClayCanvas2DCamera& camera,
                            const ClaySnap2DRequest& request,
                            ClaySnap2DResult& outResult) noexcept {
        outResult = {};
        outResult.struct_size = sizeof(ClaySnap2DResult);
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->snap_2d_point) return false;
        ClaySnap2DRequest copy = request;
        if (copy.struct_size == 0u) copy.struct_size = sizeof(ClaySnap2DRequest);
        return api->snap_2d_point(&camera, &copy, &outResult) == CLAY_OK &&
               outResult.snapped != CLAY_FALSE;
    }

    /* ---- Transient Mesh & Prim Presentation Overrides ---- */

    static TransientMeshOverride SetTransientMeshOverride(
        const HostContext& host,
        const char* primPath,
        ClayMeshPresentationMode mode,
        Color4 tint = Color4::Transparent(),
        std::string* outError = nullptr) {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->set_transient_mesh_override) {
            if (outError) *outError = "Host does not provide clay.viewport_domain.";
            return {};
        }
        ClayTransientMeshOverrideDesc desc{};
        desc.struct_size = sizeof(ClayTransientMeshOverrideDesc);
        desc.prim_path = primPath;
        desc.mode = static_cast<uint32_t>(mode);
        desc.tint = tint;

        ClayTransientOverrideHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        if (api->set_transient_mesh_override(host.Owner(), &desc, &handle, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "set_transient_mesh_override failed.");
            return {};
        }
        return TransientMeshOverride(api, host.Owner(), handle);
    }

    static bool SetTransientPrimTransform(const HostContext& host,
                                          const char* primPath,
                                          const Mat4& worldMatrix,
                                          std::string* outError = nullptr) {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->set_transient_prim_transform) {
            if (outError) *outError = "Host does not provide clay.viewport_domain.";
            return false;
        }
        const ClayMat4 rawMat = worldMatrix;
        ErrorScope err;
        if (api->set_transient_prim_transform(
                host.Owner(), primPath, &rawMat, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "set_transient_prim_transform failed.");
            return false;
        }
        return true;
    }

    static bool ClearTransientPrimTransform(const HostContext& host,
                                            const char* primPathOrNull = nullptr) noexcept {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        return api && api->clear_transient_prim_transform &&
               api->clear_transient_prim_transform(host.Owner(), primPathOrNull) == CLAY_OK;
    }

    static ClayStatus PublishMeshRenderPreview(const HostContext& host,
                                               const MeshRenderPreviewDesc& desc,
                                               std::string* outError = nullptr) {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || !api->publish_mesh_render_preview) {
            if (outError) *outError = "Host does not provide clay.viewport_domain.";
            return CLAY_ERR_UNSUPPORTED;
        }
        std::vector<ClayMeshPreviewTextureChannel> rawTex;
        rawTex.reserve(desc.previewTextures.size());
        for (const auto& ch : desc.previewTextures) {
            ClayMeshPreviewTextureChannel raw{};
            raw.struct_size = sizeof(ClayMeshPreviewTextureChannel);
            raw.width = ch.width;
            raw.height = ch.height;
            raw.target_uv_set_index = ch.targetUvSetIndex;
            raw.is_srgb = ch.isSrgb ? CLAY_TRUE : CLAY_FALSE;
            raw.channel_name = ch.channelName.c_str();
            raw.expected_target_key = ch.expectedTargetKey.empty() ? nullptr : ch.expectedTargetKey.c_str();
            raw.rgba8_pixels = ch.rgba8Pixels.empty() ? nullptr : ch.rgba8Pixels.data();
            raw.rgba8_byte_size = static_cast<uint64_t>(ch.rgba8Pixels.size());
            rawTex.push_back(raw);
        }
        ClayMeshRenderPreviewDesc rawDesc{};
        rawDesc.struct_size = sizeof(ClayMeshRenderPreviewDesc);
        rawDesc.prim_path = desc.primPath.c_str();
        rawDesc.preview_owner_id = desc.previewOwnerId.empty() ? nullptr : desc.previewOwnerId.c_str();
        rawDesc.positions = desc.positions.empty()
            ? nullptr
            : reinterpret_cast<const ClayVec3*>(desc.positions.data());
        rawDesc.position_count = static_cast<uint64_t>(desc.positions.size());
        rawDesc.vertex_colors = desc.vertexColors.empty()
            ? nullptr
            : reinterpret_cast<const ClayVec4*>(desc.vertexColors.data());
        rawDesc.vertex_color_count = static_cast<uint64_t>(desc.vertexColors.size());
        rawDesc.material_prim_path = desc.materialPrimPath.empty() ? nullptr : desc.materialPrimPath.c_str();
        rawDesc.preview_textures = rawTex.empty() ? nullptr : rawTex.data();
        rawDesc.preview_texture_count = static_cast<uint64_t>(rawTex.size());

        ErrorScope err;
        const ClayStatus st = api->publish_mesh_render_preview(host.Owner(), &rawDesc, err.Raw());
        if (st != CLAY_OK)
            err.AssignTo(outError, "publish_mesh_render_preview failed.");
        return st;
    }

    static bool ClearMeshRenderPreview(const HostContext& host,
                                       const char* primPath,
                                       const char* previewOwnerId = nullptr) noexcept {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        return api && api->clear_mesh_render_preview &&
               api->clear_mesh_render_preview(host.Owner(), primPath, previewOwnerId) == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_canvas_viewport_panel) {
                for (const auto& p : panels_) {
                    (void)api_->unregister_canvas_viewport_panel(owner_, p->spec.panelId.c_str());
                }
            }
            if (api_->unregister_domain) {
                for (const auto& d : domains_) {
                    (void)api_->unregister_domain(owner_, d.c_str());
                }
            }
        }
        panels_.clear();
        domains_.clear();
    }

private:
    struct PanelEntry { CanvasViewportPanelSpec spec; };

    const ClayViewportDomainApi* QueryApi(const HostContext& host, std::string& error) {
        const auto* api = host.QueryInterface<ClayViewportDomainApi>(
            CLAY_IFACE_VIEWPORT_DOMAIN, CLAY_ABI_VERSION);
        if (!api || api->struct_size < sizeof(ClayViewportDomainApi)) {
            error = "Host does not provide clay.viewport_domain.";
            return nullptr;
        }
        api_ = api;
        owner_ = host.Owner();
        return api_;
    }

    static void CLAY_EXT_CALL DrawToolbarTrampoline(void* ud, const ClayUiBuilder* ui) {
        auto* e = static_cast<PanelEntry*>(ud);
        if (e && e->spec.drawToolbar) {
            try { e->spec.drawToolbar(UiBuilder(ui)); } catch (...) {}
        }
    }

    static void CLAY_EXT_CALL BuildOverlayTrampoline(void* ud,
                                                     const ClayCanvasFrameInfo* frame,
                                                     const ClayOverlayDrawer* drawer) {
        auto* e = static_cast<PanelEntry*>(ud);
        if (e && e->spec.buildOverlayFrame && frame && drawer) {
            try { e->spec.buildOverlayFrame(*frame, OverlayDrawer(drawer)); } catch (...) {}
        }
    }

    static void CLAY_EXT_CALL PanZoomTrampoline(void* ud,
                                                ClayVec2 panDeltaPx,
                                                float zoomFactor,
                                                ClayVec2 cursorPx) {
        auto* e = static_cast<PanelEntry*>(ud);
        if (e && e->spec.onPanZoom) {
            try { e->spec.onPanZoom(panDeltaPx, zoomFactor, cursorPx); } catch (...) {}
        }
    }

    const ClayViewportDomainApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> domains_;
    std::vector<std::unique_ptr<PanelEntry>> panels_;
};

} // namespace clay::ext
