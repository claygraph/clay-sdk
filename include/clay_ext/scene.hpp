/**
 * @file clay_ext/scene.hpp
 * @brief C++20 RAII wrapper over clay_abi/clay_scene.h ("clay.scene", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_scene.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"
#include "clay_ext/variant.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct PrimvarMeta {
    std::string name;
    ClayPrimvarDomain domain = CLAY_PRIMVAR_DOMAIN_CONSTANT;
    ClayValueType valueType = CLAY_VAL_NONE;
    uint32_t elementSize = 1u;
    bool isIndexed = false;
};

struct StageSettings {
    ClayUpAxis upAxis = CLAY_UP_AXIS_Y;
    double metersPerUnit = 1.0;
    uint64_t stageRevision = 0u;
};

struct PrimRevisionSnapshot {
    bool isMesh = false;
    bool isEditable = false;
    uint64_t identity = 0u;
    uint64_t worldTransform = 0u;
    uint64_t animationEval = 0u;
    uint64_t meshTopology = 0u;
    uint64_t meshPositions = 0u;
    uint64_t meshAttributes = 0u;
};

struct SkeletonPoseData {
    uint32_t jointCount = 0u;
    uint64_t identity = 0u;
    uint64_t generation = 0u;
    uint64_t poseRevision = 0u;
    std::vector<Mat4> skinningMatrices;
    std::vector<float> blendshapeWeights;
};

struct SceneMeshSnapshot {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<Vec3> cornerNormals;
    std::vector<Vec2> uvs;
    std::vector<Vec3> displayColors;
    ClayPrimvarDomain displayColorDomain = CLAY_PRIMVAR_DOMAIN_VERTEX;

    bool Empty() const noexcept {
        return positions.empty() || faceVertexCounts.empty();
    }
};

/** Movable RAII undo transaction scope (cancels on unwind unless Commit() is called). */
class UndoGroupScope {
public:
    UndoGroupScope() noexcept = default;
    UndoGroupScope(const ClaySceneApi* api, ClayCommandContext* ctx) noexcept
        : api_(api), ctx_(ctx), active_(api != nullptr) {}

    ~UndoGroupScope() { Cancel(); }

    UndoGroupScope(const UndoGroupScope&) = delete;
    UndoGroupScope& operator=(const UndoGroupScope&) = delete;

    UndoGroupScope(UndoGroupScope&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          ctx_(std::exchange(other.ctx_, nullptr)),
          active_(std::exchange(other.active_, false)) {}

    UndoGroupScope& operator=(UndoGroupScope&& other) noexcept {
        if (this != &other) {
            Cancel();
            api_ = std::exchange(other.api_, nullptr);
            ctx_ = std::exchange(other.ctx_, nullptr);
            active_ = std::exchange(other.active_, false);
        }
        return *this;
    }

    bool Active() const noexcept { return active_; }
    explicit operator bool() const noexcept { return active_; }

    Result<void> Commit() {
        if (!active_ || !api_ || !api_->end_undo_group) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "UndoGroupScope is not active.");
        }
        active_ = false;
        ErrorScope err;
        const ClayStatus st = api_->end_undo_group(ctx_, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to end undo group.");
        }
        return Result<void>::Success();
    }

    void Cancel() noexcept {
        if (active_ && api_ && api_->cancel_undo_group) {
            ErrorScope err;
            (void)api_->cancel_undo_group(ctx_, err.Raw());
        }
        active_ = false;
        api_ = nullptr;
        ctx_ = nullptr;
    }

private:
    const ClaySceneApi* api_ = nullptr;
    ClayCommandContext* ctx_ = nullptr;
    bool active_ = false;
};

/** Client wrapping ClaySceneApi ("clay.scene"). */
class Scene {
public:
    Scene() noexcept = default;
    explicit Scene(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClaySceneApi>(CLAY_IFACE_SCENE)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClaySceneApi* Raw() const noexcept { return api_; }

    /* --- Prim Lifecycle & Hierarchy --- */

    Result<ClayPrimHandle> FindPrim(ClayCommandContext* ctx,
                                    const char* primPath) const {
        if (!api_ || !api_->find_prim_by_path) {
            return Result<ClayPrimHandle>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ClayPrimHandle handle{};
        const ClayStatus st = api_->find_prim_by_path(ctx, primPath, &handle);
        if (st != CLAY_OK) {
            return Result<ClayPrimHandle>::Fail(st, "Prim not found.");
        }
        return Result<ClayPrimHandle>::Success(handle);
    }

    Result<std::string> GetPrimPath(ClayCommandContext* ctx,
                                    ClayPrimHandle handle) const {
        if (!api_ || !api_->get_prim_path) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter writer;
        const ClayStatus st = api_->get_prim_path(ctx, handle, writer.Raw());
        if (st != CLAY_OK) {
            return Result<std::string>::Fail(st, "Failed to get prim path.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<std::string> GetPrimTypeId(ClayCommandContext* ctx,
                                      ClayPrimHandle handle) const {
        if (!api_ || !api_->get_prim_type_id) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter writer;
        const ClayStatus st = api_->get_prim_type_id(ctx, handle, writer.Raw());
        if (st != CLAY_OK) {
            return Result<std::string>::Fail(st, "Failed to get prim type id.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<std::string> GetPrimUsdTypeName(ClayCommandContext* ctx,
                                           const char* primPath) const {
        if (!api_ || !api_->get_prim_usd_type_name) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter writer;
        const ClayStatus st = api_->get_prim_usd_type_name(ctx, primPath, writer.Raw());
        if (st != CLAY_OK) {
            return Result<std::string>::Fail(st, "Failed to get USD type name.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<std::vector<std::string>> ListChildren(
        ClayCommandContext* ctx,
        const char* parentPathOrNull = nullptr) const {
        if (!api_ || !api_->list_children) {
            return Result<std::vector<std::string>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        std::vector<std::string> out;
        const ClayStatus st =
            api_->list_children(ctx, parentPathOrNull, &out, &CopyStringList);
        if (st != CLAY_OK) {
            return Result<std::vector<std::string>>::Fail(st, "Failed to list children.");
        }
        return Result<std::vector<std::string>>::Success(std::move(out));
    }

    Result<std::vector<std::string>> ListPrimsOfType(
        ClayCommandContext* ctx,
        const char* registryTypeIdOrNull = nullptr) const {
        if (!api_ || !api_->list_prims_of_type) {
            return Result<std::vector<std::string>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        std::vector<std::string> out;
        const ClayStatus st =
            api_->list_prims_of_type(ctx, registryTypeIdOrNull, &out, &CopyStringList);
        if (st != CLAY_OK) {
            return Result<std::vector<std::string>>::Fail(st, "Failed to list prims.");
        }
        return Result<std::vector<std::string>>::Success(std::move(out));
    }

    Result<std::string> GetParent(ClayCommandContext* ctx,
                                  const char* primPath) const {
        if (!api_ || !api_->get_parent) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter writer;
        const ClayStatus st = api_->get_parent(ctx, primPath, writer.Raw());
        if (st != CLAY_OK) {
            return Result<std::string>::Fail(st, "Failed to get parent path.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<std::string> CreatePrim(ClayCommandContext* ctx,
                                   const char* typeId,
                                   const char* parentPathOrNull = nullptr,
                                   const char* baseNameOrNull = nullptr) const {
        if (!api_ || !api_->create_prim) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter pathWriter;
        ErrorScope err;
        const ClayStatus st = api_->create_prim(
            ctx, typeId, parentPathOrNull, baseNameOrNull, pathWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Failed to create prim.");
        }
        return Result<std::string>::Success(pathWriter.Take());
    }

    Result<void> DefineTypedPrim(ClayCommandContext* ctx,
                                 const char* primPath,
                                 const char* usdTypeName) const {
        if (!api_ || !api_->define_typed_prim) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = api_->define_typed_prim(ctx, primPath, usdTypeName, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to define typed prim.");
        }
        return Result<void>::Success();
    }

    Result<void> DeletePrims(ClayCommandContext* ctx,
                             const std::vector<std::string>& primPaths,
                             bool forceNonEditable = false) const {
        if (!api_ || !api_->delete_prims) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        std::vector<const char*> ptrs;
        ptrs.reserve(primPaths.size());
        for (const std::string& p : primPaths) {
            ptrs.push_back(p.c_str());
        }
        ErrorScope err;
        const ClayStatus st = api_->delete_prims(
            ctx, ptrs.empty() ? nullptr : ptrs.data(),
            static_cast<uint32_t>(ptrs.size()),
            forceNonEditable ? CLAY_TRUE : CLAY_FALSE, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to delete prims.");
        }
        return Result<void>::Success();
    }

    Result<std::string> DuplicatePrim(ClayCommandContext* ctx,
                                      const char* sourcePrimPath,
                                      const char* parentPathOrNull = nullptr,
                                      const char* newNameOrNull = nullptr) const {
        if (!api_ || !api_->duplicate_prim) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter pathWriter;
        ErrorScope err;
        const ClayStatus st = api_->duplicate_prim(
            ctx, sourcePrimPath, parentPathOrNull, newNameOrNull,
            pathWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Failed to duplicate prim.");
        }
        return Result<std::string>::Success(pathWriter.Take());
    }

    Result<std::string> RenamePrim(ClayCommandContext* ctx,
                                   const char* primPath,
                                   const char* newName) const {
        if (!api_ || !api_->rename_prim) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter pathWriter;
        ErrorScope err;
        const ClayStatus st =
            api_->rename_prim(ctx, primPath, newName, pathWriter.Raw(), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<std::string>(st, "Failed to rename prim.");
        }
        return Result<std::string>::Success(pathWriter.Take());
    }

    Result<void> ReparentPrim(
        ClayCommandContext* ctx,
        const char* childPath,
        const char* newParentPathOrNull,
        ClayReparentPolicy policy = CLAY_REPARENT_EXACT_VISIBLE_TRS) const {
        if (!api_ || !api_->reparent_prim) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = api_->reparent_prim(
            ctx, childPath, newParentPathOrNull, static_cast<uint32_t>(policy), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to reparent prim.");
        }
        return Result<void>::Success();
    }

    Result<void> SetVisibility(ClayCommandContext* ctx,
                               const char* primPath,
                               bool visible) const {
        if (!api_ || !api_->set_visibility) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = api_->set_visibility(
            ctx, primPath, visible ? CLAY_TRUE : CLAY_FALSE, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set prim visibility.");
        }
        return Result<void>::Success();
    }

    bool IsVisibleInHierarchy(ClayCommandContext* ctx,
                              const char* primPath) const noexcept {
        if (!api_ || !api_->is_visible_in_hierarchy) {
            return false;
        }
        ClayBool visible = CLAY_FALSE;
        return api_->is_visible_in_hierarchy(ctx, primPath, &visible) == CLAY_OK &&
               visible != CLAY_FALSE;
    }

    bool IsPrimVisibleInIsolation(ClayCommandContext* ctx,
                                  const char* primPath) const noexcept {
        if (!api_ || !api_->is_prim_visible_in_isolation) {
            return true;
        }
        ClayBool visible = CLAY_FALSE;
        return api_->is_prim_visible_in_isolation(ctx, primPath, &visible) == CLAY_OK &&
               visible != CLAY_FALSE;
    }

    bool HasSourceMesh(ClayCommandContext* ctx,
                       const char* primPath) const noexcept {
        if (!api_ || !api_->has_source_mesh) {
            return false;
        }
        ClayBool hasMesh = CLAY_FALSE;
        return api_->has_source_mesh(ctx, primPath, &hasMesh) == CLAY_OK &&
               hasMesh != CLAY_FALSE;
    }

    /* --- Stage Settings, Editability & Revisions --- */

    Result<StageSettings> GetStageSettings(ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->get_stage_settings) {
            return Result<StageSettings>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ClayStageSettings raw{};
        raw.struct_size = sizeof(ClayStageSettings);
        const ClayStatus st = api_->get_stage_settings(ctx, &raw);
        if (st != CLAY_OK) {
            return Result<StageSettings>::Fail(st, "Failed to query stage settings.");
        }
        return Result<StageSettings>::Success(StageSettings{
            static_cast<ClayUpAxis>(raw.up_axis),
            raw.meters_per_unit,
            raw.stage_revision
        });
    }

    bool IsEditTargetWritable(ClayCommandContext* ctx,
                              std::string* outReason = nullptr) const {
        if (outReason) {
            outReason->clear();
        }
        if (!api_ || !api_->is_edit_target_writable) {
            if (outReason) {
                *outReason = "Host does not provide clay.scene.";
            }
            return false;
        }
        ClayBool writable = CLAY_FALSE;
        StringByteWriter reasonWriter;
        const ClayStatus st = api_->is_edit_target_writable(
            ctx, &writable, outReason ? reasonWriter.Raw() : nullptr);
        if (outReason) {
            *outReason = reasonWriter.Take();
        }
        return st == CLAY_OK && writable != CLAY_FALSE;
    }

    bool CanCreateChildUnderPrim(ClayCommandContext* ctx,
                                 const char* parentPathOrNull,
                                 std::string* outReason = nullptr) const {
        if (outReason) {
            outReason->clear();
        }
        if (!api_ || !api_->can_create_child_under_prim) {
            if (outReason) {
                *outReason = "Host does not provide clay.scene.";
            }
            return false;
        }
        ClayBool allowed = CLAY_FALSE;
        StringByteWriter reasonWriter;
        const ClayStatus st = api_->can_create_child_under_prim(
            ctx, parentPathOrNull, &allowed, outReason ? reasonWriter.Raw() : nullptr);
        if (outReason) {
            *outReason = reasonWriter.Take();
        }
        return st == CLAY_OK && allowed != CLAY_FALSE;
    }

    bool CanEditPrimPath(ClayCommandContext* ctx,
                         const char* primPath,
                         std::string* outReason = nullptr) const {
        if (outReason) {
            outReason->clear();
        }
        if (!api_ || !api_->can_edit_prim_path) {
            if (outReason) {
                *outReason = "Host does not provide clay.scene.";
            }
            return false;
        }
        ClayBool editable = CLAY_FALSE;
        StringByteWriter reasonWriter;
        const ClayStatus st = api_->can_edit_prim_path(
            ctx, primPath, &editable, outReason ? reasonWriter.Raw() : nullptr);
        if (outReason) {
            *outReason = reasonWriter.Take();
        }
        return st == CLAY_OK && editable != CLAY_FALSE;
    }

    bool IsStageRootParent(ClayCommandContext* ctx,
                           const char* primPath) const noexcept {
        if (!api_ || !primPath || !*primPath) {
            return false;
        }
        if (api_->struct_size < offsetof(ClaySceneApi, is_stage_root_parent) +
                                    sizeof(api_->is_stage_root_parent) ||
            !api_->is_stage_root_parent) {
            return false;
        }
        ClayBool isRoot = CLAY_FALSE;
        return api_->is_stage_root_parent(ctx, primPath, &isRoot) == CLAY_OK &&
               isRoot != CLAY_FALSE;
    }

    Result<PrimRevisionSnapshot> GetPrimRevision(ClayCommandContext* ctx,
                                                 const char* primPath) const {
        if (!api_ || !api_->get_prim_revision) {
            return Result<PrimRevisionSnapshot>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ClayPrimRevisionSnapshot raw{};
        raw.struct_size = sizeof(ClayPrimRevisionSnapshot);
        const ClayStatus st = api_->get_prim_revision(ctx, primPath, &raw);
        if (st != CLAY_OK) {
            return Result<PrimRevisionSnapshot>::Fail(st, "Failed to query prim revision.");
        }
        return Result<PrimRevisionSnapshot>::Success(PrimRevisionSnapshot{
            raw.is_mesh != CLAY_FALSE,
            raw.is_editable != CLAY_FALSE,
            raw.identity,
            raw.world_transform,
            raw.animation_eval,
            raw.mesh_topology,
            raw.mesh_positions,
            raw.mesh_attributes
        });
    }

    /* --- Transforms & Bounds --- */

    Result<EulerTRS> GetLocalTRS(ClayCommandContext* ctx,
                                 const char* primPath) const {
        if (!api_ || !api_->get_local_trs) {
            return Result<EulerTRS>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ClayEulerTRS raw{};
        const ClayStatus st = api_->get_local_trs(ctx, primPath, &raw);
        if (st != CLAY_OK) {
            return Result<EulerTRS>::Fail(st, "Failed to get local TRS.");
        }
        return Result<EulerTRS>::Success(EulerTRS(raw));
    }

    Result<void> SetLocalTRS(ClayCommandContext* ctx,
                             const char* primPath,
                             const EulerTRS& trs,
                             std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->set_local_trs) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        const ClayEulerTRS raw = trs;
        ErrorScope err;
        const ClayStatus st = api_->set_local_trs(
            ctx, primPath, &raw,
            timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
            timeCode.value_or(0.0), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set local TRS.");
        }
        return Result<void>::Success();
    }

    Result<Mat4> GetLocalMatrix(ClayCommandContext* ctx,
                                const char* primPath,
                                bool evaluated = true) const {
        if (!api_ || !api_->get_local_matrix) {
            return Result<Mat4>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ClayMat4 raw{};
        const ClayStatus st = api_->get_local_matrix(
            ctx, primPath, evaluated ? CLAY_TRUE : CLAY_FALSE, &raw);
        if (st != CLAY_OK) {
            return Result<Mat4>::Fail(st, "Failed to get local matrix.");
        }
        return Result<Mat4>::Success(Mat4(raw));
    }

    Result<Mat4> GetWorldMatrix(ClayCommandContext* ctx,
                                const char* primPath,
                                bool evaluated = true) const {
        if (!api_ || !api_->get_world_matrix) {
            return Result<Mat4>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ClayMat4 raw{};
        const ClayStatus st = api_->get_world_matrix(
            ctx, primPath, evaluated ? CLAY_TRUE : CLAY_FALSE, &raw);
        if (st != CLAY_OK) {
            return Result<Mat4>::Fail(st, "Failed to get world matrix.");
        }
        return Result<Mat4>::Success(Mat4(raw));
    }

    Result<BBox3> GetBounds(ClayCommandContext* ctx,
                            const char* primPath,
                            bool worldSpace = true,
                            bool includeHierarchy = false) const {
        if (!api_ || !api_->get_bounds) {
            return Result<BBox3>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ClayBBox3 raw{};
        const ClayStatus st = api_->get_bounds(
            ctx, primPath,
            worldSpace ? CLAY_TRUE : CLAY_FALSE,
            includeHierarchy ? CLAY_TRUE : CLAY_FALSE,
            &raw);
        if (st != CLAY_OK) {
            return Result<BBox3>::Fail(st, "Failed to compute prim bounds.");
        }
        return Result<BBox3>::Success(BBox3(raw));
    }

    /* --- Typed USD Attributes, Relationships, Metadata & Primvars --- */

    Result<VariantValue> ReadAttribute(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* attrName,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->read_attribute) {
            return Result<VariantValue>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        VariantValue out;
        const ClayStatus st = api_->read_attribute(
            ctx, primPath, attrName,
            timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
            timeCode.value_or(0.0),
            &out, &CopyVariant);
        if (st != CLAY_OK) {
            return Result<VariantValue>::Fail(st, "Failed to read attribute.");
        }
        return Result<VariantValue>::Success(std::move(out));
    }

    Result<void> WriteAttribute(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* attrName,
        const VariantValue& value,
        const char* usdTypeNameOrNull = nullptr,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->write_attribute) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = value.WithView([&](const ClayVariantView& view) {
            return api_->write_attribute(
                ctx, primPath, attrName, usdTypeNameOrNull, &view,
                timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
                timeCode.value_or(0.0), err.Raw());
        });
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write attribute.");
        }
        return Result<void>::Success();
    }

    bool HasAuthoredAttribute(ClayCommandContext* ctx,
                              const char* primPath,
                              const char* attrName) const noexcept {
        if (!api_ || !api_->has_authored_attribute) {
            return false;
        }
        ClayBool authored = CLAY_FALSE;
        return api_->has_authored_attribute(ctx, primPath, attrName, &authored) == CLAY_OK &&
               authored != CLAY_FALSE;
    }

    Result<void> ClearAttributeOpinion(ClayCommandContext* ctx,
                                       const char* primPath,
                                       const char* attrName) const {
        if (!api_ || !api_->clear_attribute_opinion) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st =
            api_->clear_attribute_opinion(ctx, primPath, attrName, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to clear attribute opinion.");
        }
        return Result<void>::Success();
    }

    Result<std::vector<std::string>> ReadRelationshipTargets(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* relName) const {
        if (!api_ || !api_->read_relationship_targets) {
            return Result<std::vector<std::string>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        std::vector<std::string> out;
        const ClayStatus st = api_->read_relationship_targets(
            ctx, primPath, relName, &out, &CopyStringList);
        if (st != CLAY_OK) {
            return Result<std::vector<std::string>>::Fail(
                st, "Failed to read relationship targets.");
        }
        return Result<std::vector<std::string>>::Success(std::move(out));
    }

    Result<void> SetRelationshipTargets(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* relName,
        const std::vector<std::string>& targetPaths) const {
        if (!api_ || !api_->set_relationship_targets) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        std::vector<const char*> ptrs;
        ptrs.reserve(targetPaths.size());
        for (const std::string& p : targetPaths) {
            ptrs.push_back(p.c_str());
        }
        ErrorScope err;
        const ClayStatus st = api_->set_relationship_targets(
            ctx, primPath, relName,
            ptrs.empty() ? nullptr : ptrs.data(),
            static_cast<uint32_t>(ptrs.size()), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set relationship targets.");
        }
        return Result<void>::Success();
    }

    Result<VariantValue> ReadPrimMetadata(ClayCommandContext* ctx,
                                          const char* primPath,
                                          const char* key) const {
        if (!api_ || !api_->read_prim_metadata) {
            return Result<VariantValue>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        VariantValue out;
        const ClayStatus st =
            api_->read_prim_metadata(ctx, primPath, key, &out, &CopyVariant);
        if (st != CLAY_OK) {
            return Result<VariantValue>::Fail(st, "Failed to read prim metadata.");
        }
        return Result<VariantValue>::Success(std::move(out));
    }

    Result<void> WritePrimMetadata(ClayCommandContext* ctx,
                                   const char* primPath,
                                   const char* key,
                                   const VariantValue& value) const {
        if (!api_ || !api_->write_prim_metadata) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = value.WithView([&](const ClayVariantView& view) {
            return api_->write_prim_metadata(ctx, primPath, key, &view, err.Raw());
        });
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write prim metadata.");
        }
        return Result<void>::Success();
    }

    Result<std::vector<PrimvarMeta>> ListPrimvars(ClayCommandContext* ctx,
                                                  const char* primPath) const {
        if (!api_ || !api_->list_primvars) {
            return Result<std::vector<PrimvarMeta>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        std::vector<PrimvarMeta> out;
        const ClayStatus st =
            api_->list_primvars(ctx, primPath, &out, &CopyPrimvarMetas);
        if (st != CLAY_OK) {
            return Result<std::vector<PrimvarMeta>>::Fail(st, "Failed to list primvars.");
        }
        return Result<std::vector<PrimvarMeta>>::Success(std::move(out));
    }

    Result<VariantValue> ReadPrimvar(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* primvarName,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->read_primvar) {
            return Result<VariantValue>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        VariantValue out;
        const ClayStatus st = api_->read_primvar(
            ctx, primPath, primvarName,
            timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
            timeCode.value_or(0.0),
            &out, &CopyVariant);
        if (st != CLAY_OK) {
            return Result<VariantValue>::Fail(st, "Failed to read primvar.");
        }
        return Result<VariantValue>::Success(std::move(out));
    }

    Result<void> WritePrimvar(ClayCommandContext* ctx,
                              const char* primPath,
                              const char* primvarName,
                              ClayPrimvarDomain domain,
                              const VariantValue& value,
                              uint32_t elementSize = 1u) const {
        if (!api_ || !api_->write_primvar) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = value.WithView([&](const ClayVariantView& view) {
            return api_->write_primvar(
                ctx, primPath, primvarName,
                static_cast<uint32_t>(domain), elementSize, &view, err.Raw());
        });
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write primvar.");
        }
        return Result<void>::Success();
    }

    Result<void> DeletePrimvar(ClayCommandContext* ctx,
                               const char* primPath,
                               const char* primvarName) const {
        if (!api_ || !api_->delete_primvar) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st =
            api_->delete_primvar(ctx, primPath, primvarName, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to delete primvar.");
        }
        return Result<void>::Success();
    }

    /* --- OpenPBR Materials --- */

    Result<void> CreateMaterial(ClayCommandContext* ctx,
                                const char* primPath,
                                const char* displayNameOrNull = nullptr) const {
        if (!api_ || !api_->create_material) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st =
            api_->create_material(ctx, primPath, displayNameOrNull, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to create material.");
        }
        return Result<void>::Success();
    }

    Result<void> BindMaterial(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* materialPathOrNull,
        const char* purposeOrNull = nullptr,
        ClayMaterialBindStrength strength = CLAY_MAT_STRENGTH_FALLBACK) const {
        if (!api_ || !api_->bind_material) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = api_->bind_material(
            ctx, primPath, materialPathOrNull, purposeOrNull,
            static_cast<uint32_t>(strength), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to bind material.");
        }
        return Result<void>::Success();
    }

    Result<std::string> GetBoundMaterial(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* purposeOrNull = nullptr) const {
        if (!api_ || !api_->get_bound_material) {
            return Result<std::string>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        StringByteWriter writer;
        const ClayStatus st =
            api_->get_bound_material(ctx, primPath, purposeOrNull, writer.Raw());
        if (st != CLAY_OK) {
            return Result<std::string>::Fail(st, "Failed to query bound material.");
        }
        return Result<std::string>::Success(writer.Take());
    }

    Result<VariantValue> ReadOpenPbrInput(
        ClayCommandContext* ctx,
        const char* materialPath,
        const char* inputName,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->read_openpbr_input) {
            return Result<VariantValue>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        VariantValue out;
        const ClayStatus st = api_->read_openpbr_input(
            ctx, materialPath, inputName,
            timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
            timeCode.value_or(0.0),
            &out, &CopyVariant);
        if (st != CLAY_OK) {
            return Result<VariantValue>::Fail(st, "Failed to read OpenPBR input.");
        }
        return Result<VariantValue>::Success(std::move(out));
    }

    Result<void> WriteOpenPbrInput(
        ClayCommandContext* ctx,
        const char* materialPath,
        const char* inputName,
        const VariantValue& value,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->write_openpbr_input) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = value.WithView([&](const ClayVariantView& view) {
            return api_->write_openpbr_input(
                ctx, materialPath, inputName, &view,
                timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
                timeCode.value_or(0.0), err.Raw());
        });
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write OpenPBR input.");
        }
        return Result<void>::Success();
    }

    /* --- Mesh Snapshots & Skeleton Pose --- */

    Result<SceneMeshSnapshot> ReadMeshSnapshot(ClayCommandContext* ctx,
                                               const char* primPath,
                                               bool evaluated = false) const {
        if (!api_ || !api_->read_mesh_snapshot) {
            return Result<SceneMeshSnapshot>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        SceneMeshSnapshot out;
        ErrorScope err;
        const ClayStatus st = api_->read_mesh_snapshot(
            ctx, primPath, evaluated ? CLAY_TRUE : CLAY_FALSE,
            &out, &CopyMeshSnapshot, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<SceneMeshSnapshot>(st, "Failed to read mesh snapshot.");
        }
        return Result<SceneMeshSnapshot>::Success(std::move(out));
    }

    Result<void> WriteMeshSnapshot(ClayCommandContext* ctx,
                                   const char* primPath,
                                   const SceneMeshSnapshot& snapshot) const {
        if (!api_ || !api_->write_mesh_snapshot) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        std::vector<ClayVec3> positions;
        positions.reserve(snapshot.positions.size());
        for (const Vec3& p : snapshot.positions) {
            positions.push_back(p);
        }
        std::vector<ClayVec3> normals;
        normals.reserve(snapshot.cornerNormals.size());
        for (const Vec3& n : snapshot.cornerNormals) {
            normals.push_back(n);
        }
        std::vector<ClayVec2> uvs;
        uvs.reserve(snapshot.uvs.size());
        for (const Vec2& uv : snapshot.uvs) {
            uvs.push_back(uv);
        }
        std::vector<ClayVec3> colors;
        colors.reserve(snapshot.displayColors.size());
        for (const Vec3& c : snapshot.displayColors) {
            colors.push_back(c);
        }

        ClaySceneMeshSnapshotView view{};
        view.struct_size = sizeof(ClaySceneMeshSnapshotView);
        view.display_color_domain = static_cast<uint32_t>(snapshot.displayColorDomain);
        view.positions = positions.empty() ? nullptr : positions.data();
        view.vertex_count = static_cast<uint64_t>(positions.size());
        view.face_vertex_counts =
            snapshot.faceVertexCounts.empty() ? nullptr : snapshot.faceVertexCounts.data();
        view.face_count = static_cast<uint64_t>(snapshot.faceVertexCounts.size());
        view.face_vertex_indices =
            snapshot.faceVertexIndices.empty() ? nullptr : snapshot.faceVertexIndices.data();
        view.index_count = static_cast<uint64_t>(snapshot.faceVertexIndices.size());
        view.corner_normals = normals.empty() ? nullptr : normals.data();
        view.corner_normal_count = static_cast<uint64_t>(normals.size());
        view.uvs = uvs.empty() ? nullptr : uvs.data();
        view.uv_count = static_cast<uint64_t>(uvs.size());
        view.display_colors = colors.empty() ? nullptr : colors.data();
        view.display_color_count = static_cast<uint64_t>(colors.size());

        ErrorScope err;
        const ClayStatus st = api_->write_mesh_snapshot(ctx, primPath, &view, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write mesh snapshot.");
        }
        return Result<void>::Success();
    }

    Result<SkeletonPoseData> ReadSkeletonPose(ClayCommandContext* ctx,
                                              const char* primPath) const {
        if (!api_ || !api_->read_skeleton_pose) {
            return Result<SkeletonPoseData>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        SkeletonPoseData out;
        const ClayStatus st =
            api_->read_skeleton_pose(ctx, primPath, &out, &CopySkeletonPose);
        if (st != CLAY_OK) {
            return Result<SkeletonPoseData>::Fail(st, "Failed to read skeleton pose.");
        }
        return Result<SkeletonPoseData>::Success(std::move(out));
    }

    /* --- Undo Transaction Groups --- */

    Result<UndoGroupScope> BeginUndoGroup(ClayCommandContext* ctx,
                                          const char* label) const {
        if (!api_ || !api_->begin_undo_group) {
            return Result<UndoGroupScope>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = api_->begin_undo_group(ctx, label, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<UndoGroupScope>(st, "Failed to begin undo group.");
        }
        return Result<UndoGroupScope>::Success(UndoGroupScope(api_, ctx));
    }

    Result<void> EndUndoGroup(ClayCommandContext* ctx) const {
        if (!api_ || !api_->end_undo_group) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = api_->end_undo_group(ctx, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to end undo group.");
        }
        return Result<void>::Success();
    }

    Result<void> CancelUndoGroup(ClayCommandContext* ctx) const {
        if (!api_ || !api_->cancel_undo_group) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.scene.");
        }
        ErrorScope err;
        const ClayStatus st = api_->cancel_undo_group(ctx, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to cancel undo group.");
        }
        return Result<void>::Success();
    }

private:
    static ClayStatus CLAY_EXT_CALL CopyStringList(void* ud,
                                                   const char* const* strings,
                                                   uint32_t count) {
        auto* dst = static_cast<std::vector<std::string>*>(ud);
        if (!dst) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        dst->clear();
        dst->reserve(count);
        for (uint32_t i = 0; i < count; ++i) {
            dst->emplace_back(strings[i] ? strings[i] : "");
        }
        return CLAY_OK;
    }

    static ClayStatus CLAY_EXT_CALL CopyVariant(void* ud,
                                                const ClayVariantView* value) {
        auto* dst = static_cast<VariantValue*>(ud);
        if (!dst || !value) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        *dst = VariantValue::FromView(*value);
        return CLAY_OK;
    }

    static ClayStatus CLAY_EXT_CALL CopyPrimvarMetas(void* ud,
                                                     const ClayPrimvarMeta* metas,
                                                     uint32_t count) {
        auto* dst = static_cast<std::vector<PrimvarMeta>*>(ud);
        if (!dst) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        dst->clear();
        dst->reserve(count);
        for (uint32_t i = 0; i < count; ++i) {
            dst->push_back(PrimvarMeta{
                metas[i].name ? metas[i].name : "",
                static_cast<ClayPrimvarDomain>(metas[i].domain),
                static_cast<ClayValueType>(metas[i].value_type),
                metas[i].element_size,
                metas[i].is_indexed != CLAY_FALSE
            });
        }
        return CLAY_OK;
    }

    static ClayStatus CLAY_EXT_CALL CopySkeletonPose(void* ud,
                                                     const ClaySkeletonPoseView* pose) {
        auto* dst = static_cast<SkeletonPoseData*>(ud);
        if (!dst || !pose) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        dst->jointCount = pose->joint_count;
        dst->identity = pose->identity;
        dst->generation = pose->generation;
        dst->poseRevision = pose->pose_revision;
        dst->skinningMatrices.clear();
        if (pose->skinning_matrices && pose->joint_count > 0u) {
            dst->skinningMatrices.reserve(pose->joint_count);
            for (uint32_t i = 0; i < pose->joint_count; ++i) {
                dst->skinningMatrices.emplace_back(pose->skinning_matrices[i]);
            }
        }
        dst->blendshapeWeights.clear();
        if (pose->blendshape_weights && pose->blendshape_weight_count > 0u) {
            dst->blendshapeWeights.assign(
                pose->blendshape_weights,
                pose->blendshape_weights + pose->blendshape_weight_count);
        }
        return CLAY_OK;
    }

    static ClayStatus CLAY_EXT_CALL CopyMeshSnapshot(
        void* ud,
        const ClaySceneMeshSnapshotView* snap) {
        auto* dst = static_cast<SceneMeshSnapshot*>(ud);
        if (!dst || !snap) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        dst->displayColorDomain = static_cast<ClayPrimvarDomain>(snap->display_color_domain);
        dst->positions.clear();
        if (snap->positions && snap->vertex_count > 0u) {
            dst->positions.reserve(static_cast<size_t>(snap->vertex_count));
            for (uint64_t i = 0; i < snap->vertex_count; ++i) {
                dst->positions.emplace_back(snap->positions[i]);
            }
        }
        dst->faceVertexCounts.clear();
        if (snap->face_vertex_counts && snap->face_count > 0u) {
            dst->faceVertexCounts.assign(
                snap->face_vertex_counts,
                snap->face_vertex_counts + snap->face_count);
        }
        dst->faceVertexIndices.clear();
        if (snap->face_vertex_indices && snap->index_count > 0u) {
            dst->faceVertexIndices.assign(
                snap->face_vertex_indices,
                snap->face_vertex_indices + snap->index_count);
        }
        dst->cornerNormals.clear();
        if (snap->corner_normals && snap->corner_normal_count > 0u) {
            dst->cornerNormals.reserve(static_cast<size_t>(snap->corner_normal_count));
            for (uint64_t i = 0; i < snap->corner_normal_count; ++i) {
                dst->cornerNormals.emplace_back(snap->corner_normals[i]);
            }
        }
        dst->uvs.clear();
        if (snap->uvs && snap->uv_count > 0u) {
            dst->uvs.reserve(static_cast<size_t>(snap->uv_count));
            for (uint64_t i = 0; i < snap->uv_count; ++i) {
                dst->uvs.emplace_back(snap->uvs[i]);
            }
        }
        dst->displayColors.clear();
        if (snap->display_colors && snap->display_color_count > 0u) {
            dst->displayColors.reserve(static_cast<size_t>(snap->display_color_count));
            for (uint64_t i = 0; i < snap->display_color_count; ++i) {
                dst->displayColors.emplace_back(snap->display_colors[i]);
            }
        }
        return CLAY_OK;
    }

    const ClaySceneApi* api_ = nullptr;
};

} // namespace clay::ext
