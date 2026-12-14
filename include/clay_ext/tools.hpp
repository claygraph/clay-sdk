/**
 * @file clay_ext/tools.hpp
 * @brief Header-only C++20 RAII wrappers over clay_abi/clay_tools.h ("clay.tools.v1").
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_tools.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/overlay.hpp"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct ToolOptionValue {
    std::string id;
    std::string label;
    ClayToolOptionKind kind = CLAY_TOOL_OPT_FLOAT;
    bool boolValue = false;
    float floatValue = 0.0f;
    int32_t intValue = 0;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    std::string stringValue;
    std::vector<std::string> enumOptions;
    std::string tooltip;
    bool enabled = true;
};

class ToolHostContext {
public:
    explicit ToolHostContext(const ClayToolHostView* raw) noexcept : raw_(raw) {}

    bool RaycastScene(ClayVec3 origin, ClayVec3 direction, ClayToolRaycastHit& outHit) const noexcept {
        outHit = {};
        if (!raw_ || !raw_->raycast_scene) return false;
        return raw_->raycast_scene(raw_->ctx, origin, direction, &outHit) == CLAY_STATUS_OK &&
               outHit.hit != 0;
    }

    bool ExecuteCommandJson(const char* commandId,
                            const char* argsJson,
                            std::string* outResultJson = nullptr,
                            std::string* outError = nullptr) const {
        if (!raw_ || !raw_->execute_command_json) {
            if (outError) *outError = "ToolHostContext command dispatch unavailable.";
            return false;
        }
        std::string resBuf;
        auto writer = [](void* ud, const uint8_t* data, uint64_t len) -> int32_t {
            if (ud && data && len > 0)
                static_cast<std::string*>(ud)->append(reinterpret_cast<const char*>(data), static_cast<size_t>(len));
            return CLAY_STATUS_OK;
        };
        ClayByteWriter w{&resBuf, +writer};
        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        const int32_t st = raw_->execute_command_json(raw_->ctx, commandId, argsJson, &w, &err);
        if (st != CLAY_STATUS_OK) {
            if (outError) *outError = errBuf[0] ? std::string(errBuf) : "Command execution failed.";
            return false;
        }
        if (outResultJson) *outResultJson = std::move(resBuf);
        return true;
    }

    bool ActivateTool(const char* toolId) const noexcept {
        if (!raw_ || raw_->struct_size < offsetof(ClayToolHostView, activate_tool) + sizeof(raw_->activate_tool) ||
            !raw_->activate_tool || !toolId) {
            return false;
        }
        return raw_->activate_tool(raw_->ctx, toolId) == CLAY_STATUS_OK;
    }

    std::string GetPreviousToolId() const {
        if (!raw_ || raw_->struct_size < offsetof(ClayToolHostView, get_previous_tool_id) + sizeof(raw_->get_previous_tool_id) ||
            !raw_->get_previous_tool_id) {
            return {};
        }
        char buf[256]{};
        if (raw_->get_previous_tool_id(raw_->ctx, buf, sizeof(buf)) != CLAY_STATUS_OK)
            return {};
        return std::string(buf);
    }

    void SetStatus(const char* message,
                   ClayToolStatusSeverity severity = CLAY_TOOL_STATUS_INFO) const noexcept {
        if (!raw_ || raw_->struct_size < offsetof(ClayToolHostView, set_status) + sizeof(raw_->set_status) ||
            !raw_->set_status || !message) {
            return;
        }
        raw_->set_status(raw_->ctx, static_cast<uint32_t>(severity), message);
    }

    std::string FindSelectedPrimOfType(const char* registryTypeId) const {
        if (!raw_ || raw_->struct_size < offsetof(ClayToolHostView, find_selected_prim_of_type) + sizeof(raw_->find_selected_prim_of_type) ||
            !raw_->find_selected_prim_of_type || !registryTypeId) {
            return {};
        }
        char buf[512]{};
        if (raw_->find_selected_prim_of_type(raw_->ctx, registryTypeId, buf, sizeof(buf)) != CLAY_STATUS_OK)
            return {};
        return std::string(buf);
    }

private:
    const ClayToolHostView* raw_ = nullptr;
};

template <typename TToolState>
struct ViewportToolSpec {
    std::string toolId;
    std::string displayName;
    std::string category = "Extensions";
    std::string domainId = "scene3d";
    int32_t order = 200;
    bool usesBrushResize = false;
    bool transient = false;
    bool showsSelectionProperties = false;
    bool staysActiveOnSelectionModeChange = false;
    std::string contextualHelpBody;

    std::function<void(TToolState&, const ToolHostContext&)> onActivate;
    std::function<void(TToolState&, const ToolHostContext&)> onDeactivate;
    std::function<bool(TToolState&, const ClayToolPointerEvent&, const ToolHostContext&)> onPointerDown;
    std::function<bool(TToolState&, const ClayToolPointerEvent&, const ToolHostContext&)> onPointerMove;
    std::function<bool(TToolState&, const ClayToolPointerEvent&, const ToolHostContext&)> onPointerUp;
    std::function<bool(TToolState&, float, const ToolHostContext&)> onScroll;
    std::function<bool(TToolState&, int32_t, const ToolHostContext&)> onKeyDown;
    std::function<void(TToolState&, const OverlayDrawer&)> onDrawOverlay;
    std::function<void(const TToolState&, std::vector<ToolOptionValue>&)> collectOptions;
    std::function<void(TToolState&, const std::string&, const ClayToolOptionDesc&, const ToolHostContext&)> onOptionChanged;
};

class ToolsRegistryHandle {
public:
    ToolsRegistryHandle() = default;
    ~ToolsRegistryHandle() { Clear(); }
    ToolsRegistryHandle(const ToolsRegistryHandle&) = delete;
    ToolsRegistryHandle& operator=(const ToolsRegistryHandle&) = delete;

    template <typename TToolState>
    bool Register(const HostContext& host, ViewportToolSpec<TToolState> spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayToolsApiV1>(
            CLAY_TOOLS_INTERFACE_ID, CLAY_TOOLS_INTERFACE_VERSION);
        if (!api || !api->register_tool) {
            error = "Host does not expose clay.tools.v1.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();

        struct Entry final : IEntry {
            ViewportToolSpec<TToolState> spec;
            explicit Entry(ViewportToolSpec<TToolState> s) : spec(std::move(s)) {}
            const std::string& Id() const override { return spec.toolId; }
            const std::string& Domain() const override { return spec.domainId; }
        };

        auto entry = std::make_unique<Entry>(std::move(spec));
        ClayToolDesc cDesc{};
        cDesc.struct_size = sizeof(ClayToolDesc);
        cDesc.tool_id = entry->spec.toolId.c_str();
        cDesc.display_name = entry->spec.displayName.c_str();
        cDesc.category = entry->spec.category.c_str();
        cDesc.domain_id = entry->spec.domainId.c_str();
        cDesc.order = entry->spec.order;
        cDesc.uses_brush_resize = entry->spec.usesBrushResize ? 1u : 0u;
        cDesc.user_data = entry.get();
        cDesc.create_instance = [](void*) -> void* { return new TToolState(); };
        cDesc.destroy_instance = [](void*, void* inst) { delete static_cast<TToolState*>(inst); };
        cDesc.on_activate = [](void* ud, void* inst, const ClayToolHostView* h) {
            auto* e = static_cast<Entry*>(ud);
            if (e && inst && e->spec.onActivate) {
                try { e->spec.onActivate(*static_cast<TToolState*>(inst), ToolHostContext(h)); } catch (...) {}
            }
        };
        cDesc.on_deactivate = [](void* ud, void* inst, const ClayToolHostView* h) {
            auto* e = static_cast<Entry*>(ud);
            if (e && inst && e->spec.onDeactivate) {
                try { e->spec.onDeactivate(*static_cast<TToolState*>(inst), ToolHostContext(h)); } catch (...) {}
            }
        };
        cDesc.on_pointer_down = [](void* ud, void* inst, const ClayToolPointerEvent* ev, const ClayToolHostView* h) -> int32_t {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !inst || !ev || !e->spec.onPointerDown) return 0;
            try { return e->spec.onPointerDown(*static_cast<TToolState*>(inst), *ev, ToolHostContext(h)) ? 1 : 0; } catch (...) { return 0; }
        };
        cDesc.on_pointer_move = [](void* ud, void* inst, const ClayToolPointerEvent* ev, const ClayToolHostView* h) -> int32_t {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !inst || !ev || !e->spec.onPointerMove) return 0;
            try { return e->spec.onPointerMove(*static_cast<TToolState*>(inst), *ev, ToolHostContext(h)) ? 1 : 0; } catch (...) { return 0; }
        };
        cDesc.on_pointer_up = [](void* ud, void* inst, const ClayToolPointerEvent* ev, const ClayToolHostView* h) -> int32_t {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !inst || !ev || !e->spec.onPointerUp) return 0;
            try { return e->spec.onPointerUp(*static_cast<TToolState*>(inst), *ev, ToolHostContext(h)) ? 1 : 0; } catch (...) { return 0; }
        };
        cDesc.on_scroll = [](void* ud, void* inst, float d, const ClayToolHostView* h) -> int32_t {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !inst || !e->spec.onScroll) return 0;
            try { return e->spec.onScroll(*static_cast<TToolState*>(inst), d, ToolHostContext(h)) ? 1 : 0; } catch (...) { return 0; }
        };
        cDesc.on_key_down = [](void* ud, void* inst, int32_t k, const ClayToolHostView* h) -> int32_t {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !inst || !e->spec.onKeyDown) return 0;
            try { return e->spec.onKeyDown(*static_cast<TToolState*>(inst), k, ToolHostContext(h)) ? 1 : 0; } catch (...) { return 0; }
        };
        cDesc.on_draw_overlay = [](void* ud, void* inst, const ClayOverlayDrawer* dl) {
            auto* e = static_cast<Entry*>(ud);
            if (e && inst && dl && e->spec.onDrawOverlay) {
                try { e->spec.onDrawOverlay(*static_cast<TToolState*>(inst), OverlayDrawer(dl)); } catch (...) {}
            }
        };
        cDesc.collect_options = [](void* ud, void* inst, void* sink, void (CLAY_EXT_CALL *emit)(void*, const ClayToolOptionDesc*)) {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !inst || !emit || !e->spec.collectOptions) return;
            try {
                std::vector<ToolOptionValue> opts;
                e->spec.collectOptions(*static_cast<const TToolState*>(inst), opts);
                for (const auto& o : opts) {
                    std::vector<const char*> enumPtrs;
                    enumPtrs.reserve(o.enumOptions.size());
                    for (const auto& s : o.enumOptions) enumPtrs.push_back(s.c_str());
                    ClayToolOptionDesc c{};
                    c.id = o.id.c_str();
                    c.label = o.label.c_str();
                    c.kind = static_cast<uint32_t>(o.kind);
                    c.bool_value = o.boolValue ? 1 : 0;
                    c.float_value = o.floatValue;
                    c.int_value = o.intValue;
                    c.min_value = o.minValue;
                    c.max_value = o.maxValue;
                    c.string_value = o.stringValue.c_str();
                    c.enum_options = enumPtrs.empty() ? nullptr : enumPtrs.data();
                    c.enum_option_count = static_cast<uint32_t>(enumPtrs.size());
                    c.tooltip = o.tooltip.c_str();
                    c.enabled = o.enabled ? 1 : 0;
                    emit(sink, &c);
                }
            } catch (...) {}
        };
        cDesc.on_option_changed = [](void* ud, void* inst, const char* id, const ClayToolOptionDesc* v, const ClayToolHostView* h) {
            auto* e = static_cast<Entry*>(ud);
            if (e && inst && id && v && e->spec.onOptionChanged) {
                try { e->spec.onOptionChanged(*static_cast<TToolState*>(inst), std::string(id), *v, ToolHostContext(h)); } catch (...) {}
            }
        };
        cDesc.flags =
            (entry->spec.transient ? CLAY_TOOL_FLAG_TRANSIENT : 0u) |
            (entry->spec.showsSelectionProperties ? CLAY_TOOL_FLAG_SHOWS_SELECTION_PROPERTIES : 0u) |
            (entry->spec.staysActiveOnSelectionModeChange ? CLAY_TOOL_FLAG_STAYS_ACTIVE_ON_SELECTION_MODE_CHG : 0u);
        cDesc.contextual_help_body =
            entry->spec.contextualHelpBody.empty() ? nullptr : entry->spec.contextualHelpBody.c_str();

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->register_tool(owner_, &cDesc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "register_tool failed.";
            return false;
        }
        entries_.push_back(std::move(entry));
        return true;
    }

    void Clear() noexcept {
        if (api_ && owner_ && api_->unregister_tool) {
            for (const auto& e : entries_)
                api_->unregister_tool(owner_, e->Id().c_str(), e->Domain().c_str());
        }
        entries_.clear();
    }

private:
    struct IEntry {
        virtual ~IEntry() = default;
        virtual const std::string& Id() const = 0;
        virtual const std::string& Domain() const = 0;
    };
    const ClayToolsApiV1* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<IEntry>> entries_;
};

} // namespace clay::ext
