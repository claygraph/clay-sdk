/**
 * @file clay_ext/anim_modifier.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.anim_modifier" (Host ABI 1.0).
 *
 * Wraps 100% of ClayAnimModifierApi and ClayAnimModifierEvalView callbacks with
 * full move semantics and destructor-safe RAII unregistration.
 */
#pragma once

#include "clay_abi/clay_anim_modifier.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <bit>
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
    double CompositionTimeCode() const noexcept { return raw ? raw->composition_time_code : 0.0; }
    double StartTimeCode() const noexcept { return raw ? raw->start_time_code : 0.0; }
    double EndTimeCode() const noexcept { return raw ? raw->end_time_code : 0.0; }
    double TimeCodesPerSecond() const noexcept { return raw ? raw->time_codes_per_second : 24.0; }
    float Influence() const noexcept { return raw ? raw->influence : 1.0f; }
    bool ResetState() const noexcept { return raw && raw->reset_state != CLAY_FALSE; }

    uint32_t JointCount() const noexcept { return raw ? raw->joint_count : 0u; }

    std::string_view JointName(uint32_t i) const noexcept {
        return (raw && raw->joint_names && i < raw->joint_count && raw->joint_names[i])
                   ? std::string_view(raw->joint_names[i])
                   : std::string_view{};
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
        return raw && raw->has_root_transform != CLAY_FALSE && raw->in_out_root_transform != nullptr;
    }

    ClayTransform* RootTransform() const noexcept {
        return HasRootTransform() ? raw->in_out_root_transform : nullptr;
    }

    void MarkRootTransformModified() noexcept {
        if (raw) {
            raw->root_transform_modified = CLAY_TRUE;
        }
    }

    double Number(std::string_view id, double fallback = 0.0) const noexcept {
        if (!raw || !raw->params) {
            return fallback;
        }
        for (uint32_t i = 0u; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id) {
                return raw->params[i].number_value;
            }
        }
        return fallback;
    }

    bool Bool(std::string_view id, bool fallback = false) const noexcept {
        if (!raw || !raw->params) {
            return fallback;
        }
        for (uint32_t i = 0u; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id) {
                return raw->params[i].bool_value != CLAY_FALSE;
            }
        }
        return fallback;
    }

    std::string_view String(std::string_view id, std::string_view fallback = {}) const noexcept {
        if (!raw || !raw->params) {
            return fallback;
        }
        for (uint32_t i = 0u; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id) {
                return raw->params[i].string_value
                           ? std::string_view(raw->params[i].string_value)
                           : fallback;
            }
        }
        return fallback;
    }

    bool SampleInputAt(double timeCode,
                       std::vector<ClayTransform>& outLocal,
                       ClayTransform* outRoot = nullptr,
                       std::string* error = nullptr) const {
        outLocal.clear();
        if (!raw || !raw->sample_input_at || !raw->host_ctx) {
            return false;
        }
        struct Capture {
            std::vector<ClayTransform>* local;
            ClayTransform* root;
        } cap{&outLocal, outRoot};
        auto visitor = [](void* ud, const ClayTransform* pose, uint32_t count,
                          const ClayTransform* root) -> ClayStatus {
            auto* c = static_cast<Capture*>(ud);
            try {
                if (pose && count > 0u) {
                    c->local->assign(pose, pose + count);
                }
                if (root && c->root) {
                    *c->root = *root;
                }
                return CLAY_OK;
            } catch (...) {
                return CLAY_ERR_OUT_OF_MEMORY;
            }
        };
        ErrorScope err;
        if (raw->sample_input_at(raw->host_ctx, timeCode, &cap, +visitor, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "sample_input_at failed.");
            return false;
        }
        return true;
    }

    bool ApplyInputSample(double timeCode, std::string* error = nullptr) const {
        if (!raw || !raw->apply_input_sample || !raw->host_ctx) {
            return false;
        }
        ErrorScope err;
        if (raw->apply_input_sample(raw->host_ctx, timeCode, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "apply_input_sample failed.");
            return false;
        }
        return true;
    }

    bool SampleUpstream(double timeCode,
                        std::vector<ClayTransform>& outLocal,
                        ClayTransform* outRoot = nullptr,
                        std::string* error = nullptr) const {
        outLocal.clear();
        if (!raw || !raw->sample_upstream || !raw->host_ctx) {
            return false;
        }
        struct Capture {
            std::vector<ClayTransform>* local;
            ClayTransform* root;
        } cap{&outLocal, outRoot};
        auto visitor = [](void* ud, const ClayTransform* pose, uint32_t count,
                          const ClayTransform* root) -> ClayStatus {
            auto* c = static_cast<Capture*>(ud);
            try {
                if (pose && count > 0u) {
                    c->local->assign(pose, pose + count);
                }
                if (root && c->root) {
                    *c->root = *root;
                }
                return CLAY_OK;
            } catch (...) {
                return CLAY_ERR_OUT_OF_MEMORY;
            }
        };
        ErrorScope err;
        if (raw->sample_upstream(raw->host_ctx, timeCode, &cap, +visitor, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "sample_upstream failed.");
            return false;
        }
        return true;
    }

    bool ReadWorldPose(const char* primPath,
                       const char* jointName,
                       ClayTransform& outWorld) const noexcept {
        return raw && raw->read_world_pose && raw->host_ctx &&
               raw->read_world_pose(raw->host_ctx, primPath, jointName, &outWorld) == CLAY_OK;
    }

    bool SetWorldRotation(const char* primPath,
                          const char* jointName,
                          ClayQuat worldRot) const noexcept {
        return raw && raw->set_world_rotation && raw->host_ctx &&
               raw->set_world_rotation(raw->host_ctx, primPath, jointName, worldRot) == CLAY_OK;
    }

    bool ReadWorldReference(int32_t refIndex, ClayTransform& outWorld) const noexcept {
        return raw && raw->read_world_reference && raw->host_ctx &&
               raw->read_world_reference(raw->host_ctx, refIndex, &outWorld) == CLAY_OK;
    }
};

inline void AppendCacheBindingNumber(std::string& out, double value) {
    out += std::to_string(std::bit_cast<uint64_t>(value));
    out.push_back(';');
}

inline void AppendCacheBindingText(std::string& out, std::string_view value) {
    AppendCacheBindingNumber(out, static_cast<double>(value.size()));
    out.append(value);
}

struct AnimModifierPrepareView {
    const ClayAnimModifierPrepareView* raw = nullptr;

    double FramesPerSecond() const noexcept { return raw ? raw->frames_per_second : 24.0; }
    double StartTimeCode() const noexcept { return raw ? raw->start_time_code : 0.0; }
    double EndTimeCode() const noexcept { return raw ? raw->end_time_code : 0.0; }
    double TimeCodesPerSecond() const noexcept { return raw ? raw->time_codes_per_second : 24.0; }

    std::span<const ClayAnimModifierParamValue> Params() const noexcept {
        return (raw && raw->params && raw->param_count > 0u)
                   ? std::span<const ClayAnimModifierParamValue>(raw->params, raw->param_count)
                   : std::span<const ClayAnimModifierParamValue>{};
    }

    double Number(std::string_view id, double fallback = 0.0) const noexcept {
        if (!raw || !raw->params) {
            return fallback;
        }
        for (uint32_t i = 0u; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id) {
                return raw->params[i].number_value;
            }
        }
        return fallback;
    }

    bool Bool(std::string_view id, bool fallback = false) const noexcept {
        if (!raw || !raw->params) {
            return fallback;
        }
        for (uint32_t i = 0u; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id) {
                return raw->params[i].bool_value != CLAY_FALSE;
            }
        }
        return fallback;
    }

    std::string_view String(std::string_view id, std::string_view fallback = {}) const noexcept {
        if (!raw || !raw->params) {
            return fallback;
        }
        for (uint32_t i = 0u; i < raw->param_count; ++i) {
            if (raw->params[i].id && id == raw->params[i].id) {
                return raw->params[i].string_value
                           ? std::string_view(raw->params[i].string_value)
                           : fallback;
            }
        }
        return fallback;
    }
};

template <typename TState>
struct AnimModifierSpec {
    std::string schemaName;
    std::string displayName;
    std::string category = "Motion";
    ClayAnimModifierOutputMode outputMode = CLAY_ANIM_OUTPUT_POSE_DELTA;
    uint32_t transitionGroup = 0u;
    bool generatesMotion = false;
    bool requiresSequentialCache = false;
    bool usesHistory = false;
    bool usesPoseAccess = false;
    bool samplesParameters = false;
    bool supportsTransitions = false;
    bool smoothCachedSkeleton = true;
    bool showInAddMenu = true;
    std::vector<AnimModifierFieldSpec> fields;

    std::function<bool(TState&, const AnimModifierPrepareView&,
                       std::string& outCacheRevision, std::string& err)> prepare;
    std::function<void(const TState&, std::string& outBindings)> appendCacheBindings;
    std::function<void(TState&)> freeze;
    std::function<double(TState&, double startTc, double endTc, double tcps, double tc,
                         std::span<const ClayAnimModifierParamValue>)> cacheSampleTime;
    std::function<bool(TState&, double startTc, double endTc, double tcps,
                       std::span<const ClayAnimModifierParamValue>,
                       std::vector<double>& outEvents, std::string& err)> appendCacheEvents;
    std::function<bool(TState&, double startTc, double endTc, double tcps,
                       std::span<const ClayAnimModifierParamValue>,
                       std::span<const double> inputEvents,
                       std::vector<double>& outEvents, std::string& err)> appendInputCacheEvents;
    std::function<bool(TState&, AnimModifierEvalView&, std::string&)> evaluate;
};

/** Movable, destructor-safe RAII registry for Animation Mixer modifiers. */
class AnimModifierRegistry {
public:
    AnimModifierRegistry() = default;

    AnimModifierRegistry(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit AnimModifierRegistry(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~AnimModifierRegistry() { Clear(); }

    AnimModifierRegistry(const AnimModifierRegistry&) = delete;
    AnimModifierRegistry& operator=(const AnimModifierRegistry&) = delete;

    AnimModifierRegistry(AnimModifierRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          schemaNames_(std::move(other.schemaNames_)),
          entries_(std::move(other.entries_)) {}

    AnimModifierRegistry& operator=(AnimModifierRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            schemaNames_ = std::move(other.schemaNames_);
            entries_ = std::move(other.entries_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayAnimModifierApi) &&
               api_->register_modifier != nullptr &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayAnimModifierApi* RawApi() const noexcept { return api_; }

    template <typename TState>
    bool Register(AnimModifierSpec<TState> spec, std::string& error) {
        if (!Valid()) {
            error = "Host does not provide clay.anim_modifier.";
            return false;
        }
        if (spec.schemaName.empty() || !spec.evaluate) {
            error = "AnimModifierSpec requires schemaName and evaluate callback.";
            return false;
        }

        struct Holder final : IEntry {
            AnimModifierSpec<TState> spec;
            explicit Holder(AnimModifierSpec<TState> s) : spec(std::move(s)) {}
            std::string_view Key() const noexcept override { return spec.schemaName; }
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        std::vector<ClayAnimModifierFieldDesc> cFields;
        cFields.reserve(raw->spec.fields.size());
        for (const auto& f : raw->spec.fields) {
            ClayAnimModifierFieldDesc cf{};
            cf.struct_size = sizeof(ClayAnimModifierFieldDesc);
            cf.id = f.id.c_str();
            cf.display_name = f.displayName.empty() ? f.id.c_str() : f.displayName.c_str();
            cf.kind = static_cast<uint32_t>(f.kind);
            cf.animatable = f.animatable ? CLAY_TRUE : CLAY_FALSE;
            cf.default_bool = f.defaultBool ? CLAY_TRUE : CLAY_FALSE;
            cf.has_min = f.hasMin ? CLAY_TRUE : CLAY_FALSE;
            cf.has_max = f.hasMax ? CLAY_TRUE : CLAY_FALSE;
            cf.default_number = f.defaultNumber;
            cf.default_string = f.defaultString.empty() ? nullptr : f.defaultString.c_str();
            cf.min_value = f.minValue;
            cf.max_value = f.maxValue;
            cFields.push_back(cf);
        }

        ClayAnimModifierDesc desc{};
        desc.struct_size = sizeof(ClayAnimModifierDesc);
        desc.schema_name = raw->spec.schemaName.c_str();
        desc.display_name = raw->spec.displayName.empty()
                                ? raw->spec.schemaName.c_str()
                                : raw->spec.displayName.c_str();
        desc.category = raw->spec.category.c_str();
        desc.output_mode = static_cast<uint32_t>(raw->spec.outputMode);
        desc.transition_group = raw->spec.transitionGroup;
        desc.generates_motion = raw->spec.generatesMotion ? CLAY_TRUE : CLAY_FALSE;
        desc.requires_sequential_cache = raw->spec.requiresSequentialCache ? CLAY_TRUE : CLAY_FALSE;
        desc.uses_history = raw->spec.usesHistory ? CLAY_TRUE : CLAY_FALSE;
        desc.uses_pose_access = raw->spec.usesPoseAccess ? CLAY_TRUE : CLAY_FALSE;
        desc.samples_parameters = raw->spec.samplesParameters ? CLAY_TRUE : CLAY_FALSE;
        desc.supports_transitions = raw->spec.supportsTransitions ? CLAY_TRUE : CLAY_FALSE;
        desc.smooth_cached_skeleton = raw->spec.smoothCachedSkeleton ? CLAY_TRUE : CLAY_FALSE;
        desc.show_in_add_menu = raw->spec.showInAddMenu ? CLAY_TRUE : CLAY_FALSE;
        desc.fields = cFields.empty() ? nullptr : cFields.data();
        desc.field_count = static_cast<uint64_t>(cFields.size());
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

        if (raw->spec.freeze) {
            desc.freeze = [](void* ud, void* inst) {
                auto* h = static_cast<Holder*>(ud);
                auto* st = static_cast<TState*>(inst);
                if (!h || !st || !h->spec.freeze) {
                    return;
                }
                try {
                    h->spec.freeze(*st);
                } catch (...) {
                }
            };
        }

        if (raw->spec.cacheSampleTime) {
            desc.cache_sample_time = [](void* ud, void* inst, double s, double e, double tcps,
                                        double tc, const ClayAnimModifierParamValue* p,
                                        uint32_t n) -> double {
                auto* h = static_cast<Holder*>(ud);
                auto* st = static_cast<TState*>(inst);
                if (!h || !st || !h->spec.cacheSampleTime) {
                    return tc;
                }
                try {
                    return h->spec.cacheSampleTime(
                        *st, s, e, tcps, tc,
                        std::span<const ClayAnimModifierParamValue>(p, n));
                } catch (...) {
                    return tc;
                }
            };
        }

        if (raw->spec.appendCacheEvents) {
            desc.append_cache_events = [](void* ud, void* inst, double s, double e, double tcps,
                                          const ClayAnimModifierParamValue* p, uint32_t n,
                                          const ClayAnimModifierCacheEventSink* sink,
                                          ClayErrorBuffer* outErr) -> ClayStatus {
                auto* h = static_cast<Holder*>(ud);
                auto* st = static_cast<TState*>(inst);
                if (!h || !st || !sink || !sink->add_event) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::vector<double> evs;
                    std::string err;
                    if (!h->spec.appendCacheEvents(
                            *st, s, e, tcps,
                            std::span<const ClayAnimModifierParamValue>(p, n),
                            evs, err)) {
                        clay_write_error(outErr, err.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    for (double t : evs) {
                        const ClayStatus stAdd = sink->add_event(sink->handle, t);
                        if (stAdd != CLAY_OK) {
                            return stAdd;
                        }
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(outErr, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(outErr, "Unknown exception in append_cache_events.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        if (raw->spec.appendInputCacheEvents) {
            desc.append_input_cache_events = [](void* ud, void* inst, double s, double e, double tcps,
                                                const ClayAnimModifierParamValue* p, uint32_t n,
                                                const double* inEvs, uint64_t inCount,
                                                const ClayAnimModifierCacheEventSink* sink,
                                                ClayErrorBuffer* outErr) -> ClayStatus {
                auto* h = static_cast<Holder*>(ud);
                auto* st = static_cast<TState*>(inst);
                if (!h || !st || !sink || !sink->add_event) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::vector<double> evs;
                    std::string err;
                    if (!h->spec.appendInputCacheEvents(
                            *st, s, e, tcps,
                            std::span<const ClayAnimModifierParamValue>(p, n),
                            std::span<const double>(inEvs, static_cast<size_t>(inCount)),
                            evs, err)) {
                        clay_write_error(outErr, err.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    for (double t : evs) {
                        const ClayStatus stAdd = sink->add_event(sink->handle, t);
                        if (stAdd != CLAY_OK) {
                            return stAdd;
                        }
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(outErr, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(outErr, "Unknown exception in append_input_cache_events.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        desc.evaluate = [](void* ud, void* inst,
                           ClayAnimModifierEvalView* view,
                           ClayErrorBuffer* outErr) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            auto* st = static_cast<TState*>(inst);
            if (!h || !st || !view || !h->spec.evaluate) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                AnimModifierEvalView wrapped{view};
                std::string err;
                if (!h->spec.evaluate(*st, wrapped, err)) {
                    clay_write_error(
                        outErr,
                        err.empty() ? "Animation modifier evaluate failed." : err.c_str());
                    return CLAY_ERR_UNKNOWN;
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(outErr, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(outErr, "Unknown exception in animation modifier.");
                return CLAY_ERR_UNKNOWN;
            }
        };

        if (raw->spec.prepare) {
            desc.prepare = [](void* ud, void* inst,
                              const ClayAnimModifierPrepareView* view,
                              ClayByteWriter* outCacheBinding,
                              ClayErrorBuffer* outErr) -> ClayStatus {
                auto* h = static_cast<Holder*>(ud);
                auto* st = static_cast<TState*>(inst);
                if (!h || !st || !view || !h->spec.prepare) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    AnimModifierPrepareView wrapped{view};
                    std::string cacheRev;
                    std::string err;
                    if (!h->spec.prepare(*st, wrapped, cacheRev, err)) {
                        clay_write_error(
                            outErr,
                            err.empty() ? "Animation modifier prepare failed." : err.c_str());
                        return CLAY_ERR_UNKNOWN;
                    }
                    if (outCacheBinding && outCacheBinding->write && !cacheRev.empty()) {
                        return clay_write_str(
                            outCacheBinding,
                            cacheRev.data(),
                            static_cast<uint64_t>(cacheRev.size()));
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(outErr, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(outErr, "Unknown exception in animation modifier prepare.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        if (raw->spec.appendCacheBindings) {
            desc.append_cache_bindings = [](void* ud, void* inst,
                                            ClayByteWriter* outBinding) -> ClayStatus {
                auto* h = static_cast<Holder*>(ud);
                auto* st = static_cast<const TState*>(inst);
                if (!h || !st || !outBinding || !outBinding->write || !h->spec.appendCacheBindings) {
                    return CLAY_ERR_INVALID_ARGUMENT;
                }
                try {
                    std::string binding;
                    h->spec.appendCacheBindings(*st, binding);
                    if (binding.empty()) {
                        return CLAY_OK;
                    }
                    return clay_write_str(
                        outBinding,
                        binding.data(),
                        static_cast<uint64_t>(binding.size()));
                } catch (...) {
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        ErrorScope err;
        if (api_->register_modifier(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "Failed to register animation modifier.");
            return false;
        }
        schemaNames_.push_back(raw->spec.schemaName);
        entries_.push_back(std::move(holder));
        return true;
    }

    template <typename TState>
    bool Register(const HostContext& host,
                  AnimModifierSpec<TState> spec,
                  std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return Register(std::move(spec), error);
    }

    bool Unregister(std::string_view schemaName) noexcept {
        if (!Valid() || !api_->unregister_modifier || schemaName.empty()) {
            return false;
        }
        const std::string nameStr(schemaName);
        const ClayStatus status = api_->unregister_modifier(owner_, nameStr.c_str());
        schemaNames_.erase(std::remove(schemaNames_.begin(), schemaNames_.end(), nameStr),
                           schemaNames_.end());
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const std::unique_ptr<IEntry>& e) {
                               return e && e->Key() == nameStr;
                           }),
            entries_.end());
        return status == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_ && api_->unregister_modifier) {
            for (auto it = schemaNames_.rbegin(); it != schemaNames_.rend(); ++it) {
                (void)api_->unregister_modifier(owner_, it->c_str());
            }
        }
        schemaNames_.clear();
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
            api_ = static_cast<const ClayAnimModifierApi*>(
                host->query_interface(host, CLAY_IFACE_ANIM_MODIFIER, CLAY_ABI_VERSION));
        }
    }

    const ClayAnimModifierApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> schemaNames_;
    std::vector<std::unique_ptr<IEntry>> entries_;
};

} // namespace clay::ext
