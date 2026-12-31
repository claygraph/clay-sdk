/**
 * @file clay_ext/ui.hpp
 * @brief Canonical C++20 RAII wrappers over clay_abi/clay_ui.h
 *        ("clay.ui", Host ABI 1.0) with 100% widget, table, 2D canvas, popup,
 *        multi-edit inspector row, modal, menu, notification & file-dialog coverage.
 */
#pragma once

#include "clay_abi/clay_ui.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct CanvasState {
    bool active = false;
    Vec2 origin{};
    Vec2 size{};
    Vec2 mouseLocal{};
    bool hovered = false;
    bool clicked = false;
};

/**
 * 100% C++20 wrapper over `ClayUiBuilder`.
 */
class UiBuilder {
public:
    UiBuilder() noexcept = default;
    explicit UiBuilder(const ClayUiBuilder* raw) noexcept : raw_(raw) {}

    const ClayUiBuilder* Raw() const noexcept { return raw_; }
    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayUiBuilder);
    }
    explicit operator bool() const noexcept { return Valid(); }

    /* ---- Text, Layout & Item Queries ---- */

    void Text(const char* utf8) const noexcept {
        if (Valid() && raw_->text) raw_->text(raw_->ctx, utf8);
    }
    void TextColored(Color4 rgba, const char* utf8) const noexcept {
        if (Valid() && raw_->text_colored) raw_->text_colored(raw_->ctx, rgba, utf8);
    }
    void TextDisabled(const char* utf8) const noexcept {
        if (Valid() && raw_->text_disabled) raw_->text_disabled(raw_->ctx, utf8);
    }
    void Separator() const noexcept {
        if (Valid() && raw_->separator) raw_->separator(raw_->ctx);
    }
    void SameLine(float spacing = -1.0f) const noexcept {
        if (Valid() && raw_->same_line) raw_->same_line(raw_->ctx, spacing);
    }
    void Spacing() const noexcept {
        if (Valid() && raw_->spacing) raw_->spacing(raw_->ctx);
    }
    void Indent(float w = 0.0f) const noexcept {
        if (Valid() && raw_->indent) raw_->indent(raw_->ctx, w);
    }
    void Unindent(float w = 0.0f) const noexcept {
        if (Valid() && raw_->unindent) raw_->unindent(raw_->ctx, w);
    }
    void SetNextItemWidth(float width) const noexcept {
        if (Valid() && raw_->set_next_item_width) raw_->set_next_item_width(raw_->ctx, width);
    }
    Vec2 GetContentRegionAvail() const noexcept {
        return (Valid() && raw_->get_content_region_avail)
                   ? Vec2(raw_->get_content_region_avail(raw_->ctx))
                   : Vec2{};
    }
    bool IsItemDeactivatedAfterEdit() const noexcept {
        return Valid() && raw_->is_item_deactivated_after_edit &&
               raw_->is_item_deactivated_after_edit(raw_->ctx) != CLAY_FALSE;
    }
    bool IsItemHovered() const noexcept {
        return Valid() && raw_->is_item_hovered &&
               raw_->is_item_hovered(raw_->ctx) != CLAY_FALSE;
    }
    bool IsItemActive() const noexcept {
        return Valid() && raw_->is_item_active &&
               raw_->is_item_active(raw_->ctx) != CLAY_FALSE;
    }

    /* ---- Containers, Trees, Tabs, Popups & Scopes ---- */

    bool CollapsingHeader(const char* label, bool defaultOpen = true) const noexcept {
        return Valid() && raw_->collapsing_header &&
               raw_->collapsing_header(
                   raw_->ctx, label, defaultOpen ? CLAY_TRUE : CLAY_FALSE) != CLAY_FALSE;
    }
    bool BeginChild(const char* id, float w = 0.0f, float h = 0.0f, bool border = true) const noexcept {
        return Valid() && raw_->begin_child &&
               raw_->begin_child(
                   raw_->ctx, id, w, h, border ? CLAY_TRUE : CLAY_FALSE) != CLAY_FALSE;
    }
    void EndChild() const noexcept {
        if (Valid() && raw_->end_child) raw_->end_child(raw_->ctx);
    }
    bool TreeNode(const char* label, bool defaultOpen = false) const noexcept {
        return Valid() && raw_->tree_node &&
               raw_->tree_node(
                   raw_->ctx, label, defaultOpen ? CLAY_TRUE : CLAY_FALSE) != CLAY_FALSE;
    }
    void TreePop() const noexcept {
        if (Valid() && raw_->tree_pop) raw_->tree_pop(raw_->ctx);
    }
    bool BeginTabBar(const char* id) const noexcept {
        return Valid() && raw_->begin_tab_bar &&
               raw_->begin_tab_bar(raw_->ctx, id) != CLAY_FALSE;
    }
    bool BeginTabItem(const char* label) const noexcept {
        return Valid() && raw_->begin_tab_item &&
               raw_->begin_tab_item(raw_->ctx, label) != CLAY_FALSE;
    }
    void EndTabItem() const noexcept {
        if (Valid() && raw_->end_tab_item) raw_->end_tab_item(raw_->ctx);
    }
    void EndTabBar() const noexcept {
        if (Valid() && raw_->end_tab_bar) raw_->end_tab_bar(raw_->ctx);
    }
    void OpenPopup(const char* popupId) const noexcept {
        if (Valid() && raw_->open_popup) raw_->open_popup(raw_->ctx, popupId);
    }
    bool BeginPopup(const char* popupId) const noexcept {
        return Valid() && raw_->begin_popup &&
               raw_->begin_popup(raw_->ctx, popupId) != CLAY_FALSE;
    }
    void EndPopup() const noexcept {
        if (Valid() && raw_->end_popup) raw_->end_popup(raw_->ctx);
    }
    void Tooltip(const char* utf8) const noexcept {
        if (Valid() && raw_->tooltip && utf8) raw_->tooltip(raw_->ctx, utf8);
    }
    void PushId(const char* id) const noexcept {
        if (Valid() && raw_->push_id) raw_->push_id(raw_->ctx, id);
    }
    void PushId(int32_t id) const noexcept {
        if (Valid() && raw_->push_id_int) raw_->push_id_int(raw_->ctx, id);
    }
    void PopId() const noexcept {
        if (Valid() && raw_->pop_id) raw_->pop_id(raw_->ctx);
    }
    void BeginDisabled(bool disabled = true) const noexcept {
        if (Valid() && raw_->begin_disabled) {
            raw_->begin_disabled(raw_->ctx, disabled ? CLAY_TRUE : CLAY_FALSE);
        }
    }
    void EndDisabled() const noexcept {
        if (Valid() && raw_->end_disabled) raw_->end_disabled(raw_->ctx);
    }

    /* ---- Interactive Controls ---- */

    bool Button(const char* label, float w = 0.0f, float h = 0.0f) const noexcept {
        return Valid() && raw_->button &&
               raw_->button(raw_->ctx, label, w, h) != CLAY_FALSE;
    }
    bool Checkbox(const char* label, bool& value) const noexcept {
        if (!Valid() || !raw_->checkbox) return false;
        ClayBool v = value ? CLAY_TRUE : CLAY_FALSE;
        const bool changed = raw_->checkbox(raw_->ctx, label, &v) != CLAY_FALSE;
        value = v != CLAY_FALSE;
        return changed;
    }
    bool RadioButton(const char* label, bool active) const noexcept {
        return Valid() && raw_->radio_button &&
               raw_->radio_button(
                   raw_->ctx, label, active ? CLAY_TRUE : CLAY_FALSE) != CLAY_FALSE;
    }
    bool Selectable(const char* label, bool selected = false,
                    float width = 0.0f, float height = 0.0f) const noexcept {
        return Valid() && raw_->selectable &&
               raw_->selectable(
                   raw_->ctx, label, selected ? CLAY_TRUE : CLAY_FALSE,
                   width, height) != CLAY_FALSE;
    }
    bool SliderFloat(const char* label, float& value, float minV, float maxV) const noexcept {
        return Valid() && raw_->slider_float &&
               raw_->slider_float(raw_->ctx, label, &value, minV, maxV) != CLAY_FALSE;
    }
    bool SliderInt(const char* label, int32_t& value, int32_t minV, int32_t maxV) const noexcept {
        return Valid() && raw_->slider_int &&
               raw_->slider_int(raw_->ctx, label, &value, minV, maxV) != CLAY_FALSE;
    }
    bool DragFloat(const char* label, float& value, float speed = 0.05f,
                   float minV = 0.0f, float maxV = 0.0f) const noexcept {
        return Valid() && raw_->drag_float &&
               raw_->drag_float(raw_->ctx, label, &value, speed, minV, maxV) != CLAY_FALSE;
    }
    bool DragInt(const char* label, int32_t& value, float speed = 1.0f,
                 int32_t minV = 0, int32_t maxV = 0) const noexcept {
        return Valid() && raw_->drag_int &&
               raw_->drag_int(raw_->ctx, label, &value, speed, minV, maxV) != CLAY_FALSE;
    }
    bool DragVec2(const char* label, ClayVec2& value, float speed = 0.05f) const noexcept {
        return Valid() && raw_->drag_vec2 &&
               raw_->drag_vec2(raw_->ctx, label, &value, speed) != CLAY_FALSE;
    }
    bool DragVec2(const char* label, Vec2& value, float speed = 0.05f) const noexcept {
        ClayVec2 tmp = value;
        if (!DragVec2(label, tmp, speed)) return false;
        value = tmp;
        return true;
    }
    bool DragVec3(const char* label, ClayVec3& value, float speed = 0.05f) const noexcept {
        return Valid() && raw_->drag_vec3 &&
               raw_->drag_vec3(raw_->ctx, label, &value, speed) != CLAY_FALSE;
    }
    bool DragVec3(const char* label, Vec3& value, float speed = 0.05f) const noexcept {
        ClayVec3 tmp = value;
        if (!DragVec3(label, tmp, speed)) return false;
        value = tmp;
        return true;
    }
    bool DragVec4(const char* label, ClayVec4& value, float speed = 0.05f) const noexcept {
        return Valid() && raw_->drag_vec4 &&
               raw_->drag_vec4(raw_->ctx, label, &value, speed) != CLAY_FALSE;
    }
    bool DragVec4(const char* label, Vec4& value, float speed = 0.05f) const noexcept {
        ClayVec4 tmp = value;
        if (!DragVec4(label, tmp, speed)) return false;
        value = tmp;
        return true;
    }
    bool InputFloat(const char* label, float& value,
                    float step = 0.0f, float stepFast = 0.0f) const noexcept {
        return Valid() && raw_->input_float &&
               raw_->input_float(raw_->ctx, label, &value, step, stepFast) != CLAY_FALSE;
    }
    bool InputInt(const char* label, int32_t& value) const noexcept {
        return Valid() && raw_->input_int &&
               raw_->input_int(raw_->ctx, label, &value) != CLAY_FALSE;
    }
    bool InputText(const char* label, std::string& value) const {
        if (!Valid() || !raw_->input_text) return false;
        StringByteWriter writer;
        if (raw_->input_text(raw_->ctx, label, value.c_str(), writer.Raw()) != CLAY_FALSE) {
            value = writer.Take();
            return true;
        }
        return false;
    }
    bool InputTextMultiline(const char* label, std::string& value,
                            float width = 0.0f, float height = 0.0f) const {
        if (!Valid() || !raw_->input_text_multiline) return false;
        StringByteWriter writer;
        if (raw_->input_text_multiline(
                raw_->ctx, label, value.c_str(), width, height, writer.Raw()) != CLAY_FALSE) {
            value = writer.Take();
            return true;
        }
        return false;
    }
    bool Combo(const char* label, int32_t& index,
               std::span<const char* const> items) const noexcept {
        return Valid() && raw_->combo &&
               raw_->combo(
                   raw_->ctx, label, &index, items.data(),
                   static_cast<uint32_t>(items.size())) != CLAY_FALSE;
    }
    bool ColorEdit3(const char* label, float rgb[3]) const noexcept {
        return Valid() && raw_->color_edit3 &&
               raw_->color_edit3(raw_->ctx, label, rgb) != CLAY_FALSE;
    }
    bool ColorEdit4(const char* label, float rgba[4]) const noexcept {
        return Valid() && raw_->color_edit4 &&
               raw_->color_edit4(raw_->ctx, label, rgba) != CLAY_FALSE;
    }
    void ProgressBar(float fraction, const char* overlay = nullptr) const noexcept {
        if (Valid() && raw_->progress_bar) {
            raw_->progress_bar(raw_->ctx, fraction, overlay);
        }
    }
    void Image(ClayUiTextureHandle texture, float width, float height,
               Vec2 uv0 = {0.0f, 0.0f}, Vec2 uv1 = {1.0f, 1.0f}) const noexcept {
        if (Valid() && raw_->image && texture != CLAY_INVALID_HANDLE) {
            raw_->image(raw_->ctx, texture, width, height, uv0, uv1);
        }
    }
    bool CurveEditor2D(const char* id, float width, float height,
                       std::span<ClayVec2> points,
                       Vec2 domainMin = {0.0f, 0.0f},
                       Vec2 domainMax = {1.0f, 1.0f}) const noexcept {
        return Valid() && raw_->curve_editor_2d && !points.empty() &&
               raw_->curve_editor_2d(
                   raw_->ctx, id, width, height,
                   points.data(), static_cast<uint32_t>(points.size()),
                   domainMin, domainMax) != CLAY_FALSE;
    }
    void DrawMessageBox(const char* id, const char* messageUtf8,
                        ClayStatusSeverity severity = CLAY_SEVERITY_INFO) const noexcept {
        if (Valid() && raw_->draw_message_box && messageUtf8) {
            raw_->draw_message_box(raw_->ctx, id, messageUtf8, static_cast<uint32_t>(severity));
        }
    }
    Vec2 ModalFooterButtonSize(int32_t buttonCount) const noexcept {
        ClayVec2 out{110.0f, 0.0f};
        if (Valid() && raw_->modal_footer_button_size) {
            raw_->modal_footer_button_size(raw_->ctx, buttonCount, &out);
        }
        return out;
    }

    /* ---- Tables ---- */

    bool BeginTable(const char* id, int32_t columns) const noexcept {
        return Valid() && raw_->begin_table &&
               raw_->begin_table(raw_->ctx, id, columns) != CLAY_FALSE;
    }
    void TableSetupColumn(const char* label) const noexcept {
        if (Valid() && raw_->table_setup_column) {
            raw_->table_setup_column(raw_->ctx, label);
        }
    }
    void TableHeadersRow() const noexcept {
        if (Valid() && raw_->table_headers_row) {
            raw_->table_headers_row(raw_->ctx);
        }
    }
    void TableNextRow() const noexcept {
        if (Valid() && raw_->table_next_row) {
            raw_->table_next_row(raw_->ctx);
        }
    }
    bool TableSetColumnIndex(int32_t column) const noexcept {
        return Valid() && raw_->table_set_column_index &&
               raw_->table_set_column_index(raw_->ctx, column) != CLAY_FALSE;
    }
    void EndTable() const noexcept {
        if (Valid() && raw_->end_table) {
            raw_->end_table(raw_->ctx);
        }
    }

    /* ---- 2D Interactive Canvas Draw List ---- */

    CanvasState CanvasBegin(const char* id, float width, float height, Color4 bg) const noexcept {
        CanvasState st;
        if (!Valid() || !raw_->canvas_begin) return st;
        ClayVec2 origin{}, sz{}, mouse{};
        ClayBool hov = CLAY_FALSE;
        ClayBool clk = CLAY_FALSE;
        st.active = raw_->canvas_begin(
            raw_->ctx, id, width, height, bg,
            &origin, &sz, &mouse, &hov, &clk) != CLAY_FALSE;
        st.origin = origin;
        st.size = sz;
        st.mouseLocal = mouse;
        st.hovered = hov != CLAY_FALSE;
        st.clicked = clk != CLAY_FALSE;
        return st;
    }
    void CanvasAddLine(Vec2 a, Vec2 b, Color4 rgba, float thickness = 1.5f) const noexcept {
        if (Valid() && raw_->canvas_add_line) {
            raw_->canvas_add_line(raw_->ctx, a, b, rgba, thickness);
        }
    }
    void CanvasAddRect(Vec2 pMin, Vec2 pMax, Color4 rgba,
                       float rounding = 4.0f, float thickness = 1.5f) const noexcept {
        if (Valid() && raw_->canvas_add_rect) {
            raw_->canvas_add_rect(raw_->ctx, pMin, pMax, rgba, rounding, thickness);
        }
    }
    void CanvasAddRectFilled(Vec2 pMin, Vec2 pMax, Color4 rgba,
                             float rounding = 4.0f) const noexcept {
        if (Valid() && raw_->canvas_add_rect_filled) {
            raw_->canvas_add_rect_filled(raw_->ctx, pMin, pMax, rgba, rounding);
        }
    }
    void CanvasAddCircle(Vec2 center, float radius, Color4 rgba,
                         float thickness = 1.5f) const noexcept {
        if (Valid() && raw_->canvas_add_circle) {
            raw_->canvas_add_circle(raw_->ctx, center, radius, rgba, thickness);
        }
    }
    void CanvasAddCircleFilled(Vec2 center, float radius, Color4 rgba) const noexcept {
        if (Valid() && raw_->canvas_add_circle_filled) {
            raw_->canvas_add_circle_filled(raw_->ctx, center, radius, rgba);
        }
    }
    void CanvasAddPolyline(std::span<const ClayVec2> points, Color4 rgba,
                           bool closed = false, float thickness = 1.5f) const noexcept {
        if (Valid() && raw_->canvas_add_polyline && !points.empty()) {
            raw_->canvas_add_polyline(
                raw_->ctx, points.data(), static_cast<uint32_t>(points.size()),
                rgba, closed ? CLAY_TRUE : CLAY_FALSE, thickness);
        }
    }
    void CanvasAddBezierCubic(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, Color4 rgba,
                              float thickness = 1.5f, uint32_t segments = 0u) const noexcept {
        if (Valid() && raw_->canvas_add_bezier_cubic) {
            raw_->canvas_add_bezier_cubic(
                raw_->ctx, p0, p1, p2, p3, rgba, thickness, segments);
        }
    }
    void CanvasAddPolygonFilled(std::span<const ClayVec2> points, Color4 rgba) const noexcept {
        if (Valid() && raw_->canvas_add_polygon_filled && !points.empty()) {
            raw_->canvas_add_polygon_filled(
                raw_->ctx, points.data(), static_cast<uint32_t>(points.size()), rgba);
        }
    }
    void CanvasAddText(Vec2 pos, Color4 rgba, const char* utf8) const noexcept {
        if (Valid() && raw_->canvas_add_text) {
            raw_->canvas_add_text(raw_->ctx, pos, rgba, utf8);
        }
    }
    void CanvasEnd() const noexcept {
        if (Valid() && raw_->canvas_end) {
            raw_->canvas_end(raw_->ctx);
        }
    }

    /* ---- Drag & Drop ---- */

    bool BeginDragDropSource(const char* payloadType,
                             std::span<const uint8_t> bytes,
                             const char* previewLabel = nullptr) const noexcept {
        return Valid() && raw_->begin_drag_drop_source &&
               raw_->begin_drag_drop_source(
                   raw_->ctx, payloadType,
                   bytes.empty() ? nullptr : bytes.data(),
                   static_cast<uint64_t>(bytes.size()),
                   previewLabel) != CLAY_FALSE;
    }
    void EndDragDropSource() const noexcept {
        if (Valid() && raw_->end_drag_drop_source) {
            raw_->end_drag_drop_source(raw_->ctx);
        }
    }
    bool BeginDragDropTarget() const noexcept {
        return Valid() && raw_->begin_drag_drop_target &&
               raw_->begin_drag_drop_target(raw_->ctx) != CLAY_FALSE;
    }
    bool AcceptDragDropPayload(const char* payloadType,
                               std::vector<uint8_t>& outBytes) const {
        outBytes.clear();
        if (!Valid() || !raw_->accept_drag_drop_payload) return false;
        BytesByteWriter writer(outBytes);
        return raw_->accept_drag_drop_payload(
                   raw_->ctx, payloadType, writer.Raw()) != CLAY_FALSE;
    }
    void EndDragDropTarget() const noexcept {
        if (Valid() && raw_->end_drag_drop_target) {
            raw_->end_drag_drop_target(raw_->ctx);
        }
    }

private:
    const ClayUiBuilder* raw_ = nullptr;
};

struct InspectorRowOptions {
    const char* rowId = nullptr;
    const char* tooltip = nullptr;
    const char* propertyId = nullptr;
    float speed = 0.0f;
    float minValue = 0.0f;
    float maxValue = 0.0f;
    float defaultValue = 0.0f;
    bool hasRange = false;
    bool hasDefault = false;
    bool isMixed = false;
    bool readOnly = false;
    bool animatable = false;

    ClayInspectorRowOptions ToAbi() const noexcept {
        ClayInspectorRowOptions o{};
        o.struct_size = sizeof(ClayInspectorRowOptions);
        o.row_id = rowId;
        o.tooltip = tooltip;
        o.property_id = propertyId;
        o.speed = speed;
        o.min_value = minValue;
        o.max_value = maxValue;
        o.default_value = defaultValue;
        o.has_range = hasRange ? CLAY_TRUE : CLAY_FALSE;
        o.has_default = hasDefault ? CLAY_TRUE : CLAY_FALSE;
        o.is_mixed = isMixed ? CLAY_TRUE : CLAY_FALSE;
        o.read_only = readOnly ? CLAY_TRUE : CLAY_FALSE;
        o.animatable = animatable ? CLAY_TRUE : CLAY_FALSE;
        return o;
    }
};

/**
 * 100% C++20 wrapper over `ClayInspectorContext`, including all multi-edit
 * inspector row widgets.
 */
class InspectorContext {
public:
    InspectorContext() noexcept = default;
    explicit InspectorContext(const ClayInspectorContext* raw) noexcept : raw_(raw) {}

    const ClayInspectorContext* Raw() const noexcept { return raw_; }
    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayInspectorContext);
    }
    explicit operator bool() const noexcept { return Valid(); }

    std::string_view PrimaryPrimPath() const noexcept {
        return (Valid() && raw_->primary_prim_path)
                   ? std::string_view(raw_->primary_prim_path)
                   : std::string_view{};
    }
    std::string_view SchemaInstanceName() const noexcept {
        return (Valid() && raw_->schema_instance_name)
                   ? std::string_view(raw_->schema_instance_name)
                   : std::string_view{};
    }
    std::string_view CommonTypeId() const noexcept {
        return (Valid() && raw_->common_type_id)
                   ? std::string_view(raw_->common_type_id)
                   : std::string_view{};
    }
    ClaySelectionMode SelectionMode() const noexcept {
        return Valid() ? static_cast<ClaySelectionMode>(raw_->selection_mode)
                       : CLAY_SELECT_OBJECT;
    }
    std::span<const char* const> TargetPrimPaths() const noexcept {
        return (Valid() && raw_->target_prim_paths && raw_->target_prim_count > 0u)
                   ? std::span<const char* const>(raw_->target_prim_paths, raw_->target_prim_count)
                   : std::span<const char* const>{};
    }
    UiBuilder Ui() const noexcept { return UiBuilder(Valid() ? raw_->ui : nullptr); }

    /* ---- Multi-Edit Inspector Row Widgets ---- */

    bool FloatRow(const char* label, float& value,
                  const InspectorRowOptions& opts = {},
                  bool* outCommitted = nullptr) const noexcept {
        if (!Valid() || !raw_->inspector_float_row) return false;
        const ClayInspectorRowOptions abiOpts = opts.ToAbi();
        ClayBool committed = CLAY_FALSE;
        const bool changed = raw_->inspector_float_row(
            raw_->ctx, label, &value, &abiOpts,
            outCommitted ? &committed : nullptr) != CLAY_FALSE;
        if (outCommitted) *outCommitted = committed != CLAY_FALSE;
        return changed;
    }

    bool IntRow(const char* label, int32_t& value,
                const InspectorRowOptions& opts = {},
                bool* outCommitted = nullptr) const noexcept {
        if (!Valid() || !raw_->inspector_int_row) return false;
        const ClayInspectorRowOptions abiOpts = opts.ToAbi();
        ClayBool committed = CLAY_FALSE;
        const bool changed = raw_->inspector_int_row(
            raw_->ctx, label, &value, &abiOpts,
            outCommitted ? &committed : nullptr) != CLAY_FALSE;
        if (outCommitted) *outCommitted = committed != CLAY_FALSE;
        return changed;
    }

    bool BoolRow(const char* label, bool& value,
                 const InspectorRowOptions& opts = {}) const noexcept {
        if (!Valid() || !raw_->inspector_bool_row) return false;
        const ClayInspectorRowOptions abiOpts = opts.ToAbi();
        ClayBool v = value ? CLAY_TRUE : CLAY_FALSE;
        const bool changed = raw_->inspector_bool_row(
            raw_->ctx, label, &v, &abiOpts) != CLAY_FALSE;
        value = v != CLAY_FALSE;
        return changed;
    }

    bool Vec3Row(const char* label, Vec3& value,
                 const InspectorRowOptions& opts = {},
                 bool* outCommitted = nullptr) const noexcept {
        if (!Valid() || !raw_->inspector_vec3_row) return false;
        const ClayInspectorRowOptions abiOpts = opts.ToAbi();
        ClayVec3 v = value;
        ClayBool committed = CLAY_FALSE;
        const bool changed = raw_->inspector_vec3_row(
            raw_->ctx, label, &v, &abiOpts,
            outCommitted ? &committed : nullptr) != CLAY_FALSE;
        value = v;
        if (outCommitted) *outCommitted = committed != CLAY_FALSE;
        return changed;
    }

    bool ColorRow(const char* label, Color4& value,
                  bool includeAlpha = true,
                  const InspectorRowOptions& opts = {},
                  bool* outCommitted = nullptr) const noexcept {
        if (!Valid() || !raw_->inspector_color_row) return false;
        const ClayInspectorRowOptions abiOpts = opts.ToAbi();
        ClayColor4 c = value;
        ClayBool committed = CLAY_FALSE;
        const bool changed = raw_->inspector_color_row(
            raw_->ctx, label, &c, includeAlpha ? CLAY_TRUE : CLAY_FALSE,
            &abiOpts, outCommitted ? &committed : nullptr) != CLAY_FALSE;
        value = c;
        if (outCommitted) *outCommitted = committed != CLAY_FALSE;
        return changed;
    }

    bool EnumRow(const char* label, int32_t& index,
                 std::span<const char* const> items,
                 const InspectorRowOptions& opts = {}) const noexcept {
        if (!Valid() || !raw_->inspector_enum_row) return false;
        const ClayInspectorRowOptions abiOpts = opts.ToAbi();
        return raw_->inspector_enum_row(
                   raw_->ctx, label, &index, items.data(),
                   static_cast<uint32_t>(items.size()), &abiOpts) != CLAY_FALSE;
    }

    bool PrimRefRow(const char* label,
                    std::string& inOutPath,
                    const char* capabilityFilter = nullptr,
                    const InspectorRowOptions& opts = {}) const {
        if (!Valid() || !raw_->inspector_prim_ref_row) return false;
        const ClayInspectorRowOptions abiOpts = opts.ToAbi();
        StringByteWriter writer;
        if (raw_->inspector_prim_ref_row(
                raw_->ctx, label, inOutPath.c_str(), capabilityFilter,
                &abiOpts, writer.Raw()) != CLAY_FALSE) {
            inOutPath = writer.Take();
            return true;
        }
        return false;
    }

    /* ---- Structural, Action & Animatable Inspector Rows ---- */

    bool DrawPropertyRowButton(const char* label, const char* rowId,
                               const char* buttonLabel,
                               const char* tooltip = nullptr) const noexcept {
        return Valid() && raw_->draw_property_row_button &&
               raw_->draw_property_row_button(
                   raw_->ctx, label, rowId, buttonLabel, tooltip) != CLAY_FALSE;
    }

    void DrawPropertyRowText(const char* label, const char* rowId,
                             const char* text, const char* tooltip = nullptr,
                             bool disabled = false) const noexcept {
        if (Valid() && raw_->draw_property_row_text) {
            raw_->draw_property_row_text(
                raw_->ctx, label, rowId, text, tooltip,
                disabled ? CLAY_TRUE : CLAY_FALSE);
        }
    }

    void DrawSubsectionHeader(const char* title) const noexcept {
        if (Valid() && raw_->draw_property_subsection_header) {
            raw_->draw_property_subsection_header(raw_->ctx, title);
        }
    }

    bool DrawIndexedAnimatableFloat(const char* label, const char* rowId,
                                    const char* propertyId, int32_t componentIndex,
                                    const char* tooltip = nullptr) const noexcept {
        return Valid() && raw_->draw_indexed_animatable_float &&
               raw_->draw_indexed_animatable_float(
                   raw_->ctx, label, rowId, propertyId, componentIndex, tooltip) != CLAY_FALSE;
    }

    void DrawStatsBar(const char* id,
                      std::span<const ClayStatsBarItem> items,
                      int32_t maxColumns = 4) const noexcept {
        if (Valid() && raw_->draw_stats_bar && !items.empty()) {
            raw_->draw_stats_bar(
                raw_->ctx, id, items.data(),
                static_cast<uint32_t>(items.size()), maxColumns);
        }
    }

    void DrawPropertyMessageBox(const char* id, const char* message,
                                ClayStatusSeverity severity = CLAY_SEVERITY_INFO) const noexcept {
        if (Valid() && raw_->draw_property_message_box) {
            raw_->draw_property_message_box(
                raw_->ctx, id, message, static_cast<uint32_t>(severity));
        }
    }

    bool DrawAnimatableFloat(const char* label, const char* widgetId,
                             const char* propertyId, float& value,
                             float defaultVal, float minVal, float maxVal,
                             const char* tooltip = nullptr) const noexcept {
        return Valid() && raw_->draw_animatable_float &&
               raw_->draw_animatable_float(
                   raw_->ctx, label, widgetId, propertyId,
                   &value, defaultVal, minVal, maxVal, tooltip) != CLAY_FALSE;
    }

    bool ExecuteCommand(const char* commandId,
                        const char* argsJson = "{}",
                        std::string* outError = nullptr) const {
        if (!Valid() || !raw_->execute_command) {
            if (outError) *outError = "InspectorContext execute_command unavailable.";
            return false;
        }
        ErrorScope err;
        const ClayStatus st = raw_->execute_command(raw_->ctx, commandId, argsJson, err.Raw());
        if (st != CLAY_OK) {
            err.AssignTo(outError, "Command failed.");
            return false;
        }
        return true;
    }

    bool OpenEditor(const char* editorId,
                    const char* operation = "open",
                    const char* argsJson = "{}") const noexcept {
        return Valid() && raw_->open_editor &&
               raw_->open_editor(raw_->ctx, editorId, operation, argsJson) == CLAY_OK;
    }

private:
    const ClayInspectorContext* raw_ = nullptr;
};

class ActionModalHost {
public:
    ActionModalHost() noexcept = default;
    explicit ActionModalHost(const ClayActionModalHost* raw) noexcept : raw_(raw) {}

    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayActionModalHost);
    }

    void Close() const noexcept {
        if (Valid() && raw_->close) raw_->close(raw_->ctx);
    }
    bool ExecuteCommand(const char* commandId,
                        const char* argsJson = "{}",
                        std::string* outError = nullptr) const {
        if (!Valid() || !raw_->execute_command) {
            if (outError) *outError = "ActionModalHost execute_command unavailable.";
            return false;
        }
        ErrorScope err;
        const ClayStatus st = raw_->execute_command(raw_->ctx, commandId, argsJson, err.Raw());
        if (st != CLAY_OK) {
            err.AssignTo(outError, "Command failed.");
            return false;
        }
        return true;
    }
    bool BeginHistoryGroup(const char* label) const noexcept {
        return Valid() && raw_->begin_history_group &&
               raw_->begin_history_group(raw_->ctx, label) == CLAY_OK;
    }
    bool CloseHistoryGroup() const noexcept {
        return Valid() && raw_->close_history_group &&
               raw_->close_history_group(raw_->ctx) == CLAY_OK;
    }
    bool RollbackHistoryGroup() const noexcept {
        return Valid() && raw_->rollback_history_group &&
               raw_->rollback_history_group(raw_->ctx) == CLAY_OK;
    }
    void SetStatus(ClayStatusSeverity severity, const char* messageUtf8) const noexcept {
        if (Valid() && raw_->set_status) {
            raw_->set_status(raw_->ctx, static_cast<uint32_t>(severity), messageUtf8);
        }
    }
    void SetStatus(const char* messageUtf8,
                   ClayStatusSeverity severity = CLAY_SEVERITY_INFO) const noexcept {
        SetStatus(severity, messageUtf8);
    }

private:
    const ClayActionModalHost* raw_ = nullptr;
};

/* ---- Declarative UI Specs ---- */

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

struct SchemaViewSpec {
    std::string viewId;
    std::string schemaIdentifier;
    std::string displayName;
    ClaySchemaViewKind kind = CLAY_SCHEMA_VIEW_TYPED;
    int32_t order = 100;
    bool defaultOpen = true;
    std::string consumerTypeId;
    std::vector<std::string> coveredProperties;
    std::vector<std::string> primaryProperties;
    std::function<bool(std::string_view primary, std::span<const char* const> targets)> isAvailable;
    std::function<void(const InspectorContext&)> draw;
    std::function<void(const InspectorContext&)> drawAdvanced;
};

struct InspectorPanelSpec {
    std::string panelId;
    std::string sliceId;
    std::string displayName;
    int32_t order = 100;
    std::function<bool(const InspectorContext&)> draw;
};

struct ActionModalSpec {
    std::string modalId;
    std::string title;
    float preferredWidth = 0.0f;
    std::function<void(const ClayActionModalOpenInfo&)> onOpen;
    std::function<void(const UiBuilder&, const ActionModalHost&)> draw;
    std::function<void()> onClose;
    std::function<bool(const ClayActionModalOpenInfo&, ClayCommandIsolationSink&)> getIsolationRequirements;
};

struct UiActionParamSpec {
    std::string id;
    std::string label;
    ClayActionParamType type = CLAY_ACTION_PARAM_STRING;
    std::string defaultValueJson;
    std::string minValueJson;
    std::string maxValueJson;
    std::vector<std::string> enumOptions;
    std::vector<std::string> enumLabels;
    bool required = false;
    std::string section;
    std::string tooltip;
};

struct UiActionSpec {
    std::string id;
    std::string label;
    std::string category = "Extensions";
    std::string group;
    std::string description;
    int32_t order = 0;
    uint32_t surfaceMask = CLAY_ACTION_SURFACE_ALL;
    bool enabled = true;
    std::string disabledReason;
    ClayActionIntentKind intentKind = CLAY_ACTION_INTENT_COMMAND;
    ClayActionButtonStyle buttonStyle = CLAY_ACTION_BTN_NORMAL;
    std::string commandId;
    std::string toolId;
    std::string editorId;
    std::string editorOperation;
    std::string modalId;
    std::string optionsModalId;
    std::string argsJson;
    std::vector<UiActionParamSpec> parameters;
};

struct UiCreationActionSpec {
    UiActionSpec action;
    std::string resultField;
    std::string resultItemField;
};

struct UiActionProviderSpec {
    std::string providerId;
    int32_t order = 100;
    std::function<void(const ClayUiSelectionSnapshotView&, std::vector<UiActionSpec>&)> collect;
    std::function<void(const ClayUiCreationContextView&, std::vector<UiCreationActionSpec>&)> collectCreation;
    std::vector<std::string> preparedActionIds;
    std::function<bool(std::string_view actionId,
                       const ClayUiSelectionSnapshotView& snapshot,
                       std::string& outCommandsJson,
                       std::string& outError)> prepareCommands;
};

/**
 * Movable, destructor-safe RAII registry covering 100% of `ClayUiApi` ("clay.ui").
 */
class UiRegistry {
public:
    UiRegistry() noexcept = default;
    ~UiRegistry() { Clear(); }

    UiRegistry(const UiRegistry&) = delete;
    UiRegistry& operator=(const UiRegistry&) = delete;

    UiRegistry(UiRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          panels_(std::move(other.panels_)),
          menuItems_(std::move(other.menuItems_)),
          notifications_(std::move(other.notifications_)),
          schemaViews_(std::move(other.schemaViews_)),
          inspectorPanels_(std::move(other.inspectorPanels_)),
          modals_(std::move(other.modals_)),
          actionProviders_(std::move(other.actionProviders_)) {}

    UiRegistry& operator=(UiRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            panels_ = std::move(other.panels_);
            menuItems_ = std::move(other.menuItems_);
            notifications_ = std::move(other.notifications_);
            schemaViews_ = std::move(other.schemaViews_);
            inspectorPanels_ = std::move(other.inspectorPanels_);
            modals_ = std::move(other.modals_);
            actionProviders_ = std::move(other.actionProviders_);
        }
        return *this;
    }

    /* ---- Panels ---- */

    bool RegisterPanel(const HostContext& host, UiPanelSpec spec, std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_panel) return false;
        auto entry = std::make_unique<PanelEntry>();
        entry->spec = std::move(spec);
        ClayUiPanelDesc desc{};
        desc.struct_size = sizeof(ClayUiPanelDesc);
        desc.panel_id = entry->spec.panelId.c_str();
        desc.display_name = entry->spec.displayName.c_str();
        desc.window_menu_section = entry->spec.windowMenuSection.c_str();
        desc.menu_order = entry->spec.menuOrder;
        desc.dock_preference = static_cast<uint32_t>(entry->spec.dockPreference);
        desc.visible_by_default = entry->spec.visibleByDefault ? CLAY_TRUE : CLAY_FALSE;
        desc.user_data = entry.get();
        desc.draw = &DrawPanelTrampoline;
        ErrorScope err;
        if (api->register_panel(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_panel failed.");
            return false;
        }
        panels_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterPanel(std::string_view panelId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_panel || panelId.empty()) return false;
        const std::string idStr(panelId);
        const ClayStatus st = api_->unregister_panel(owner_, idStr.c_str());
        panels_.erase(
            std::remove_if(panels_.begin(), panels_.end(),
                           [&](const std::unique_ptr<PanelEntry>& e) {
                               return e && e->spec.panelId == idStr;
                           }),
            panels_.end());
        return st == CLAY_OK;
    }

    bool SetPanelVisible(const HostContext& host, const char* panelId, bool visible) const noexcept {
        const auto* api = host.QueryInterface<ClayUiApi>(CLAY_IFACE_UI, CLAY_ABI_VERSION);
        return api && api->set_panel_visible &&
               api->set_panel_visible(panelId, visible ? CLAY_TRUE : CLAY_FALSE) == CLAY_OK;
    }

    bool IsPanelVisible(const HostContext& host, const char* panelId) const noexcept {
        const auto* api = host.QueryInterface<ClayUiApi>(CLAY_IFACE_UI, CLAY_ABI_VERSION);
        if (!api || !api->is_panel_visible) return false;
        ClayBool visible = CLAY_FALSE;
        return api->is_panel_visible(panelId, &visible) == CLAY_OK && visible != CLAY_FALSE;
    }

    /* ---- Menus ---- */

    bool RegisterMenuItem(const HostContext& host, UiMenuItemSpec spec, std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_menu_item) return false;
        auto entry = std::make_unique<MenuEntry>();
        entry->spec = std::move(spec);
        ClayUiMenuItemDesc desc{};
        desc.struct_size = sizeof(ClayUiMenuItemDesc);
        desc.path = entry->spec.path.c_str();
        desc.display_label = entry->spec.displayLabel.empty() ? nullptr : entry->spec.displayLabel.c_str();
        desc.command_id = entry->spec.commandId.empty() ? nullptr : entry->spec.commandId.c_str();
        desc.section = entry->spec.section.empty() ? nullptr : entry->spec.section.c_str();
        desc.order = entry->spec.order;
        desc.separator_before = entry->spec.separatorBefore ? CLAY_TRUE : CLAY_FALSE;
        desc.user_data = entry.get();
        desc.on_click = entry->spec.onClick ? &MenuClickTrampoline : nullptr;
        desc.is_checked = entry->spec.isChecked ? &MenuCheckedTrampoline : nullptr;
        desc.is_enabled = entry->spec.isEnabled ? &MenuEnabledTrampoline : nullptr;
        ErrorScope err;
        if (api->register_menu_item(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_menu_item failed.");
            return false;
        }
        menuItems_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterMenuItem(std::string_view path) noexcept {
        if (!api_ || !owner_ || !api_->unregister_menu_item || path.empty()) return false;
        const std::string pathStr(path);
        const ClayStatus st = api_->unregister_menu_item(owner_, pathStr.c_str());
        menuItems_.erase(
            std::remove_if(menuItems_.begin(), menuItems_.end(),
                           [&](const std::unique_ptr<MenuEntry>& e) {
                               return e && e->spec.path == pathStr;
                           }),
            menuItems_.end());
        return st == CLAY_OK;
    }

    /* ---- Notifications ---- */

    bool PublishNotification(const HostContext& host,
                             const char* notificationId,
                             const char* title,
                             const char* message,
                             ClayStatusSeverity severity = CLAY_SEVERITY_INFO) {
        std::string ignored;
        const auto* api = QueryApi(host, ignored);
        if (!api || !api->publish_notification || !notificationId) return false;
        if (api->publish_notification(
                owner_, notificationId, title, message,
                static_cast<uint32_t>(severity)) != CLAY_OK) {
            return false;
        }
        const std::string idStr(notificationId);
        if (std::find(notifications_.begin(), notifications_.end(), idStr) == notifications_.end()) {
            notifications_.push_back(idStr);
        }
        return true;
    }

    bool DismissNotification(const HostContext& host, const char* notificationId) noexcept {
        const auto* api = host.QueryInterface<ClayUiApi>(CLAY_IFACE_UI, CLAY_ABI_VERSION);
        if (!api || !api->dismiss_notification || !notificationId) return false;
        const std::string idStr(notificationId);
        notifications_.erase(
            std::remove(notifications_.begin(), notifications_.end(), idStr),
            notifications_.end());
        return api->dismiss_notification(host.Owner(), notificationId) == CLAY_OK;
    }

    /* ---- Inspectors ---- */

    bool RegisterSchemaView(const HostContext& host, SchemaViewSpec spec, std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_schema_view) return false;
        auto entry = std::make_unique<SchemaViewEntry>();
        entry->spec = std::move(spec);
        std::vector<const char*> covPtrs, primPtrs;
        for (const auto& p : entry->spec.coveredProperties) covPtrs.push_back(p.c_str());
        for (const auto& p : entry->spec.primaryProperties) primPtrs.push_back(p.c_str());

        ClaySchemaViewDesc desc{};
        desc.struct_size = sizeof(ClaySchemaViewDesc);
        desc.view_id = entry->spec.viewId.c_str();
        desc.schema_identifier = entry->spec.schemaIdentifier.c_str();
        desc.display_name = entry->spec.displayName.c_str();
        desc.kind = static_cast<uint32_t>(entry->spec.kind);
        desc.order = entry->spec.order;
        desc.default_open = entry->spec.defaultOpen ? CLAY_TRUE : CLAY_FALSE;
        desc.consumer_type_id =
            entry->spec.consumerTypeId.empty() ? nullptr : entry->spec.consumerTypeId.c_str();
        desc.covered_properties = covPtrs.empty() ? nullptr : covPtrs.data();
        desc.covered_property_count = static_cast<uint32_t>(covPtrs.size());
        desc.primary_properties = primPtrs.empty() ? nullptr : primPtrs.data();
        desc.primary_property_count = static_cast<uint32_t>(primPtrs.size());
        desc.user_data = entry.get();
        desc.is_available = entry->spec.isAvailable ? &SchemaAvailableTrampoline : nullptr;
        desc.draw = entry->spec.draw ? &SchemaDrawTrampoline : nullptr;
        desc.draw_advanced = entry->spec.drawAdvanced ? &SchemaDrawAdvancedTrampoline : nullptr;

        ErrorScope err;
        if (api->register_schema_view(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_schema_view failed.");
            return false;
        }
        schemaViews_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterSchemaView(std::string_view viewId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_schema_view || viewId.empty()) return false;
        const std::string idStr(viewId);
        const ClayStatus st = api_->unregister_schema_view(owner_, idStr.c_str());
        schemaViews_.erase(
            std::remove_if(schemaViews_.begin(), schemaViews_.end(),
                           [&](const std::unique_ptr<SchemaViewEntry>& e) {
                               return e && e->spec.viewId == idStr;
                           }),
            schemaViews_.end());
        return st == CLAY_OK;
    }

    bool RegisterInspectorPanel(const HostContext& host, InspectorPanelSpec spec, std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_inspector_panel) return false;
        auto entry = std::make_unique<InspectorPanelEntry>();
        entry->spec = std::move(spec);
        ClayInspectorPanelDesc desc{};
        desc.struct_size = sizeof(ClayInspectorPanelDesc);
        desc.panel_id = entry->spec.panelId.c_str();
        desc.slice_id = entry->spec.sliceId.c_str();
        desc.display_name = entry->spec.displayName.c_str();
        desc.order = entry->spec.order;
        desc.user_data = entry.get();
        desc.draw = &InspectorPanelDrawTrampoline;
        ErrorScope err;
        if (api->register_inspector_panel(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_inspector_panel failed.");
            return false;
        }
        inspectorPanels_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterInspectorPanel(std::string_view panelId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_inspector_panel || panelId.empty()) return false;
        const std::string idStr(panelId);
        const ClayStatus st = api_->unregister_inspector_panel(owner_, idStr.c_str());
        inspectorPanels_.erase(
            std::remove_if(inspectorPanels_.begin(), inspectorPanels_.end(),
                           [&](const std::unique_ptr<InspectorPanelEntry>& e) {
                               return e && e->spec.panelId == idStr;
                           }),
            inspectorPanels_.end());
        return st == CLAY_OK;
    }

    /* ---- Modals ---- */

    bool RegisterActionModal(const HostContext& host, ActionModalSpec spec, std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_action_modal) return false;
        auto entry = std::make_unique<ModalEntry>();
        entry->spec = std::move(spec);
        ClayActionModalDesc desc{};
        desc.struct_size = sizeof(ClayActionModalDesc);
        desc.modal_id = entry->spec.modalId.c_str();
        desc.title = entry->spec.title.c_str();
        desc.preferred_width = entry->spec.preferredWidth;
        desc.user_data = entry.get();
        desc.on_open = entry->spec.onOpen ? &ModalOpenTrampoline : nullptr;
        desc.draw = &ModalDrawTrampoline;
        desc.on_close = entry->spec.onClose ? &ModalCloseTrampoline : nullptr;
        desc.get_isolation_requirements =
            entry->spec.getIsolationRequirements ? &ModalIsolationTrampoline : nullptr;
        ErrorScope err;
        if (api->register_action_modal(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_action_modal failed.");
            return false;
        }
        modals_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterActionModal(std::string_view modalId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_action_modal || modalId.empty()) return false;
        const std::string idStr(modalId);
        const ClayStatus st = api_->unregister_action_modal(owner_, idStr.c_str());
        modals_.erase(
            std::remove_if(modals_.begin(), modals_.end(),
                           [&](const std::unique_ptr<ModalEntry>& e) {
                               return e && e->spec.modalId == idStr;
                           }),
            modals_.end());
        return st == CLAY_OK;
    }

    bool OpenActionModal(const HostContext& host,
                         const char* modalId,
                         const char* argsJson = "{}") const noexcept {
        const auto* api = host.QueryInterface<ClayUiApi>(CLAY_IFACE_UI, CLAY_ABI_VERSION);
        return api && api->open_action_modal &&
               api->open_action_modal(modalId, argsJson) == CLAY_OK;
    }

    bool CloseActionModal(const HostContext& host, const char* modalId) const noexcept {
        const auto* api = host.QueryInterface<ClayUiApi>(CLAY_IFACE_UI, CLAY_ABI_VERSION);
        return api && api->close_action_modal &&
               api->close_action_modal(modalId) == CLAY_OK;
    }

    /* ---- Actions ---- */

    bool RegisterActionProvider(const HostContext& host,
                                UiActionProviderSpec spec,
                                std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_action_provider) return false;
        auto entry = std::make_unique<ActionProviderEntry>();
        entry->spec = std::move(spec);
        std::vector<const char*> preparedPtrs;
        preparedPtrs.reserve(entry->spec.preparedActionIds.size());
        for (const auto& aid : entry->spec.preparedActionIds) {
            if (!aid.empty()) preparedPtrs.push_back(aid.c_str());
        }
        ClayUiActionProviderDesc desc{};
        desc.struct_size = sizeof(ClayUiActionProviderDesc);
        desc.provider_id = entry->spec.providerId.c_str();
        desc.order = entry->spec.order;
        desc.user_data = entry.get();
        desc.collect = entry->spec.collect ? &CollectActionsTrampoline : nullptr;
        desc.collect_creation = entry->spec.collectCreation ? &CollectCreationTrampoline : nullptr;
        desc.prepare_commands = entry->spec.prepareCommands ? &PrepareCommandsTrampoline : nullptr;
        desc.prepared_action_ids = preparedPtrs.empty() ? nullptr : preparedPtrs.data();
        desc.prepared_action_count = static_cast<uint32_t>(preparedPtrs.size());

        ErrorScope err;
        if (api->register_action_provider(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_action_provider failed.");
            return false;
        }
        actionProviders_.push_back(std::move(entry));
        return true;
    }

    bool UnregisterActionProvider(std::string_view providerId) noexcept {
        if (!api_ || !owner_ || !api_->unregister_action_provider || providerId.empty()) return false;
        const std::string idStr(providerId);
        const ClayStatus st = api_->unregister_action_provider(owner_, idStr.c_str());
        actionProviders_.erase(
            std::remove_if(actionProviders_.begin(), actionProviders_.end(),
                           [&](const std::unique_ptr<ActionProviderEntry>& e) {
                               return e && e->spec.providerId == idStr;
                           }),
            actionProviders_.end());
        return st == CLAY_OK;
    }

    /* ---- Native File Dialog ---- */

    ClayStatus ShowFileDialog(const HostContext& host,
                              const ClayFileDialogRequest& req,
                              std::string& outPath) const {
        outPath.clear();
        const auto* api = host.QueryInterface<ClayUiApi>(CLAY_IFACE_UI, CLAY_ABI_VERSION);
        if (!api || !api->show_file_dialog) return CLAY_ERR_UNSUPPORTED;
        ClayFileDialogRequest copy = req;
        if (copy.struct_size == 0u) copy.struct_size = sizeof(ClayFileDialogRequest);
        StringByteWriter writer(outPath);
        return api->show_file_dialog(&copy, writer.Raw());
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_action_modal) {
                for (const auto& m : modals_) {
                    (void)api_->unregister_action_modal(owner_, m->spec.modalId.c_str());
                }
            }
            if (api_->unregister_action_provider) {
                for (const auto& a : actionProviders_) {
                    (void)api_->unregister_action_provider(owner_, a->spec.providerId.c_str());
                }
            }
            if (api_->unregister_menu_item) {
                for (const auto& m : menuItems_) {
                    (void)api_->unregister_menu_item(owner_, m->spec.path.c_str());
                }
            }
            if (api_->dismiss_notification) {
                for (const auto& n : notifications_) {
                    (void)api_->dismiss_notification(owner_, n.c_str());
                }
            }
            if (api_->unregister_panel) {
                for (const auto& p : panels_) {
                    (void)api_->unregister_panel(owner_, p->spec.panelId.c_str());
                }
            }
            if (api_->unregister_inspector_panel) {
                for (const auto& ip : inspectorPanels_) {
                    (void)api_->unregister_inspector_panel(owner_, ip->spec.panelId.c_str());
                }
            }
            if (api_->unregister_schema_view) {
                for (const auto& sv : schemaViews_) {
                    (void)api_->unregister_schema_view(owner_, sv->spec.viewId.c_str());
                }
            }
        }
        modals_.clear();
        actionProviders_.clear();
        menuItems_.clear();
        notifications_.clear();
        panels_.clear();
        inspectorPanels_.clear();
        schemaViews_.clear();
    }

private:
    struct PanelEntry { UiPanelSpec spec; };
    struct MenuEntry { UiMenuItemSpec spec; };
    struct SchemaViewEntry { SchemaViewSpec spec; };
    struct InspectorPanelEntry { InspectorPanelSpec spec; };
    struct ModalEntry { ActionModalSpec spec; };
    struct ActionProviderEntry { UiActionProviderSpec spec; };

    const ClayUiApi* QueryApi(const HostContext& host, std::string& error) {
        const auto* api = host.QueryInterface<ClayUiApi>(CLAY_IFACE_UI, CLAY_ABI_VERSION);
        if (!api || api->struct_size < sizeof(ClayUiApi)) {
            error = "Host does not provide clay.ui.";
            return nullptr;
        }
        api_ = api;
        owner_ = host.Owner();
        return api_;
    }

    static void CLAY_EXT_CALL DrawPanelTrampoline(void* ud, const ClayUiBuilder* ui) {
        auto* e = static_cast<PanelEntry*>(ud);
        if (e && e->spec.draw) { try { e->spec.draw(UiBuilder(ui)); } catch (...) {} }
    }
    static void CLAY_EXT_CALL MenuClickTrampoline(void* ud) {
        auto* e = static_cast<MenuEntry*>(ud);
        if (e && e->spec.onClick) { try { e->spec.onClick(); } catch (...) {} }
    }
    static ClayBool CLAY_EXT_CALL MenuCheckedTrampoline(void* ud) {
        auto* e = static_cast<MenuEntry*>(ud);
        if (!e || !e->spec.isChecked) return CLAY_FALSE;
        try { return e->spec.isChecked() ? CLAY_TRUE : CLAY_FALSE; } catch (...) { return CLAY_FALSE; }
    }
    static ClayBool CLAY_EXT_CALL MenuEnabledTrampoline(void* ud) {
        auto* e = static_cast<MenuEntry*>(ud);
        if (!e || !e->spec.isEnabled) return CLAY_TRUE;
        try { return e->spec.isEnabled() ? CLAY_TRUE : CLAY_FALSE; } catch (...) { return CLAY_FALSE; }
    }
    static ClayBool CLAY_EXT_CALL SchemaAvailableTrampoline(
        void* ud, const char* prim, const char* const* targets, uint32_t n) {
        auto* e = static_cast<SchemaViewEntry*>(ud);
        if (!e || !e->spec.isAvailable) return CLAY_TRUE;
        try {
            return e->spec.isAvailable(
                       prim ? prim : "",
                       std::span<const char* const>(targets, n))
                       ? CLAY_TRUE
                       : CLAY_FALSE;
        } catch (...) {
            return CLAY_FALSE;
        }
    }
    static void CLAY_EXT_CALL SchemaDrawTrampoline(void* ud, const ClayInspectorContext* ctx) {
        auto* e = static_cast<SchemaViewEntry*>(ud);
        if (e && e->spec.draw) { try { e->spec.draw(InspectorContext(ctx)); } catch (...) {} }
    }
    static void CLAY_EXT_CALL SchemaDrawAdvancedTrampoline(void* ud, const ClayInspectorContext* ctx) {
        auto* e = static_cast<SchemaViewEntry*>(ud);
        if (e && e->spec.drawAdvanced) { try { e->spec.drawAdvanced(InspectorContext(ctx)); } catch (...) {} }
    }
    static ClayBool CLAY_EXT_CALL InspectorPanelDrawTrampoline(void* ud, const ClayInspectorContext* ctx) {
        auto* e = static_cast<InspectorPanelEntry*>(ud);
        if (!e || !e->spec.draw) return CLAY_FALSE;
        try { return e->spec.draw(InspectorContext(ctx)) ? CLAY_TRUE : CLAY_FALSE; } catch (...) { return CLAY_FALSE; }
    }
    static void CLAY_EXT_CALL ModalOpenTrampoline(void* ud, const ClayActionModalOpenInfo* info) {
        auto* e = static_cast<ModalEntry*>(ud);
        if (e && e->spec.onOpen && info) { try { e->spec.onOpen(*info); } catch (...) {} }
    }
    static void CLAY_EXT_CALL ModalDrawTrampoline(void* ud, const ClayUiBuilder* ui, const ClayActionModalHost* host) {
        auto* e = static_cast<ModalEntry*>(ud);
        if (e && e->spec.draw) { try { e->spec.draw(UiBuilder(ui), ActionModalHost(host)); } catch (...) {} }
    }
    static void CLAY_EXT_CALL ModalCloseTrampoline(void* ud) {
        auto* e = static_cast<ModalEntry*>(ud);
        if (e && e->spec.onClose) { try { e->spec.onClose(); } catch (...) {} }
    }
    static ClayStatus CLAY_EXT_CALL ModalIsolationTrampoline(
        void* ud, const ClayActionModalOpenInfo* info, ClayCommandIsolationSink* sink) {
        auto* e = static_cast<ModalEntry*>(ud);
        if (!e || !e->spec.getIsolationRequirements || !info || !sink) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            return e->spec.getIsolationRequirements(*info, *sink) ? CLAY_OK : CLAY_ERR_UNKNOWN;
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }

    static void PopulateActionItem(const UiActionSpec& src,
                                   ClayUiActionItem& dst,
                                   std::vector<ClayActionParameterDesc>& paramBuf,
                                   std::vector<std::vector<const char*>>& enumOptBufs,
                                   std::vector<std::vector<const char*>>& enumLblBufs) {
        paramBuf.clear();
        enumOptBufs.clear();
        enumLblBufs.clear();
        paramBuf.reserve(src.parameters.size());
        enumOptBufs.resize(src.parameters.size());
        enumLblBufs.resize(src.parameters.size());
        for (size_t i = 0u; i < src.parameters.size(); ++i) {
            const auto& p = src.parameters[i];
            for (const auto& o : p.enumOptions) enumOptBufs[i].push_back(o.c_str());
            for (const auto& l : p.enumLabels) enumLblBufs[i].push_back(l.c_str());
            ClayActionParameterDesc cp{};
            cp.struct_size = sizeof(ClayActionParameterDesc);
            cp.id = p.id.c_str();
            cp.label = p.label.c_str();
            cp.type = static_cast<uint32_t>(p.type);
            cp.default_value_json = p.defaultValueJson.empty() ? nullptr : p.defaultValueJson.c_str();
            cp.min_value_json = p.minValueJson.empty() ? nullptr : p.minValueJson.c_str();
            cp.max_value_json = p.maxValueJson.empty() ? nullptr : p.maxValueJson.c_str();
            cp.enum_options = enumOptBufs[i].empty() ? nullptr : enumOptBufs[i].data();
            cp.enum_labels = enumLblBufs[i].empty() ? nullptr : enumLblBufs[i].data();
            cp.enum_count = static_cast<uint32_t>(enumOptBufs[i].size());
            cp.required = p.required ? CLAY_TRUE : CLAY_FALSE;
            cp.section = p.section.empty() ? nullptr : p.section.c_str();
            cp.tooltip = p.tooltip.empty() ? nullptr : p.tooltip.c_str();
            paramBuf.push_back(cp);
        }
        dst = {};
        dst.struct_size = sizeof(ClayUiActionItem);
        dst.id = src.id.c_str();
        dst.label = src.label.c_str();
        dst.category = src.category.c_str();
        dst.group = src.group.empty() ? nullptr : src.group.c_str();
        dst.description = src.description.empty() ? nullptr : src.description.c_str();
        dst.order = src.order;
        dst.surface_mask = src.surfaceMask;
        dst.enabled = src.enabled ? CLAY_TRUE : CLAY_FALSE;
        dst.disabled_reason = src.disabledReason.empty() ? nullptr : src.disabledReason.c_str();
        dst.intent_kind = static_cast<uint32_t>(src.intentKind);
        dst.button_style = static_cast<uint32_t>(src.buttonStyle);
        dst.command_id = src.commandId.empty() ? nullptr : src.commandId.c_str();
        dst.tool_id = src.toolId.empty() ? nullptr : src.toolId.c_str();
        dst.editor_id = src.editorId.empty() ? nullptr : src.editorId.c_str();
        dst.editor_operation = src.editorOperation.empty() ? nullptr : src.editorOperation.c_str();
        dst.modal_id = src.modalId.empty() ? nullptr : src.modalId.c_str();
        dst.options_modal_id = src.optionsModalId.empty() ? nullptr : src.optionsModalId.c_str();
        dst.args_json = src.argsJson.empty() ? nullptr : src.argsJson.c_str();
        dst.parameters = paramBuf.empty() ? nullptr : paramBuf.data();
        dst.parameter_count = static_cast<uint32_t>(paramBuf.size());
    }

    static void CLAY_EXT_CALL CollectActionsTrampoline(
        void* ud,
        const ClayUiSelectionSnapshotView* snap,
        void* sinkCtx,
        void (CLAY_EXT_CALL *emit)(void*, const ClayUiActionItem*)) {
        auto* e = static_cast<ActionProviderEntry*>(ud);
        if (!e || !e->spec.collect || !snap || !emit) return;
        try {
            std::vector<UiActionSpec> items;
            e->spec.collect(*snap, items);
            std::vector<ClayActionParameterDesc> paramBuf;
            std::vector<std::vector<const char*>> enumOptBufs, enumLblBufs;
            for (const auto& item : items) {
                ClayUiActionItem c{};
                PopulateActionItem(item, c, paramBuf, enumOptBufs, enumLblBufs);
                emit(sinkCtx, &c);
            }
        } catch (...) {}
    }

    static void CLAY_EXT_CALL CollectCreationTrampoline(
        void* ud,
        const ClayUiCreationContextView* ctx,
        void* sinkCtx,
        void (CLAY_EXT_CALL *emit)(void*, const ClayUiCreationActionItem*)) {
        auto* e = static_cast<ActionProviderEntry*>(ud);
        if (!e || !e->spec.collectCreation || !ctx || !emit) return;
        try {
            std::vector<UiCreationActionSpec> items;
            e->spec.collectCreation(*ctx, items);
            std::vector<ClayActionParameterDesc> paramBuf;
            std::vector<std::vector<const char*>> enumOptBufs, enumLblBufs;
            for (const auto& item : items) {
                ClayUiCreationActionItem c{};
                c.struct_size = sizeof(ClayUiCreationActionItem);
                PopulateActionItem(item.action, c.action, paramBuf, enumOptBufs, enumLblBufs);
                c.result_field = item.resultField.empty() ? nullptr : item.resultField.c_str();
                c.result_item_field = item.resultItemField.empty() ? nullptr : item.resultItemField.c_str();
                emit(sinkCtx, &c);
            }
        } catch (...) {}
    }

    static ClayStatus CLAY_EXT_CALL PrepareCommandsTrampoline(
        void* ud,
        const char* actionId,
        const ClayUiSelectionSnapshotView* snap,
        ClayByteWriter* outCommandsJson,
        ClayErrorBuffer* outError) {
        auto* e = static_cast<ActionProviderEntry*>(ud);
        if (!e || !e->spec.prepareCommands || !actionId || !snap || !outCommandsJson) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            std::string commandsJson;
            std::string err;
            if (!e->spec.prepareCommands(actionId, *snap, commandsJson, err)) {
                clay_write_error(
                    outError, err.empty() ? "Action command preparation failed." : err.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            return clay_write_str(
                outCommandsJson, commandsJson.data(), static_cast<uint64_t>(commandsJson.size()));
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in action command preparation.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    const ClayUiApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<PanelEntry>> panels_;
    std::vector<std::unique_ptr<MenuEntry>> menuItems_;
    std::vector<std::string> notifications_;
    std::vector<std::unique_ptr<SchemaViewEntry>> schemaViews_;
    std::vector<std::unique_ptr<InspectorPanelEntry>> inspectorPanels_;
    std::vector<std::unique_ptr<ModalEntry>> modals_;
    std::vector<std::unique_ptr<ActionProviderEntry>> actionProviders_;
};

} // namespace clay::ext
