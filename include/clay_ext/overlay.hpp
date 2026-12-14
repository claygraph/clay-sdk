/**
 * @file clay_ext/overlay.hpp
 * @brief C++20 viewport overlay wrapper over clay_abi/clay_overlay.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_overlay.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace clay::ext {

class OverlayDrawer {
public:
    explicit OverlayDrawer(const ClayOverlayDrawer* raw) noexcept : raw_(raw) {}

    void Line(ClayVec3 a, ClayVec3 b, ClayVec4 rgba, float thickness = 1.5f) const noexcept {
        if (raw_ && raw_->line)
            raw_->line(raw_->host_ctx, a, b, rgba, thickness);
    }

    void Point(ClayVec3 p, ClayVec4 rgba, float sizePx = 5.0f) const noexcept {
        if (raw_ && raw_->point)
            raw_->point(raw_->host_ctx, p, rgba, sizePx);
    }

    void Sphere(ClayVec3 center, float radius, ClayVec4 rgba, float thickness = 1.5f) const noexcept {
        if (raw_ && raw_->sphere)
            raw_->sphere(raw_->host_ctx, center, radius, rgba, thickness);
    }

    void Box(ClayVec3 minPt, ClayVec3 maxPt, ClayVec4 rgba, float thickness = 1.5f) const noexcept {
        if (raw_ && raw_->box)
            raw_->box(raw_->host_ctx, minPt, maxPt, rgba, thickness);
    }

    void Text(ClayVec3 worldPos, std::string_view text, ClayVec4 rgba) const noexcept {
        if (raw_ && raw_->text)
            raw_->text(raw_->host_ctx, worldPos, detail::ToView(text), rgba);
    }

private:
    const ClayOverlayDrawer* raw_ = nullptr;
};

using OverlayDrawCallback = std::function<void(std::string_view, const OverlayDrawer&)>;

class OverlayRegistryHandle {
public:
    bool RegisterProvider(const HostContext& host,
                          std::string providerId,
                          std::string consumerTypeId,
                          OverlayDrawCallback callback,
                          std::string& error) {
        const auto* api = host.QueryInterface<ClayOverlayApiV1>(
            CLAY_OVERLAY_INTERFACE_ID, CLAY_OVERLAY_INTERFACE_VERSION);
        if (!api || !api->register_provider) {
            error = "Host does not provide clay.overlay.v1.";
            return false;
        }
        auto entry = std::make_unique<OverlayDrawCallback>(std::move(callback));
        ClayOverlayProviderDesc desc{};
        desc.struct_size = sizeof(ClayOverlayProviderDesc);
        desc.provider_id = providerId.c_str();
        desc.consumer_type_id = consumerTypeId.c_str();
        desc.user_data = entry.get();
        desc.draw = &DrawTrampoline;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_provider(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register overlay provider.";
            return false;
        }
        providers_.push_back(std::move(entry));
        return true;
    }

    void Clear() noexcept { providers_.clear(); }

private:
    static void CLAY_EXT_CALL DrawTrampoline(void* userData,
                                             const char* hostPrimPath,
                                             const ClayOverlayDrawer* drawer) {
        auto* fn = static_cast<OverlayDrawCallback*>(userData);
        if (!fn || !*fn || !drawer)
            return;
        try {
            (*fn)(hostPrimPath ? hostPrimPath : "", OverlayDrawer(drawer));
        } catch (...) {
        }
    }

    std::vector<std::unique_ptr<OverlayDrawCallback>> providers_;
};

} // namespace clay::ext
