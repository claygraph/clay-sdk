/**
 * @file clay_ext/prim.hpp
 * @brief C++20 RAII wrapper over clay_abi/clay_prim.h ("clay.prim", Host ABI 1.0).
 *
 * Standalone header: does not require clay_ext/overlay.hpp (passes opaque
 * `const ClayOverlayDrawer*` directly to overlay callbacks).
 */
#pragma once

#include "clay_abi/clay_prim.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace clay::ext {

struct PrimPickHit {
    bool hasNormal = false;
    float distance = 0.0f;
    Vec3 hitPoint{};
    Vec3 normal{};
};

struct PrimTypeSpec {
    std::string typeId;
    std::string displayName;
    std::string category;
    std::string shortTypeName;
    std::string usdTypeName;
    std::string iconName;
    std::vector<std::string> capabilityTags;
    int32_t inferencePriority = 0;
    bool isTransformable = true;
    bool supportsVisibility = true;

    std::function<Result<void>(ClayCommandContext*, std::string_view)> onAuthorPrim;
    std::function<void(std::string_view)> onSyncPrim;
    std::function<bool(std::string_view, BBox3&)> buildLocalBounds;
    std::function<bool(std::string_view, const Ray&, PrimPickHit&)> pickViewport;
    std::function<void(std::string_view, const ClayOverlayDrawer*)> onDrawOverlay;
};

struct DomainEvaluatorSpec {
    std::string evaluatorId;
    ClaySceneEvalPhase phase = CLAY_EVAL_PHASE_SIMULATION;
    uint32_t stableOrder = 0u;

    std::function<void*()> createSceneState;
    std::function<void(void*)> destroySceneState;
    std::function<void(void*)> onSceneReset;
    std::function<void(void*, std::string_view)> onGeometryInvalidated;
    std::function<void(void*, const std::vector<std::string_view>&)> onSceneChanged;
    std::function<void(void*, double, double, bool)> evaluate;
};

/** Stateless client for ClayPrimApi runtime notifications ("clay.prim"). */
class Prim {
public:
    Prim() noexcept = default;
    explicit Prim(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayPrimApi>(CLAY_IFACE_PRIM)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayPrimApi* Raw() const noexcept { return api_; }

    Result<void> NotifyLocalBoundsDirty(ClayCommandContext* ctx,
                                        const char* primPath) const {
        if (!api_ || !api_->notify_local_bounds_dirty) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.prim.");
        }
        const ClayStatus st = api_->notify_local_bounds_dirty(ctx, primPath);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to mark prim bounds dirty.");
    }

private:
    const ClayPrimApi* api_ = nullptr;
};

/**
 * Movable, destructor-safe RAII registry owning custom prim types and
 * multi-instance-safe scene domain evaluators.
 */
class PrimRegistry {
public:
    PrimRegistry() noexcept = default;
    ~PrimRegistry() { Clear(); }

    PrimRegistry(const PrimRegistry&) = delete;
    PrimRegistry& operator=(const PrimRegistry&) = delete;

    PrimRegistry(PrimRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          primTypes_(std::move(other.primTypes_)),
          evaluators_(std::move(other.evaluators_)) {}

    PrimRegistry& operator=(PrimRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            primTypes_ = std::move(other.primTypes_);
            evaluators_ = std::move(other.evaluators_);
        }
        return *this;
    }

    Result<void> RegisterPrimType(const HostContext& host, PrimTypeSpec spec) {
        const auto* api = host.QueryInterface<ClayPrimApi>(CLAY_IFACE_PRIM);
        if (!api || !api->register_prim_type) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.prim.");
        }
        auto entry = std::make_unique<PrimTypeSpec>(std::move(spec));
        std::vector<const char*> tagPtrs;
        tagPtrs.reserve(entry->capabilityTags.size());
        for (const std::string& tag : entry->capabilityTags) {
            tagPtrs.push_back(tag.c_str());
        }

        ClayPrimTypeDesc desc{};
        desc.struct_size = sizeof(ClayPrimTypeDesc);
        desc.capability_tag_count = static_cast<uint32_t>(tagPtrs.size());
        desc.inference_priority = entry->inferencePriority;
        desc.flags = (entry->isTransformable ? CLAY_PRIM_FLAG_TRANSFORMABLE : 0u) |
                     (entry->supportsVisibility ? CLAY_PRIM_FLAG_SUPPORTS_VISIBILITY : 0u);
        desc.type_id = entry->typeId.c_str();
        desc.display_name =
            entry->displayName.empty() ? nullptr : entry->displayName.c_str();
        desc.category = entry->category.empty() ? nullptr : entry->category.c_str();
        desc.short_type_name =
            entry->shortTypeName.empty() ? nullptr : entry->shortTypeName.c_str();
        desc.usd_type_name =
            entry->usdTypeName.empty() ? nullptr : entry->usdTypeName.c_str();
        desc.icon_name = entry->iconName.empty() ? nullptr : entry->iconName.c_str();
        desc.capability_tags = tagPtrs.empty() ? nullptr : tagPtrs.data();
        desc.user_data = entry.get();
        desc.on_author_prim = entry->onAuthorPrim ? &OnAuthorPrimTrampoline : nullptr;
        desc.on_sync_prim = entry->onSyncPrim ? &OnSyncPrimTrampoline : nullptr;
        desc.build_local_bounds =
            entry->buildLocalBounds ? &BuildLocalBoundsTrampoline : nullptr;
        desc.pick_viewport = entry->pickViewport ? &PickViewportTrampoline : nullptr;
        desc.on_draw_overlay = entry->onDrawOverlay ? &OnDrawOverlayTrampoline : nullptr;

        ErrorScope err;
        const ClayStatus st = api->register_prim_type(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register prim type.");
        }
        api_ = api;
        owner_ = host.Owner();
        const std::string id = entry->typeId;
        primTypes_.erase(
            std::remove_if(primTypes_.begin(), primTypes_.end(),
                           [&](const auto& existing) {
                               return existing && existing->typeId == id;
                           }),
            primTypes_.end());
        primTypes_.push_back(std::move(entry));
        return Result<void>::Success();
    }

    Result<void> UnregisterPrimType(std::string_view typeId) {
        if (!api_ || !api_->unregister_prim_type || !owner_) {
            return Result<void>::Fail(CLAY_ERR_NOT_FOUND, "PrimRegistry is empty.");
        }
        const std::string id(typeId);
        const ClayStatus st = api_->unregister_prim_type(owner_, id.c_str());
        primTypes_.erase(
            std::remove_if(primTypes_.begin(), primTypes_.end(),
                           [&](const auto& existing) {
                               return existing && existing->typeId == id;
                           }),
            primTypes_.end());
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to unregister prim type.");
    }

    Result<void> RegisterDomainEvaluator(const HostContext& host,
                                         DomainEvaluatorSpec spec) {
        const auto* api = host.QueryInterface<ClayPrimApi>(CLAY_IFACE_PRIM);
        if (!api || !api->register_domain_evaluator) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.prim.");
        }
        auto entry = std::make_unique<EvaluatorEntry>();
        entry->spec = std::move(spec);

        ClayDomainEvaluatorDesc desc{};
        desc.struct_size = sizeof(ClayDomainEvaluatorDesc);
        desc.phase = static_cast<uint32_t>(entry->spec.phase);
        desc.stable_order = entry->spec.stableOrder;
        desc.evaluator_id = entry->spec.evaluatorId.c_str();
        desc.user_data = entry.get();
        desc.create_scene_state =
            entry->spec.createSceneState ? &CreateSceneStateTrampoline : nullptr;
        desc.destroy_scene_state =
            entry->spec.destroySceneState ? &DestroySceneStateTrampoline : nullptr;
        desc.on_scene_reset =
            entry->spec.onSceneReset ? &OnSceneResetTrampoline : nullptr;
        desc.on_geometry_invalidated =
            entry->spec.onGeometryInvalidated ? &OnGeometryInvalidatedTrampoline : nullptr;
        desc.on_scene_changed =
            entry->spec.onSceneChanged ? &OnSceneChangedTrampoline : nullptr;
        desc.evaluate = entry->spec.evaluate ? &EvaluateTrampoline : nullptr;

        ErrorScope err;
        const ClayStatus st =
            api->register_domain_evaluator(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register scene domain evaluator.");
        }
        api_ = api;
        owner_ = host.Owner();
        const std::string id = entry->spec.evaluatorId;
        evaluators_.erase(
            std::remove_if(evaluators_.begin(), evaluators_.end(),
                           [&](const auto& existing) {
                               return existing && existing->spec.evaluatorId == id;
                           }),
            evaluators_.end());
        evaluators_.push_back(std::move(entry));
        return Result<void>::Success();
    }

    template <typename TState>
    Result<void> RegisterTypedDomainEvaluator(
        const HostContext& host,
        std::string evaluatorId,
        ClaySceneEvalPhase phase,
        uint32_t stableOrder,
        std::function<void(TState&)> onSceneReset,
        std::function<void(TState&, std::string_view)> onGeometryInvalidated,
        std::function<void(TState&, const std::vector<std::string_view>&)> onSceneChanged,
        std::function<void(TState&, double, double, bool)> evaluate) {
        DomainEvaluatorSpec spec;
        spec.evaluatorId = std::move(evaluatorId);
        spec.phase = phase;
        spec.stableOrder = stableOrder;
        spec.createSceneState = []() -> void* { return new TState(); };
        spec.destroySceneState = [](void* state) { delete static_cast<TState*>(state); };
        if (onSceneReset) {
            spec.onSceneReset = [fn = std::move(onSceneReset)](void* state) {
                if (state) {
                    fn(*static_cast<TState*>(state));
                }
            };
        }
        if (onGeometryInvalidated) {
            spec.onGeometryInvalidated =
                [fn = std::move(onGeometryInvalidated)](void* state, std::string_view path) {
                    if (state) {
                        fn(*static_cast<TState*>(state), path);
                    }
                };
        }
        if (onSceneChanged) {
            spec.onSceneChanged =
                [fn = std::move(onSceneChanged)](
                    void* state, const std::vector<std::string_view>& paths) {
                    if (state) {
                        fn(*static_cast<TState*>(state), paths);
                    }
                };
        }
        if (evaluate) {
            spec.evaluate =
                [fn = std::move(evaluate)](
                    void* state, double timeCode, double dt, bool playing) {
                    if (state) {
                        fn(*static_cast<TState*>(state), timeCode, dt, playing);
                    }
                };
        }
        return RegisterDomainEvaluator(host, std::move(spec));
    }

    Result<void> UnregisterDomainEvaluator(std::string_view evaluatorId) {
        if (!api_ || !api_->unregister_domain_evaluator || !owner_) {
            return Result<void>::Fail(CLAY_ERR_NOT_FOUND, "PrimRegistry is empty.");
        }
        const std::string id(evaluatorId);
        const ClayStatus st = api_->unregister_domain_evaluator(owner_, id.c_str());
        evaluators_.erase(
            std::remove_if(evaluators_.begin(), evaluators_.end(),
                           [&](const auto& existing) {
                               return existing && existing->spec.evaluatorId == id;
                           }),
            evaluators_.end());
        return st == CLAY_OK
                   ? Result<void>::Success()
                   : Result<void>::Fail(st, "Failed to unregister domain evaluator.");
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_domain_evaluator) {
                for (auto it = evaluators_.rbegin(); it != evaluators_.rend(); ++it) {
                    if (*it) {
                        (void)api_->unregister_domain_evaluator(
                            owner_, (*it)->spec.evaluatorId.c_str());
                    }
                }
            }
            if (api_->unregister_prim_type) {
                for (auto it = primTypes_.rbegin(); it != primTypes_.rend(); ++it) {
                    if (*it) {
                        (void)api_->unregister_prim_type(owner_, (*it)->typeId.c_str());
                    }
                }
            }
        }
        for (auto& entry : evaluators_) {
            if (entry) {
                entry->DestroyRemainingStates();
            }
        }
        evaluators_.clear();
        primTypes_.clear();
        api_ = nullptr;
        owner_ = nullptr;
    }

private:
    /** Multi-instance-safe state tracker keyed by state pointer. */
    struct EvaluatorEntry {
        DomainEvaluatorSpec spec;
        std::mutex stateMutex;
        std::unordered_set<void*> liveStates;

        ~EvaluatorEntry() { DestroyRemainingStates(); }

        void DestroyRemainingStates() noexcept {
            std::vector<void*> remaining;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                remaining.assign(liveStates.begin(), liveStates.end());
                liveStates.clear();
            }
            if (!spec.destroySceneState) {
                return;
            }
            for (void* st : remaining) {
                if (st) {
                    try {
                        spec.destroySceneState(st);
                    } catch (...) {
                    }
                }
            }
        }
    };

    static ClayStatus CLAY_EXT_CALL OnAuthorPrimTrampoline(void* ud,
                                                           ClayCommandContext* ctx,
                                                           const char* primPath,
                                                           ClayErrorBuffer* err) {
        auto* spec = static_cast<PrimTypeSpec*>(ud);
        if (!spec || !spec->onAuthorPrim) {
            return CLAY_OK;
        }
        try {
            auto res = spec->onAuthorPrim(ctx, primPath ? primPath : "");
            if (!res) {
                clay_write_error(
                    err,
                    res.Message().empty() ? "on_author_prim failed."
                                          : res.Message().c_str());
                return res.Status();
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(err, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(err, "Unknown exception in on_author_prim.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static void CLAY_EXT_CALL OnSyncPrimTrampoline(void* ud, const char* primPath) {
        auto* spec = static_cast<PrimTypeSpec*>(ud);
        if (!spec || !spec->onSyncPrim) {
            return;
        }
        try {
            spec->onSyncPrim(primPath ? primPath : "");
        } catch (...) {
        }
    }

    static ClayStatus CLAY_EXT_CALL BuildLocalBoundsTrampoline(void* ud,
                                                               const char* primPath,
                                                               ClayBBox3* outBounds) {
        auto* spec = static_cast<PrimTypeSpec*>(ud);
        if (!spec || !spec->buildLocalBounds || !outBounds) {
            return CLAY_ERR_NOT_FOUND;
        }
        try {
            BBox3 bounds;
            if (!spec->buildLocalBounds(primPath ? primPath : "", bounds)) {
                return CLAY_ERR_NOT_FOUND;
            }
            *outBounds = bounds;
            return CLAY_OK;
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL PickViewportTrampoline(void* ud,
                                                           const char* primPath,
                                                           ClayRay3 ray,
                                                           ClayPrimPickHit* outHit) {
        auto* spec = static_cast<PrimTypeSpec*>(ud);
        if (!spec || !spec->pickViewport || !outHit) {
            return CLAY_ERR_NOT_FOUND;
        }
        try {
            PrimPickHit hit;
            if (!spec->pickViewport(primPath ? primPath : "", Ray(ray), hit)) {
                return CLAY_ERR_NOT_FOUND;
            }
            outHit->has_normal = hit.hasNormal ? CLAY_TRUE : CLAY_FALSE;
            outHit->distance = hit.distance;
            outHit->hit_point = hit.hitPoint;
            outHit->normal = hit.normal;
            return CLAY_OK;
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }

    static void CLAY_EXT_CALL OnDrawOverlayTrampoline(void* ud,
                                                      const char* primPath,
                                                      const ClayOverlayDrawer* drawer) {
        auto* spec = static_cast<PrimTypeSpec*>(ud);
        if (!spec || !spec->onDrawOverlay) {
            return;
        }
        try {
            spec->onDrawOverlay(primPath ? primPath : "", drawer);
        } catch (...) {
        }
    }

    static void* CLAY_EXT_CALL CreateSceneStateTrampoline(void* ud) {
        auto* entry = static_cast<EvaluatorEntry*>(ud);
        if (!entry || !entry->spec.createSceneState) {
            return nullptr;
        }
        try {
            void* state = entry->spec.createSceneState();
            if (state) {
                std::lock_guard<std::mutex> lock(entry->stateMutex);
                entry->liveStates.insert(state);
            }
            return state;
        } catch (...) {
            return nullptr;
        }
    }

    static void CLAY_EXT_CALL DestroySceneStateTrampoline(void* ud, void* state) {
        auto* entry = static_cast<EvaluatorEntry*>(ud);
        if (!entry) {
            return;
        }
        if (state) {
            std::lock_guard<std::mutex> lock(entry->stateMutex);
            entry->liveStates.erase(state);
        }
        if (!entry->spec.destroySceneState) {
            return;
        }
        try {
            entry->spec.destroySceneState(state);
        } catch (...) {
        }
    }

    static void CLAY_EXT_CALL OnSceneResetTrampoline(void* ud, void* state) {
        auto* entry = static_cast<EvaluatorEntry*>(ud);
        if (!entry || !entry->spec.onSceneReset) {
            return;
        }
        try {
            entry->spec.onSceneReset(state);
        } catch (...) {
        }
    }

    static void CLAY_EXT_CALL OnGeometryInvalidatedTrampoline(void* ud,
                                                              void* state,
                                                              const char* primPath) {
        auto* entry = static_cast<EvaluatorEntry*>(ud);
        if (!entry || !entry->spec.onGeometryInvalidated) {
            return;
        }
        try {
            entry->spec.onGeometryInvalidated(state, primPath ? primPath : "");
        } catch (...) {
        }
    }

    static void CLAY_EXT_CALL OnSceneChangedTrampoline(void* ud,
                                                       void* state,
                                                       const char* const* changedPaths,
                                                       uint32_t count) {
        auto* entry = static_cast<EvaluatorEntry*>(ud);
        if (!entry || !entry->spec.onSceneChanged) {
            return;
        }
        try {
            std::vector<std::string_view> views;
            views.reserve(count);
            for (uint32_t i = 0; i < count; ++i) {
                views.emplace_back(changedPaths[i] ? changedPaths[i] : "");
            }
            entry->spec.onSceneChanged(state, views);
        } catch (...) {
        }
    }

    static void CLAY_EXT_CALL EvaluateTrampoline(void* ud,
                                                 void* state,
                                                 double timeCode,
                                                 double dtSeconds,
                                                 ClayBool isPlaying) {
        auto* entry = static_cast<EvaluatorEntry*>(ud);
        if (!entry || !entry->spec.evaluate) {
            return;
        }
        try {
            entry->spec.evaluate(state, timeCode, dtSeconds, isPlaying != CLAY_FALSE);
        } catch (...) {
        }
    }

    const ClayPrimApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<PrimTypeSpec>> primTypes_;
    std::vector<std::unique_ptr<EvaluatorEntry>> evaluators_;
};

} // namespace clay::ext
