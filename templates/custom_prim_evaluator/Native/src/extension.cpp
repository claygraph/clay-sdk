/**
 * @file extension.cpp
 * @brief Acme Custom Prim Evaluator — canonical Host ABI 1.0 template exercising:
 *   - `clay.prim`: custom transformable USD typed prim (`AcmeCustomPrim`) with
 *     authoring hook, local bounds, viewport ray picking, 3D wireframe overlay,
 *     and a multi-instance scene domain evaluator (`RegisterTypedDomainEvaluator`).
 *   - `clay.schema`: USD property policy (`RegisterUsdPropertyPolicy`),
 *     relationship-to-slot sync (`RegisterRelationshipSlotSync`), and inspector
 *     property metadata (`RegisterProperty`).
 *   - `clay.ui`: custom Inspector schema view (`RegisterSchemaView`) using
 *     `InspectorContext` multi-edit rows and `CLAY_SEVERITY_INFO` messaging.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kPrimTypeId    = "acme.custom-prim-evaluator.prim";
constexpr const char* kEvaluatorId   = "acme.custom-prim-evaluator.eval";
constexpr const char* kSchemaViewId  = "acme.custom-prim-evaluator.view";
constexpr const char* kUsdTypeName   = "AcmeCustomPrim";
constexpr const char* kAttrRadius    = "acme:custom:radius";
constexpr const char* kAttrFreq      = "acme:custom:pulseFrequency";
constexpr const char* kAttrStatus    = "acme:custom:status";
constexpr const char* kRelTargets    = "acme:custom:targets";
constexpr const char* kAttrSlots     = "acme:custom:targetSlots";

struct EvaluatorSceneState {
    double lastTimeSeconds = 0.0;
    uint64_t evalTicks = 0u;
    std::unordered_map<std::string, float> cachedRadiusByPrim;
};

struct HotState {
    uint32_t magic = 0x50524D31u; // 'PRM1'
    uint32_t version = 1u;
    float defaultRadius = 1.0f;
    float defaultFrequency = 1.5f;
    uint32_t authoredCount = 0u;
};

class AcmeCustomPrimEvaluatorExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;

        // 1. Register custom USD typed prim (`AcmeCustomPrim`).
        PrimTypeSpec primSpec;
        primSpec.typeId = kPrimTypeId;
        primSpec.displayName = "Acme Custom Prim";
        primSpec.category = "Extensions";
        primSpec.shortTypeName = "AcmePrim";
        primSpec.usdTypeName = kUsdTypeName;
        primSpec.capabilityTags = {"custom", "evaluator"};
        primSpec.isTransformable = true;
        primSpec.supportsVisibility = true;

        primSpec.onAuthorPrim = [this](ClayCommandContext* ctx,
                                       std::string_view primPath) -> Result<void> {
            Scene scene(host_);
            if (!scene) {
                return Result<void>::Fail(CLAY_ERR_UNSUPPORTED, "clay.scene unavailable.");
            }
            const std::string path(primPath);
            if (auto r = scene.WriteAttribute(ctx, path.c_str(), kAttrRadius, VariantValue::Float(state_.defaultRadius)); !r) {
                return r;
            }
            if (auto r = scene.WriteAttribute(ctx, path.c_str(), kAttrFreq, VariantValue::Float(state_.defaultFrequency)); !r) {
                return r;
            }
            if (auto r = scene.WriteAttribute(ctx, path.c_str(), kAttrStatus, VariantValue::String("ready")); !r) {
                return r;
            }
            radiusByPrim_[path] = state_.defaultRadius;
            ++state_.authoredCount;
            (void)Prim(host_).NotifyLocalBoundsDirty(ctx, path.c_str());
            return Result<void>::Success();
        };

        primSpec.onSyncPrim = [this](std::string_view primPath) {
            const std::string path(primPath);
            if (radiusByPrim_.find(path) == radiusByPrim_.end()) {
                radiusByPrim_[path] = state_.defaultRadius;
            }
        };

        primSpec.buildLocalBounds = [this](std::string_view primPath, BBox3& outBounds) -> bool {
            const float r = GetRadius(primPath);
            outBounds = BBox3(Vec3(-r), Vec3(r));
            return true;
        };

        primSpec.pickViewport = [this](std::string_view primPath,
                                       const Ray& localRay,
                                       PrimPickHit& outHit) -> bool {
            const float r = GetRadius(primPath);
            // Ray-sphere intersection in prim local space centered at origin.
            const float b = Dot(localRay.origin, localRay.direction);
            const float c = Dot(localRay.origin, localRay.origin) - r * r;
            const float disc = b * b - c;
            if (disc < 0.0f) {
                return false;
            }
            const float t = -b - std::sqrt(disc);
            if (t < 0.0f) {
                return false;
            }
            outHit.distance = t;
            outHit.hitPoint = localRay.PointAt(t);
            outHit.normal = outHit.hitPoint.Normalized();
            outHit.hasNormal = true;
            return true;
        };

        primSpec.onDrawOverlay = [this](std::string_view primPath,
                                        const ClayOverlayDrawer* rawDrawer) {
            OverlayDrawer drawer(rawDrawer);
            if (!drawer) {
                return;
            }
            const float r = GetRadius(primPath);
            const Color4 accent(0.28f, 0.86f, 0.96f, 0.95f);
            drawer.Sphere(nullptr, Vec3::Zero(), r, accent, 1.5f);
            drawer.Box(nullptr, Vec3(-r), Vec3(r), Color4(0.28f, 0.86f, 0.96f, 0.35f), 1.0f);
        };

        if (auto res = prims_.RegisterPrimType(host, std::move(primSpec)); !res) {
            error = res.Message();
            return false;
        }

        // 2. Register scene domain evaluator via clay.prim.
        auto evalRes = prims_.RegisterTypedDomainEvaluator<EvaluatorSceneState>(
            host,
            kEvaluatorId,
            CLAY_EVAL_PHASE_SIMULATION,
            150u,
            [](EvaluatorSceneState& s) {
                s.lastTimeSeconds = 0.0;
                s.evalTicks = 0u;
                s.cachedRadiusByPrim.clear();
            },
            [](EvaluatorSceneState& s, std::string_view primPath) {
                s.cachedRadiusByPrim.erase(std::string(primPath));
            },
            [](EvaluatorSceneState& s, const std::vector<std::string_view>& paths) {
                for (std::string_view p : paths) {
                    s.cachedRadiusByPrim.erase(std::string(p));
                }
            },
            [](EvaluatorSceneState& s, double timeSeconds, double, bool) {
                s.lastTimeSeconds = timeSeconds;
                ++s.evalTicks;
            });
        if (!evalRes) {
            error = evalRes.Message();
            return false;
        }

        // 3. Register USD property policy, relationship slot sync, and schema metadata.
        UsdPropertyPolicySpec policy;
        policy.schemaIdentifier = kUsdTypeName;
        policy.properties = {kAttrStatus};
        policy.guidance = "acme:custom:status is maintained by the Acme Custom Prim Evaluator.";
        if (auto res = schemas_.RegisterUsdPropertyPolicy(host, policy); !res) {
            error = res.Message();
            return false;
        }

        RelationshipSlotSyncSpec slotSync;
        slotSync.schemaIdentifier = kUsdTypeName;
        slotSync.relationshipName = kRelTargets;
        slotSync.slotsAttributeName = kAttrSlots;
        if (auto res = schemas_.RegisterRelationshipSlotSync(host, slotSync); !res) {
            error = res.Message();
            return false;
        }

        SchemaPropertySpec radiusProp;
        radiusProp.schemaIdentifier = kUsdTypeName;
        radiusProp.propertyId = kAttrRadius;
        radiusProp.displayName = "Radius";
        radiusProp.section = "Acme Prim";
        radiusProp.displayOrder = 10;
        radiusProp.widgetHint = CLAY_WIDGET_FLOAT_DRAG;
        radiusProp.minValue = 0.05;
        radiusProp.maxValue = 25.0;
        radiusProp.dragSpeed = 0.05;
        radiusProp.keyable = true;
        if (auto res = schemas_.RegisterProperty(host, radiusProp); !res) {
            error = res.Message();
            return false;
        }

        // 4. Register custom Inspector schema view via clay.ui.
        SchemaViewSpec view;
        view.viewId = kSchemaViewId;
        view.schemaIdentifier = kUsdTypeName;
        view.displayName = "Acme Custom Prim";
        view.kind = CLAY_SCHEMA_VIEW_TYPED;
        view.order = 120;
        view.defaultOpen = true;
        view.coveredProperties = {kAttrRadius, kAttrFreq, kAttrStatus};
        view.draw = [this](const InspectorContext& ctx) {
            const std::string primary(ctx.PrimaryPrimPath());
            float radius = GetRadius(primary);
            InspectorRowOptions opts;
            opts.hasRange = true;
            opts.minValue = 0.05f;
            opts.maxValue = 25.0f;
            opts.speed = 0.05f;
            opts.tooltip = "Local-space visual bounding radius.";
            bool committed = false;
            if (ctx.FloatRow("Radius", radius, opts, &committed)) {
                radiusByPrim_[primary] = radius;
                state_.defaultRadius = radius;
            }
            ctx.DrawPropertyMessageBox(
                "Status",
                "Managed by Acme Custom Prim Evaluator (Host ABI 1.0).",
                CLAY_SEVERITY_INFO);
        };
        if (!ui_.RegisterSchemaView(host, std::move(view), error)) {
            return false;
        }

        host.LogInfo(
                 "Acme Custom Prim Evaluator ready (prim type, domain evaluator, schema policy, inspector view).");
        return true;
    }

    void Shutdown() override {
        ui_.Clear();
        schemas_.Clear();
        prims_.Clear();
        radiusByPrim_.clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        outBytes.resize(sizeof(HotState));
        std::memcpy(outBytes.data(), &state_, sizeof(HotState));
        return true;
    }

    bool DeserializeHotState(std::span<const uint8_t> bytes) override {
        if (bytes.size() != sizeof(HotState)) {
            return false;
        }
        HotState restored{};
        std::memcpy(&restored, bytes.data(), sizeof(HotState));
        if (restored.magic != state_.magic || restored.version != state_.version) {
            return false;
        }
        state_ = restored;
        return true;
    }

private:
    float GetRadius(std::string_view primPath) const {
        if (const auto it = radiusByPrim_.find(std::string(primPath));
            it != radiusByPrim_.end()) {
            return std::max(it->second, 0.05f);
        }
        return std::max(state_.defaultRadius, 0.05f);
    }

    HostContext host_;
    PrimRegistry prims_;
    SchemaRegistry schemas_;
    UiRegistry ui_;
    std::unordered_map<std::string, float> radiusByPrim_;
    HotState state_{};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeCustomPrimEvaluatorExtension)
