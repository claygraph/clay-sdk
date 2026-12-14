/**
 * @file clay_ext/retarget.hpp
 * @brief C++20 retarget post-solve modifier wrapper over clay_abi/clay_retarget.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_retarget.h"
#include "clay_ext/extension.hpp"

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
    double defaultValue = 0.0;
    double minValue = -1e9;
    double maxValue = 1e9;
};

struct RetargetEvalView {
    ClayRetargetEvalView* raw = nullptr;

    double TimeSeconds() const noexcept { return raw ? raw->time_seconds : 0.0; }
    double DeltaTimeSeconds() const noexcept { return raw ? raw->delta_time_seconds : 0.0; }
    float Strength() const noexcept { return raw ? raw->strength : 1.0f; }

    uint32_t SourceJointCount() const noexcept { return raw ? raw->source_joint_count : 0u; }
    uint32_t TargetJointCount() const noexcept { return raw ? raw->target_joint_count : 0u; }
    double SourceMetersPerUnit() const noexcept { return raw ? raw->source_meters_per_unit : 1.0; }
    double TargetMetersPerUnit() const noexcept { return raw ? raw->target_meters_per_unit : 1.0; }

    std::string_view SourceJointName(uint32_t i) const noexcept {
        return (raw && raw->source_joint_names && i < raw->source_joint_count && raw->source_joint_names[i])
            ? std::string_view(raw->source_joint_names[i]) : std::string_view{};
    }
    std::string_view TargetJointName(uint32_t i) const noexcept {
        return (raw && raw->target_joint_names && i < raw->target_joint_count && raw->target_joint_names[i])
            ? std::string_view(raw->target_joint_names[i]) : std::string_view{};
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
        if (!raw || !raw->param_names || !raw->param_values)
            return fallback;
        for (uint32_t i = 0; i < raw->param_count; ++i) {
            if (raw->param_names[i] && name == raw->param_names[i])
                return raw->param_values[i];
        }
        return fallback;
    }
};

struct RetargetModifierSpec {
    std::string id;
    std::string displayName;
    std::string description;
    int32_t priority = 100;
    std::vector<RetargetParamSpec> params;
    std::function<bool(RetargetEvalView&, std::string&)> evaluate;
};

class RetargetRegistryHandle {
public:
    bool Register(const HostContext& host,
                  RetargetModifierSpec spec,
                  std::string& error) {
        const auto* api = host.QueryInterface<ClayRetargetApiV1>(
            CLAY_RETARGET_INTERFACE_ID, CLAY_RETARGET_INTERFACE_VERSION);
        if (!api || !api->register_modifier) {
            error = "Host does not provide clay.retarget.v1.";
            return false;
        }
        auto holder = std::make_unique<RetargetModifierSpec>(std::move(spec));
        auto* raw = holder.get();

        std::vector<ClayRetargetParamDesc> cParams;
        cParams.reserve(raw->params.size());
        for (const auto& p : raw->params) {
            cParams.push_back(ClayRetargetParamDesc{
                p.id.c_str(),
                p.label.empty() ? p.id.c_str() : p.label.c_str(),
                p.units.c_str(),
                static_cast<uint32_t>(p.kind),
                p.defaultValue,
                p.minValue,
                p.maxValue,
            });
        }

        ClayRetargetModifierDesc desc{};
        desc.struct_size = sizeof(ClayRetargetModifierDesc);
        desc.id = raw->id.c_str();
        desc.display_name = raw->displayName.empty()
            ? raw->id.c_str() : raw->displayName.c_str();
        desc.description = raw->description.c_str();
        desc.priority = raw->priority;
        desc.params = cParams.empty() ? nullptr : cParams.data();
        desc.param_count = static_cast<uint64_t>(cParams.size());
        desc.user_data = raw;
        desc.evaluate = [](void* ud, ClayRetargetEvalView* view,
                           ClayErrorBuffer* outErr) -> int32_t {
            auto* s = static_cast<RetargetModifierSpec*>(ud);
            if (!s || !view || !s->evaluate)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                RetargetEvalView wrapped{view};
                std::string err;
                if (!s->evaluate(wrapped, err)) {
                    clay_abi_write_error(
                        outErr, err.empty() ? "Retarget modifier failed." : err.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(outErr, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(outErr, "Unknown exception in retarget modifier.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_modifier(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register retarget modifier.";
            return false;
        }
        entries_.push_back(std::move(holder));
        return true;
    }

    void Clear() noexcept { entries_.clear(); }

private:
    std::vector<std::unique_ptr<RetargetModifierSpec>> entries_;
};

} // namespace clay::ext
