/**
 * @file sim_solver.hpp
 * @brief Header-only C++20 RAII wrapper for clay.sim_solver.v1 (ABI 1.8).
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_sim_solver.h"
#include "clay_ext/extension.hpp"

#include <cstring>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace clay::ext {

struct SimSolverParamSpec {
    std::string id;
    std::string label;
    double defaultValue = 0.0;
    double minValue = 0.0;
    double maxValue = 1.0;
};

inline double ReadSimParam(const ClaySimStepInput& input,
                           std::string_view key,
                           double fallback) noexcept {
    if (!input.params)
        return fallback;
    for (uint64_t i = 0; i < input.param_count; ++i) {
        if (input.params[i].key_utf8 && key == input.params[i].key_utf8)
            return input.params[i].number_value;
    }
    return fallback;
}

template <typename TState>
struct SimSolverSpec {
    std::string solverId;
    std::string displayName;
    std::string category = "Simulation";
    bool participatesInTransientBake = true;
    std::vector<SimSolverParamSpec> params;

    std::function<bool(TState&, const ClaySimStepInput&, ClaySimStepOutput&, std::string&)> onReset;
    std::function<bool(TState&, const ClaySimStepInput&, ClaySimStepOutput&, std::string&)> onSubstep;
};

class SimSolverRegistryHandle {
public:
    SimSolverRegistryHandle() = default;
    ~SimSolverRegistryHandle() { Clear(); }

    SimSolverRegistryHandle(const SimSolverRegistryHandle&) = delete;
    SimSolverRegistryHandle& operator=(const SimSolverRegistryHandle&) = delete;

    template <typename TState>
    bool RegisterSolver(const HostContext& host,
                        SimSolverSpec<TState> spec,
                        std::string& error) {
        const auto* api = host.QueryInterface<ClaySimSolverApiV1>(
            CLAY_IFACE_SIM_SOLVER_V1, CLAY_IFACE_SIM_SOLVER_V1_VERSION);
        if (!api || !api->register_solver) {
            error = "Host does not support clay.sim_solver.v1 (requires ABI 1.8+).";
            return false;
        }

        struct Holder {
            SimSolverSpec<TState> spec;
            std::vector<ClaySimSolverParamDesc> rawParams;
        };
        auto holder = std::make_shared<Holder>();
        holder->spec = std::move(spec);
        holder->rawParams.reserve(holder->spec.params.size());
        for (const auto& p : holder->spec.params) {
            ClaySimSolverParamDesc rp{};
            rp.struct_size = sizeof(ClaySimSolverParamDesc);
            rp.id_utf8 = p.id.c_str();
            rp.label_utf8 = p.label.c_str();
            rp.default_value = p.defaultValue;
            rp.min_value = p.minValue;
            rp.max_value = p.maxValue;
            holder->rawParams.push_back(rp);
        }

        ClaySimSolverDesc desc{};
        desc.struct_size = sizeof(ClaySimSolverDesc);
        desc.solver_id_utf8 = holder->spec.solverId.c_str();
        desc.display_name_utf8 = holder->spec.displayName.c_str();
        desc.category_utf8 = holder->spec.category.c_str();
        desc.params = holder->rawParams.empty() ? nullptr : holder->rawParams.data();
        desc.param_count = static_cast<uint64_t>(holder->rawParams.size());
        desc.participates_in_transient_bake = holder->spec.participatesInTransientBake ? 1u : 0u;
        desc.user_data = holder.get();
        desc.create_instance = [](void*) -> void* { return new TState{}; };
        desc.destroy_instance = [](void*, void* inst) { delete static_cast<TState*>(inst); };
        desc.reset = [](void* ud, void* inst, const ClaySimStepInput* in,
                        ClaySimStepOutput* out, ClayErrorBuffer* err) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            auto* st = static_cast<TState*>(inst);
            if (!h || !st || !in || !out)
                return CLAY_STATUS_INVALID_ARGUMENT;
            if (!h->spec.onReset)
                return CLAY_STATUS_OK;
            try {
                std::string msg;
                if (!h->spec.onReset(*st, *in, *out, msg)) {
                    clay_abi_write_error(err, msg.empty() ? "Sim reset failed." : msg.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(err, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(err, "Unknown exception in sim solver reset.");
                return CLAY_STATUS_ERROR;
            }
        };
        desc.substep = [](void* ud, void* inst, const ClaySimStepInput* in,
                          ClaySimStepOutput* out, ClayErrorBuffer* err) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            auto* st = static_cast<TState*>(inst);
            if (!h || !st || !in || !out)
                return CLAY_STATUS_INVALID_ARGUMENT;
            if (!h->spec.onSubstep)
                return CLAY_STATUS_OK;
            try {
                std::string msg;
                if (!h->spec.onSubstep(*st, *in, *out, msg)) {
                    clay_abi_write_error(err, msg.empty() ? "Sim substep failed." : msg.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(err, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(err, "Unknown exception in sim solver substep.");
                return CLAY_STATUS_ERROR;
            }
        };

        char errText[512]{};
        ClayErrorBuffer errBuf{errText, sizeof(errText)};
        if (api->register_solver(host.Owner(), &desc, &errBuf) != CLAY_STATUS_OK) {
            error = errText[0] ? errText : "register_solver failed.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();
        registeredIds_.push_back(holder->spec.solverId);
        keepAlive_.push_back(std::move(holder));
        return true;
    }

    void Clear() {
        if (api_ && api_->unregister_solver && owner_) {
            for (const auto& id : registeredIds_)
                api_->unregister_solver(owner_, id.c_str());
        }
        registeredIds_.clear();
        keepAlive_.clear();
    }

private:
    const ClaySimSolverApiV1* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> registeredIds_;
    std::vector<std::shared_ptr<void>> keepAlive_;
};

} // namespace clay::ext
