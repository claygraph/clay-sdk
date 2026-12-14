/**
 * @file clay_ext/rig_solver.hpp
 * @brief C++20 rig solver & behavior-function wrapper over clay_abi/clay_rig_solver.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_rig_solver.h"
#include "clay_ext/extension.hpp"

#include <cstring>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct RigPoseEvalView {
    ClayRigPoseEvalView* raw = nullptr;

    uint32_t JointCount() const noexcept { return raw ? raw->joint_count : 0u; }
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
    std::string_view JointName(uint32_t i) const noexcept {
        return (raw && raw->joint_names && i < raw->joint_count && raw->joint_names[i])
            ? std::string_view(raw->joint_names[i])
            : std::string_view{};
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
    double TimeSeconds() const noexcept { return raw ? raw->time_seconds : 0.0; }
    double DeltaTimeSeconds() const noexcept { return raw ? raw->delta_time_seconds : 0.0; }
    float Weight() const noexcept { return raw ? raw->weight : 1.0f; }
};

struct RigPoseSolverSpec {
    std::string solverId;
    std::string displayName;
    std::string description;
    std::function<bool(RigPoseEvalView&, std::string&)> evaluate;
};

template <typename TInput, typename TOutput>
struct BehaviorFunctionSpec {
    std::string stableId;
    uint32_t abiVersion = 1u;
    std::function<bool(const TInput&, TOutput&)> invoke;
};

class RigSolverRegistryHandle {
public:
    template <typename TInput, typename TOutput>
    bool RegisterBehaviorFunction(const HostContext& host,
                                  BehaviorFunctionSpec<TInput, TOutput> spec,
                                  std::string& error) {
        static_assert(std::is_standard_layout_v<TInput>, "Behavior function input must be standard layout.");
        static_assert(std::is_standard_layout_v<TOutput>, "Behavior function output must be standard layout.");
        const auto* api = host.QueryInterface<ClayRigSolverApiV1>(
            CLAY_RIG_SOLVER_INTERFACE_ID, CLAY_RIG_SOLVER_INTERFACE_VERSION);
        if (!api || !api->register_behavior_function) {
            error = "Host does not provide clay.rig_solver.v1.";
            return false;
        }
        struct Holder final : IEntry {
            BehaviorFunctionSpec<TInput, TOutput> spec;
            explicit Holder(BehaviorFunctionSpec<TInput, TOutput> s) : spec(std::move(s)) {}
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        ClayBehaviorFunctionDesc desc{};
        desc.struct_size = sizeof(ClayBehaviorFunctionDesc);
        desc.stable_id = raw->spec.stableId.c_str();
        desc.abi_version = raw->spec.abiVersion;
        desc.input_bytes = static_cast<uint32_t>(sizeof(TInput));
        desc.output_bytes = static_cast<uint32_t>(sizeof(TOutput));
        desc.user_data = raw;
        desc.invoke = [](void* ud, const void* inPtr, uint32_t inBytes,
                         void* outPtr, uint32_t outBytes) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !h->spec.invoke || !inPtr || !outPtr ||
                inBytes != sizeof(TInput) || outBytes != sizeof(TOutput)) {
                return 0;
            }
            try {
                return h->spec.invoke(*static_cast<const TInput*>(inPtr),
                                      *static_cast<TOutput*>(outPtr)) ? 1 : 0;
            } catch (...) {
                return 0;
            }
        };

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_behavior_function(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register behavior function.";
            return false;
        }
        entries_.push_back(std::move(holder));
        return true;
    }

    bool RegisterPoseSolver(const HostContext& host,
                            RigPoseSolverSpec spec,
                            std::string& error) {
        const auto* api = host.QueryInterface<ClayRigSolverApiV1>(
            CLAY_RIG_SOLVER_INTERFACE_ID, CLAY_RIG_SOLVER_INTERFACE_VERSION);
        if (!api || !api->register_pose_solver) {
            error = "Host does not provide clay.rig_solver.v1.";
            return false;
        }
        struct Holder final : IEntry {
            RigPoseSolverSpec spec;
            explicit Holder(RigPoseSolverSpec s) : spec(std::move(s)) {}
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        ClayRigPoseSolverDesc desc{};
        desc.struct_size = sizeof(ClayRigPoseSolverDesc);
        desc.solver_id = raw->spec.solverId.c_str();
        desc.display_name = raw->spec.displayName.empty()
            ? raw->spec.solverId.c_str() : raw->spec.displayName.c_str();
        desc.description = raw->spec.description.c_str();
        desc.user_data = raw;
        desc.evaluate = [](void* ud, ClayRigPoseEvalView* view,
                           ClayErrorBuffer* outErr) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !view || !h->spec.evaluate)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                RigPoseEvalView wrapped{view};
                std::string err;
                if (!h->spec.evaluate(wrapped, err)) {
                    clay_abi_write_error(outErr, err.empty() ? "Pose solver failed." : err.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(outErr, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(outErr, "Unknown exception in pose solver.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_pose_solver(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register pose solver.";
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
