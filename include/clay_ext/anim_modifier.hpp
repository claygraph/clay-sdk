/**
 * @file clay_ext/anim_modifier.hpp
 * @brief C++20 Animation Mixer modifier wrapper over clay_abi/clay_anim_modifier.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_anim_modifier.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct AnimModifierFieldSpec {
    std::string id;
    std::string displayName;
    ClayAnimModifierFieldKind kind = CLAY_ANIM_FIELD_FLOAT;
    bool animatable = true;
    double defaultNumber = 0.0;
    bool defaultBool = false;
    std::string defaultString;
    bool hasMin = false;
    double minValue = 0.0;
    bool hasMax = false;
    double maxValue = 0.0;
};

struct AnimModifierEvalView {
    ClayAnimModifierEvalView* raw = nullptr;

    double TimeSeconds() const noexcept { return raw ? raw->time_seconds : 0.0; }
    double DeltaTimeSeconds() const noexcept { return raw ? raw->delta_time_seconds : 0.0; }
    double NormalizedTime() const noexcept { return raw ? raw->normalized_time : 0.0; }
    float Influence() const noexcept { return raw ? raw->influence : 1.0f; }
    bool ResetState() const noexcept { return raw && raw->reset_state != 0; }

    uint32_t JointCount() const noexcept { return raw ? raw->joint_count : 0u; }
    std::string_view JointName(uint32_t i) const noexcept {
        return (raw && raw->joint_names && i < raw->joint_count && raw->joint_names[i])
            ? std::string_view(raw->joint_names[i]) : std::string_view{};
    }
    std::span<const int32_t> ParentIndices() const noexcept {
        return (raw && raw->parent_indices)
            ? std::span<const int32_t>(raw->parent_indices, raw->joint_count)
            : std::span<const int32_t>{};
    }
    std::span<const ClayTransform> RestLocal() const noexcept {
        return (raw && raw->rest_local)
            ? std::span<const ClayTransform>(raw->rest_local, raw->joint_count)
            : std::span<const ClayTransform>{};
    }
    std::span<ClayTransform> LocalPose() const noexcept {
        return (raw && raw->in_out_local)
            ? std::span<ClayTransform>(raw->in_out_local, raw->joint_count)
            : std::span<ClayTransform>{};
    }
    bool HasRootTransform() const noexcept {
        return raw && raw->has_root_transform != 0 && raw->in_out_root_transform != nullptr;
    }
    ClayTransform* RootTransform() const noexcept {
        return HasRootTransform() ? raw->in_out_root_transform : nullptr;
    }

    double Number(std::string_view id, double fallback = 0.0) const noexcept {
        if (!raw || !raw->params)
            return fallback;
        for (uint32_t i = 0; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id)
                return raw->params[i].number_value;
        }
        return fallback;
    }

    bool Bool(std::string_view id, bool fallback = false) const noexcept {
        if (!raw || !raw->params)
            return fallback;
        for (uint32_t i = 0; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id)
                return raw->params[i].bool_value != 0;
        }
        return fallback;
    }

    std::string_view String(std::string_view id, std::string_view fallback = {}) const noexcept {
        if (!raw || !raw->params)
            return fallback;
        for (uint32_t i = 0; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id)
                return raw->params[i].string_value ? std::string_view(raw->params[i].string_value) : fallback;
        }
        return fallback;
    }
};

template <typename TState>
struct AnimModifierSpec {
    std::string schemaName;
    std::string displayName;
    std::string category = "Motion";
    uint32_t transitionGroup = 0u;
    bool generatesMotion = false;
    bool requiresSequentialCache = false;
    bool showInAddMenu = true;
    std::vector<AnimModifierFieldSpec> fields;
    std::function<bool(TState&, AnimModifierEvalView&, std::string&)> evaluate;
};

class AnimModifierRegistryHandle {
public:
    template <typename TState>
    bool Register(const HostContext& host,
                  AnimModifierSpec<TState> spec,
                  std::string& error) {
        const auto* api = host.QueryInterface<ClayAnimModifierApiV1>(
            CLAY_ANIM_MODIFIER_INTERFACE_ID, CLAY_ANIM_MODIFIER_INTERFACE_VERSION);
        if (!api || !api->register_modifier) {
            error = "Host does not provide clay.anim_modifier.v1.";
            return false;
        }
        struct Holder final : IEntry {
            AnimModifierSpec<TState> spec;
            explicit Holder(AnimModifierSpec<TState> s) : spec(std::move(s)) {}
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        std::vector<ClayAnimModifierFieldDesc> cFields;
        cFields.reserve(raw->spec.fields.size());
        for (const auto& f : raw->spec.fields) {
            cFields.push_back(ClayAnimModifierFieldDesc{
                f.id.c_str(),
                f.displayName.empty() ? f.id.c_str() : f.displayName.c_str(),
                static_cast<uint32_t>(f.kind),
                f.animatable ? 1u : 0u,
                f.defaultNumber,
                f.defaultBool ? 1u : 0u,
                f.defaultString.empty() ? nullptr : f.defaultString.c_str(),
                f.hasMin ? 1u : 0u,
                f.minValue,
                f.hasMax ? 1u : 0u,
                f.maxValue,
            });
        }

        ClayAnimModifierDesc desc{};
        desc.struct_size = sizeof(ClayAnimModifierDesc);
        desc.schema_name = raw->spec.schemaName.c_str();
        desc.display_name = raw->spec.displayName.empty()
            ? raw->spec.schemaName.c_str() : raw->spec.displayName.c_str();
        desc.category = raw->spec.category.c_str();
        desc.transition_group = raw->spec.transitionGroup;
        desc.generates_motion = raw->spec.generatesMotion ? 1u : 0u;
        desc.requires_sequential_cache = raw->spec.requiresSequentialCache ? 1u : 0u;
        desc.show_in_add_menu = raw->spec.showInAddMenu ? 1u : 0u;
        desc.fields = cFields.empty() ? nullptr : cFields.data();
        desc.field_count = static_cast<uint64_t>(cFields.size());
        desc.user_data = raw;
        desc.create_instance = [](void*) -> void* { return new TState{}; };
        desc.destroy_instance = [](void*, void* inst) { delete static_cast<TState*>(inst); };
        desc.evaluate = [](void* ud, void* inst,
                           ClayAnimModifierEvalView* view,
                           ClayErrorBuffer* outErr) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            auto* st = static_cast<TState*>(inst);
            if (!h || !st || !view || !h->spec.evaluate)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                AnimModifierEvalView wrapped{view};
                std::string err;
                if (!h->spec.evaluate(*st, wrapped, err)) {
                    clay_abi_write_error(
                        outErr, err.empty() ? "Animation modifier evaluate failed." : err.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(outErr, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(outErr, "Unknown exception in animation modifier.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_modifier(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register animation modifier.";
            return false;
        }
        entries_.push_back(std::move(holder));
        return true;
    }

    void Clear() noexcept { entries_.clear(); }

private:
    struct IEntry { virtual ~IEntry() = default; };
    std::vector<std::unique_ptr<IEntry>> entries_;
};

} // namespace clay::ext
