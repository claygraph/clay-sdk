/**
 * @file clay_ext/ui.hpp
 * @brief Header-only C++20 RAII wrappers over clay_abi/clay_ui.h ("clay.ui.v1").
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_ui.h"
#include "clay_ext/extension.hpp"

#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct CanvasState {
    bool active = false;
    ClayVec2 origin{0.0f, 0.0f};
    ClayVec2 size{0.0f, 0.0f};
    ClayVec2 mouseLocal{0.0f, 0.0f};
    bool hovered = false;
    bool clicked = false;
};

class UiBuilder {
public:
    explicit UiBuilder(const ClayUiBuilder* raw) noexcept : raw_(raw) {}

    void Text(const char* utf8) const noexcept {
        if (raw_ && raw_->text) raw_->text(raw_->ctx, utf8);
    }
    void TextColored(ClayVec4 rgba, const char* utf8) const noexcept {
        if (raw_ && raw_->text_colored) raw_->text_colored(raw_->ctx, rgba, utf8);
    }
    void Separator() const noexcept {
        if (raw_ && raw_->separator) raw_->separator(raw_->ctx);
    }
    void SameLine(float spacing = -1.0f) const noexcept {
        if (raw_ && raw_->same_line) raw_->same_line(raw_->ctx, spacing);
    }
    void Spacing() const noexcept {
        if (raw_ && raw_->spacing) raw_->spacing(raw_->ctx);
    }
    void Indent(float w = 0.0f) const noexcept {
        if (raw_ && raw_->indent) raw_->indent(raw_->ctx, w);
    }
    void Unindent(float w = 0.0f) const noexcept {
        if (raw_ && raw_->unindent) raw_->unindent(raw_->ctx, w);
    }
    bool CollapsingHeader(const char* label, bool defaultOpen = true) const noexcept {
        return raw_ && raw_->collapsing_header &&
               raw_->collapsing_header(raw_->ctx, label, defaultOpen ? 1 : 0) != 0;
    }
    bool BeginChild(const char* id, float w = 0.0f, float h = 0.0f, bool border = true) const noexcept {
        return raw_ && raw_->begin_child &&
               raw_->begin_child(raw_->ctx, id, w, h, border ? 1 : 0) != 0;
    }
    void EndChild() const noexcept {
        if (raw_ && raw_->end_child) raw_->end_child(raw_->ctx);
    }
    bool Button(const char* label, float w = 0.0f, float h = 0.0f) const noexcept {
        return raw_ && raw_->button && raw_->button(raw_->ctx, label, w, h) != 0;
    }
    bool Checkbox(const char* label, bool& value) const noexcept {
        if (!raw_ || !raw_->checkbox) return false;
        int32_t v = value ? 1 : 0;
        const bool changed = raw_->checkbox(raw_->ctx, label, &v) != 0;
        value = v != 0;
        return changed;
    }
    bool SliderFloat(const char* label, float& value, float minV, float maxV) const noexcept {
        return raw_ && raw_->slider_float &&
               raw_->slider_float(raw_->ctx, label, &value, minV, maxV) != 0;
    }
    bool DragFloat(const char* label, float& value, float speed = 0.05f, float minV = 0.0f, float maxV = 0.0f) const noexcept {
        return raw_ && raw_->drag_float &&
               raw_->drag_float(raw_->ctx, label, &value, speed, minV, maxV) != 0;
    }
    bool DragVec3(const char* label, ClayVec3& value, float speed = 0.05f) const noexcept {
        return raw_ && raw_->drag_vec3 && raw_->drag_vec3(raw_->ctx, label, &value, speed) != 0;
    }
    bool InputInt(const char* label, int32_t& value) const noexcept {
        return raw_ && raw_->input_int && raw_->input_int(raw_->ctx, label, &value) != 0;
    }
    bool InputText(const char* label, std::string& value, size_t maxBytes = 256) const {
        if (!raw_ || !raw_->input_text) return false;
        std::vector<char> buf(std::max(maxBytes, value.size() + 32), '\0');
        std::memcpy(buf.data(), value.data(), value.size());
        if (raw_->input_text(raw_->ctx, label, buf.data(), static_cast<uint64_t>(buf.size())) != 0) {
            value = buf.data();
            return true;
        }
        return false;
    }
    bool Combo(const char* label, int32_t& index, std::span<const char* const> items) const noexcept {
        return raw_ && raw_->combo &&
               raw_->combo(raw_->ctx, label, &index, items.data(), static_cast<uint32_t>(items.size())) != 0;
    }
    void ProgressBar(float fraction, const char* overlay = nullptr) const noexcept {
        if (raw_ && raw_->progress_bar) raw_->progress_bar(raw_->ctx, fraction, overlay);
    }

    CanvasState BeginCanvas(const char* id, float w, float h, ClayVec4 bg) const noexcept {
        CanvasState st;
        if (!raw_ || !raw_->canvas_begin) return st;
        int32_t hov = 0, clk = 0;
        st.active = raw_->canvas_begin(
            raw_->ctx, id, w, h, bg, &st.origin, &st.size, &st.mouseLocal, &hov, &clk) != 0;
        st.hovered = hov != 0;
        st.clicked = clk != 0;
        return st;
    }
    void CanvasRectFilled(ClayVec2 pMin, ClayVec2 pMax, ClayVec4 rgba, float rounding = 4.0f) const noexcept {
        if (raw_ && raw_->canvas_rect_filled) raw_->canvas_rect_filled(raw_->ctx, pMin, pMax, rgba, rounding);
    }
    void CanvasRect(ClayVec2 pMin, ClayVec2 pMax, ClayVec4 rgba, float rounding = 4.0f, float thickness = 1.5f) const noexcept {
        if (raw_ && raw_->canvas_rect) raw_->canvas_rect(raw_->ctx, pMin, pMax, rgba, rounding, thickness);
    }
    void CanvasCircleFilled(ClayVec2 center, float r, ClayVec4 rgba) const noexcept {
        if (raw_ && raw_->canvas_circle_filled) raw_->canvas_circle_filled(raw_->ctx, center, r, rgba);
    }
    void CanvasCircle(ClayVec2 center, float r, ClayVec4 rgba, float thickness = 1.5f) const noexcept {
        if (raw_ && raw_->canvas_circle) raw_->canvas_circle(raw_->ctx, center, r, rgba, thickness);
    }
    void CanvasLine(ClayVec2 a, ClayVec2 b, ClayVec4 rgba, float thickness = 1.5f) const noexcept {
        if (raw_ && raw_->canvas_line) raw_->canvas_line(raw_->ctx, a, b, rgba, thickness);
    }
    void CanvasText(ClayVec2 pos, ClayVec4 rgba, const char* utf8) const noexcept {
        if (raw_ && raw_->canvas_text) raw_->canvas_text(raw_->ctx, pos, rgba, utf8);
    }
    void EndCanvas() const noexcept {
        if (raw_ && raw_->canvas_end) raw_->canvas_end(raw_->ctx);
    }

private:
    const ClayUiBuilder* raw_ = nullptr;
};

struct UiPanelSpec {
    std::string panelId;
    std::string displayName;
    std::string windowMenuSection = "Extensions";
    int32_t menuOrder = 250;
    ClayUiDockPreference dockPreference = CLAY_UI_DOCK_RIGHT;
    bool visibleByDefault = false;
    std::function<void(const UiBuilder&)> draw;
};

struct UiMenuItemSpec {
    std::string path;
    std::string displayLabel;
    std::string commandId;
    std::string section;
    int32_t order = 100;
    bool separatorBefore = false;
    std::function<void()> onClick;
    std::function<bool()> isChecked;
    std::function<bool()> isEnabled;
};

struct UiActionSpec {
    std::string id;
    std::string label;
    std::string category = "Extensions";
    std::string commandId;
    std::string tooltip;
    bool enabled = true;
};

class UiRegistryHandle {
public:
    UiRegistryHandle() = default;
    ~UiRegistryHandle() { Clear(); }
    UiRegistryHandle(const UiRegistryHandle&) = delete;
    UiRegistryHandle& operator=(const UiRegistryHandle&) = delete;

    bool RegisterPanel(const HostContext& host, UiPanelSpec spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayUiApiV1>(
            CLAY_UI_INTERFACE_ID, CLAY_UI_INTERFACE_VERSION);
        if (!api || !api->register_panel) {
            error = "Host does not expose clay.ui.v1.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();

        auto entry = std::make_unique<PanelEntry>();
        entry->spec = std::move(spec);

        ClayUiPanelDesc cDesc{};
        cDesc.struct_size = sizeof(ClayUiPanelDesc);
        cDesc.panel_id = entry->spec.panelId.c_str();
        cDesc.display_name = entry->spec.displayName.c_str();
        cDesc.window_menu_section = entry->spec.windowMenuSection.c_str();
        cDesc.menu_order = entry->spec.menuOrder;
        cDesc.dock_preference = static_cast<uint32_t>(entry->spec.dockPreference);
        cDesc.visible_by_default = entry->spec.visibleByDefault ? 1u : 0u;
        cDesc.user_data = entry.get();
        cDesc.draw = &DrawPanelTrampoline;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->register_panel(owner_, &cDesc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "register_panel failed.";
            return false;
        }
        panels_.push_back(std::move(entry));
        return true;
    }

    bool RegisterMenuItem(const HostContext& host, UiMenuItemSpec spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayUiApiV1>(
            CLAY_UI_INTERFACE_ID, CLAY_UI_INTERFACE_VERSION);
        if (!api || !api->register_menu_item) {
            error = "Host does not expose clay.ui.v1.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();

        auto entry = std::make_unique<MenuEntry>();
        entry->spec = std::move(spec);

        ClayUiMenuItemDesc cDesc{};
        cDesc.struct_size = sizeof(ClayUiMenuItemDesc);
        cDesc.path = entry->spec.path.c_str();
        cDesc.display_label = entry->spec.displayLabel.empty() ? nullptr : entry->spec.displayLabel.c_str();
        cDesc.command_id = entry->spec.commandId.empty() ? nullptr : entry->spec.commandId.c_str();
        cDesc.section = entry->spec.section.empty() ? nullptr : entry->spec.section.c_str();
        cDesc.order = entry->spec.order;
        cDesc.separator_before = entry->spec.separatorBefore ? 1u : 0u;
        cDesc.user_data = entry.get();
        cDesc.on_click = entry->spec.onClick ? &MenuClickTrampoline : nullptr;
        cDesc.is_checked = entry->spec.isChecked ? &MenuCheckedTrampoline : nullptr;
        cDesc.is_enabled = entry->spec.isEnabled ? &MenuEnabledTrampoline : nullptr;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->register_menu_item(owner_, &cDesc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "register_menu_item failed.";
            return false;
        }
        menuItems_.push_back(std::move(entry));
        return true;
    }

    bool RegisterActionProvider(const HostContext& host,
                                std::string providerId,
                                std::function<void(std::span<const char* const>, std::vector<UiActionSpec>&)> collect,
                                std::string& error,
                                int32_t order = 100) {
        const auto* api = host.QueryInterface<ClayUiApiV1>(
            CLAY_UI_INTERFACE_ID, CLAY_UI_INTERFACE_VERSION);
        if (!api || !api->register_action_provider) {
            error = "Host does not expose clay.ui.v1.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();

        auto entry = std::make_unique<ActionEntry>();
        entry->providerId = std::move(providerId);
        entry->collect = std::move(collect);

        ClayUiActionProviderDesc cDesc{};
        cDesc.struct_size = sizeof(ClayUiActionProviderDesc);
        cDesc.provider_id = entry->providerId.c_str();
        cDesc.order = order;
        cDesc.user_data = entry.get();
        cDesc.collect = &CollectActionsTrampoline;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->register_action_provider(owner_, &cDesc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "register_action_provider failed.";
            return false;
        }
        actionProviders_.push_back(std::move(entry));
        return true;
    }

    bool PublishNotification(const HostContext& host,
                             const char* id,
                             const char* title,
                             const char* message,
                             ClayUiNotificationSeverity severity = CLAY_UI_NOTIFY_INFO) const noexcept {
        const auto* api = host.QueryInterface<ClayUiApiV1>(
            CLAY_UI_INTERFACE_ID, CLAY_UI_INTERFACE_VERSION);
        return api && api->publish_notification &&
               api->publish_notification(host.Owner(), id, title, message, static_cast<uint32_t>(severity)) == CLAY_STATUS_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            for (const auto& p : panels_) {
                if (api_->unregister_panel) api_->unregister_panel(owner_, p->spec.panelId.c_str());
            }
            for (const auto& m : menuItems_) {
                if (api_->unregister_menu_item) api_->unregister_menu_item(owner_, m->spec.path.c_str());
            }
            for (const auto& a : actionProviders_) {
                if (api_->unregister_action_provider) api_->unregister_action_provider(owner_, a->providerId.c_str());
            }
        }
        panels_.clear();
        menuItems_.clear();
        actionProviders_.clear();
    }

private:
    struct PanelEntry { UiPanelSpec spec; };
    struct MenuEntry { UiMenuItemSpec spec; };
    struct ActionEntry {
        std::string providerId;
        std::function<void(std::span<const char* const>, std::vector<UiActionSpec>&)> collect;
    };

    static void CLAY_EXT_CALL DrawPanelTrampoline(void* ud, const ClayUiBuilder* ui) {
        auto* e = static_cast<PanelEntry*>(ud);
        if (!e || !e->spec.draw) return;
        try {
            e->spec.draw(UiBuilder(ui));
        } catch (...) {}
    }

    static void CLAY_EXT_CALL MenuClickTrampoline(void* ud) {
        auto* e = static_cast<MenuEntry*>(ud);
        if (!e || !e->spec.onClick) return;
        try { e->spec.onClick(); } catch (...) {}
    }

    static int32_t CLAY_EXT_CALL MenuCheckedTrampoline(void* ud) {
        auto* e = static_cast<MenuEntry*>(ud);
        if (!e || !e->spec.isChecked) return 0;
        try { return e->spec.isChecked() ? 1 : 0; } catch (...) { return 0; }
    }

    static int32_t CLAY_EXT_CALL MenuEnabledTrampoline(void* ud) {
        auto* e = static_cast<MenuEntry*>(ud);
        if (!e || !e->spec.isEnabled) return 1;
        try { return e->spec.isEnabled() ? 1 : 0; } catch (...) { return 1; }
    }

    static void CLAY_EXT_CALL CollectActionsTrampoline(
        void* ud,
        const char* const* selected,
        uint32_t count,
        void* sinkCtx,
        void (CLAY_EXT_CALL *emit)(void*, const ClayUiActionItem*)) {
        auto* e = static_cast<ActionEntry*>(ud);
        if (!e || !e->collect || !emit) return;
        try {
            std::vector<UiActionSpec> items;
            e->collect(std::span<const char* const>(selected, count), items);
            for (const auto& it : items) {
                ClayUiActionItem c{};
                c.id = it.id.c_str();
                c.label = it.label.c_str();
                c.category = it.category.c_str();
                c.command_id = it.commandId.c_str();
                c.tooltip = it.tooltip.c_str();
                c.enabled = it.enabled ? 1 : 0;
                emit(sinkCtx, &c);
            }
        } catch (...) {}
    }

    const ClayUiApiV1* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<PanelEntry>> panels_;
    std::vector<std::unique_ptr<MenuEntry>> menuItems_;
    std::vector<std::unique_ptr<ActionEntry>> actionProviders_;
};

} // namespace clay::ext
