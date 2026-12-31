/**
 * @file clay_ext/selection.hpp
 * @brief Canonical C++20 RAII client and snapshot guard over clay_abi/clay_selection.h
 *        ("clay.selection", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_selection.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct ActiveSelectionElement {
    ClaySelectionMode mode = CLAY_SELECT_OBJECT;
    uint32_t elementId = CLAY_INVALID_INDEX;
    std::string primPath;
    bool valid = false;
};

struct SelectionPickHit {
    bool hit = false;
    bool hasNormal = false;
    ClaySelectionMode kind = CLAY_SELECT_OBJECT;
    uint32_t elementId = CLAY_INVALID_INDEX;
    float distance = 0.0f;
    Vec3 point{};
    Vec3 normal{};
    std::string primPath;
    std::string subId;
};

struct SoftSelectionWeight {
    uint32_t vertexId = CLAY_INVALID_INDEX;
    float weight = 0.0f;
};

/**
 * Movable RAII guard owning a host selection snapshot token.
 * Automatically releases the token on destruction unless moved or released.
 */
class SelectionSnapshot {
public:
    SelectionSnapshot() noexcept = default;
    SelectionSnapshot(const ClaySelectionApi* api,
                      ClaySelectionSnapshotHandle handle) noexcept
        : api_(api), handle_(handle) {}

    ~SelectionSnapshot() { Reset(); }

    SelectionSnapshot(const SelectionSnapshot&) = delete;
    SelectionSnapshot& operator=(const SelectionSnapshot&) = delete;

    SelectionSnapshot(SelectionSnapshot&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    SelectionSnapshot& operator=(SelectionSnapshot&& other) noexcept {
        if (this != &other) {
            Reset();
            api_ = std::exchange(other.api_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept { return api_ != nullptr && handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClaySelectionSnapshotHandle Handle() const noexcept { return handle_; }

    bool Restore(ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->restore_snapshot &&
               api_->restore_snapshot(ctx, handle_) == CLAY_OK;
    }

    bool Commit(const char* actionName, ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->commit_selection_change &&
               api_->commit_selection_change(ctx, handle_, actionName) == CLAY_OK;
    }

    ClaySelectionSnapshotHandle Release() noexcept {
        api_ = nullptr;
        return std::exchange(handle_, CLAY_INVALID_HANDLE);
    }

    void Reset() noexcept {
        if (api_ && handle_ != CLAY_INVALID_HANDLE && api_->release_snapshot) {
            api_->release_snapshot(handle_);
        }
        api_ = nullptr;
        handle_ = CLAY_INVALID_HANDLE;
    }

private:
    const ClaySelectionApi* api_ = nullptr;
    ClaySelectionSnapshotHandle handle_ = CLAY_INVALID_HANDLE;
};

/**
 * Canonical C++20 client over `ClaySelectionApi` ("clay.selection").
 */
class Selection {
public:
    Selection() noexcept = default;

    explicit Selection(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClaySelectionApi>(
              CLAY_IFACE_SELECTION, CLAY_ABI_VERSION)) {}

    bool Valid() const noexcept {
        return api_ != nullptr && api_->struct_size >= sizeof(ClaySelectionApi);
    }
    explicit operator bool() const noexcept { return Valid(); }
    const ClaySelectionApi* Raw() const noexcept { return api_; }

    /* ---- Mode & Domain Counts ---- */

    ClaySelectionMode Mode(ClayCommandContext* ctx = nullptr) const noexcept {
        uint32_t m = CLAY_SELECT_OBJECT;
        if (Valid() && api_->get_mode) {
            (void)api_->get_mode(ctx, &m);
        }
        return static_cast<ClaySelectionMode>(m);
    }

    bool SetMode(ClaySelectionMode mode,
                 const char* targetPrimPath = nullptr,
                 ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->set_mode &&
               api_->set_mode(ctx, static_cast<uint32_t>(mode), targetPrimPath) == CLAY_OK;
    }

    bool GetCounts(ClaySelectionCounts& outCounts,
                   const char* primPath = nullptr,
                   ClayCommandContext* ctx = nullptr) const noexcept {
        outCounts = {};
        outCounts.struct_size = sizeof(ClaySelectionCounts);
        return Valid() && api_->get_selection_counts &&
               api_->get_selection_counts(ctx, primPath, &outCounts) == CLAY_OK;
    }

    /* ---- Object Selection & Active Object ---- */

    std::vector<std::string> SelectedObjects(ClayCommandContext* ctx = nullptr) const {
        std::vector<std::string> out;
        if (!Valid() || !api_->get_selected_objects) {
            return out;
        }
        auto visitor = [](void* ud, const char* const* items, uint64_t n) -> ClayStatus {
            auto* dst = static_cast<std::vector<std::string>*>(ud);
            dst->reserve(static_cast<size_t>(n));
            for (uint64_t i = 0u; i < n; ++i) {
                dst->emplace_back(items[i] ? items[i] : "");
            }
            return CLAY_OK;
        };
        (void)api_->get_selected_objects(ctx, &out, +visitor);
        return out;
    }

    bool SetSelectedObjects(std::span<const char* const> paths,
                            ClaySelectionOp op = CLAY_SEL_OP_REPLACE,
                            const char* activePath = nullptr,
                            ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->set_selected_objects &&
               api_->set_selected_objects(
                   ctx, paths.data(), static_cast<uint64_t>(paths.size()),
                   static_cast<uint32_t>(op), activePath) == CLAY_OK;
    }

    std::string ActiveObject(ClayCommandContext* ctx = nullptr) const {
        if (!Valid() || !api_->get_active_object) {
            return {};
        }
        StringByteWriter writer;
        if (api_->get_active_object(ctx, writer.Raw()) != CLAY_OK) {
            return {};
        }
        return writer.Take();
    }

    bool SetActiveObject(const char* primPath,
                         ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->set_active_object &&
               api_->set_active_object(ctx, primPath) == CLAY_OK;
    }

    /* ---- Component, Strand, CV & 2D Selection ---- */

    std::vector<uint32_t> SelectedComponents(ClaySelectionMode kind,
                                             const char* primPath = nullptr,
                                             ClayCommandContext* ctx = nullptr) const {
        std::vector<uint32_t> out;
        if (!Valid() || !api_->get_selected_components) {
            return out;
        }
        (void)api_->get_selected_components(
            ctx, primPath, static_cast<uint32_t>(kind), &out, &CopyIds);
        return out;
    }

    bool SetSelectedComponents(ClaySelectionMode kind,
                               std::span<const uint32_t> ids,
                               ClaySelectionOp op = CLAY_SEL_OP_REPLACE,
                               const char* primPath = nullptr,
                               ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->set_selected_components &&
               api_->set_selected_components(
                   ctx, primPath, static_cast<uint32_t>(kind),
                   ids.data(), static_cast<uint64_t>(ids.size()),
                   static_cast<uint32_t>(op)) == CLAY_OK;
    }

    bool ConvertSelection(ClaySelectionMode targetKind,
                          ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->convert_selection &&
               api_->convert_selection(ctx, static_cast<uint32_t>(targetKind)) == CLAY_OK;
    }

    /* ---- Active Element & Click-Selection Order ---- */

    ActiveSelectionElement ActiveElement(ClayCommandContext* ctx = nullptr) const {
        ActiveSelectionElement out;
        if (!Valid() || !api_->get_active_element) {
            return out;
        }
        ClaySelectionElementRef ref{};
        ref.struct_size = sizeof(ClaySelectionElementRef);
        StringByteWriter pathWriter;
        if (api_->get_active_element(ctx, &ref, pathWriter.Raw()) != CLAY_OK) {
            return out;
        }
        out.mode = static_cast<ClaySelectionMode>(ref.mode);
        out.elementId = ref.element_id;
        out.primPath = pathWriter.Take();
        out.valid = ref.valid != CLAY_FALSE;
        return out;
    }

    bool SetActiveElement(ClaySelectionMode mode,
                          uint32_t elementId,
                          const char* primPath = nullptr,
                          ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->set_active_element &&
               api_->set_active_element(
                   ctx, primPath, static_cast<uint32_t>(mode), elementId) == CLAY_OK;
    }

    std::vector<uint32_t> OrderedSelection(ClaySelectionMode kind,
                                           const char* primPath = nullptr,
                                           ClayCommandContext* ctx = nullptr) const {
        std::vector<uint32_t> out;
        if (!Valid() || !api_->get_ordered_selection) {
            return out;
        }
        (void)api_->get_ordered_selection(
            ctx, primPath, static_cast<uint32_t>(kind), &out, &CopyIds);
        return out;
    }

    /* ---- Soft Selection Weights ---- */

    std::vector<SoftSelectionWeight> SoftSelectionWeights(
        const char* primPath = nullptr,
        ClayCommandContext* ctx = nullptr) const {
        std::vector<SoftSelectionWeight> out;
        if (!Valid() || !api_->get_soft_selection_weights) {
            return out;
        }
        auto visitor = [](void* ud,
                          const uint32_t* ids,
                          const float* weights,
                          uint64_t n) -> ClayStatus {
            auto* dst = static_cast<std::vector<SoftSelectionWeight>*>(ud);
            if (ids && weights && n > 0u) {
                dst->reserve(static_cast<size_t>(n));
                for (uint64_t i = 0u; i < n; ++i) {
                    dst->push_back(SoftSelectionWeight{ids[i], weights[i]});
                }
            }
            return CLAY_OK;
        };
        (void)api_->get_soft_selection_weights(ctx, primPath, &out, +visitor);
        return out;
    }

    bool SetSoftSelectionWeights(std::span<const uint32_t> vertexIds,
                                 std::span<const float> weights,
                                 const char* primPath = nullptr,
                                 ClayCommandContext* ctx = nullptr) const noexcept {
        if (!Valid() || !api_->set_soft_selection_weights ||
            vertexIds.size() != weights.size()) {
            return false;
        }
        return api_->set_soft_selection_weights(
                   ctx, primPath, vertexIds.data(), weights.data(),
                   static_cast<uint64_t>(vertexIds.size())) == CLAY_OK;
    }

    /* ---- Hover & Live Selection Preview ---- */

    bool SetHoverComponent(ClaySelectionMode kind,
                           uint32_t elementId,
                           const char* primPath = nullptr,
                           ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->set_hover_component &&
               api_->set_hover_component(
                   ctx, primPath, static_cast<uint32_t>(kind), elementId) == CLAY_OK;
    }

    bool ClearHover(ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->clear_hover && api_->clear_hover(ctx) == CLAY_OK;
    }

    bool SetSelectionPreview(ClaySelectionMode kind,
                             std::span<const uint32_t> ids,
                             const char* primPath = nullptr,
                             ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->set_selection_preview &&
               api_->set_selection_preview(
                   ctx, primPath, static_cast<uint32_t>(kind),
                   ids.data(), static_cast<uint64_t>(ids.size())) == CLAY_OK;
    }

    bool ClearSelectionPreview(ClayCommandContext* ctx = nullptr) const noexcept {
        return Valid() && api_->clear_selection_preview &&
               api_->clear_selection_preview(ctx) == CLAY_OK;
    }

    /* ---- Viewport Picking Queries ---- */

    bool PickPoint(const ClayViewportCamera& camera,
                   float screenX,
                   float screenY,
                   uint32_t mask,
                   SelectionPickHit& outHit,
                   bool respectBackface = true,
                   ClayCommandContext* ctx = nullptr) const {
        outHit = {};
        if (!Valid() || !api_->pick_point) {
            return false;
        }
        ClaySelectionPickHit raw{};
        raw.struct_size = sizeof(ClaySelectionPickHit);
        StringByteWriter primWriter;
        StringByteWriter subWriter;
        const ClayStatus st = api_->pick_point(
            ctx, &camera, screenX, screenY, mask,
            respectBackface ? CLAY_TRUE : CLAY_FALSE,
            &raw, primWriter.Raw(), subWriter.Raw());
        if (st != CLAY_OK || raw.hit == CLAY_FALSE) {
            return false;
        }
        outHit.hit = true;
        outHit.hasNormal = raw.has_normal != CLAY_FALSE;
        outHit.kind = static_cast<ClaySelectionMode>(raw.kind);
        outHit.elementId = raw.element_id;
        outHit.distance = raw.distance;
        outHit.point = raw.point;
        outHit.normal = raw.normal;
        outHit.primPath = primWriter.Take();
        outHit.subId = subWriter.Take();
        return true;
    }

    bool PickPointEx(const ClayViewportCamera& camera,
                     float screenX,
                     float screenY,
                     uint32_t mask,
                     SelectionPickHit& outHit,
                     bool respectBackface = true,
                     bool cullBackfaces = false,
                     ClayCommandContext* ctx = nullptr) const {
        if (!Valid()) {
            outHit = {};
            return false;
        }
        if (api_->struct_size >= offsetof(ClaySelectionApi, pick_point_ex) +
                                     sizeof(api_->pick_point_ex) &&
            api_->pick_point_ex) {
            outHit = {};
            ClaySelectionPickHit raw{};
            raw.struct_size = sizeof(ClaySelectionPickHit);
            StringByteWriter primWriter;
            StringByteWriter subWriter;
            const ClayStatus st = api_->pick_point_ex(
                ctx, &camera, screenX, screenY, mask,
                respectBackface ? CLAY_TRUE : CLAY_FALSE,
                cullBackfaces ? CLAY_TRUE : CLAY_FALSE,
                &raw, primWriter.Raw(), subWriter.Raw());
            if (st != CLAY_OK || raw.hit == CLAY_FALSE) {
                return false;
            }
            outHit.hit = true;
            outHit.hasNormal = raw.has_normal != CLAY_FALSE;
            outHit.kind = static_cast<ClaySelectionMode>(raw.kind);
            outHit.elementId = raw.element_id;
            outHit.distance = raw.distance;
            outHit.point = raw.point;
            outHit.normal = raw.normal;
            outHit.primPath = primWriter.Take();
            outHit.subId = subWriter.Take();
            return true;
        }
        return PickPoint(camera, screenX, screenY, mask, outHit, respectBackface, ctx);
    }

    std::vector<SelectionPickHit> PickMarquee(
        const ClayViewportCamera& camera,
        Vec2 rectMin,
        Vec2 rectMax,
        uint32_t mask,
        ClayPickOcclusionMode occlusion = CLAY_PICK_OCCLUSION_FRONT_ONLY,
        ClayCommandContext* ctx = nullptr) const {
        std::vector<SelectionPickHit> hits;
        if (!Valid() || !api_->pick_marquee) {
            return hits;
        }
        (void)api_->pick_marquee(
            ctx, &camera, rectMin, rectMax, mask,
            static_cast<uint32_t>(occlusion), &hits, &CopyHits);
        return hits;
    }

    std::vector<SelectionPickHit> PickLasso(
        const ClayViewportCamera& camera,
        std::span<const ClayVec2> polygonPts2d,
        uint32_t mask,
        ClayPickOcclusionMode occlusion = CLAY_PICK_OCCLUSION_FRONT_ONLY,
        ClayCommandContext* ctx = nullptr) const {
        std::vector<SelectionPickHit> hits;
        if (!Valid() || !api_->pick_lasso || polygonPts2d.empty()) {
            return hits;
        }
        (void)api_->pick_lasso(
            ctx, &camera, polygonPts2d.data(),
            static_cast<uint64_t>(polygonPts2d.size()),
            mask, static_cast<uint32_t>(occlusion), &hits, &CopyHits);
        return hits;
    }

    std::vector<SelectionPickHit> PickBrushRadius(
        const ClayViewportCamera& camera,
        Vec2 centerPx,
        float radiusPx,
        uint32_t mask,
        ClayCommandContext* ctx = nullptr) const {
        std::vector<SelectionPickHit> hits;
        if (!Valid() || !api_->pick_brush_radius) {
            return hits;
        }
        (void)api_->pick_brush_radius(
            ctx, &camera, centerPx, radiusPx, mask, &hits, &CopyHits);
        return hits;
    }

    /* ---- Lossless RAII Snapshots & History Commit ---- */

    SelectionSnapshot CaptureSnapshot(ClayCommandContext* ctx = nullptr) const noexcept {
        if (!Valid() || !api_->capture_snapshot) {
            return {};
        }
        ClaySelectionSnapshotHandle tok = CLAY_INVALID_HANDLE;
        if (api_->capture_snapshot(ctx, &tok) != CLAY_OK ||
            tok == CLAY_INVALID_HANDLE) {
            return {};
        }
        return SelectionSnapshot(api_, tok);
    }

    bool RestoreSnapshot(const SelectionSnapshot& snapshot,
                         ClayCommandContext* ctx = nullptr) const noexcept {
        return snapshot.Restore(ctx);
    }

    bool CommitSelectionChange(const SelectionSnapshot& beforeSnapshot,
                               const char* actionName,
                               ClayCommandContext* ctx = nullptr) const noexcept {
        return beforeSnapshot.Commit(actionName, ctx);
    }

    /* ---- 2D <-> 3D Cross-Domain Selection Synchronization ---- */

    bool SyncCanvasToMeshSelection(const char* domainId,
                                   const char* targetPrimPath,
                                   ClaySelectionMode targetMode,
                                   std::string* outError = nullptr,
                                   ClayCommandContext* ctx = nullptr) const {
        if (!Valid() || !api_->sync_canvas_to_mesh_selection) {
            if (outError) {
                *outError = "Host clay.selection does not support sync_canvas_to_mesh_selection.";
            }
            return false;
        }
        ErrorScope err;
        const ClayStatus st = api_->sync_canvas_to_mesh_selection(
            ctx, domainId, targetPrimPath, static_cast<uint32_t>(targetMode), err.Raw());
        if (st != CLAY_OK) {
            err.AssignTo(outError, "sync_canvas_to_mesh_selection failed.");
            return false;
        }
        return true;
    }

    bool SyncMeshToCanvasSelection(const char* sourcePrimPath,
                                   const char* domainId,
                                   std::string* outError = nullptr,
                                   ClayCommandContext* ctx = nullptr) const {
        if (!Valid() || !api_->sync_mesh_to_canvas_selection) {
            if (outError) {
                *outError = "Host clay.selection does not support sync_mesh_to_canvas_selection.";
            }
            return false;
        }
        ErrorScope err;
        const ClayStatus st = api_->sync_mesh_to_canvas_selection(
            ctx, sourcePrimPath, domainId, err.Raw());
        if (st != CLAY_OK) {
            err.AssignTo(outError, "sync_mesh_to_canvas_selection failed.");
            return false;
        }
        return true;
    }

    struct AppliedSelectionStateResult {
        std::string resultJson;
        std::string canonicalParamsJson;
        std::string statusMessage;
    };

    Result<AppliedSelectionStateResult> ApplyStatePayload(
        ClayCommandContext* ctx,
        std::string_view argsJson) const {
        if (!api_ || !api_->apply_state_payload) {
            return Result<AppliedSelectionStateResult>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host clay.selection does not provide apply_state_payload.");
        }
        StringByteWriter resWriter;
        StringByteWriter canonicalWriter;
        StringByteWriter statusWriter;
        ErrorScope err;
        const ClayStatus st = api_->apply_state_payload(
            ctx,
            ClayStringView{argsJson.data(), static_cast<uint64_t>(argsJson.size())},
            resWriter.Raw(),
            canonicalWriter.Raw(),
            statusWriter.Raw(),
            err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<AppliedSelectionStateResult>(st, "apply_state_payload failed.");
        }
        AppliedSelectionStateResult out;
        out.resultJson = resWriter.Take();
        out.canonicalParamsJson = canonicalWriter.Take();
        out.statusMessage = statusWriter.Take();
        return Result<AppliedSelectionStateResult>::Success(std::move(out));
    }

    bool SetSubSelection(const char* primPath,
                         const char* subSelectionJsonOrNull,
                         ClaySelectionOp op = CLAY_SEL_OP_REPLACE,
                         ClayCommandContext* ctx = nullptr) const noexcept {
        if (!api_ || !primPath || !*primPath) {
            return false;
        }
        if (api_->struct_size < offsetof(ClaySelectionApi, set_sub_selection) +
                                    sizeof(api_->set_sub_selection) ||
            !api_->set_sub_selection) {
            return false;
        }
        return api_->set_sub_selection(
            ctx, primPath, subSelectionJsonOrNull, static_cast<uint32_t>(op)) == CLAY_OK;
    }

private:
    static ClayStatus CLAY_EXT_CALL CopyIds(void* ud, const uint32_t* ids, uint64_t n) {
        auto* dst = static_cast<std::vector<uint32_t>*>(ud);
        if (ids && n > 0u) {
            dst->assign(ids, ids + static_cast<size_t>(n));
        }
        return CLAY_OK;
    }

    static ClayStatus CLAY_EXT_CALL CopyHits(void* ud,
                                             const ClaySelectionPickHit* hits,
                                             uint64_t n) {
        auto* dst = static_cast<std::vector<SelectionPickHit>*>(ud);
        if (!dst || !hits || n == 0u) {
            return CLAY_OK;
        }
        dst->reserve(dst->size() + static_cast<size_t>(n));
        for (uint64_t i = 0u; i < n; ++i) {
            const ClaySelectionPickHit& src = hits[i];
            SelectionPickHit item;
            item.hit = src.hit != CLAY_FALSE;
            item.hasNormal = src.has_normal != CLAY_FALSE;
            item.kind = static_cast<ClaySelectionMode>(src.kind);
            item.elementId = src.element_id;
            item.distance = src.distance;
            item.point = src.point;
            item.normal = src.normal;
            item.primPath = src.prim_path ? src.prim_path : "";
            item.subId = src.sub_id ? src.sub_id : "";
            dst->push_back(std::move(item));
        }
        return CLAY_OK;
    }

    const ClaySelectionApi* api_ = nullptr;
};

} // namespace clay::ext
