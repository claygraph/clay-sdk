/**
 * @file clay_ext/rig_solver.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.rig_solver" (Host ABI 1.0).
 *
 * Wraps behavior functions, stateful/stateless rig pose solvers, and explicit
 * per-rig solver instances with full move semantics and automatic RAII cleanup.
 */
#pragma once

#include "clay_abi/clay_rig_solver.h"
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
#include <type_traits>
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

    double TimeSeconds() const noexcept { return raw ? raw->time_seconds : 0.0; }
    double DeltaTimeSeconds() const noexcept { return raw ? raw->delta_time_seconds : 0.0; }
    float Weight() const noexcept { return raw ? raw->weight : 1.0f; }
};

template <typename TInput, typename TOutput>
struct BehaviorFunctionSpec {
    std::string stableId;
    uint32_t abiVersion = CLAY_ABI_VERSION;
    std::function<bool(const TInput&, TOutput&)> invoke;
    std::function<void(uint32_t invocationIndex, bool success)> complete;
};

template <typename TState>
struct RigPoseSolverSpec {
    std::string solverId;
    std::string displayName;
    std::string description;
    std::function<void(TState&)> resetState;
    std::function<bool(TState&, RigPoseEvalView&, bool isReset, std::string&)> evaluate;
};

struct StatelessRigPoseSolverSpec {
    std::string solverId;
    std::string displayName;
    std::string description;
    std::function<bool(RigPoseEvalView&, bool isReset, std::string&)> evaluate;
};

/** Movable RAII handle owning one host-managed per-rig pose solver instance. */
class RigSolverInstance {
public:
    RigSolverInstance() = default;

    RigSolverInstance(const ClayRigSolverApi* api,
                      ClayOwnerToken owner,
                      ClayRigSolverInstanceHandle handle) noexcept
        : api_(api), owner_(owner), handle_(handle) {}

    ~RigSolverInstance() { Release(); }

    RigSolverInstance(const RigSolverInstance&) = delete;
    RigSolverInstance& operator=(const RigSolverInstance&) = delete;

    RigSolverInstance(RigSolverInstance&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    RigSolverInstance& operator=(RigSolverInstance&& other) noexcept {
        if (this != &other) {
            Release();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr && owner_ != nullptr && handle_ != CLAY_INVALID_HANDLE;
    }

    explicit operator bool() const noexcept { return Valid(); }
    ClayRigSolverInstanceHandle RawHandle() const noexcept { return handle_; }

    bool Reset() const noexcept {
        if (!Valid() || !api_->reset_solver_instance) {
            return false;
        }
        return api_->reset_solver_instance(owner_, handle_) == CLAY_OK;
    }

    bool Evaluate(ClayRigPoseEvalView& view,
                  bool isReset,
                  std::string& error) const {
        if (!Valid() || !api_->evaluate_solver_instance) {
            error = "Rig solver instance is invalid.";
            return false;
        }
        ClayRigPoseEvalView copy = view;
        if (copy.struct_size == 0u) {
            copy.struct_size = sizeof(ClayRigPoseEvalView);
        }
        ErrorScope err;
        if (api_->evaluate_solver_instance(
                owner_, handle_, &copy, isReset ? CLAY_TRUE : CLAY_FALSE, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "evaluate_solver_instance failed.");
            return false;
        }
        return true;
    }

    void Release() noexcept {
        if (api_ && owner_ && handle_ != CLAY_INVALID_HANDLE && api_->destroy_solver_instance) {
            (void)api_->destroy_solver_instance(owner_, handle_);
        }
        api_ = nullptr;
        owner_ = nullptr;
        handle_ = CLAY_INVALID_HANDLE;
    }

private:
    const ClayRigSolverApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClayRigSolverInstanceHandle handle_ = CLAY_INVALID_HANDLE;
};

/** Movable RAII registry for rig pose solvers and behavior functions. */
class RigSolverRegistry {
public:
    RigSolverRegistry() = default;

    RigSolverRegistry(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit RigSolverRegistry(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~RigSolverRegistry() { Clear(); }

    RigSolverRegistry(const RigSolverRegistry&) = delete;
    RigSolverRegistry& operator=(const RigSolverRegistry&) = delete;

    RigSolverRegistry(RigSolverRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          solverIds_(std::move(other.solverIds_)),
          behaviorIds_(std::move(other.behaviorIds_)),
          entries_(std::move(other.entries_)) {}

    RigSolverRegistry& operator=(RigSolverRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            solverIds_ = std::move(other.solverIds_);
            behaviorIds_ = std::move(other.behaviorIds_);
            entries_ = std::move(other.entries_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayRigSolverApi) &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayRigSolverApi* RawApi() const noexcept { return api_; }

    template <typename TInput, typename TOutput>
    bool RegisterBehaviorFunction(BehaviorFunctionSpec<TInput, TOutput> spec,
                                  std::string& error) {
        static_assert(std::is_standard_layout_v<TInput>,
                      "Behavior function input must be standard layout.");
        static_assert(std::is_standard_layout_v<TOutput>,
                      "Behavior function output must be standard layout.");
        if (!Valid() || !api_->register_behavior_function) {
            error = "Host does not provide clay.rig_solver.";
            return false;
        }
        if (spec.stableId.empty() || !spec.invoke) {
            error = "BehaviorFunctionSpec requires stableId and invoke callback.";
            return false;
        }

        struct Holder final : IEntry {
            BehaviorFunctionSpec<TInput, TOutput> spec;
            explicit Holder(BehaviorFunctionSpec<TInput, TOutput> s) : spec(std::move(s)) {}
            std::string_view Key() const noexcept override { return spec.stableId; }
            bool IsSolver() const noexcept override { return false; }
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
                         void* outPtr, uint32_t outBytes) -> ClayBool {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !h->spec.invoke || !inPtr || !outPtr ||
                inBytes != sizeof(TInput) || outBytes != sizeof(TOutput)) {
                return CLAY_FALSE;
            }
            try {
                return h->spec.invoke(*static_cast<const TInput*>(inPtr),
                                      *static_cast<TOutput*>(outPtr))
                           ? CLAY_TRUE
                           : CLAY_FALSE;
            } catch (...) {
                return CLAY_FALSE;
            }
        };
        if (raw->spec.complete) {
            desc.complete = [](void* ud, uint32_t invocationIndex, ClayBool success) {
                auto* h = static_cast<Holder*>(ud);
                if (!h || !h->spec.complete) {
                    return;
                }
                try {
                    h->spec.complete(invocationIndex, success != CLAY_FALSE);
                } catch (...) {
                }
            };
        }

        ErrorScope err;
        if (api_->register_behavior_function(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "Failed to register behavior function.");
            return false;
        }
        behaviorIds_.push_back(raw->spec.stableId);
        entries_.push_back(std::move(holder));
        return true;
    }

    template <typename TInput, typename TOutput>
    bool RegisterBehaviorFunction(const HostContext& host,
                                  BehaviorFunctionSpec<TInput, TOutput> spec,
                                  std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterBehaviorFunction(std::move(spec), error);
    }

    bool UnregisterBehaviorFunction(std::string_view stableId) noexcept {
        if (!Valid() || !api_->unregister_behavior_function || stableId.empty()) {
            return false;
        }
        const std::string idStr(stableId);
        const ClayStatus status = api_->unregister_behavior_function(owner_, idStr.c_str());
        behaviorIds_.erase(std::remove(behaviorIds_.begin(), behaviorIds_.end(), idStr),
                           behaviorIds_.end());
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const std::unique_ptr<IEntry>& e) {
                               return e && !e->IsSolver() && e->Key() == idStr;
                           }),
            entries_.end());
        return status == CLAY_OK;
    }

    template <typename TState>
    bool RegisterPoseSolver(RigPoseSolverSpec<TState> spec, std::string& error) {
        if (!Valid() || !api_->register_pose_solver) {
            error = "Host does not provide clay.rig_solver.";
            return false;
        }
        if (spec.solverId.empty() || !spec.evaluate) {
            error = "RigPoseSolverSpec requires solverId and evaluate callback.";
            return false;
        }

        struct Holder final : IEntry {
            RigPoseSolverSpec<TState> spec;
            explicit Holder(RigPoseSolverSpec<TState> s) : spec(std::move(s)) {}
            std::string_view Key() const noexcept override { return spec.solverId; }
            bool IsSolver() const noexcept override { return true; }
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        ClayRigPoseSolverDesc desc{};
        desc.struct_size = sizeof(ClayRigPoseSolverDesc);
        desc.solver_id = raw->spec.solverId.c_str();
        desc.display_name = raw->spec.displayName.empty()
                                ? raw->spec.solverId.c_str()
                                : raw->spec.displayName.c_str();
        desc.description = raw->spec.description.c_str();
        desc.user_data = raw;
        desc.create_instance = [](void*) -> void* {
            try {
                return new TState();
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
        desc.evaluate = [](void* ud, void* inst, ClayRigPoseEvalView* view,
                           ClayBool isReset, ClayErrorBuffer* outErr) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            auto* st = static_cast<TState*>(inst);
            if (!h || !st || !view || !h->spec.evaluate) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                RigPoseEvalView wrapped{view};
                std::string err;
                if (!h->spec.evaluate(*st, wrapped, isReset != CLAY_FALSE, err)) {
                    clay_write_error(outErr, err.empty() ? "Pose solver failed." : err.c_str());
                    return CLAY_ERR_UNKNOWN;
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(outErr, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(outErr, "Unknown exception in pose solver.");
                return CLAY_ERR_UNKNOWN;
            }
        };

        ErrorScope err;
        if (api_->register_pose_solver(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "Failed to register pose solver.");
            return false;
        }
        solverIds_.push_back(raw->spec.solverId);
        entries_.push_back(std::move(holder));
        return true;
    }

    template <typename TState>
    bool RegisterPoseSolver(const HostContext& host,
                            RigPoseSolverSpec<TState> spec,
                            std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterPoseSolver(std::move(spec), error);
    }

    bool RegisterPoseSolver(StatelessRigPoseSolverSpec spec, std::string& error) {
        struct EmptyState {};
        RigPoseSolverSpec<EmptyState> adapted;
        adapted.solverId = std::move(spec.solverId);
        adapted.displayName = std::move(spec.displayName);
        adapted.description = std::move(spec.description);
        adapted.evaluate = [fn = std::move(spec.evaluate)](
                               EmptyState&, RigPoseEvalView& view, bool isReset, std::string& err) {
            return fn ? fn(view, isReset, err) : false;
        };
        return RegisterPoseSolver<EmptyState>(std::move(adapted), error);
    }

    bool RegisterPoseSolver(const HostContext& host,
                            StatelessRigPoseSolverSpec spec,
                            std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterPoseSolver(std::move(spec), error);
    }

    bool UnregisterPoseSolver(std::string_view solverId) noexcept {
        if (!Valid() || !api_->unregister_pose_solver || solverId.empty()) {
            return false;
        }
        const std::string idStr(solverId);
        const ClayStatus status = api_->unregister_pose_solver(owner_, idStr.c_str());
        solverIds_.erase(std::remove(solverIds_.begin(), solverIds_.end(), idStr),
                         solverIds_.end());
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const std::unique_ptr<IEntry>& e) {
                               return e && e->IsSolver() && e->Key() == idStr;
                           }),
            entries_.end());
        return status == CLAY_OK;
    }

    bool ResetPoseSolverState(std::string_view solverId) const noexcept {
        if (!Valid() || !api_->reset_pose_solver_state || solverId.empty()) {
            return false;
        }
        const std::string idStr(solverId);
        return api_->reset_pose_solver_state(owner_, idStr.c_str()) == CLAY_OK;
    }

    bool ResetPoseSolverState(const HostContext& host, std::string_view solverId) noexcept {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return ResetPoseSolverState(solverId);
    }

    RigSolverInstance CreateSolverInstance(std::string_view solverId,
                                           std::string& error) const {
        if (!Valid() || !api_->create_solver_instance || solverId.empty()) {
            error = "Host does not provide clay.rig_solver instance creation.";
            return {};
        }
        const std::string idStr(solverId);
        ClayRigSolverInstanceHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        if (api_->create_solver_instance(owner_, idStr.c_str(), &handle, err.Raw()) != CLAY_OK ||
            handle == CLAY_INVALID_HANDLE) {
            err.AssignTo(error, "create_solver_instance failed.");
            return {};
        }
        return RigSolverInstance(api_, owner_, handle);
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_pose_solver) {
                for (auto it = solverIds_.rbegin(); it != solverIds_.rend(); ++it) {
                    (void)api_->unregister_pose_solver(owner_, it->c_str());
                }
            }
            if (api_->unregister_behavior_function) {
                for (auto it = behaviorIds_.rbegin(); it != behaviorIds_.rend(); ++it) {
                    (void)api_->unregister_behavior_function(owner_, it->c_str());
                }
            }
        }
        solverIds_.clear();
        behaviorIds_.clear();
        entries_.clear();
    }

private:
    struct IEntry {
        virtual ~IEntry() = default;
        virtual std::string_view Key() const noexcept = 0;
        virtual bool IsSolver() const noexcept = 0;
    };

    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayRigSolverApi*>(
                host->query_interface(host, CLAY_IFACE_RIG_SOLVER, CLAY_ABI_VERSION));
        }
    }

    const ClayRigSolverApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> solverIds_;
    std::vector<std::string> behaviorIds_;
    std::vector<std::unique_ptr<IEntry>> entries_;
};

} // namespace clay::ext
