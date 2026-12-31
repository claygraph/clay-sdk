/**
 * @file clay_ext/retarget.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.retarget" (Host ABI 1.0).
 *
 * Wraps staged and stateful retarget modifiers with safe variant reading
 * (strict uint8_t bool layout per ClayVariantView), full move semantics, and
 * destructor-safe RAII unregistration.
 */
#pragma once

#include "clay_abi/clay_retarget.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/result.hpp"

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

struct RetargetParamSpec {
    std::string id;
    std::string label;
    std::string units;
    ClayRetargetParamKind kind = CLAY_RETARGET_PARAM_FLOAT;
    ClayValueType valueType = CLAY_VAL_DOUBLE;
    double defaultValue = 0.0;
    double minValue = -1e9;
    double maxValue = 1e9;
    std::string defaultString;
    std::vector<std::string> enumLabels;
};

struct RetargetEvalView {
    ClayRetargetEvalView* raw = nullptr;

    double TimeSeconds() const noexcept { return raw ? raw->time_seconds : 0.0; }
    double DeltaTimeSeconds() const noexcept { return raw ? raw->delta_time_seconds : 0.0; }
    float Strength() const noexcept { return raw ? raw->strength : 1.0f; }
    bool ResetState() const noexcept { return raw && raw->reset_state != CLAY_FALSE; }
    ClayRetargetStageMode StageMode() const noexcept {
        return raw ? static_cast<ClayRetargetStageMode>(raw->stage_mode)
                   : CLAY_RETARGET_STAGE_POST_SOLVE_TAIL;
    }

    uint32_t SourceJointCount() const noexcept { return raw ? raw->source_joint_count : 0u; }
    uint32_t TargetJointCount() const noexcept { return raw ? raw->target_joint_count : 0u; }
    double SourceMetersPerUnit() const noexcept { return raw ? raw->source_meters_per_unit : 1.0; }
    double TargetMetersPerUnit() const noexcept { return raw ? raw->target_meters_per_unit : 1.0; }

    std::string_view SourceJointName(uint32_t i) const noexcept {
        return (raw && raw->source_joint_names && i < raw->source_joint_count && raw->source_joint_names[i])
                   ? std::string_view(raw->source_joint_names[i])
                   : std::string_view{};
    }

    std::string_view TargetJointName(uint32_t i) const noexcept {
        return (raw && raw->target_joint_names && i < raw->target_joint_count && raw->target_joint_names[i])
                   ? std::string_view(raw->target_joint_names[i])
                   : std::string_view{};
    }

    std::string_view SourceJointTag(uint32_t i) const noexcept {
        return (raw && raw->source_joint_tags && i < raw->source_joint_count && raw->source_joint_tags[i])
                   ? std::string_view(raw->source_joint_tags[i])
                   : std::string_view{};
    }

    std::string_view TargetJointTag(uint32_t i) const noexcept {
        return (raw && raw->target_joint_tags && i < raw->target_joint_count && raw->target_joint_tags[i])
                   ? std::string_view(raw->target_joint_tags[i])
                   : std::string_view{};
    }

    std::span<const int32_t> SourceParents() const noexcept {
        return (raw && raw->source_parent_indices)
                   ? std::span<const int32_t>(raw->source_parent_indices, raw->source_joint_count)
                   : std::span<const int32_t>{};
    }

    std::span<const int32_t> TargetParents() const noexcept {
        return (raw && raw->target_parent_indices)
                   ? std::span<const int32_t>(raw->target_parent_indices, raw->target_joint_count)
                   : std::span<const int32_t>{};
    }

    std::span<const ClayTransform> SourceRestLocal() const noexcept {
        return (raw && raw->source_rest_local)
                   ? std::span<const ClayTransform>(raw->source_rest_local, raw->source_joint_count)
                   : std::span<const ClayTransform>{};
    }

    std::span<const ClayTransform> SourcePoseLocal() const noexcept {
        return (raw && raw->source_pose_local)
                   ? std::span<const ClayTransform>(raw->source_pose_local, raw->source_joint_count)
                   : std::span<const ClayTransform>{};
    }

    std::span<const ClayTransform> TargetRestLocal() const noexcept {
        return (raw && raw->target_rest_local)
                   ? std::span<const ClayTransform>(raw->target_rest_local, raw->target_joint_count)
                   : std::span<const ClayTransform>{};
    }

    std::span<ClayTransform> TargetPoseLocal() const noexcept {
        return (raw && raw->target_pose_local)
                   ? std::span<ClayTransform>(raw->target_pose_local, raw->target_joint_count)
                   : std::span<ClayTransform>{};
    }

    double Param(std::string_view name, double fallback = 0.0) const noexcept {
        if (!raw || !raw->param_names || !raw->param_values) {
            return fallback;
        }
        for (uint32_t i = 0u; i < raw->param_count; ++i) {
            if (raw->param_names[i] && name == raw->param_names[i]) {
                return raw->param_values[i];
            }
        }
        return fallback;
    }

    const ClayVariantView* Setting(std::string_view name) const noexcept {
        if (!raw || !raw->settings) {
            return nullptr;
        }
        for (uint32_t i = 0u; i < raw->setting_count; ++i) {
            if (raw->settings[i].id && name == raw->settings[i].id) {
                return &raw->settings[i].value;
            }
        }
        return nullptr;
    }

    std::span<const int32_t> LimbJointIndices() const noexcept {
        return (raw && raw->limb_joint_indices && raw->limb_joint_count > 0u)
                   ? std::span<const int32_t>(raw->limb_joint_indices, raw->limb_joint_count)
                   : std::span<const int32_t>{};
    }

    std::span<const ClayVec3> BendAxes() const noexcept {
        return (raw && raw->bend_axes && raw->bend_axis_count > 0u)
                   ? std::span<const ClayVec3>(raw->bend_axes, raw->bend_axis_count)
                   : std::span<const ClayVec3>{};
    }

    std::span<const int32_t> BoundSourceIndices() const noexcept {
        return (raw && raw->bound_source_indices && raw->bound_source_count > 0u)
                   ? std::span<const int32_t>(raw->bound_source_indices, raw->bound_source_count)
                   : std::span<const int32_t>{};
    }

    std::span<const int32_t> BoundTargetIndices() const noexcept {
        return (raw && raw->bound_target_indices && raw->bound_target_count > 0u)
                   ? std::span<const int32_t>(raw->bound_target_indices, raw->bound_target_count)
                   : std::span<const int32_t>{};
    }

    std::span<const ClayTransform> SourceRestWorld() const noexcept {
        return (raw && raw->source_rest_world && raw->source_joint_count > 0u)
                   ? std::span<const ClayTransform>(raw->source_rest_world, raw->source_joint_count)
                   : std::span<const ClayTransform>{};
    }

    std::span<const ClayTransform> TargetRestWorld() const noexcept {
        return (raw && raw->target_rest_world && raw->target_joint_count > 0u)
                   ? std::span<const ClayTransform>(raw->target_rest_world, raw->target_joint_count)
                   : std::span<const ClayTransform>{};
    }

    ClayQuat SourceCommonRotation() const noexcept {
        return raw ? raw->source_common_rotation : ClayQuat{0.0f, 0.0f, 0.0f, 1.0f};
    }

    ClayQuat TargetCommonRotation() const noexcept {
        return raw ? raw->target_common_rotation : ClayQuat{0.0f, 0.0f, 0.0f, 1.0f};
    }

    ClayVec3 SourceUp() const noexcept {
        return raw ? raw->source_up : ClayVec3{0.0f, 1.0f, 0.0f};
    }

    ClayVec3 TargetUp() const noexcept {
        return raw ? raw->target_up : ClayVec3{0.0f, 1.0f, 0.0f};
    }

    float SourceScale() const noexcept { return raw ? raw->source_scale : 1.0f; }
    float TargetScale() const noexcept { return raw ? raw->target_scale : 1.0f; }

    double AnimationDurationSeconds() const noexcept { return raw ? raw->animation_duration_seconds : 0.0; }
    double AnimationFps() const noexcept { return raw ? raw->animation_fps : 60.0; }
    bool AnimationHasSamples() const noexcept { return raw && raw->animation_has_samples != CLAY_FALSE; }
    bool AnimationLoop() const noexcept { return raw && raw->animation_loop != CLAY_FALSE; }
    double AnimationStartSeconds() const noexcept { return raw ? raw->animation_start_seconds : 0.0; }

    std::span<const ClayBool> SourceIgnored() const noexcept {
        return (raw && raw->source_ignored && raw->source_joint_count > 0u)
                   ? std::span<const ClayBool>(raw->source_ignored, raw->source_joint_count)
                   : std::span<const ClayBool>{};
    }

    std::span<const ClayBool> TargetIgnored() const noexcept {
        return (raw && raw->target_ignored && raw->target_joint_count > 0u)
                   ? std::span<const ClayBool>(raw->target_ignored, raw->target_joint_count)
                   : std::span<const ClayBool>{};
    }

    bool HasUpstreamEvaluator() const noexcept {
        return raw != nullptr && raw->evaluate_upstream_at != nullptr;
    }

    bool EvaluateUpstreamAt(double timeSeconds,
                            std::span<ClayTransform> outSourcePose,
                            std::span<ClayTransform> outTargetPose) const noexcept {
        if (!HasUpstreamEvaluator()) {
            return false;
        }
        return raw->evaluate_upstream_at(
                   raw->host_ctx,
                   timeSeconds,
                   outSourcePose.empty() ? nullptr : outSourcePose.data(),
                   static_cast<uint32_t>(outSourcePose.size()),
                   outTargetPose.empty() ? nullptr : outTargetPose.data(),
                   static_cast<uint32_t>(outTargetPose.size())) == CLAY_OK;
    }

    bool HasLimbIkSolver() const noexcept {
        return raw != nullptr && raw->solve_limb_ik != nullptr;
    }

    bool SolveLimbIk(const ClayTransform& rootWorld,
                     const ClayTransform& targetWorld,
                     std::span<const ClayTransform> restLocal,
                     std::span<const ClayVec3> bendAxes,
                     std::span<const float> lengths,
                     float softIk,
                     float stretch,
                     std::span<ClayTransform> outLocal,
                     std::span<ClayTransform> outWorld) const noexcept {
        if (!HasLimbIkSolver()) {
            return false;
        }
        const uint32_t count = static_cast<uint32_t>(restLocal.size());
        if (count < 2u || bendAxes.size() < count || lengths.size() + 1u < count ||
            outLocal.size() < count || outWorld.size() < count) {
            return false;
        }
        return raw->solve_limb_ik(
                   raw->host_ctx,
                   &rootWorld,
                   &targetWorld,
                   restLocal.data(),
                   bendAxes.data(),
                   lengths.data(),
                   count,
                   softIk,
                   stretch,
                   outLocal.data(),
                   outWorld.data()) == CLAY_OK;
    }

    bool HasDenseChainIkSolver() const noexcept {
        return raw != nullptr && raw->solve_dense_chain_ik != nullptr;
    }

    bool SolveDenseChainIk(const ClayTransform& rootWorld,
                           const ClayTransform& targetWorld,
                           std::span<const ClayTransform> restLocal,
                           std::span<const ClayVec3> bendAxes,
                           std::span<const float> lengths,
                           float softIk,
                           float stretch,
                           float bendStiffness,
                           uint32_t iterations,
                           std::span<ClayTransform> outLocal,
                           std::span<ClayTransform> outWorld) const noexcept {
        if (!HasDenseChainIkSolver()) {
            return false;
        }
        const uint32_t count = static_cast<uint32_t>(restLocal.size());
        if (count < 2u || bendAxes.size() < count || lengths.size() + 1u < count ||
            outLocal.size() < count || outWorld.size() < count) {
            return false;
        }
        return raw->solve_dense_chain_ik(
                   raw->host_ctx,
                   &rootWorld,
                   &targetWorld,
                   restLocal.data(),
                   bendAxes.data(),
                   lengths.data(),
                   count,
                   softIk,
                   stretch,
                   bendStiffness,
                   iterations,
                   outLocal.data(),
                   outWorld.data()) == CLAY_OK;
    }

    float SettingFloat(std::string_view name, float fallback = 0.0f) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data) {
            return fallback;
        }
        switch (static_cast<ClayValueType>(v->type)) {
            case CLAY_VAL_FLOAT:
                return *static_cast<const float*>(v->data);
            case CLAY_VAL_DOUBLE:
                return static_cast<float>(*static_cast<const double*>(v->data));
            case CLAY_VAL_INT32:
                return static_cast<float>(*static_cast<const int32_t*>(v->data));
            case CLAY_VAL_UINT32:
                return static_cast<float>(*static_cast<const uint32_t*>(v->data));
            default:
                return fallback;
        }
    }

    double SettingDouble(std::string_view name, double fallback = 0.0) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data) {
            return fallback;
        }
        switch (static_cast<ClayValueType>(v->type)) {
            case CLAY_VAL_DOUBLE:
                return *static_cast<const double*>(v->data);
            case CLAY_VAL_FLOAT:
                return static_cast<double>(*static_cast<const float*>(v->data));
            case CLAY_VAL_INT32:
                return static_cast<double>(*static_cast<const int32_t*>(v->data));
            case CLAY_VAL_UINT32:
                return static_cast<double>(*static_cast<const uint32_t*>(v->data));
            default:
                return fallback;
        }
    }

    int32_t SettingInt32(std::string_view name, int32_t fallback = 0) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data) {
            return fallback;
        }
        switch (static_cast<ClayValueType>(v->type)) {
            case CLAY_VAL_INT32:
                return *static_cast<const int32_t*>(v->data);
            case CLAY_VAL_UINT32:
                return static_cast<int32_t>(*static_cast<const uint32_t*>(v->data));
            case CLAY_VAL_INT64:
                return static_cast<int32_t>(*static_cast<const int64_t*>(v->data));
            case CLAY_VAL_FLOAT:
                return static_cast<int32_t>(*static_cast<const float*>(v->data));
            case CLAY_VAL_DOUBLE:
                return static_cast<int32_t>(*static_cast<const double*>(v->data));
            default:
                return fallback;
        }
    }

    uint32_t SettingUInt32(std::string_view name, uint32_t fallback = 0u) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data) {
            return fallback;
        }
        switch (static_cast<ClayValueType>(v->type)) {
            case CLAY_VAL_UINT32:
                return *static_cast<const uint32_t*>(v->data);
            case CLAY_VAL_INT32: {
                const int32_t iv = *static_cast<const int32_t*>(v->data);
                return iv >= 0 ? static_cast<uint32_t>(iv) : fallback;
            }
            default:
                return fallback;
        }
    }

    bool SettingBool(std::string_view name, bool fallback = false) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data) {
            return fallback;
        }
        switch (static_cast<ClayValueType>(v->type)) {
            case CLAY_VAL_BOOL:
                return *static_cast<const uint8_t*>(v->data) != 0u;
            case CLAY_VAL_INT32:
                return *static_cast<const int32_t*>(v->data) != 0;
            case CLAY_VAL_UINT32:
                return *static_cast<const uint32_t*>(v->data) != 0u;
            default:
                return fallback;
        }
    }

    ClayVec3 SettingVec3(std::string_view name, ClayVec3 fallback = {0.0f, 0.0f, 0.0f}) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data || v->type != CLAY_VAL_VEC3F) {
            return fallback;
        }
        return *static_cast<const ClayVec3*>(v->data);
    }

    std::string_view SettingString(std::string_view name, std::string_view fallback = {}) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data) {
            return fallback;
        }
        if (v->type != CLAY_VAL_STRING && v->type != CLAY_VAL_TOKEN && v->type != CLAY_VAL_ASSET_PATH) {
            return fallback;
        }
        return std::string_view(static_cast<const char*>(v->data), v->count);
    }

    std::span<const int32_t> SettingInt32Array(std::string_view name) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data || v->type != CLAY_VAL_INT32_ARRAY || v->count == 0u) {
            return {};
        }
        return std::span<const int32_t>(static_cast<const int32_t*>(v->data), v->count);
    }

    std::span<const float> SettingFloatArray(std::string_view name) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data || v->type != CLAY_VAL_FLOAT_ARRAY || v->count == 0u) {
            return {};
        }
        return std::span<const float>(static_cast<const float*>(v->data), v->count);
    }

    std::span<const ClayVec3> SettingVec3Array(std::string_view name) const noexcept {
        const ClayVariantView* v = Setting(name);
        if (!v || !v->data || v->type != CLAY_VAL_VEC3F_ARRAY || v->count == 0u) {
            return {};
        }
        return std::span<const ClayVec3>(static_cast<const ClayVec3*>(v->data), v->count);
    }
};

template <typename TState>
struct RetargetModifierSpec {
    std::string id;
    std::string displayName;
    std::string description;
    int32_t priority = 100;
    ClayRetargetStageMode stageMode = CLAY_RETARGET_STAGE_POST_SOLVE_TAIL;
    std::vector<RetargetParamSpec> params;
    std::function<void(TState&)> resetState;
    std::function<bool(TState&, RetargetEvalView&, std::string&)> evaluate;
};

struct StatelessRetargetModifierSpec {
    std::string id;
    std::string displayName;
    std::string description;
    int32_t priority = 100;
    ClayRetargetStageMode stageMode = CLAY_RETARGET_STAGE_POST_SOLVE_TAIL;
    std::vector<RetargetParamSpec> params;
    std::function<bool(RetargetEvalView&, std::string&)> evaluate;
};

/** Movable, destructor-safe RAII registry for retarget modifiers. */
class RetargetRegistry {
public:
    RetargetRegistry() = default;

    RetargetRegistry(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit RetargetRegistry(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~RetargetRegistry() { Clear(); }

    RetargetRegistry(const RetargetRegistry&) = delete;
    RetargetRegistry& operator=(const RetargetRegistry&) = delete;

    RetargetRegistry(RetargetRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          ids_(std::move(other.ids_)),
          entries_(std::move(other.entries_)) {}

    RetargetRegistry& operator=(RetargetRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            ids_ = std::move(other.ids_);
            entries_ = std::move(other.entries_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayRetargetApi) &&
               api_->register_modifier != nullptr &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayRetargetApi* RawApi() const noexcept { return api_; }

    template <typename TState>
    bool Register(RetargetModifierSpec<TState> spec, std::string& error) {
        if (!Valid()) {
            error = "Host does not provide clay.retarget.";
            return false;
        }
        if (spec.id.empty() || !spec.evaluate) {
            error = "RetargetModifierSpec requires id and evaluate callback.";
            return false;
        }

        struct Holder final : IEntry {
            RetargetModifierSpec<TState> spec;
            explicit Holder(RetargetModifierSpec<TState> s) : spec(std::move(s)) {}
            std::string_view Key() const noexcept override { return spec.id; }
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        std::vector<std::vector<const char*>> enumPtrs(raw->spec.params.size());
        std::vector<ClayRetargetParamDesc> cParams;
        cParams.reserve(raw->spec.params.size());
        for (size_t i = 0; i < raw->spec.params.size(); ++i) {
            const auto& p = raw->spec.params[i];
            for (const auto& lbl : p.enumLabels) {
                enumPtrs[i].push_back(lbl.c_str());
            }
            ClayRetargetParamDesc cp{};
            cp.struct_size = sizeof(ClayRetargetParamDesc);
            cp.id = p.id.c_str();
            cp.label = p.label.empty() ? p.id.c_str() : p.label.c_str();
            cp.units = p.units.c_str();
            cp.kind = static_cast<uint32_t>(p.kind);
            cp.value_type = static_cast<uint32_t>(p.valueType);
            cp.default_value = p.defaultValue;
            cp.min_value = p.minValue;
            cp.max_value = p.maxValue;
            cp.default_string = p.defaultString.empty() ? nullptr : p.defaultString.c_str();
            cp.enum_labels = enumPtrs[i].empty() ? nullptr : enumPtrs[i].data();
            cp.enum_label_count = static_cast<uint32_t>(enumPtrs[i].size());
            cParams.push_back(cp);
        }

        ClayRetargetModifierDesc desc{};
        desc.struct_size = sizeof(ClayRetargetModifierDesc);
        desc.id = raw->spec.id.c_str();
        desc.display_name = raw->spec.displayName.empty()
                                ? raw->spec.id.c_str()
                                : raw->spec.displayName.c_str();
        desc.description = raw->spec.description.c_str();
        desc.priority = raw->spec.priority;
        desc.stage_mode = static_cast<uint32_t>(raw->spec.stageMode);
        desc.params = cParams.empty() ? nullptr : cParams.data();
        desc.param_count = static_cast<uint64_t>(cParams.size());
        desc.user_data = raw;
        desc.create_instance = [](void*) -> void* {
            try {
                return new TState{};
            } catch (...) {
                return nullptr;
            }
        };
        desc.destroy_instance = [](void*, void* inst) {
            delete static_cast<TState*>(inst);
        };
        desc.reset_state = [](void* ud, void* inst) {
            auto* h = static_cast<Holder*>(ud);
            auto* st = static_cast<TState*>(inst);
            if (!h || !st) {
                return;
            }
            try {
                if (h->spec.resetState) {
                    h->spec.resetState(*st);
                } else {
                    *st = TState{};
                }
            } catch (...) {
            }
        };
        desc.evaluate = [](void* ud, void* inst,
                           ClayRetargetEvalView* view,
                           ClayErrorBuffer* outErr) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            auto* st = static_cast<TState*>(inst);
            if (!h || !st || !view || !h->spec.evaluate) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                RetargetEvalView wrapped{view};
                std::string err;
                if (!h->spec.evaluate(*st, wrapped, err)) {
                    clay_write_error(
                        outErr, err.empty() ? "Retarget modifier failed." : err.c_str());
                    return CLAY_ERR_UNKNOWN;
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(outErr, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(outErr, "Unknown exception in retarget modifier.");
                return CLAY_ERR_UNKNOWN;
            }
        };

        ErrorScope err;
        if (api_->register_modifier(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "Failed to register retarget modifier.");
            return false;
        }
        ids_.push_back(raw->spec.id);
        entries_.push_back(std::move(holder));
        return true;
    }

    template <typename TState>
    bool Register(const HostContext& host,
                  RetargetModifierSpec<TState> spec,
                  std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return Register(std::move(spec), error);
    }

    bool Register(StatelessRetargetModifierSpec spec, std::string& error) {
        struct EmptyState {};
        RetargetModifierSpec<EmptyState> adapted;
        adapted.id = std::move(spec.id);
        adapted.displayName = std::move(spec.displayName);
        adapted.description = std::move(spec.description);
        adapted.priority = spec.priority;
        adapted.stageMode = spec.stageMode;
        adapted.params = std::move(spec.params);
        adapted.evaluate = [fn = std::move(spec.evaluate)](
                               EmptyState&, RetargetEvalView& view, std::string& err) {
            return fn ? fn(view, err) : false;
        };
        return Register<EmptyState>(std::move(adapted), error);
    }

    bool Register(const HostContext& host,
                  StatelessRetargetModifierSpec spec,
                  std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return Register(std::move(spec), error);
    }

    bool Unregister(std::string_view id) noexcept {
        if (!Valid() || !api_->unregister_modifier || id.empty()) {
            return false;
        }
        const std::string idStr(id);
        const ClayStatus status = api_->unregister_modifier(owner_, idStr.c_str());
        ids_.erase(std::remove(ids_.begin(), ids_.end(), idStr), ids_.end());
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const std::unique_ptr<IEntry>& e) {
                               return e && e->Key() == idStr;
                           }),
            entries_.end());
        return status == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_ && api_->unregister_modifier) {
            for (auto it = ids_.rbegin(); it != ids_.rend(); ++it) {
                (void)api_->unregister_modifier(owner_, it->c_str());
            }
        }
        ids_.clear();
        entries_.clear();
    }

private:
    struct IEntry {
        virtual ~IEntry() = default;
        virtual std::string_view Key() const noexcept = 0;
    };

    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayRetargetApi*>(
                host->query_interface(host, CLAY_IFACE_RETARGET, CLAY_ABI_VERSION));
        }
    }

    const ClayRetargetApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> ids_;
    std::vector<std::unique_ptr<IEntry>> entries_;
};

} // namespace clay::ext
