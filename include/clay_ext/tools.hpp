/**
 * @file clay_ext/tools.hpp
 * @brief Canonical standalone C++20 RAII wrappers over clay_abi/clay_tools.h
 *        ("clay.tools", Host ABI 1.0).
 *
 * Includes clay_ext/overlay.hpp and clay_ext/ui.hpp directly so this header
 * compiles 100% standalone.
 */
#pragma once

#include "clay_abi/clay_tools.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/overlay.hpp"
#include "clay_ext/ui.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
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
    std::vector<std::string> enumTooltips;
    std::string tooltip;
    bool enabled = true;
    float defaultValue = 0.0f;
    float dragSpeed = 0.0f;
    uint32_t optionFlags = 0u;
};

struct ToolRaycastHit {
    bool hit = false;
    bool hasNormal = false;
    float distance = 0.0f;
    Vec3 point{};
    Vec3 normal{};
    std::string primPath;
};

struct SnapHit {
    bool hit = false;
    bool hasNormal = false;
    uint32_t matchedKind = CLAY_SNAP_FLAG_NONE;
    Vec3 worldPoint{};
    Vec3 worldNormal{};
    std::string primPath;
};

struct EditOpCommitData {
    std::string commandId;
    std::string argsJson;
    std::string resultDataJson;
};

struct HotkeyHintSpec {
    std::string id;
    std::string bindingId;
    std::string commandId;
    std::string label;
    std::string category;
    std::string description;
    std::string displayChord;
    int32_t order = 0;
    bool available = true;
    std::string unavailableReason;
};

/**
 * Optional Brush Tool sub-host wrapper over `ClayBrushToolHost`.
 */
class BrushToolHost {
public:
    BrushToolHost() noexcept = default;
    explicit BrushToolHost(const ClayBrushToolHost* raw) noexcept : raw_(raw) {}

    const ClayBrushToolHost* Raw() const noexcept { return raw_; }
    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayBrushToolHost);
    }
    explicit operator bool() const noexcept { return Valid(); }

    float GetBrushSize() const noexcept {
        return (Valid() && raw_->get_brush_size) ? raw_->get_brush_size(raw_->ctx) : 0.0f;
    }
    void SetBrushSize(float size) const noexcept {
        if (Valid() && raw_->set_brush_size) raw_->set_brush_size(raw_->ctx, size);
    }
    bool IsBrushResizing() const noexcept {
        return Valid() && raw_->is_brush_resizing &&
               raw_->is_brush_resizing(raw_->ctx) != CLAY_FALSE;
    }
    Vec2 GetBrushResizeAnchor() const noexcept {
        return (Valid() && raw_->get_brush_resize_anchor)
                   ? Vec2(raw_->get_brush_resize_anchor(raw_->ctx))
                   : Vec2{};
    }
    bool HandleBrushResize(const ClayToolPointerEvent& ev,
                           float* inOutRadius = nullptr,
                           float minRadius = 0.0f,
                           float maxRadius = 0.0f,
                           bool worldSpace = false) const noexcept {
        return Valid() && raw_->handle_brush_resize &&
               raw_->handle_brush_resize(
                   raw_->ctx, &ev, inOutRadius, minRadius, maxRadius,
                   worldSpace ? CLAY_TRUE : CLAY_FALSE) != CLAY_FALSE;
    }
    float GetBrushWorldRadius(Vec3 worldPos) const noexcept {
        return (Valid() && raw_->get_brush_world_radius)
                   ? raw_->get_brush_world_radius(raw_->ctx, worldPos)
                   : 0.0f;
    }
    float GetDefaultBrushSize() const noexcept {
        return (Valid() && raw_->get_default_brush_size)
                   ? raw_->get_default_brush_size(raw_->ctx)
                   : 50.0f;
    }
    float GetDefaultBrushWorldRadius() const noexcept {
        return (Valid() && raw_->get_default_brush_world_radius)
                   ? raw_->get_default_brush_world_radius(raw_->ctx)
                   : 0.25f;
    }
    bool GetBrushHit(ToolRaycastHit& outHit,
                     float* outWorldRadius = nullptr,
                     float* outWorldPerPixel = nullptr) const {
        outHit = {};
        if (!Valid() || !raw_->get_brush_hit) return false;
        ClayToolRaycastHit raw{};
        raw.struct_size = sizeof(ClayToolRaycastHit);
        StringByteWriter pathWriter;
        const ClayStatus st = raw_->get_brush_hit(
            raw_->ctx, &raw, pathWriter.Raw(), outWorldRadius, outWorldPerPixel);
        if (st != CLAY_OK || raw.hit == CLAY_FALSE) return false;
        outHit.hit = true;
        outHit.hasNormal = raw.has_normal != CLAY_FALSE;
        outHit.distance = raw.distance;
        outHit.point = raw.point;
        outHit.normal = raw.normal;
        outHit.primPath = pathWriter.Take();
        return true;
    }
    void UpdateBrushHit(float screenX, float screenY) const noexcept {
        if (Valid() && raw_->update_brush_hit) {
            raw_->update_brush_hit(raw_->ctx, screenX, screenY);
        }
    }
    void SetBrushPreviewVisible(bool visible) const noexcept {
        if (Valid() && raw_->set_brush_preview_visible) {
            raw_->set_brush_preview_visible(raw_->ctx, visible ? CLAY_TRUE : CLAY_FALSE);
        }
    }
    float GetBrushScreenRadius(Vec3 worldPos, float worldRadius) const noexcept {
        return (Valid() && raw_->get_brush_screen_radius)
                   ? raw_->get_brush_screen_radius(raw_->ctx, worldPos, worldRadius)
                   : 0.0f;
    }

private:
    const ClayBrushToolHost* raw_ = nullptr;
};

struct EditOpSpec;

/**
 * Canonical C++20 wrapper over `ClayToolHost`.
 */
class ToolHost {
public:
    ToolHost() noexcept = default;
    explicit ToolHost(const ClayToolHost* raw) noexcept : raw_(raw) {}

    const ClayToolHost* Raw() const noexcept { return raw_; }
    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayToolHost);
    }
    explicit operator bool() const noexcept { return Valid(); }

    BrushToolHost Brush() const noexcept {
        return (Valid() && raw_->get_brush_host)
                   ? BrushToolHost(raw_->get_brush_host(raw_->ctx))
                   : BrushToolHost{};
    }

    bool RaycastScene(Ray ray, ToolRaycastHit& outHit) const {
        outHit = {};
        if (!Valid() || !raw_->raycast_scene) return false;
        ClayToolRaycastHit raw{};
        raw.struct_size = sizeof(ClayToolRaycastHit);
        StringByteWriter pathWriter;
        const ClayStatus st = raw_->raycast_scene(raw_->ctx, ray, &raw, pathWriter.Raw());
        if (st != CLAY_OK || raw.hit == CLAY_FALSE) return false;
        outHit.hit = true;
        outHit.hasNormal = raw.has_normal != CLAY_FALSE;
        outHit.distance = raw.distance;
        outHit.point = raw.point;
        outHit.normal = raw.normal;
        outHit.primPath = pathWriter.Take();
        return true;
    }

    bool ExecuteCommandJson(const char* commandId,
                            const char* argsJson = "{}",
                            std::string* outResultJson = nullptr,
                            std::string* outError = nullptr) const {
        if (!Valid() || !raw_->execute_command_json) {
            if (outError) *outError = "ToolHost execute_command_json unavailable.";
            return false;
        }
        StringByteWriter resultWriter;
        ErrorScope err;
        const ClayStatus st = raw_->execute_command_json(
            raw_->ctx, commandId, argsJson ? argsJson : "{}",
            outResultJson ? resultWriter.Raw() : nullptr, err.Raw());
        if (st != CLAY_OK) {
            err.AssignTo(outError, "Command failed.");
            return false;
        }
        if (outResultJson) *outResultJson = resultWriter.Take();
        return true;
    }

    bool ExecuteCommandIndependentHistoryJson(const char* commandId,
                                              const char* argsJson = "{}",
                                              std::string* outResultJson = nullptr,
                                              std::string* outError = nullptr) const {
        if (!Valid() || !raw_->execute_command_independent_history_json) {
            if (outError) *outError = "ToolHost execute_command_independent_history_json unavailable.";
            return false;
        }
        StringByteWriter resultWriter;
        ErrorScope err;
        const ClayStatus st = raw_->execute_command_independent_history_json(
            raw_->ctx, commandId, argsJson ? argsJson : "{}",
            outResultJson ? resultWriter.Raw() : nullptr, err.Raw());
        if (st != CLAY_OK) {
            err.AssignTo(outError, "Command failed.");
            return false;
        }
        if (outResultJson) *outResultJson = resultWriter.Take();
        return true;
    }

    bool ActivateTool(const char* toolId) const noexcept {
        return Valid() && raw_->activate_tool && toolId &&
               raw_->activate_tool(raw_->ctx, toolId) == CLAY_OK;
    }

    std::string GetPreviousToolId() const {
        if (!Valid() || !raw_->get_previous_tool_id) return {};
        StringByteWriter writer;
        if (raw_->get_previous_tool_id(raw_->ctx, writer.Raw()) != CLAY_OK) return {};
        return writer.Take();
    }

    void SetStatus(const char* message,
                   ClayStatusSeverity severity = CLAY_SEVERITY_INFO) const noexcept {
        if (Valid() && raw_->set_status && message) {
            raw_->set_status(raw_->ctx, static_cast<uint32_t>(severity), message);
        }
    }

    std::string FindSelectedPrimOfType(const char* registryTypeId) const {
        if (!Valid() || !raw_->find_selected_prim_of_type || !registryTypeId) return {};
        StringByteWriter writer;
        if (raw_->find_selected_prim_of_type(
                raw_->ctx, registryTypeId, writer.Raw()) != CLAY_OK) {
            return {};
        }
        return writer.Take();
    }

    bool ScreenToRay(const ClayViewportCamera& camera,
                     float screenX,
                     float screenY,
                     Ray& outRay) const noexcept {
        if (!Valid() || !raw_->screen_to_ray) return false;
        ClayRay3 r{};
        if (raw_->screen_to_ray(raw_->ctx, &camera, screenX, screenY, &r) != CLAY_OK) {
            return false;
        }
        outRay = r;
        return true;
    }

    bool ProjectWorldToScreen(const ClayViewportCamera& camera,
                              Vec3 worldPos,
                              Vec2& outScreenPos) const noexcept {
        if (!Valid() || !raw_->project_world_to_screen) return false;
        ClayVec2 p{};
        if (raw_->project_world_to_screen(raw_->ctx, &camera, worldPos, &p) != CLAY_OK) {
            return false;
        }
        outScreenPos = p;
        return true;
    }

    bool SnapPoint(const ClayViewportCamera& camera,
                   float screenX,
                   float screenY,
                   uint32_t snapFlags,
                   SnapHit& outHit) const {
        outHit = {};
        if (!Valid() || !raw_->snap_point) return false;
        ClaySnapHit raw{};
        raw.struct_size = sizeof(ClaySnapHit);
        StringByteWriter pathWriter;
        const ClayStatus st = raw_->snap_point(
            raw_->ctx, &camera, screenX, screenY, snapFlags, &raw, pathWriter.Raw());
        if (st != CLAY_OK || raw.hit == CLAY_FALSE) return false;
        outHit.hit = true;
        outHit.hasNormal = raw.has_normal != CLAY_FALSE;
        outHit.matchedKind = raw.matched_kind;
        outHit.worldPoint = raw.world_point;
        outHit.worldNormal = raw.world_normal;
        outHit.primPath = pathWriter.Take();
        return true;
    }

    bool GetViewportPresentationState(ClayViewportPresentationState& outState) const noexcept {
        outState = {};
        outState.struct_size = sizeof(ClayViewportPresentationState);
        return Valid() && raw_->get_viewport_presentation_state &&
               raw_->get_viewport_presentation_state(raw_->ctx, &outState) == CLAY_OK;
    }

    bool BeginEditOperation(const ClayEditOpDesc& desc, std::string* outError = nullptr) const {
        if (!Valid() || !raw_->begin_edit_operation) {
            if (outError) *outError = "EditOperationHost unavailable.";
            return false;
        }
        ClayEditOpDesc copy = desc;
        if (copy.struct_size == 0u) copy.struct_size = sizeof(ClayEditOpDesc);
        ErrorScope err;
        if (raw_->begin_edit_operation(raw_->ctx, &copy, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "begin_edit_operation failed.");
            return false;
        }
        return true;
    }

    inline bool BeginEditOperation(EditOpSpec spec, std::string* outError = nullptr) const;

    bool AcceptEditOperation() const noexcept {
        return Valid() && raw_->accept_edit_operation &&
               raw_->accept_edit_operation(raw_->ctx) == CLAY_OK;
    }

    bool CancelEditOperation() const noexcept {
        return Valid() && raw_->cancel_edit_operation &&
               raw_->cancel_edit_operation(raw_->ctx) == CLAY_OK;
    }

    bool IsEditOperationActive() const noexcept {
        return Valid() && raw_->is_edit_operation_active &&
               raw_->is_edit_operation_active(raw_->ctx) != CLAY_FALSE;
    }

    bool NotifyEditOpOptionChanged(const char* optionId,
                                   const ClayToolOptionDesc& value,
                                   bool committed) const noexcept {
        return Valid() && raw_->notify_edit_op_option_changed &&
               raw_->notify_edit_op_option_changed(
                   raw_->ctx, optionId, &value,
                   committed ? CLAY_TRUE : CLAY_FALSE) == CLAY_OK;
    }

    bool CommitSubStep(const char* labelUtf8,
                       const char* workingStateJsonOrNull = nullptr,
                       std::string* outError = nullptr) const {
        if (!Valid() || !raw_->commit_sub_step) {
            if (outError) *outError = "ToolHost commit_sub_step unavailable.";
            return false;
        }
        ErrorScope err;
        if (raw_->commit_sub_step(
                raw_->ctx, labelUtf8, workingStateJsonOrNull, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "commit_sub_step failed.");
            return false;
        }
        return true;
    }

    bool PrepareEditOperationFrame(const char* hostToolIdOrNull,
                                   Vec3& outPivotWorld,
                                   Quat& outPlaneWorld,
                                   Quat& outNormalWorld) const noexcept {
        if (!Valid() || !raw_->prepare_edit_operation_frame) return false;
        ClayVec3 p{};
        ClayQuat pl{}, n{};
        if (raw_->prepare_edit_operation_frame(
                raw_->ctx, hostToolIdOrNull, &p, &pl, &n) != CLAY_OK) {
            return false;
        }
        outPivotWorld = p;
        outPlaneWorld = pl;
        outNormalWorld = n;
        return true;
    }

    bool ShowTransformGizmo(const OverlayDrawer* drawer,
                            ClayGizmoMode mode,
                            ClayGizmoSpace space,
                            Vec3 pivotWorld,
                            const Mat4& orientation,
                            ClayGizmoDragState& outDragDelta) const noexcept {
        outDragDelta = {};
        outDragDelta.struct_size = sizeof(ClayGizmoDragState);
        if (!Valid() || !raw_->show_transform_gizmo) return false;
        return raw_->show_transform_gizmo(
                   raw_->ctx, drawer ? drawer->Raw() : nullptr,
                   static_cast<uint32_t>(mode), static_cast<uint32_t>(space),
                   pivotWorld, orientation, &outDragDelta) == CLAY_OK;
    }

    template <typename TController = void>
    TController* SharedController() const noexcept {
        if (!Valid() || !raw_->get_shared_controller) return nullptr;
        return static_cast<TController*>(raw_->get_shared_controller(raw_->ctx));
    }

    bool InvokeStandardToolAction(const char* actionId) const noexcept {
        return Valid() && raw_->invoke_standard_tool_action && actionId && *actionId &&
               raw_->invoke_standard_tool_action(raw_->ctx, actionId) == CLAY_OK;
    }

    void SetWantsPointerCapture(bool wants) const noexcept {
        if (Valid() && raw_->set_wants_pointer_capture) {
            raw_->set_wants_pointer_capture(raw_->ctx, wants ? CLAY_TRUE : CLAY_FALSE);
        }
    }

    void SetHasSelectionPreview(bool hasPreview) const noexcept {
        if (Valid() && raw_->set_has_selection_preview) {
            raw_->set_has_selection_preview(raw_->ctx, hasPreview ? CLAY_TRUE : CLAY_FALSE);
        }
    }

    bool BeginHistoryGroup(const char* label) const noexcept {
        return Valid() && raw_->begin_history_group &&
               raw_->begin_history_group(raw_->ctx, label) == CLAY_OK;
    }

    bool CloseHistoryGroup() const noexcept {
        return Valid() && raw_->close_history_group &&
               raw_->close_history_group(raw_->ctx) == CLAY_OK;
    }

    bool ReadPreferenceBool(const char* keyUtf8, bool& outValue) const noexcept {
        if (!Valid() || !keyUtf8 || !*keyUtf8) {
            return false;
        }
        if (raw_->struct_size < offsetof(ClayToolHost, read_preference_bool) +
                                    sizeof(raw_->read_preference_bool) ||
            !raw_->read_preference_bool) {
            return false;
        }
        ClayBool value = CLAY_FALSE;
        if (raw_->read_preference_bool(raw_->ctx, keyUtf8, &value) != CLAY_OK) {
            return false;
        }
        outValue = (value != CLAY_FALSE);
        return true;
    }

private:
    const ClayToolHost* raw_ = nullptr;
};

struct EditOpSpec {
    std::string name;
    std::string commitCommandId;
    std::string ownerPrimPath;
    Vec3 sourcePivotWorld{};
    Quat sourcePlaneWorld = Quat::Identity();
    Quat sourceNormalWorld = Quat::Identity();

    std::function<bool(const ToolHost&)> onBegin;
    std::function<bool(const ToolHost&)> onAccept;
    std::function<void(const ToolHost&)> onCancelPreview;
    std::function<void(EditOpCommitData&)> describeCommit;
    std::function<void(std::vector<ToolOptionValue>&)> collectOptions;
    std::function<void(const std::string& optionId,
                       const ClayToolOptionDesc& value,
                       bool committed,
                       const ToolHost&)> onOptionChanged;
    std::function<void(std::vector<uint32_t>& elementIds,
                       std::vector<ClayVec3>& positionsWorld)> captureComponentPoints;
    std::function<void(std::vector<ClayEditOpComponentBinding>& bindings,
                       ClayEditOpFrameGrouping& grouping)> captureComponentBindings;
    std::function<bool()> onTransformBegin;
    std::function<void(Mat4 deltaWorld)> onTransformPreview;
    std::function<void(Mat4 deltaWorld,
                       std::span<const ClayVec3> pointsWorld,
                       std::span<const ClayMat4> pointDeltasWorld)> onTransformPreviewPoints;
    std::function<bool(const std::string& name)> onTransformCommit;
    std::function<void()> onTransformCancel;
    std::function<std::shared_ptr<void>()> captureStateSnapshot;
    std::function<void(const std::shared_ptr<void>&)> restoreStateSnapshot;
};

namespace detail {

inline void EmitToolOptions(
    const std::vector<ToolOptionValue>& opts,
    void* sink,
    void (CLAY_EXT_CALL *emit)(void*, const ClayToolOptionDesc*)) {
    for (const auto& opt : opts) {
        std::vector<const char*> enumPtrs;
        enumPtrs.reserve(opt.enumOptions.size());
        for (const auto& s : opt.enumOptions) enumPtrs.push_back(s.c_str());

        std::vector<const char*> tooltipPtrs;
        if (!opt.enumTooltips.empty()) {
            tooltipPtrs.reserve(opt.enumOptions.size());
            for (size_t i = 0u; i < opt.enumOptions.size(); ++i) {
                tooltipPtrs.push_back(
                    i < opt.enumTooltips.size() ? opt.enumTooltips[i].c_str() : "");
            }
        }

        ClayToolOptionDesc c{};
        c.struct_size = sizeof(ClayToolOptionDesc);
        c.kind = static_cast<uint32_t>(opt.kind);
        c.id = opt.id.c_str();
        c.label = opt.label.c_str();
        c.bool_value = opt.boolValue ? CLAY_TRUE : CLAY_FALSE;
        c.enabled = opt.enabled ? CLAY_TRUE : CLAY_FALSE;
        c.float_value = opt.floatValue;
        c.int_value = opt.intValue;
        c.min_value = opt.minValue;
        c.max_value = opt.maxValue;
        c.default_value = opt.defaultValue;
        c.drag_speed = opt.dragSpeed;
        c.option_flags = opt.optionFlags |
            (tooltipPtrs.empty() ? 0u : CLAY_TOOL_OPT_FLAG_HAS_ENUM_TOOLTIPS);
        c.enum_option_count = static_cast<uint32_t>(enumPtrs.size());
        c.string_value = opt.stringValue.c_str();
        c.enum_options = enumPtrs.empty() ? nullptr : enumPtrs.data();
        c.enum_tooltips = tooltipPtrs.empty() ? nullptr : tooltipPtrs.data();
        c.tooltip = opt.tooltip.c_str();
        emit(sink, &c);
    }
}

struct OwnedEditOp {
    EditOpSpec spec;
    bool* destroyedFlag = nullptr;

    OwnedEditOp(EditOpSpec s, bool* flag)
        : spec(std::move(s)), destroyedFlag(flag) {}

    ~OwnedEditOp() {
        if (destroyedFlag) *destroyedFlag = true;
    }
};

struct EditOpSnapshotBox {
    std::shared_ptr<void> state;
};

inline ClayEditOpDesc MakeClayEditOpDesc(OwnedEditOp& owned) noexcept {
    ClayEditOpDesc d{};
    d.struct_size = sizeof(ClayEditOpDesc);
    d.name = owned.spec.name.empty() ? nullptr : owned.spec.name.c_str();
    d.commit_command_id =
        owned.spec.commitCommandId.empty() ? nullptr : owned.spec.commitCommandId.c_str();
    d.owner_prim_path =
        owned.spec.ownerPrimPath.empty() ? nullptr : owned.spec.ownerPrimPath.c_str();
    d.source_pivot_world = owned.spec.sourcePivotWorld;
    d.source_plane_world = owned.spec.sourcePlaneWorld;
    d.source_normal_world = owned.spec.sourceNormalWorld;
    d.user_data = &owned;

    if (owned.spec.onBegin) {
        d.on_begin = [](void* ud, const ClayToolHost* h) -> ClayStatus {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !o->spec.onBegin) return CLAY_OK;
            try { return o->spec.onBegin(ToolHost(h)) ? CLAY_OK : CLAY_ERR_UNKNOWN; }
            catch (...) { return CLAY_ERR_UNKNOWN; }
        };
    }
    if (owned.spec.onAccept) {
        d.on_accept = [](void* ud, const ClayToolHost* h) -> ClayStatus {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !o->spec.onAccept) return CLAY_OK;
            try { return o->spec.onAccept(ToolHost(h)) ? CLAY_OK : CLAY_ERR_UNKNOWN; }
            catch (...) { return CLAY_ERR_UNKNOWN; }
        };
    }
    if (owned.spec.onCancelPreview) {
        d.on_cancel_preview = [](void* ud, const ClayToolHost* h) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (o && o->spec.onCancelPreview) {
                try { o->spec.onCancelPreview(ToolHost(h)); } catch (...) {}
            }
        };
    }
    if (owned.spec.describeCommit) {
        d.describe_commit = [](void* ud, const ClayEditOpCommitSink* sink) -> ClayStatus {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !sink || !sink->set_commit || !o->spec.describeCommit) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                EditOpCommitData data;
                data.commandId = o->spec.commitCommandId;
                o->spec.describeCommit(data);
                return sink->set_commit(
                    sink->host_ctx,
                    ToView(data.commandId),
                    ToView(data.argsJson),
                    ToView(data.resultDataJson));
            } catch (...) {
                return CLAY_ERR_UNKNOWN;
            }
        };
    }
    if (owned.spec.collectOptions) {
        d.collect_options = [](void* ud, void* sink,
                               void (CLAY_EXT_CALL *emit)(void*, const ClayToolOptionDesc*)) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !emit || !o->spec.collectOptions) return;
            try {
                std::vector<ToolOptionValue> opts;
                o->spec.collectOptions(opts);
                EmitToolOptions(opts, sink, emit);
            } catch (...) {}
        };
    }
    if (owned.spec.onOptionChanged) {
        d.on_option_changed = [](void* ud, const char* id, const ClayToolOptionDesc* val,
                                 ClayBool committed, const ClayToolHost* h) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (o && id && val && o->spec.onOptionChanged) {
                try {
                    o->spec.onOptionChanged(
                        std::string(id), *val, committed != CLAY_FALSE, ToolHost(h));
                } catch (...) {}
            }
        };
    }
    if (owned.spec.captureComponentPoints) {
        d.capture_component_points = [](void* ud, void* sinkCtx,
                                        ClayEditOpEmitComponentPointsFn emit) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !emit || !o->spec.captureComponentPoints) return;
            try {
                std::vector<uint32_t> elementIds;
                std::vector<ClayVec3> positionsWorld;
                o->spec.captureComponentPoints(elementIds, positionsWorld);
                const size_t count = (std::min)(elementIds.size(), positionsWorld.size());
                if (count > 0u) {
                    emit(sinkCtx, elementIds.data(), positionsWorld.data(),
                         static_cast<uint32_t>(count));
                }
            } catch (...) {}
        };
    }
    if (owned.spec.captureComponentBindings) {
        d.capture_component_bindings = [](void* ud, void* sinkCtx,
                                          ClayEditOpEmitComponentBindingsFn emit) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !emit || !o->spec.captureComponentBindings) return;
            try {
                std::vector<ClayEditOpComponentBinding> bindings;
                ClayEditOpFrameGrouping grouping = CLAY_EDIT_OP_GROUP_CONNECTED;
                o->spec.captureComponentBindings(bindings, grouping);
                if (!bindings.empty()) {
                    emit(sinkCtx, bindings.data(), static_cast<uint32_t>(bindings.size()),
                         static_cast<uint32_t>(grouping));
                }
            } catch (...) {}
        };
    }
    if (owned.spec.onTransformBegin) {
        d.on_transform_begin = [](void* ud) -> ClayStatus {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !o->spec.onTransformBegin) return CLAY_OK;
            try { return o->spec.onTransformBegin() ? CLAY_OK : CLAY_ERR_UNKNOWN; }
            catch (...) { return CLAY_ERR_UNKNOWN; }
        };
    }
    if (owned.spec.onTransformPreview) {
        d.on_transform_preview = [](void* ud, ClayMat4 deltaWorld) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (o && o->spec.onTransformPreview) {
                try { o->spec.onTransformPreview(Mat4(deltaWorld)); } catch (...) {}
            }
        };
    }
    if (owned.spec.onTransformPreviewPoints) {
        d.on_transform_preview_points = [](void* ud, ClayMat4 deltaWorld,
                                           const ClayVec3* pts, const ClayMat4* deltas,
                                           uint32_t count) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (o && o->spec.onTransformPreviewPoints) {
                try {
                    const std::span<const ClayVec3> pSpan =
                        (pts && count > 0u) ? std::span<const ClayVec3>(pts, count)
                                            : std::span<const ClayVec3>{};
                    const std::span<const ClayMat4> dSpan =
                        (deltas && count > 0u) ? std::span<const ClayMat4>(deltas, count)
                                               : std::span<const ClayMat4>{};
                    o->spec.onTransformPreviewPoints(Mat4(deltaWorld), pSpan, dSpan);
                } catch (...) {}
            }
        };
    }
    if (owned.spec.onTransformCommit) {
        d.on_transform_commit = [](void* ud, const char* name) -> ClayStatus {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !o->spec.onTransformCommit) return CLAY_OK;
            try {
                return o->spec.onTransformCommit(name ? std::string(name) : std::string{})
                           ? CLAY_OK
                           : CLAY_ERR_UNKNOWN;
            } catch (...) {
                return CLAY_ERR_UNKNOWN;
            }
        };
    }
    if (owned.spec.onTransformCancel) {
        d.on_transform_cancel = [](void* ud) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (o && o->spec.onTransformCancel) {
                try { o->spec.onTransformCancel(); } catch (...) {}
            }
        };
    }
    if (owned.spec.captureStateSnapshot && owned.spec.restoreStateSnapshot) {
        d.capture_state_snapshot = [](void* ud) -> void* {
            auto* o = static_cast<OwnedEditOp*>(ud);
            if (!o || !o->spec.captureStateSnapshot) return nullptr;
            try {
                return new EditOpSnapshotBox{o->spec.captureStateSnapshot()};
            } catch (...) {
                return nullptr;
            }
        };
        d.restore_state_snapshot = [](void* ud, const void* rawSnap) {
            auto* o = static_cast<OwnedEditOp*>(ud);
            auto* box = static_cast<const EditOpSnapshotBox*>(rawSnap);
            if (o && box && o->spec.restoreStateSnapshot) {
                try { o->spec.restoreStateSnapshot(box->state); } catch (...) {}
            }
        };
        d.destroy_state_snapshot = [](void*, void* rawSnap) {
            delete static_cast<EditOpSnapshotBox*>(rawSnap);
        };
    }
    d.on_destroy = [](void* ud) { delete static_cast<OwnedEditOp*>(ud); };
    return d;
}

} // namespace detail

inline bool ToolHost::BeginEditOperation(EditOpSpec spec, std::string* outError) const {
    if (!Valid() || !raw_->begin_edit_operation) {
        if (outError) *outError = "EditOperationHost unavailable.";
        return false;
    }
    bool destroyedDuringStart = false;
    auto owned = std::make_unique<detail::OwnedEditOp>(std::move(spec), &destroyedDuringStart);
    const ClayEditOpDesc d = detail::MakeClayEditOpDesc(*owned);
    detail::OwnedEditOp* raw = owned.release();
    const bool ok = BeginEditOperation(d, outError);
    if (!ok) {
        if (!destroyedDuringStart) {
            raw->destroyedFlag = nullptr;
            delete raw;
        }
        return false;
    }
    if (!destroyedDuringStart) raw->destroyedFlag = nullptr;
    return true;
}

template <typename TToolState, typename TSharedController = void>
struct ViewportToolSpec {
    std::string toolId;
    std::string displayName;
    std::string category = "Extensions";
    std::string domainId = "scene3d";
    std::string controllerGroupId;
    int32_t order = 200;
    uint32_t flags = 0u;
    std::string iconAssetPath;
    std::string iconGlyph;
    std::string contextualHelpBody;
    std::string activationIsolationCommandId;

    std::function<void(TToolState&, const ToolHost&)> onActivate;
    std::function<void(TToolState&, const ToolHost&)> onDeactivate;
    std::function<void(TToolState&, const ToolHost&)> onUpdate;
    std::function<void(TToolState&)> onSceneWillChange;
    std::function<void(TToolState&, const ToolHost&)> onHistoryChanged;
    std::function<void(TToolState&, const ToolHost&)> applyToolSession;
    std::function<void(TToolState&, const ToolHost&)> cancelToolSession;
    std::function<void(TToolState&, const ToolHost&)> onCancelSelectionGesture;
    std::function<bool(TToolState&, const ClayToolPointerEvent&, const ToolHost&)> onPointerDown;
    std::function<bool(TToolState&, const ClayToolPointerEvent&, const ToolHost&)> onPointerMove;
    std::function<bool(TToolState&, const ClayToolPointerEvent&, const ToolHost&)> onPointerUp;
    std::function<bool(TToolState&, float, const ClayViewportCamera&, const ToolHost&)> onScroll;
    std::function<bool(TToolState&, ClayKeyCode, uint32_t modifiers, const ClayViewportCamera&, const ToolHost&)> onKeyDown;
    std::function<bool(TToolState&, ClayKeyCode, uint32_t modifiers, const ClayViewportCamera&, const ToolHost&)> onKeyUp;
    std::function<void(TToolState&, const ClayViewportCamera&, const OverlayDrawer&, const ToolHost&)> onDrawOverlay;
    std::function<void(const TToolState&, std::vector<ToolOptionValue>&)> collectOptions;
    std::function<void(TToolState&, const std::string&, const ClayToolOptionDesc&, const ToolHost&)> onOptionChanged;
    std::function<void(TToolState&, const std::string&, const ToolHost&)> onOptionChangeCommit;
    std::function<std::string(const TToolState&)> queryDebugStateJson;
    std::function<void(const TToolState&, std::vector<HotkeyHintSpec>&)> collectHotkeyHints;
    std::function<bool(TToolState&, const UiBuilder&, const ToolHost&)> onDrawPropertyUi;
    std::function<bool(const TToolState&)> isActive;
    std::function<bool(const TToolState&)> canDeactivate;
    std::function<bool(const ClayUiSelectionSnapshotView&)> isAvailable;
    std::function<bool(const TToolState&)> canApplyToolSession;
    std::function<bool(const TToolState&)> staysActiveOnSelectionModeChange;
};

struct ToolCategorySpec {
    std::string categoryId;
    bool hasAccentColor = false;
    Color4 accentColor = Color4::White();
    std::string stageMenuBlock;
    int32_t stageMenuPriority = 0;
};

struct HotkeyContextSpec {
    std::string contextId;
    std::string displayName;
    int32_t priority = 100;
    bool localOnly = false;
    std::string parentId;
    std::string exclusiveGroup;
    std::string domainId;
    std::function<bool()> isActive;
};

struct HotkeyBindingSpec {
    std::string bindingId;
    std::string contextId;
    std::string commandId;
    std::string commandArgsJson;
    std::string inputIntentId;
    std::string defaultChord;
    std::string displayName;
    std::string category;
    bool held = false;
    bool remappable = true;
};

template <typename TGestureState>
struct ManipulatorSpec {
    std::string manipulatorId;
    std::string domainId = "scene3d";
    std::string subjectPrefix;
    std::vector<std::string> toolIds;
    std::function<std::unique_ptr<TGestureState>(
        const ClayPickCandidateView&, const ClayToolPointerEvent&, const ToolHost&)> beginGesture;
    std::function<bool(const TGestureState&)> isGestureValid;
    std::function<bool(TGestureState&, const ClayToolPointerEvent&, const ToolHost&)> previewGesture;
    std::function<void(TGestureState&, const ToolHost&)> commitGesture;
    std::function<void(TGestureState&, const ToolHost&)> cancelGesture;
    std::function<void(const ClayPickCandidateView&, bool entering, const ToolHost&)> onHover;
};

struct TransformShiftDragHandlerSpec {
    std::string handlerId;
    int32_t order = 0;
    uint32_t selectionModeMask = CLAY_SHIFT_DRAG_MODE_MASK_ANY;
    std::function<ClayTransformShiftDragResult(
        const ClayTransformShiftDragRequest&,
        const ToolHost&)> tryStartOperation;
};

/**
 * Movable, destructor-safe RAII registry covering 100% of `ClayToolsApi` ("clay.tools").
 */
class ToolsRegistry {
public:
    ToolsRegistry() noexcept = default;
    ~ToolsRegistry() { Clear(); }

    ToolsRegistry(const ToolsRegistry&) = delete;
    ToolsRegistry& operator=(const ToolsRegistry&) = delete;

    ToolsRegistry(ToolsRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          tools_(std::move(other.tools_)),
          categories_(std::move(other.categories_)),
          manipulators_(std::move(other.manipulators_)),
          hotkeyContexts_(std::move(other.hotkeyContexts_)),
          hotkeyBindings_(std::move(other.hotkeyBindings_)),
          shiftDragHandlers_(std::move(other.shiftDragHandlers_)) {}

    ToolsRegistry& operator=(ToolsRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            tools_ = std::move(other.tools_);
            categories_ = std::move(other.categories_);
            manipulators_ = std::move(other.manipulators_);
            hotkeyContexts_ = std::move(other.hotkeyContexts_);
            hotkeyBindings_ = std::move(other.hotkeyBindings_);
            shiftDragHandlers_ = std::move(other.shiftDragHandlers_);
        }
        return *this;
    }

    template <typename TToolState, typename TSharedController = void>
    bool RegisterTool(const HostContext& host,
                      ViewportToolSpec<TToolState, TSharedController> spec,
                      std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_tool) return false;

        struct Entry final : IToolEntry {
            ViewportToolSpec<TToolState, TSharedController> spec;
            explicit Entry(ViewportToolSpec<TToolState, TSharedController> s)
                : spec(std::move(s)) {}
            const std::string& Id() const override { return spec.toolId; }
            const std::string& Domain() const override { return spec.domainId; }
        };

        auto entry = std::make_unique<Entry>(std::move(spec));
        ClayToolDesc d{};
        d.struct_size = sizeof(ClayToolDesc);
        d.tool_id = entry->spec.toolId.c_str();
        d.display_name = entry->spec.displayName.c_str();
        d.category = entry->spec.category.c_str();
        d.domain_id = entry->spec.domainId.c_str();
        d.controller_group_id =
            entry->spec.controllerGroupId.empty() ? nullptr : entry->spec.controllerGroupId.c_str();
        d.order = entry->spec.order;
        d.flags = entry->spec.flags;
        d.icon_asset_path = entry->spec.iconAssetPath.empty() ? nullptr : entry->spec.iconAssetPath.c_str();
        d.icon_glyph = entry->spec.iconGlyph.empty() ? nullptr : entry->spec.iconGlyph.c_str();
        d.contextual_help_body =
            entry->spec.contextualHelpBody.empty() ? nullptr : entry->spec.contextualHelpBody.c_str();
        d.activation_isolation_command_id =
            entry->spec.activationIsolationCommandId.empty()
                ? nullptr
                : entry->spec.activationIsolationCommandId.c_str();
        d.user_data = entry.get();

        if constexpr (!std::is_void_v<TSharedController>) {
            d.create_shared_controller = [](void*) -> void* { return new TSharedController(); };
            d.destroy_shared_controller = [](void*, void* c) { delete static_cast<TSharedController*>(c); };
        }
        d.create_instance = [](void*, void*) -> void* { return new TToolState(); };
        d.destroy_instance = [](void*, void* inst) { delete static_cast<TToolState*>(inst); };

        if (entry->spec.onActivate) {
            d.on_activate = [](void* ud, void* inst, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.onActivate) {
                    try { e->spec.onActivate(*static_cast<TToolState*>(inst), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.onDeactivate) {
            d.on_deactivate = [](void* ud, void* inst, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.onDeactivate) {
                    try { e->spec.onDeactivate(*static_cast<TToolState*>(inst), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.onUpdate) {
            d.on_update = [](void* ud, void* inst, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.onUpdate) {
                    try { e->spec.onUpdate(*static_cast<TToolState*>(inst), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.onSceneWillChange) {
            d.on_scene_will_change = [](void* ud, void* inst) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.onSceneWillChange) {
                    try { e->spec.onSceneWillChange(*static_cast<TToolState*>(inst)); } catch (...) {}
                }
            };
        }
        if (entry->spec.onHistoryChanged) {
            d.on_history_changed = [](void* ud, void* inst, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.onHistoryChanged) {
                    try { e->spec.onHistoryChanged(*static_cast<TToolState*>(inst), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.applyToolSession) {
            d.apply_tool_session = [](void* ud, void* inst, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.applyToolSession) {
                    try { e->spec.applyToolSession(*static_cast<TToolState*>(inst), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.cancelToolSession) {
            d.cancel_tool_session = [](void* ud, void* inst, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.cancelToolSession) {
                    try { e->spec.cancelToolSession(*static_cast<TToolState*>(inst), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.onCancelSelectionGesture) {
            d.on_cancel_selection_gesture = [](void* ud, void* inst, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && e->spec.onCancelSelectionGesture) {
                    try { e->spec.onCancelSelectionGesture(*static_cast<TToolState*>(inst), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.onPointerDown) {
            d.on_pointer_down = [](void* ud, void* inst, const ClayToolPointerEvent* ev, const ClayToolHost* h) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !ev || !e->spec.onPointerDown) return CLAY_FALSE;
                try { return e->spec.onPointerDown(*static_cast<TToolState*>(inst), *ev, ToolHost(h)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.onPointerMove) {
            d.on_pointer_move = [](void* ud, void* inst, const ClayToolPointerEvent* ev, const ClayToolHost* h) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !ev || !e->spec.onPointerMove) return CLAY_FALSE;
                try { return e->spec.onPointerMove(*static_cast<TToolState*>(inst), *ev, ToolHost(h)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.onPointerUp) {
            d.on_pointer_up = [](void* ud, void* inst, const ClayToolPointerEvent* ev, const ClayToolHost* h) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !ev || !e->spec.onPointerUp) return CLAY_FALSE;
                try { return e->spec.onPointerUp(*static_cast<TToolState*>(inst), *ev, ToolHost(h)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.onScroll) {
            d.on_scroll = [](void* ud, void* inst, float delta, const ClayViewportCamera* cam, const ClayToolHost* h) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !cam || !e->spec.onScroll) return CLAY_FALSE;
                try { return e->spec.onScroll(*static_cast<TToolState*>(inst), delta, *cam, ToolHost(h)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.onKeyDown) {
            d.on_key_down = [](void* ud, void* inst, int32_t k, uint32_t mods, const ClayViewportCamera* cam, const ClayToolHost* h) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !cam || !e->spec.onKeyDown) return CLAY_FALSE;
                try { return e->spec.onKeyDown(*static_cast<TToolState*>(inst), static_cast<ClayKeyCode>(k), mods, *cam, ToolHost(h)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.onKeyUp) {
            d.on_key_up = [](void* ud, void* inst, int32_t k, uint32_t mods, const ClayViewportCamera* cam, const ClayToolHost* h) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !cam || !e->spec.onKeyUp) return CLAY_FALSE;
                try { return e->spec.onKeyUp(*static_cast<TToolState*>(inst), static_cast<ClayKeyCode>(k), mods, *cam, ToolHost(h)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.onDrawOverlay) {
            d.on_draw_overlay = [](void* ud, void* inst, const ClayViewportCamera* cam, const ClayOverlayDrawer* dl, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && cam && dl && e->spec.onDrawOverlay) {
                    try { e->spec.onDrawOverlay(*static_cast<TToolState*>(inst), *cam, OverlayDrawer(dl), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.collectOptions) {
            d.collect_options = [](void* ud, void* inst, void* sink, void (CLAY_EXT_CALL *emit)(void*, const ClayToolOptionDesc*)) {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !emit || !e->spec.collectOptions) return;
                try {
                    std::vector<ToolOptionValue> opts;
                    e->spec.collectOptions(*static_cast<const TToolState*>(inst), opts);
                    detail::EmitToolOptions(opts, sink, emit);
                } catch (...) {}
            };
        }
        if (entry->spec.onOptionChanged) {
            d.on_option_changed = [](void* ud, void* inst, const char* id, const ClayToolOptionDesc* v, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && id && v && e->spec.onOptionChanged) {
                    try { e->spec.onOptionChanged(*static_cast<TToolState*>(inst), std::string(id), *v, ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.onOptionChangeCommit) {
            d.on_option_change_commit = [](void* ud, void* inst, const char* id, const ClayToolHost* h) {
                auto* e = static_cast<Entry*>(ud);
                if (e && inst && id && e->spec.onOptionChangeCommit) {
                    try { e->spec.onOptionChangeCommit(*static_cast<TToolState*>(inst), std::string(id), ToolHost(h)); } catch (...) {}
                }
            };
        }
        if (entry->spec.queryDebugStateJson) {
            d.query_debug_state_json = [](void* ud, void* inst, ClayByteWriter* outJson) -> ClayStatus {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !outJson || !e->spec.queryDebugStateJson) return CLAY_ERR_UNSUPPORTED;
                try {
                    const std::string json = e->spec.queryDebugStateJson(*static_cast<const TToolState*>(inst));
                    return clay_write_str(outJson, json.data(), static_cast<uint64_t>(json.size()));
                } catch (...) {
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }
        if (entry->spec.collectHotkeyHints) {
            d.collect_hotkey_hints = [](void* ud, void* inst, void* sink, void (CLAY_EXT_CALL *emit)(void*, const ClayHotkeyHintDesc*)) {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !emit || !e->spec.collectHotkeyHints) return;
                try {
                    std::vector<HotkeyHintSpec> hints;
                    e->spec.collectHotkeyHints(*static_cast<const TToolState*>(inst), hints);
                    for (const auto& h : hints) {
                        ClayHotkeyHintDesc c{};
                        c.struct_size = sizeof(ClayHotkeyHintDesc);
                        c.id = h.id.c_str();
                        c.binding_id = h.bindingId.c_str();
                        c.command_id = h.commandId.c_str();
                        c.label = h.label.c_str();
                        c.category = h.category.c_str();
                        c.description = h.description.c_str();
                        c.display_chord = h.displayChord.c_str();
                        c.order = h.order;
                        c.available = h.available ? CLAY_TRUE : CLAY_FALSE;
                        c.unavailable_reason = h.unavailableReason.c_str();
                        emit(sink, &c);
                    }
                } catch (...) {}
            };
        }
        if (entry->spec.onDrawPropertyUi) {
            d.on_draw_property_ui = [](void* ud, void* inst, const ClayUiBuilder* ui, const ClayToolHost* h) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !ui || !e->spec.onDrawPropertyUi) return CLAY_FALSE;
                try {
                    return e->spec.onDrawPropertyUi(*static_cast<TToolState*>(inst), UiBuilder(ui), ToolHost(h))
                               ? CLAY_TRUE
                               : CLAY_FALSE;
                } catch (...) {
                    return CLAY_FALSE;
                }
            };
        }
        if (entry->spec.isActive) {
            d.is_active = [](void* ud, void* inst) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !e->spec.isActive) return CLAY_FALSE;
                try { return e->spec.isActive(*static_cast<const TToolState*>(inst)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.canDeactivate) {
            d.can_deactivate = [](void* ud, void* inst) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !e->spec.canDeactivate) return CLAY_TRUE;
                try { return e->spec.canDeactivate(*static_cast<const TToolState*>(inst)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_TRUE; }
            };
        }
        if (entry->spec.isAvailable) {
            d.is_available = [](void* ud, const ClayUiSelectionSnapshotView* snap) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !snap || !e->spec.isAvailable) return CLAY_TRUE;
                try { return e->spec.isAvailable(*snap) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.canApplyToolSession) {
            d.can_apply_tool_session = [](void* ud, void* inst) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !e->spec.canApplyToolSession) return CLAY_TRUE;
                try { return e->spec.canApplyToolSession(*static_cast<const TToolState*>(inst)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }
        if (entry->spec.staysActiveOnSelectionModeChange) {
            d.stays_active_on_selection_mode_change = [](void* ud, void* inst) -> ClayBool {
                auto* e = static_cast<Entry*>(ud);
                if (!e || !inst || !e->spec.staysActiveOnSelectionModeChange) return CLAY_FALSE;
                try { return e->spec.staysActiveOnSelectionModeChange(*static_cast<const TToolState*>(inst)) ? CLAY_TRUE : CLAY_FALSE; }
                catch (...) { return CLAY_FALSE; }
            };
        }

        ErrorScope err;
        if (api->register_tool(owner_, &d, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_tool failed.");
            return false;
        }
        tools_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterTool(std::string_view toolId, std::string_view domainId = "scene3d") noexcept {
        if (!api_ || !owner_ || !api_->unregister_tool || toolId.empty()) return false;
        const std::string idStr(toolId);
        const std::string domStr(domainId);
        const ClayStatus st = api_->unregister_tool(owner_, idStr.c_str(), domStr.c_str());
        tools_.erase(
            std::remove_if(tools_.begin(), tools_.end(),
                           [&](const std::unique_ptr<IToolEntry>& e) {
                               return e && e->Id() == idStr && e->Domain() == domStr;
                           }),
            tools_.end());
        return st == CLAY_OK;
    }

    bool RegisterCategory(const HostContext& host,
                          const ToolCategorySpec& spec,
                          std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_tool_category) return false;
        ClayToolCategoryDesc d{};
        d.struct_size = sizeof(ClayToolCategoryDesc);
        d.category_id = spec.categoryId.c_str();
        d.has_accent_color = spec.hasAccentColor ? CLAY_TRUE : CLAY_FALSE;
        d.accent_color = spec.accentColor;
        d.stage_menu_block = spec.stageMenuBlock.empty() ? nullptr : spec.stageMenuBlock.c_str();
        d.stage_menu_priority = spec.stageMenuPriority;
        ErrorScope err;
        if (api->register_tool_category(owner_, &d, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_tool_category failed.");
            return false;
        }
        categories_.push_back(spec.categoryId);
        return true;
    }

    template <typename TGestureState>
    bool RegisterManipulator(const HostContext& host,
                             ManipulatorSpec<TGestureState> spec,
                             std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_manipulator) return false;

        struct Entry final : IManipEntry {
            ManipulatorSpec<TGestureState> spec;
            explicit Entry(ManipulatorSpec<TGestureState> s) : spec(std::move(s)) {}
            const std::string& Id() const override { return spec.manipulatorId; }
        };

        auto entry = std::make_unique<Entry>(std::move(spec));
        std::vector<const char*> toolPtrs;
        for (const auto& t : entry->spec.toolIds) toolPtrs.push_back(t.c_str());

        ClayManipulatorDesc d{};
        d.struct_size = sizeof(ClayManipulatorDesc);
        d.manipulator_id = entry->spec.manipulatorId.c_str();
        d.domain_id = entry->spec.domainId.c_str();
        d.subject_prefix = entry->spec.subjectPrefix.c_str();
        d.tool_ids = toolPtrs.empty() ? nullptr : toolPtrs.data();
        d.tool_id_count = static_cast<uint32_t>(toolPtrs.size());
        d.user_data = entry.get();
        d.begin_gesture = [](void* ud, const ClayPickCandidateView* hit,
                             const ClayToolPointerEvent* ev, const ClayToolHost* h) -> void* {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !hit || !ev || !e->spec.beginGesture) return nullptr;
            try { return e->spec.beginGesture(*hit, *ev, ToolHost(h)).release(); }
            catch (...) { return nullptr; }
        };
        d.is_gesture_valid = [](void* ud, void* g) -> ClayBool {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !g) return CLAY_FALSE;
            if (!e->spec.isGestureValid) return CLAY_TRUE;
            try { return e->spec.isGestureValid(*static_cast<const TGestureState*>(g)) ? CLAY_TRUE : CLAY_FALSE; }
            catch (...) { return CLAY_FALSE; }
        };
        d.preview_gesture = [](void* ud, void* g, const ClayToolPointerEvent* ev, const ClayToolHost* h) -> ClayBool {
            auto* e = static_cast<Entry*>(ud);
            if (!e || !g || !ev || !e->spec.previewGesture) return CLAY_FALSE;
            try { return e->spec.previewGesture(*static_cast<TGestureState*>(g), *ev, ToolHost(h)) ? CLAY_TRUE : CLAY_FALSE; }
            catch (...) { return CLAY_FALSE; }
        };
        d.commit_gesture = [](void* ud, void* g, const ClayToolHost* h) {
            auto* e = static_cast<Entry*>(ud);
            if (e && g && e->spec.commitGesture) {
                try { e->spec.commitGesture(*static_cast<TGestureState*>(g), ToolHost(h)); } catch (...) {}
            }
        };
        d.cancel_gesture = [](void* ud, void* g, const ClayToolHost* h) {
            auto* e = static_cast<Entry*>(ud);
            if (e && g && e->spec.cancelGesture) {
                try { e->spec.cancelGesture(*static_cast<TGestureState*>(g), ToolHost(h)); } catch (...) {}
            }
        };
        d.destroy_gesture = [](void*, void* g) { delete static_cast<TGestureState*>(g); };
        d.on_hover = [](void* ud, const ClayPickCandidateView* hit, ClayBool entering, const ClayToolHost* h) {
            auto* e = static_cast<Entry*>(ud);
            if (e && hit && e->spec.onHover) {
                try { e->spec.onHover(*hit, entering != CLAY_FALSE, ToolHost(h)); } catch (...) {}
            }
        };

        ErrorScope err;
        if (api->register_manipulator(owner_, &d, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_manipulator failed.");
            return false;
        }
        manipulators_.push_back(std::move(entry));
        return true;
    }

    bool RegisterHotkeyContext(const HostContext& host, HotkeyContextSpec spec, std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_hotkey_context) return false;
        auto entry = std::make_unique<HotkeyCtxEntry>();
        entry->spec = std::move(spec);
        ClayHotkeyContextDesc d{};
        d.struct_size = sizeof(ClayHotkeyContextDesc);
        d.context_id = entry->spec.contextId.c_str();
        d.display_name = entry->spec.displayName.c_str();
        d.priority = entry->spec.priority;
        d.local_only = entry->spec.localOnly ? CLAY_TRUE : CLAY_FALSE;
        d.parent_id = entry->spec.parentId.empty() ? nullptr : entry->spec.parentId.c_str();
        d.exclusive_group = entry->spec.exclusiveGroup.empty() ? nullptr : entry->spec.exclusiveGroup.c_str();
        d.domain_id = entry->spec.domainId.empty() ? nullptr : entry->spec.domainId.c_str();
        d.user_data = entry.get();
        d.is_active = entry->spec.isActive ? &HotkeyContextActiveTrampoline : nullptr;
        ErrorScope err;
        if (api->register_hotkey_context(owner_, &d, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_hotkey_context failed.");
            return false;
        }
        hotkeyContexts_.push_back(std::move(entry));
        return true;
    }

    bool RegisterHotkeyBinding(const HostContext& host,
                               const HotkeyBindingSpec& spec,
                               std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_hotkey_binding) return false;
        ClayHotkeyBindingDesc d{};
        d.struct_size = sizeof(ClayHotkeyBindingDesc);
        d.binding_id = spec.bindingId.c_str();
        d.context_id = spec.contextId.c_str();
        d.command_id = spec.commandId.empty() ? nullptr : spec.commandId.c_str();
        d.command_args_json = spec.commandArgsJson.empty() ? nullptr : spec.commandArgsJson.c_str();
        d.input_intent_id = spec.inputIntentId.empty() ? nullptr : spec.inputIntentId.c_str();
        d.default_chord = spec.defaultChord.c_str();
        d.display_name = spec.displayName.c_str();
        d.category = spec.category.c_str();
        d.held = spec.held ? CLAY_TRUE : CLAY_FALSE;
        d.remappable = spec.remappable ? CLAY_TRUE : CLAY_FALSE;
        ErrorScope err;
        if (api->register_hotkey_binding(owner_, &d, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_hotkey_binding failed.");
            return false;
        }
        hotkeyBindings_.push_back(spec.bindingId);
        return true;
    }

    std::vector<HotkeyHintSpec> GetHotkeyHints(const HostContext& host,
                                               const char* domainId = "scene3d") const {
        std::vector<HotkeyHintSpec> out;
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        if (!api || !api->get_hotkey_hints) return out;
        auto emit = [](void* ud, const ClayHotkeyHintDesc* h) {
            if (!ud || !h) return;
            auto* dst = static_cast<std::vector<HotkeyHintSpec>*>(ud);
            HotkeyHintSpec item;
            item.id = h->id ? h->id : "";
            item.bindingId = h->binding_id ? h->binding_id : "";
            item.commandId = h->command_id ? h->command_id : "";
            item.label = h->label ? h->label : "";
            item.category = h->category ? h->category : "";
            item.description = h->description ? h->description : "";
            item.displayChord = h->display_chord ? h->display_chord : "";
            item.order = h->order;
            item.available = h->available != CLAY_FALSE;
            item.unavailableReason = h->unavailable_reason ? h->unavailable_reason : "";
            dst->push_back(std::move(item));
        };
        (void)api->get_hotkey_hints(domainId, &out, +emit);
        return out;
    }

    bool RegisterTransformShiftDragHandler(const HostContext& host,
                                           TransformShiftDragHandlerSpec spec,
                                           std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_transform_shift_drag_handler) return false;
        auto entry = std::make_unique<ShiftDragEntry>();
        entry->spec = std::move(spec);
        ClayTransformShiftDragHandlerDesc d{};
        d.struct_size = sizeof(ClayTransformShiftDragHandlerDesc);
        d.handler_id = entry->spec.handlerId.c_str();
        d.order = entry->spec.order;
        d.selection_mode_mask = entry->spec.selectionModeMask;
        d.user_data = entry.get();
        d.try_start_operation = &ShiftDragTrampoline;
        ErrorScope err;
        if (api->register_transform_shift_drag_handler(owner_, &d, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_transform_shift_drag_handler failed.");
            return false;
        }
        const std::string& id = entry->spec.handlerId;
        shiftDragHandlers_.erase(
            std::remove_if(shiftDragHandlers_.begin(), shiftDragHandlers_.end(),
                           [&](const std::unique_ptr<ShiftDragEntry>& e) {
                               return e && e->spec.handlerId == id;
                           }),
            shiftDragHandlers_.end());
        shiftDragHandlers_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterTransformShiftDragHandler(const char* handlerId) noexcept {
        if (!api_ || !owner_ || !handlerId || !*handlerId ||
            !api_->unregister_transform_shift_drag_handler) {
            return false;
        }
        const ClayStatus st = api_->unregister_transform_shift_drag_handler(owner_, handlerId);
        shiftDragHandlers_.erase(
            std::remove_if(shiftDragHandlers_.begin(), shiftDragHandlers_.end(),
                           [&](const std::unique_ptr<ShiftDragEntry>& e) {
                               return e && e->spec.handlerId == handlerId;
                           }),
            shiftDragHandlers_.end());
        return st == CLAY_OK;
    }

    /* ---- Ambient EditOperationHost & Tool Activation ---- */

    bool BeginEditOperation(const HostContext& host,
                            EditOpSpec spec,
                            std::string* outError = nullptr) {
        std::string queryErr;
        const auto* api = QueryApi(host, queryErr);
        if (!api || !api->begin_edit_operation) {
            if (outError) *outError = queryErr.empty() ? "EditOperationHost unavailable." : queryErr;
            return false;
        }
        bool destroyedDuringStart = false;
        auto owned = std::make_unique<detail::OwnedEditOp>(std::move(spec), &destroyedDuringStart);
        const ClayEditOpDesc d = detail::MakeClayEditOpDesc(*owned);
        detail::OwnedEditOp* raw = owned.release();
        ErrorScope err;
        if (api->begin_edit_operation(owner_, &d, err.Raw()) != CLAY_OK) {
            if (!destroyedDuringStart) {
                raw->destroyedFlag = nullptr;
                delete raw;
            }
            err.AssignTo(outError, "begin_edit_operation failed.");
            return false;
        }
        if (!destroyedDuringStart) raw->destroyedFlag = nullptr;
        return true;
    }

    bool AcceptEditOperation(const HostContext& host) const noexcept {
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        return api && api->accept_edit_operation &&
               api->accept_edit_operation(host.Owner()) == CLAY_OK;
    }

    bool CancelEditOperation(const HostContext& host) const noexcept {
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        return api && api->cancel_edit_operation &&
               api->cancel_edit_operation(host.Owner()) == CLAY_OK;
    }

    bool IsEditOperationActive(const HostContext& host) const noexcept {
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        return api && api->is_edit_operation_active &&
               api->is_edit_operation_active(host.Owner()) != CLAY_FALSE;
    }

    bool NotifyEditOpOptionChanged(const HostContext& host,
                                   const char* optionId,
                                   const ClayToolOptionDesc& value,
                                   bool committed) const noexcept {
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        return api && api->notify_edit_op_option_changed &&
               api->notify_edit_op_option_changed(
                   host.Owner(), optionId, &value,
                   committed ? CLAY_TRUE : CLAY_FALSE) == CLAY_OK;
    }

    bool CommitSubStep(const HostContext& host,
                       const char* labelUtf8,
                       const char* workingStateJsonOrNull = nullptr,
                       std::string* outError = nullptr) const {
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        if (!api || !api->commit_sub_step) {
            if (outError) *outError = "commit_sub_step unavailable.";
            return false;
        }
        ErrorScope err;
        if (api->commit_sub_step(
                host.Owner(), labelUtf8, workingStateJsonOrNull, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "commit_sub_step failed.");
            return false;
        }
        return true;
    }

    bool ActivateTool(const HostContext& host,
                      const char* toolId,
                      const char* domainId = nullptr) const noexcept {
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        if (!api) return false;
        if (domainId && *domainId && api->activate_tool_in_domain) {
            return api->activate_tool_in_domain(toolId, domainId) == CLAY_OK;
        }
        return api->activate_tool && api->activate_tool(toolId) == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_transform_shift_drag_handler) {
                for (const auto& h : shiftDragHandlers_) {
                    (void)api_->unregister_transform_shift_drag_handler(owner_, h->spec.handlerId.c_str());
                }
            }
            if (api_->unregister_hotkey_binding) {
                for (const auto& b : hotkeyBindings_) {
                    (void)api_->unregister_hotkey_binding(owner_, b.c_str());
                }
            }
            if (api_->unregister_hotkey_context) {
                for (const auto& c : hotkeyContexts_) {
                    (void)api_->unregister_hotkey_context(owner_, c->spec.contextId.c_str());
                }
            }
            if (api_->unregister_manipulator) {
                for (const auto& m : manipulators_) {
                    (void)api_->unregister_manipulator(owner_, m->Id().c_str());
                }
            }
            if (api_->unregister_tool) {
                for (const auto& t : tools_) {
                    (void)api_->unregister_tool(owner_, t->Id().c_str(), t->Domain().c_str());
                }
            }
            if (api_->unregister_tool_category) {
                for (const auto& cat : categories_) {
                    (void)api_->unregister_tool_category(owner_, cat.c_str());
                }
            }
        }
        shiftDragHandlers_.clear();
        hotkeyBindings_.clear();
        hotkeyContexts_.clear();
        manipulators_.clear();
        tools_.clear();
        categories_.clear();
    }

private:
    struct IToolEntry {
        virtual ~IToolEntry() = default;
        virtual const std::string& Id() const = 0;
        virtual const std::string& Domain() const = 0;
    };
    struct IManipEntry {
        virtual ~IManipEntry() = default;
        virtual const std::string& Id() const = 0;
    };
    struct HotkeyCtxEntry { HotkeyContextSpec spec; };
    struct ShiftDragEntry { TransformShiftDragHandlerSpec spec; };

    const ClayToolsApi* QueryApi(const HostContext& host, std::string& error) {
        const auto* api = host.QueryInterface<ClayToolsApi>(CLAY_IFACE_TOOLS, CLAY_ABI_VERSION);
        if (!api || api->struct_size < sizeof(ClayToolsApi)) {
            error = "Host does not provide clay.tools.";
            return nullptr;
        }
        api_ = api;
        owner_ = host.Owner();
        return api_;
    }

    static ClayBool CLAY_EXT_CALL HotkeyContextActiveTrampoline(void* ud) {
        auto* e = static_cast<HotkeyCtxEntry*>(ud);
        if (!e || !e->spec.isActive) return CLAY_TRUE;
        try { return e->spec.isActive() ? CLAY_TRUE : CLAY_FALSE; }
        catch (...) { return CLAY_FALSE; }
    }

    static uint32_t CLAY_EXT_CALL ShiftDragTrampoline(
        void* ud,
        const ClayTransformShiftDragRequest* req,
        const ClayToolHost* host) {
        auto* e = static_cast<ShiftDragEntry*>(ud);
        if (!e || !req || !e->spec.tryStartOperation) {
            return static_cast<uint32_t>(CLAY_SHIFT_DRAG_NOT_APPLICABLE);
        }
        try {
            return static_cast<uint32_t>(e->spec.tryStartOperation(*req, ToolHost(host)));
        } catch (...) {
            return static_cast<uint32_t>(CLAY_SHIFT_DRAG_FAILED);
        }
    }

    const ClayToolsApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<IToolEntry>> tools_;
    std::vector<std::string> categories_;
    std::vector<std::unique_ptr<IManipEntry>> manipulators_;
    std::vector<std::unique_ptr<HotkeyCtxEntry>> hotkeyContexts_;
    std::vector<std::string> hotkeyBindings_;
    std::vector<std::unique_ptr<ShiftDragEntry>> shiftDragHandlers_;
};

} // namespace clay::ext
