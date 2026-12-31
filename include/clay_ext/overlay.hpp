/**
 * @file clay_ext/overlay.hpp
 * @brief Canonical C++20 RAII wrappers over clay_abi/clay_overlay.h
 *        ("clay.overlay", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_overlay.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"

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

class OverlayDrawer {
public:
    OverlayDrawer() noexcept = default;
    explicit OverlayDrawer(const ClayOverlayDrawer* raw) noexcept : raw_(raw) {}

    const ClayOverlayDrawer* Raw() const noexcept { return raw_; }
    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayOverlayDrawer);
    }
    explicit operator bool() const noexcept { return Valid(); }

    bool IsChannelVisible(const char* channel) const noexcept {
        return Valid() && raw_->is_channel_visible &&
               raw_->is_channel_visible(raw_->host_ctx, channel) != CLAY_FALSE;
    }

    bool AllowGpuResourceUpdates() const noexcept {
        return Valid() && raw_->allow_gpu_resource_updates &&
               raw_->allow_gpu_resource_updates(raw_->host_ctx) != CLAY_FALSE;
    }

    void Line(const char* channel,
              Vec3 a,
              Vec3 b,
              Color4 rgba,
              float thickness = 1.5f,
              const char* ownerId = nullptr,
              ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->line) {
            raw_->line(raw_->host_ctx, channel, a, b, rgba, thickness, ownerId, hitProxy);
        }
    }

    void Polyline(const char* channel,
                  std::span<const ClayVec3> points,
                  bool closed,
                  Color4 rgba,
                  float thickness = 1.5f,
                  const char* ownerId = nullptr,
                  ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->polyline && !points.empty()) {
            raw_->polyline(
                raw_->host_ctx, channel, points.data(),
                static_cast<uint32_t>(points.size()),
                closed ? CLAY_TRUE : CLAY_FALSE,
                rgba, thickness, ownerId, hitProxy);
        }
    }

    void Point(const char* channel,
               Vec3 pos,
               Color4 rgba,
               float sizePx = 5.0f,
               ClayOverlayPointShape shape = CLAY_OVERLAY_POINT_SQUARE,
               const char* ownerId = nullptr,
               ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->point) {
            raw_->point(
                raw_->host_ctx, channel, pos, rgba, sizePx,
                static_cast<uint32_t>(shape), ownerId, hitProxy);
        }
    }

    void Circle2D(const char* channel,
                  Vec2 center,
                  float radius,
                  Color4 rgba,
                  float thickness = 1.5f,
                  bool filled = false,
                  uint32_t segments = 0u,
                  const char* ownerId = nullptr,
                  ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->circle_2d) {
            raw_->circle_2d(
                raw_->host_ctx, channel, center, radius, rgba, thickness,
                filled ? CLAY_TRUE : CLAY_FALSE, segments, ownerId, hitProxy);
        }
    }

    void Sphere(const char* channel,
                Vec3 center,
                float radius,
                Color4 rgba,
                float thickness = 1.5f,
                const char* ownerId = nullptr,
                ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->sphere) {
            raw_->sphere(raw_->host_ctx, channel, center, radius, rgba, thickness, ownerId, hitProxy);
        }
    }

    void Capsule(const char* channel,
                 const Mat4& transform,
                 float radius,
                 float halfLength,
                 Color4 rgba,
                 float thickness = 1.5f,
                 const char* ownerId = nullptr,
                 ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->capsule) {
            raw_->capsule(
                raw_->host_ctx, channel, transform, radius, halfLength,
                rgba, thickness, ownerId, hitProxy);
        }
    }

    void Box(const char* channel,
             Vec3 minPt,
             Vec3 maxPt,
             Color4 rgba,
             float thickness = 1.5f,
             const char* ownerId = nullptr,
             ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->box) {
            raw_->box(raw_->host_ctx, channel, minPt, maxPt, rgba, thickness, ownerId, hitProxy);
        }
    }

    void OrientedBox(const char* channel,
                     const Mat4& transform,
                     Vec3 halfExtents,
                     Color4 rgba,
                     float thickness = 1.5f,
                     const char* ownerId = nullptr,
                     ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->oriented_box) {
            raw_->oriented_box(
                raw_->host_ctx, channel, transform, halfExtents,
                rgba, thickness, ownerId, hitProxy);
        }
    }

    void Arrow(const char* channel,
               Vec3 start,
               Vec3 end,
               Color4 rgba,
               float headLength = 0.15f,
               float headRadius = 0.06f,
               float thickness = 1.5f,
               const char* ownerId = nullptr,
               ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->arrow) {
            raw_->arrow(
                raw_->host_ctx, channel, start, end, headLength, headRadius,
                rgba, thickness, ownerId, hitProxy);
        }
    }

    void PlaneGrid(const char* channel,
                   const Mat4& transform,
                   Vec2 halfExtents,
                   float spacing,
                   Color4 rgba,
                   float thickness = 1.0f,
                   const char* ownerId = nullptr,
                   ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->plane_grid) {
            raw_->plane_grid(
                raw_->host_ctx, channel, transform, halfExtents, spacing,
                rgba, thickness, ownerId, hitProxy);
        }
    }

    void Text(const char* channel,
              Vec3 pos,
              std::string_view text,
              Color4 rgba,
              float sizePx = 16.0f,
              bool screenSpace = false,
              bool bold = false,
              const char* ownerId = nullptr,
              ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->text) {
            raw_->text(
                raw_->host_ctx, channel, pos, detail::ToView(text), rgba,
                sizePx,
                screenSpace ? CLAY_TRUE : CLAY_FALSE,
                bold ? CLAY_TRUE : CLAY_FALSE,
                ownerId, hitProxy);
        }
    }

    void Triangles(const char* channel,
                   std::span<const ClayOverlayTriangleVertex> vertices,
                   bool writeDepth = false,
                   float depthBias = 0.0f,
                   const char* ownerId = nullptr,
                   ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->triangles && !vertices.empty()) {
            raw_->triangles(
                raw_->host_ctx, channel, vertices.data(),
                static_cast<uint32_t>(vertices.size()),
                writeDepth ? CLAY_TRUE : CLAY_FALSE,
                depthBias, ownerId, hitProxy);
        }
    }

    void ScreenTexturedQuad(const char* channel,
                            const Mat4& mvp,
                            ClayUiTextureHandle texture,
                            float opacity = 1.0f,
                            bool flipY = false,
                            const char* ownerId = nullptr) const noexcept {
        if (Valid() && raw_->screen_textured_quad && texture != CLAY_INVALID_HANDLE) {
            raw_->screen_textured_quad(
                raw_->host_ctx, channel, mvp, texture, opacity,
                flipY ? CLAY_TRUE : CLAY_FALSE, ownerId);
        }
    }

    void BezierCubic2D(const char* channel,
                       Vec2 p0,
                       Vec2 p1,
                       Vec2 p2,
                       Vec2 p3,
                       Color4 rgba,
                       float thickness = 1.5f,
                       uint32_t segments = 0u,
                       const char* ownerId = nullptr,
                       ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->bezier_cubic_2d) {
            raw_->bezier_cubic_2d(
                raw_->host_ctx, channel, p0, p1, p2, p3, rgba,
                thickness, segments, ownerId, hitProxy);
        }
    }

    void BezierQuadratic2D(const char* channel,
                           Vec2 p0,
                           Vec2 p1,
                           Vec2 p2,
                           Color4 rgba,
                           float thickness = 1.5f,
                           uint32_t segments = 0u,
                           const char* ownerId = nullptr,
                           ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->bezier_quadratic_2d) {
            raw_->bezier_quadratic_2d(
                raw_->host_ctx, channel, p0, p1, p2, rgba,
                thickness, segments, ownerId, hitProxy);
        }
    }

    void PolygonFilled2D(const char* channel,
                         std::span<const ClayVec2> points,
                         Color4 rgba,
                         const char* ownerId = nullptr,
                         ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->polygon_filled_2d && !points.empty()) {
            raw_->polygon_filled_2d(
                raw_->host_ctx, channel, points.data(),
                static_cast<uint32_t>(points.size()), rgba, ownerId, hitProxy);
        }
    }

    void DrawRetained(const char* channel,
                      ClayOverlayResourceHandle handle,
                      const Mat4& mvp,
                      const ClayOverlayStyle* style = nullptr,
                      const char* ownerId = nullptr,
                      ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (Valid() && raw_->draw_retained && handle != CLAY_INVALID_HANDLE) {
            raw_->draw_retained(
                raw_->host_ctx, channel, handle, mvp, style, ownerId, hitProxy);
        }
    }

    bool DrawGpuInstanced(const char* channel,
                          const ClayOverlayGpuInstancedDesc& desc,
                          const char* ownerId = nullptr,
                          ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (!Valid() || !raw_->draw_gpu_instanced ||
            desc.instance_buffer == CLAY_INVALID_HANDLE) {
            return false;
        }
        ClayOverlayGpuInstancedDesc copy = desc;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayOverlayGpuInstancedDesc);
        }
        if (copy.style.struct_size == 0u) {
            copy.style.struct_size = sizeof(ClayOverlayStyle);
        }
        return raw_->draw_gpu_instanced(
                   raw_->host_ctx, channel, &copy, ownerId, hitProxy) == CLAY_OK;
    }

    ClayHitProxyHandle RegisterHitProxy(const ClayOverlayHitProxyDesc& desc) const noexcept {
        if (!Valid() || !raw_->register_hit_proxy) {
            return 0u;
        }
        ClayOverlayHitProxyDesc copy = desc;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayOverlayHitProxyDesc);
        }
        return raw_->register_hit_proxy(raw_->host_ctx, &copy);
    }

    void SubmitInteractionRegions(const char* channel,
                                  std::span<const ClayInteractionRegion> regions) const noexcept {
        if (Valid() && raw_->submit_interaction_regions && !regions.empty()) {
            raw_->submit_interaction_regions(
                raw_->host_ctx, channel, regions.data(),
                static_cast<uint32_t>(regions.size()));
        }
    }

private:
    const ClayOverlayDrawer* raw_ = nullptr;
};

struct OverlayChannelSpec {
    std::string channelId;
    ClayOverlayPhase phase = CLAY_OVERLAY_PHASE_OVERLAY;
    ClayOverlayDepthMode depthMode = CLAY_OVERLAY_DEPTH_SCENE;
    ClayOverlayBlendMode blendMode = CLAY_OVERLAY_BLEND_ALPHA;
    bool selectedOnly = false;
    bool respectIsolation = true;
    bool hiddenByDefault = false;
    bool ignoreOwnerVisibility = false;
    uint64_t maxLines = 0u;
    uint64_t maxPoints = 0u;
    uint64_t maxTriangles = 0u;
    uint64_t maxInstances = 0u;
};

struct OverlayProviderSpec {
    std::string providerId;
    std::string consumerTypeId;
    int32_t order = 0;
    std::vector<std::string> demandChannels;
    std::function<void(const ClayOverlayFrameContext&, const OverlayDrawer&)> drawScene;
    std::function<void(std::string_view hostPath,
                       std::string_view consumerPath,
                       Mat4 worldTransform,
                       bool selected,
                       bool active,
                       const OverlayDrawer&)> drawConsumer;
};

/**
 * Movable, destructor-safe RAII registry over `ClayOverlayApi` ("clay.overlay").
 */
class OverlayRegistry {
public:
    OverlayRegistry() noexcept = default;
    ~OverlayRegistry() { Clear(); }

    OverlayRegistry(const OverlayRegistry&) = delete;
    OverlayRegistry& operator=(const OverlayRegistry&) = delete;

    OverlayRegistry(OverlayRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          channels_(std::move(other.channels_)),
          providers_(std::move(other.providers_)),
          retainedHandles_(std::move(other.retainedHandles_)) {}

    OverlayRegistry& operator=(OverlayRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            channels_ = std::move(other.channels_);
            providers_ = std::move(other.providers_);
            retainedHandles_ = std::move(other.retainedHandles_);
        }
        return *this;
    }

    bool RegisterChannel(const HostContext& host,
                         const OverlayChannelSpec& spec,
                         std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_channel) {
            return false;
        }
        ClayOverlayChannelDesc desc{};
        desc.struct_size = sizeof(ClayOverlayChannelDesc);
        desc.channel_id = spec.channelId.c_str();
        desc.phase = static_cast<uint32_t>(spec.phase);
        desc.depth_mode = static_cast<uint32_t>(spec.depthMode);
        desc.blend_mode = static_cast<uint32_t>(spec.blendMode);
        desc.selected_only = spec.selectedOnly ? CLAY_TRUE : CLAY_FALSE;
        desc.respect_isolation = spec.respectIsolation ? CLAY_TRUE : CLAY_FALSE;
        desc.hidden_by_default = spec.hiddenByDefault ? CLAY_TRUE : CLAY_FALSE;
        desc.ignore_owner_visibility = spec.ignoreOwnerVisibility ? CLAY_TRUE : CLAY_FALSE;
        desc.max_lines = spec.maxLines;
        desc.max_points = spec.maxPoints;
        desc.max_triangles = spec.maxTriangles;
        desc.max_instances = spec.maxInstances;

        ErrorScope err;
        if (api->register_channel(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_channel failed.");
            return false;
        }
        channels_.push_back(spec.channelId);
        return true;
    }

    bool UnregisterChannel(std::string_view channelId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_channel || channelId.empty()) {
            return false;
        }
        const std::string idStr(channelId);
        channels_.erase(std::remove(channels_.begin(), channels_.end(), idStr), channels_.end());
        return api_->unregister_channel(owner_, idStr.c_str()) == CLAY_OK;
    }

    bool RegisterProvider(const HostContext& host,
                          OverlayProviderSpec spec,
                          std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_provider) {
            return false;
        }
        auto entry = std::make_unique<ProviderEntry>();
        entry->spec = std::move(spec);
        std::vector<const char*> demandPtrs;
        demandPtrs.reserve(entry->spec.demandChannels.size());
        for (const auto& ch : entry->spec.demandChannels) {
            demandPtrs.push_back(ch.c_str());
        }

        ClayOverlayProviderDesc desc{};
        desc.struct_size = sizeof(ClayOverlayProviderDesc);
        desc.provider_id = entry->spec.providerId.c_str();
        desc.consumer_type_id =
            entry->spec.consumerTypeId.empty() ? nullptr : entry->spec.consumerTypeId.c_str();
        desc.order = entry->spec.order;
        desc.demand_channels = demandPtrs.empty() ? nullptr : demandPtrs.data();
        desc.demand_channel_count = static_cast<uint32_t>(demandPtrs.size());
        desc.user_data = entry.get();
        desc.draw_scene = entry->spec.drawScene ? &DrawSceneTrampoline : nullptr;
        desc.draw_consumer = entry->spec.drawConsumer ? &DrawConsumerTrampoline : nullptr;

        ErrorScope err;
        if (api->register_provider(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_provider failed.");
            return false;
        }
        providers_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterProvider(std::string_view providerId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_provider || providerId.empty()) {
            return false;
        }
        const std::string idStr(providerId);
        const ClayStatus st = api_->unregister_provider(owner_, idStr.c_str());
        providers_.erase(
            std::remove_if(providers_.begin(), providers_.end(),
                           [&](const std::unique_ptr<ProviderEntry>& p) {
                               return p && p->spec.providerId == idStr;
                           }),
            providers_.end());
        return st == CLAY_OK;
    }

    ClayOverlayResourceHandle CreateRetainedGeometry(const HostContext& host,
                                                     const char* resourceName,
                                                     ClayOverlayTopology topology,
                                                     uint32_t positionComponents,
                                                     bool dynamic,
                                                     std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->create_retained_geometry) {
            return CLAY_INVALID_HANDLE;
        }
        ClayOverlayResourceHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        if (api->create_retained_geometry(
                owner_, resourceName, static_cast<uint32_t>(topology),
                positionComponents, dynamic ? CLAY_TRUE : CLAY_FALSE,
                &handle, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "create_retained_geometry failed.");
            return CLAY_INVALID_HANDLE;
        }
        retainedHandles_.push_back(handle);
        return handle;
    }

    bool UpdateRetainedGeometry(ClayOverlayResourceHandle handle,
                                std::span<const float> positions,
                                std::span<const ClayColorRgba8> colors,
                                uint32_t vertexCount,
                                uint64_t revision) const noexcept {
        if (!api_ || !owner_ || !api_->update_retained_geometry ||
            handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        return api_->update_retained_geometry(
                   owner_, handle,
                   positions.empty() ? nullptr : positions.data(),
                   colors.empty() ? nullptr : colors.data(),
                   vertexCount, revision) == CLAY_OK;
    }

    bool UpdateRetainedVertexRange(ClayOverlayResourceHandle handle,
                                   uint32_t firstVertex,
                                   std::span<const float> positions,
                                   uint32_t vertexCount,
                                   uint64_t revision) const noexcept {
        if (!api_ || !owner_ || !api_->update_retained_vertex_range ||
            handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        return api_->update_retained_vertex_range(
                   owner_, handle, firstVertex,
                   positions.empty() ? nullptr : positions.data(),
                   vertexCount, revision) == CLAY_OK;
    }

    bool UpdateRetainedInstances(ClayOverlayResourceHandle handle,
                                 std::span<const ClayOverlayInstance> instances,
                                 uint64_t revision) const noexcept {
        if (!api_ || !owner_ || !api_->update_retained_instances ||
            handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        return api_->update_retained_instances(
                   owner_, handle,
                   instances.empty() ? nullptr : instances.data(),
                   static_cast<uint32_t>(instances.size()),
                   revision) == CLAY_OK;
    }

    bool DestroyRetainedGeometry(ClayOverlayResourceHandle handle) noexcept {
        if (!api_ || !owner_ || !api_->destroy_retained_geometry ||
            handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        retainedHandles_.erase(
            std::remove(retainedHandles_.begin(), retainedHandles_.end(), handle),
            retainedHandles_.end());
        return api_->destroy_retained_geometry(owner_, handle) == CLAY_OK;
    }

    bool DrawRetained(const OverlayDrawer& drawer,
                      const char* channel,
                      ClayOverlayResourceHandle handle,
                      const Mat4& mvp,
                      const ClayOverlayStyle* style = nullptr,
                      const char* ownerId = nullptr,
                      ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (!api_ || !api_->draw_retained || !drawer.Valid() ||
            handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        return api_->draw_retained(
                   drawer.Raw(), channel, handle, mvp, style, ownerId, hitProxy) == CLAY_OK;
    }

    bool DrawGpuInstanced(const OverlayDrawer& drawer,
                          const char* channel,
                          const ClayOverlayGpuInstancedDesc& desc,
                          const char* ownerId = nullptr,
                          ClayHitProxyHandle hitProxy = 0u) const noexcept {
        if (!api_ || !api_->draw_gpu_instanced || !drawer.Valid()) {
            return false;
        }
        ClayOverlayGpuInstancedDesc copy = desc;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayOverlayGpuInstancedDesc);
        }
        if (copy.style.struct_size == 0u) {
            copy.style.struct_size = sizeof(ClayOverlayStyle);
        }
        return api_->draw_gpu_instanced(
                   drawer.Raw(), channel, &copy, ownerId, hitProxy) == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->destroy_retained_geometry) {
                for (const ClayOverlayResourceHandle h : retainedHandles_) {
                    (void)api_->destroy_retained_geometry(owner_, h);
                }
            }
            if (api_->unregister_provider) {
                for (const auto& p : providers_) {
                    (void)api_->unregister_provider(owner_, p->spec.providerId.c_str());
                }
            }
            if (api_->unregister_channel) {
                for (const auto& ch : channels_) {
                    (void)api_->unregister_channel(owner_, ch.c_str());
                }
            }
        }
        retainedHandles_.clear();
        providers_.clear();
        channels_.clear();
    }

private:
    struct ProviderEntry { OverlayProviderSpec spec; };

    const ClayOverlayApi* QueryApi(const HostContext& host, std::string& error) {
        const auto* api = host.QueryInterface<ClayOverlayApi>(
            CLAY_IFACE_OVERLAY, CLAY_ABI_VERSION);
        if (!api || api->struct_size < sizeof(ClayOverlayApi)) {
            error = "Host does not provide clay.overlay.";
            return nullptr;
        }
        api_ = api;
        owner_ = host.Owner();
        return api_;
    }

    static void CLAY_EXT_CALL DrawSceneTrampoline(void* ud,
                                                  const ClayOverlayFrameContext* frame,
                                                  const ClayOverlayDrawer* drawer) {
        auto* e = static_cast<ProviderEntry*>(ud);
        if (!e || !e->spec.drawScene || !frame || !drawer) {
            return;
        }
        try {
            e->spec.drawScene(*frame, OverlayDrawer(drawer));
        } catch (...) {
        }
    }

    static void CLAY_EXT_CALL DrawConsumerTrampoline(void* ud,
                                                     const char* hostPath,
                                                     const char* consumerPath,
                                                     ClayMat4 worldTransform,
                                                     ClayBool selected,
                                                     ClayBool active,
                                                     const ClayOverlayDrawer* drawer) {
        auto* e = static_cast<ProviderEntry*>(ud);
        if (!e || !e->spec.drawConsumer || !drawer) {
            return;
        }
        try {
            e->spec.drawConsumer(
                hostPath ? hostPath : "",
                consumerPath ? consumerPath : "",
                Mat4(worldTransform),
                selected != CLAY_FALSE,
                active != CLAY_FALSE,
                OverlayDrawer(drawer));
        } catch (...) {
        }
    }

    const ClayOverlayApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> channels_;
    std::vector<std::unique_ptr<ProviderEntry>> providers_;
    std::vector<ClayOverlayResourceHandle> retainedHandles_;
};

} // namespace clay::ext
