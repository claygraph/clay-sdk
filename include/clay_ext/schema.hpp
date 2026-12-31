/**
 * @file clay_ext/schema.hpp
 * @brief C++20 RAII USD schema registration & query wrapper over
 *        clay_abi/clay_schema.h ("clay.schema", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_schema.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/result.hpp"

#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct SchemaStatusResult {
    ClaySchemaStatusLevel level = CLAY_SCHEMA_STATUS_RUNNING;
    std::string message;
};

struct SchemaConsumerSpec {
    std::string schemaIdentifier;
    std::string typeId;
    std::string displayName;
    std::string category;
    std::string enabledProperty;
    ClaySchemaConsumerKind kind = CLAY_SCHEMA_CONSUMER_DEFORMER;
    std::vector<std::string> consumedProperties;
    bool suppressDuringTakePlayback = false;

    std::function<Result<void>(ClayCommandContext*, std::string_view, std::string_view)> onApply;
    std::function<void(std::string_view)> onChanged;
    std::function<SchemaStatusResult(std::string_view, std::string_view)> getStatus;
};

struct UsdBindingConsumerSpec {
    std::string schemaIdentifier;
    std::string typeId;
    std::string displayName;
    std::string enabledProperty;
    ClaySchemaDeformationSource deformationSource = CLAY_SCHEMA_SOURCE_USD_SKEL_BINDING_API;
    int32_t order = 0;
    std::vector<std::string> ownedProperties;
    std::vector<std::string> ownedSchemas;

    /** Returns USD identity path if present on hostPrimPath, or empty string if absent. */
    std::function<std::string(std::string_view)> identify;
    std::function<SchemaStatusResult(std::string_view, std::string_view)> getStatus;
};

struct SchemaPropertySpec {
    std::string schemaIdentifier;
    std::string propertyId;
    std::string displayName;
    std::string section;
    std::string tooltip;
    std::string format;
    int32_t displayOrder = 0;
    ClayPropertyWidgetHint widgetHint = CLAY_WIDGET_DEFAULT;
    ClayPropertyValueRole valueRole = CLAY_VALUE_ROLE_NONE;
    std::optional<double> minValue;
    std::optional<double> maxValue;
    std::optional<double> dragSpeed;
    bool keyable = false;
    bool stepped = false;
    bool editable = true;
    bool visible = true;
    std::vector<std::string> enumLabels;
    std::vector<std::string> enumValues;
};

struct SchemaCategorySpec {
    std::string schemaIdentifier;
    std::string category;
    std::string displayName;
};

struct UsdPropertyPolicySpec {
    std::string schemaIdentifier;
    std::vector<std::string> properties;
    std::string guidance;
};

struct RelationshipSlotSyncSpec {
    std::string schemaIdentifier;
    std::string relationshipName;
    std::string slotsAttributeName;
};

struct DynamicParamSpec {
    std::string name;
    ClayDynamicParamType paramType = CLAY_DYNAMIC_PARAM_FLOAT;
    std::string displayName;
    std::string section;
    std::string tooltip;
    std::string format;
    int32_t displayOrder = 0;
    ClayPropertyWidgetHint widgetHint = CLAY_WIDGET_DEFAULT;
    ClayPropertyValueRole valueRole = CLAY_VALUE_ROLE_NONE;
    std::optional<double> minValue;
    std::optional<double> maxValue;
    std::optional<double> dragSpeed;
    bool keyable = true;
    bool stepped = false;
    bool editable = true;
    bool visible = true;
    bool defaultBool = false;
    int64_t defaultInt = 0;
    double defaultDouble = 0.0;
    double defaultVec3[3] = {0.0, 0.0, 0.0};
    std::string defaultString;
    std::vector<std::string> enumValues;
    std::vector<std::string> enumLabels;
};

/**
 * Movable, destructor-safe RAII handle for a single dynamic USD schema
 * registered via `DynamicSchemaSpec::Register(host)`.
 */
class DynamicSchemaHandle {
public:
    struct CallbackState {
        std::function<Result<void>(ClayCommandContext*, std::string_view, std::string_view)> onApply;
        std::function<void(std::string_view)> onChanged;
        std::function<SchemaStatusResult(std::string_view, std::string_view)> getStatus;
    };

    DynamicSchemaHandle() noexcept = default;
    ~DynamicSchemaHandle() { Reset(); }

    DynamicSchemaHandle(const DynamicSchemaHandle&) = delete;
    DynamicSchemaHandle& operator=(const DynamicSchemaHandle&) = delete;

    DynamicSchemaHandle(DynamicSchemaHandle&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          schemaIdentifier_(std::move(other.schemaIdentifier_)),
          callbacks_(std::move(other.callbacks_)) {}

    DynamicSchemaHandle& operator=(DynamicSchemaHandle&& other) noexcept {
        if (this != &other) {
            Reset();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            schemaIdentifier_ = std::move(other.schemaIdentifier_);
            callbacks_ = std::move(other.callbacks_);
        }
        return *this;
    }

    bool Valid() const noexcept { return api_ != nullptr && !schemaIdentifier_.empty(); }
    explicit operator bool() const noexcept { return Valid(); }
    const std::string& SchemaIdentifier() const noexcept { return schemaIdentifier_; }

    void Reset() noexcept {
        if (api_ && api_->unregister_dynamic_schema && owner_ && !schemaIdentifier_.empty()) {
            (void)api_->unregister_dynamic_schema(owner_, schemaIdentifier_.c_str());
        }
        callbacks_.reset();
        schemaIdentifier_.clear();
        api_ = nullptr;
        owner_ = nullptr;
    }

private:
    friend struct DynamicSchemaSpec;

    DynamicSchemaHandle(const ClaySchemaApi* api,
                        ClayOwnerToken owner,
                        std::string schemaId,
                        std::unique_ptr<CallbackState> callbacks) noexcept
        : api_(api),
          owner_(owner),
          schemaIdentifier_(std::move(schemaId)),
          callbacks_(std::move(callbacks)) {}

    const ClaySchemaApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::string schemaIdentifier_;
    std::unique_ptr<CallbackState> callbacks_;
};

/**
 * Fluent C++20 builder for zero-restart dynamic USD applied API schemas.
 *
 * Example:
 * @code
 *   auto handle = clay::ext::DynamicSchemaSpec("ClayWaveDeformerAPI", "deform.wave", "Wave")
 *       .CanOnlyApplyTo("Mesh")
 *       .Float("amplitude", "Amplitude", 0.5, 0.0, 10.0)
 *       .Color3("tint", "Tint", 1.0, 1.0, 1.0)
 *       .WeightMap("weightPrimvar", "Weight Map")
 *       .ColliderRef("colliders", "Colliders")
 *       .Register(host);
 * @endcode
 */
struct DynamicSchemaSpec {
    std::string schemaIdentifier;
    std::string typeId;
    std::string displayName;
    std::string category;
    std::string propertyNamespace;
    ClaySchemaConsumerKind kind = CLAY_SCHEMA_CONSUMER_DEFORMER;
    bool multiApply = true;
    bool suppressDuringTakePlayback = false;
    std::vector<std::string> canOnlyApplyTo;
    std::vector<DynamicParamSpec> params;

    std::function<Result<void>(ClayCommandContext*, std::string_view, std::string_view)> onApply;
    std::function<void(std::string_view)> onChanged;
    std::function<SchemaStatusResult(std::string_view, std::string_view)> getStatus;

    DynamicSchemaSpec() = default;
    DynamicSchemaSpec(std::string schemaId,
                      std::string consumerTypeId,
                      std::string name = {},
                      ClaySchemaConsumerKind consumerKind = CLAY_SCHEMA_CONSUMER_DEFORMER)
        : schemaIdentifier(std::move(schemaId)),
          typeId(std::move(consumerTypeId)),
          displayName(std::move(name)),
          kind(consumerKind) {}

    DynamicSchemaSpec& Kind(ClaySchemaConsumerKind consumerKind) {
        kind = consumerKind;
        return *this;
    }

    DynamicSchemaSpec& DisplayName(std::string name) {
        displayName = std::move(name);
        return *this;
    }

    DynamicSchemaSpec& Category(std::string cat) {
        category = std::move(cat);
        return *this;
    }

    DynamicSchemaSpec& PropertyNamespace(std::string ns) {
        propertyNamespace = std::move(ns);
        return *this;
    }

    DynamicSchemaSpec& MultiApply(bool enabled) {
        multiApply = enabled;
        return *this;
    }

    DynamicSchemaSpec& SuppressDuringTakePlayback(bool suppress) {
        suppressDuringTakePlayback = suppress;
        return *this;
    }

    DynamicSchemaSpec& CanOnlyApplyTo(std::string primType) {
        if (!primType.empty()) {
            canOnlyApplyTo.push_back(std::move(primType));
        }
        return *this;
    }

    DynamicSchemaSpec& CanOnlyApplyTo(std::vector<std::string> primTypes) {
        canOnlyApplyTo = std::move(primTypes);
        return *this;
    }

    DynamicSchemaSpec& OnApply(
        std::function<Result<void>(ClayCommandContext*, std::string_view, std::string_view)> fn) {
        onApply = std::move(fn);
        return *this;
    }

    DynamicSchemaSpec& OnChanged(std::function<void(std::string_view)> fn) {
        onChanged = std::move(fn);
        return *this;
    }

    DynamicSchemaSpec& GetStatus(
        std::function<SchemaStatusResult(std::string_view, std::string_view)> fn) {
        getStatus = std::move(fn);
        return *this;
    }

    DynamicSchemaSpec& Param(DynamicParamSpec param) {
        params.push_back(std::move(param));
        return *this;
    }

    DynamicSchemaSpec& Bool(std::string paramName,
                            std::string label = {},
                            bool defaultVal = false,
                            std::string tip = {},
                            std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_BOOL;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_BOOL;
        p.keyable = true;
        p.defaultBool = defaultVal;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& Int(std::string paramName,
                           std::string label = {},
                           int64_t defaultVal = 0,
                           std::optional<int64_t> minVal = std::nullopt,
                           std::optional<int64_t> maxVal = std::nullopt,
                           std::string tip = {},
                           std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_INT;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_INT_DRAG;
        p.keyable = true;
        p.defaultInt = defaultVal;
        if (minVal) p.minValue = static_cast<double>(*minVal);
        if (maxVal) p.maxValue = static_cast<double>(*maxVal);
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& Float(std::string paramName,
                             std::string label = {},
                             double defaultVal = 0.0,
                             std::optional<double> minVal = std::nullopt,
                             std::optional<double> maxVal = std::nullopt,
                             std::string tip = {},
                             std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_FLOAT;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_FLOAT_DRAG;
        p.keyable = true;
        p.defaultDouble = defaultVal;
        p.minValue = minVal;
        p.maxValue = maxVal;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& Double(std::string paramName,
                              std::string label = {},
                              double defaultVal = 0.0,
                              std::optional<double> minVal = std::nullopt,
                              std::optional<double> maxVal = std::nullopt,
                              std::string tip = {},
                              std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_DOUBLE;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_FLOAT_DRAG;
        p.keyable = true;
        p.defaultDouble = defaultVal;
        p.minValue = minVal;
        p.maxValue = maxVal;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& Vec3(std::string paramName,
                            std::string label = {},
                            double x = 0.0,
                            double y = 0.0,
                            double z = 0.0,
                            std::string tip = {},
                            std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_VEC3;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_VEC3;
        p.keyable = true;
        p.defaultVec3[0] = x;
        p.defaultVec3[1] = y;
        p.defaultVec3[2] = z;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& Vec3(std::string paramName,
                            std::string label,
                            ClayVec3 defaultVal,
                            std::string tip = {},
                            std::string sec = {}) {
        return Vec3(std::move(paramName), std::move(label),
                    static_cast<double>(defaultVal.x),
                    static_cast<double>(defaultVal.y),
                    static_cast<double>(defaultVal.z),
                    std::move(tip), std::move(sec));
    }

    DynamicSchemaSpec& Color3(std::string paramName,
                              std::string label = {},
                              double r = 1.0,
                              double g = 1.0,
                              double b = 1.0,
                              std::string tip = {},
                              std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_COLOR3;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_COLOR3;
        p.valueRole = CLAY_VALUE_ROLE_COLOR;
        p.keyable = true;
        p.defaultVec3[0] = r;
        p.defaultVec3[1] = g;
        p.defaultVec3[2] = b;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& Color3(std::string paramName,
                              std::string label,
                              ClayVec3 defaultVal,
                              std::string tip = {},
                              std::string sec = {}) {
        return Color3(std::move(paramName), std::move(label),
                      static_cast<double>(defaultVal.x),
                      static_cast<double>(defaultVal.y),
                      static_cast<double>(defaultVal.z),
                      std::move(tip), std::move(sec));
    }

    DynamicSchemaSpec& String(std::string paramName,
                              std::string label = {},
                              std::string defaultVal = {},
                              std::string tip = {},
                              std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_STRING;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_TEXT;
        p.keyable = false;
        p.defaultString = std::move(defaultVal);
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& Enum(std::string paramName,
                            std::string label,
                            std::vector<std::string> values,
                            std::string defaultVal = {},
                            std::vector<std::string> labels = {},
                            std::string tip = {},
                            std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_ENUM;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_COMBO;
        p.keyable = true;
        p.stepped = true;
        if (defaultVal.empty() && !values.empty()) {
            p.defaultString = values.front();
        } else {
            p.defaultString = std::move(defaultVal);
        }
        p.enumValues = std::move(values);
        p.enumLabels = std::move(labels);
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& WeightMap(std::string paramName,
                                 std::string label = {},
                                 std::string defaultPrimvar = {},
                                 std::string tip = {},
                                 std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_WEIGHT_MAP;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_TEXT;
        p.keyable = false;
        p.defaultString = std::move(defaultPrimvar);
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& PrimRef(std::string paramName,
                               std::string label = {},
                               std::string tip = {},
                               std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_PRIM_REF;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_OBJECT_REF;
        p.keyable = false;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& ColliderRef(std::string paramName,
                                   std::string label = {},
                                   std::string tip = {},
                                   std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_COLLIDER_REF;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_OBJECT_REF;
        p.keyable = false;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& TransformRef(std::string paramName,
                                    std::string label = {},
                                    std::string tip = {},
                                    std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_TRANSFORM_REF;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.widgetHint = CLAY_WIDGET_OBJECT_REF;
        p.keyable = false;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& FloatArray(std::string paramName,
                                  std::string label = {},
                                  std::string tip = {},
                                  std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_FLOAT_ARRAY;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.keyable = false;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& IntArray(std::string paramName,
                                std::string label = {},
                                std::string tip = {},
                                std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_INT_ARRAY;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.keyable = false;
        params.push_back(std::move(p));
        return *this;
    }

    DynamicSchemaSpec& StringArray(std::string paramName,
                                   std::string label = {},
                                   std::string tip = {},
                                   std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_STRING_ARRAY;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params.size());
        p.keyable = false;
        params.push_back(std::move(p));
        return *this;
    }

    /* --- Fluent modifiers applying to the most recently declared parameter --- */

    DynamicSchemaSpec& Tooltip(std::string tip) {
        if (!params.empty()) params.back().tooltip = std::move(tip);
        return *this;
    }

    DynamicSchemaSpec& Section(std::string sec) {
        if (!params.empty()) params.back().section = std::move(sec);
        return *this;
    }

    DynamicSchemaSpec& Format(std::string fmt) {
        if (!params.empty()) params.back().format = std::move(fmt);
        return *this;
    }

    DynamicSchemaSpec& DragSpeed(double speed) {
        if (!params.empty()) params.back().dragSpeed = speed;
        return *this;
    }

    DynamicSchemaSpec& Keyable(bool allowKey) {
        if (!params.empty()) params.back().keyable = allowKey;
        return *this;
    }

    DynamicSchemaSpec& Stepped(bool isStepped) {
        if (!params.empty()) params.back().stepped = isStepped;
        return *this;
    }

    DynamicSchemaSpec& Editable(bool allowEdit) {
        if (!params.empty()) params.back().editable = allowEdit;
        return *this;
    }

    DynamicSchemaSpec& Visible(bool isVisible) {
        if (!params.empty()) params.back().visible = isVisible;
        return *this;
    }

    DynamicSchemaSpec& WidgetHint(ClayPropertyWidgetHint hint) {
        if (!params.empty()) params.back().widgetHint = hint;
        return *this;
    }

    DynamicSchemaSpec& ValueRole(ClayPropertyValueRole role) {
        if (!params.empty()) params.back().valueRole = role;
        return *this;
    }

    DynamicSchemaSpec& DisplayOrder(int32_t order) {
        if (!params.empty()) params.back().displayOrder = order;
        return *this;
    }

    Result<DynamicSchemaHandle> Register(const HostContext& host) const {
        const auto* api = host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA);
        if (!api || !api->register_dynamic_schema) {
            return Result<DynamicSchemaHandle>::Fail(
                CLAY_ERR_UNSUPPORTED,
                "Host does not provide clay.schema dynamic schema registration.");
        }

        auto cbState = std::make_unique<DynamicSchemaHandle::CallbackState>();
        cbState->onApply = onApply;
        cbState->onChanged = onChanged;
        cbState->getStatus = getStatus;

        std::vector<const char*> targetPtrs;
        targetPtrs.reserve(canOnlyApplyTo.size());
        for (const std::string& t : canOnlyApplyTo) {
            targetPtrs.push_back(t.c_str());
        }

        std::vector<std::vector<const char*>> enumValPtrs;
        std::vector<std::vector<const char*>> enumLabelPtrs;
        enumValPtrs.reserve(params.size());
        enumLabelPtrs.reserve(params.size());

        std::vector<ClayDynamicParamDesc> paramDescs;
        paramDescs.reserve(params.size());
        for (const DynamicParamSpec& p : params) {
            auto& vals = enumValPtrs.emplace_back();
            vals.reserve(p.enumValues.size());
            for (const std::string& v : p.enumValues) {
                vals.push_back(v.c_str());
            }
            auto& labels = enumLabelPtrs.emplace_back();
            labels.reserve(p.enumLabels.size());
            for (const std::string& l : p.enumLabels) {
                labels.push_back(l.c_str());
            }

            ClayDynamicParamDesc pd{};
            pd.struct_size = sizeof(ClayDynamicParamDesc);
            pd.param_type = static_cast<uint32_t>(p.paramType);
            pd.display_order = p.displayOrder;
            pd.widget_hint = static_cast<uint32_t>(p.widgetHint);
            pd.value_role = static_cast<uint32_t>(p.valueRole);
            pd.has_min = p.minValue.has_value() ? CLAY_TRUE : CLAY_FALSE;
            pd.has_max = p.maxValue.has_value() ? CLAY_TRUE : CLAY_FALSE;
            pd.has_drag_speed = p.dragSpeed.has_value() ? CLAY_TRUE : CLAY_FALSE;
            pd.keyable = p.keyable ? CLAY_TRUE : CLAY_FALSE;
            pd.stepped = p.stepped ? CLAY_TRUE : CLAY_FALSE;
            pd.editable = p.editable ? CLAY_TRUE : CLAY_FALSE;
            pd.visible = p.visible ? CLAY_TRUE : CLAY_FALSE;
            pd.default_bool = p.defaultBool ? CLAY_TRUE : CLAY_FALSE;
            pd.min_value = p.minValue.value_or(0.0);
            pd.max_value = p.maxValue.value_or(1.0);
            pd.drag_speed = p.dragSpeed.value_or(0.01);
            pd.default_int = p.defaultInt;
            pd.default_double = p.defaultDouble;
            pd.default_vec3[0] = p.defaultVec3[0];
            pd.default_vec3[1] = p.defaultVec3[1];
            pd.default_vec3[2] = p.defaultVec3[2];
            pd.name = p.name.c_str();
            pd.display_name = p.displayName.empty() ? nullptr : p.displayName.c_str();
            pd.section = p.section.empty() ? nullptr : p.section.c_str();
            pd.tooltip = p.tooltip.empty() ? nullptr : p.tooltip.c_str();
            pd.format = p.format.empty() ? nullptr : p.format.c_str();
            pd.default_string = p.defaultString.empty() ? nullptr : p.defaultString.c_str();
            pd.enum_values = vals.empty() ? nullptr : vals.data();
            pd.enum_value_count = static_cast<uint32_t>(vals.size());
            pd.enum_labels = labels.empty() ? nullptr : labels.data();
            pd.enum_label_count = static_cast<uint32_t>(labels.size());
            paramDescs.push_back(pd);
        }

        ClayDynamicSchemaDesc desc{};
        desc.struct_size = sizeof(ClayDynamicSchemaDesc);
        desc.kind = static_cast<uint32_t>(kind);
        desc.multi_apply = multiApply ? CLAY_TRUE : CLAY_FALSE;
        desc.suppress_during_take_playback =
            suppressDuringTakePlayback ? CLAY_TRUE : CLAY_FALSE;
        desc.can_only_apply_to_count = static_cast<uint32_t>(targetPtrs.size());
        desc.param_count = static_cast<uint32_t>(paramDescs.size());
        desc.schema_identifier = schemaIdentifier.c_str();
        desc.type_id = typeId.c_str();
        desc.display_name = displayName.empty() ? nullptr : displayName.c_str();
        desc.category = category.empty() ? nullptr : category.c_str();
        desc.property_namespace =
            propertyNamespace.empty() ? nullptr : propertyNamespace.c_str();
        desc.can_only_apply_to = targetPtrs.empty() ? nullptr : targetPtrs.data();
        desc.params = paramDescs.empty() ? nullptr : paramDescs.data();
        desc.user_data = cbState.get();
        desc.on_apply = cbState->onApply ? &OnApplyTrampoline : nullptr;
        desc.on_changed = cbState->onChanged ? &OnChangedTrampoline : nullptr;
        desc.get_status = cbState->getStatus ? &GetStatusTrampoline : nullptr;

        ErrorScope err;
        const ClayStatus st = api->register_dynamic_schema(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<DynamicSchemaHandle>(
                st, "Failed to register dynamic USD schema.");
        }

        return Result<DynamicSchemaHandle>::Success(
            DynamicSchemaHandle(api, host.Owner(), schemaIdentifier, std::move(cbState)));
    }

private:
    static ClayStatus CLAY_EXT_CALL OnApplyTrampoline(
        void* userData,
        ClayCommandContext* ctx,
        const char* hostPrimPath,
        const char* instanceName,
        ClayErrorBuffer* outError) {
        auto* state = static_cast<DynamicSchemaHandle::CallbackState*>(userData);
        if (!state || !state->onApply) {
            return CLAY_OK;
        }
        try {
            auto res = state->onApply(
                ctx, hostPrimPath ? hostPrimPath : "", instanceName ? instanceName : "");
            if (!res) {
                clay_write_error(
                    outError,
                    res.Message().empty() ? "Dynamic schema apply hook failed."
                                          : res.Message().c_str());
                return res.Status();
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in dynamic schema apply hook.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static void CLAY_EXT_CALL OnChangedTrampoline(void* userData,
                                                  const char* identityPath) {
        auto* state = static_cast<DynamicSchemaHandle::CallbackState*>(userData);
        if (!state || !state->onChanged) {
            return;
        }
        try {
            state->onChanged(identityPath ? identityPath : "");
        } catch (...) {
        }
    }

    static ClayStatus CLAY_EXT_CALL GetStatusTrampoline(
        void* userData,
        const char* hostPrimPath,
        const char* identityPath,
        uint32_t* outLevel,
        ClayByteWriter* outMessage) {
        auto* state = static_cast<DynamicSchemaHandle::CallbackState*>(userData);
        if (!state || !state->getStatus || !outLevel) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            const SchemaStatusResult res = state->getStatus(
                hostPrimPath ? hostPrimPath : "", identityPath ? identityPath : "");
            *outLevel = static_cast<uint32_t>(res.level);
            if (outMessage && outMessage->write && !res.message.empty()) {
                return clay_write_str(outMessage, res.message.data(),
                                      static_cast<uint64_t>(res.message.size()));
            }
            return CLAY_OK;
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }
};

/** Stateless client for applied API schema & property policy queries ("clay.schema"). */
class Schema {
public:
    Schema() noexcept = default;
    explicit Schema(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClaySchemaApi* Raw() const noexcept { return api_; }

    bool CanAuthorUsdProperty(ClayCommandContext* ctx,
                              const char* primPath,
                              const char* propertyName,
                              std::string* outReason = nullptr) const {
        if (outReason) {
            outReason->clear();
        }
        if (!api_ || !api_->can_author_usd_property) {
            return true;
        }
        ClayBool allowed = CLAY_TRUE;
        StringByteWriter writer;
        const ClayStatus st = api_->can_author_usd_property(
            ctx, primPath, propertyName, &allowed, outReason ? writer.Raw() : nullptr);
        if (outReason) {
            *outReason = writer.Take();
        }
        return st == CLAY_OK && allowed != CLAY_FALSE;
    }

    Result<void> AttachAppliedSchema(ClayCommandContext* ctx,
                                     const char* primPath,
                                     const char* schemaIdentifier,
                                     const char* instanceNameOrNull = nullptr) const {
        if (!api_ || !api_->attach_applied_schema) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        ErrorScope err;
        const ClayStatus st = api_->attach_applied_schema(
            ctx, primPath, schemaIdentifier, instanceNameOrNull, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to attach applied schema.");
        }
        return Result<void>::Success();
    }

    Result<void> DetachAppliedSchema(ClayCommandContext* ctx,
                                     const char* primPath,
                                     const char* schemaIdentifier,
                                     const char* instanceNameOrNull = nullptr) const {
        if (!api_ || !api_->detach_applied_schema) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        ErrorScope err;
        const ClayStatus st = api_->detach_applied_schema(
            ctx, primPath, schemaIdentifier, instanceNameOrNull, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to detach applied schema.");
        }
        return Result<void>::Success();
    }

    bool HasAppliedSchema(ClayCommandContext* ctx,
                          const char* primPath,
                          const char* schemaIdentifier,
                          const char* instanceNameOrNull = nullptr) const noexcept {
        if (!api_ || !api_->has_applied_schema) {
            return false;
        }
        ClayBool hasSchema = CLAY_FALSE;
        return api_->has_applied_schema(
                   ctx, primPath, schemaIdentifier, instanceNameOrNull, &hasSchema) == CLAY_OK &&
               hasSchema != CLAY_FALSE;
    }

    Result<std::vector<std::string>> ListAppliedSchemas(
        ClayCommandContext* ctx,
        const char* primPath) const {
        if (!api_ || !api_->list_applied_schemas) {
            return Result<std::vector<std::string>>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        std::vector<std::string> out;
        auto visitor = [](void* ud, const char* const* strings, uint32_t count) -> ClayStatus {
            auto* dst = static_cast<std::vector<std::string>*>(ud);
            dst->clear();
            dst->reserve(count);
            for (uint32_t i = 0; i < count; ++i) {
                dst->emplace_back(strings[i] ? strings[i] : "");
            }
            return CLAY_OK;
        };
        const ClayStatus st = api_->list_applied_schemas(ctx, primPath, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<std::vector<std::string>>::Fail(
                st, "Failed to list applied schemas.");
        }
        return Result<std::vector<std::string>>::Success(std::move(out));
    }

private:
    const ClaySchemaApi* api_ = nullptr;
};

/**
 * Movable, destructor-safe RAII registry owning all registered schema consumers,
 * USD binding consumers, properties, categories, policies, and slot sync rules.
 */
class SchemaRegistry {
public:
    SchemaRegistry() noexcept = default;
    ~SchemaRegistry() { Clear(); }

    SchemaRegistry(const SchemaRegistry&) = delete;
    SchemaRegistry& operator=(const SchemaRegistry&) = delete;

    SchemaRegistry(SchemaRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          consumers_(std::move(other.consumers_)),
          bindings_(std::move(other.bindings_)),
          registeredProperties_(std::move(other.registeredProperties_)),
          registeredCategories_(std::move(other.registeredCategories_)),
          registeredPolicies_(std::move(other.registeredPolicies_)),
          registeredSlotSchemas_(std::move(other.registeredSlotSchemas_)),
          dynamicSchemas_(std::move(other.dynamicSchemas_)) {}

    SchemaRegistry& operator=(SchemaRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            consumers_ = std::move(other.consumers_);
            bindings_ = std::move(other.bindings_);
            registeredProperties_ = std::move(other.registeredProperties_);
            registeredCategories_ = std::move(other.registeredCategories_);
            registeredPolicies_ = std::move(other.registeredPolicies_);
            registeredSlotSchemas_ = std::move(other.registeredSlotSchemas_);
            dynamicSchemas_ = std::move(other.dynamicSchemas_);
        }
        return *this;
    }

    Result<void> RegisterDynamicSchema(const HostContext& host,
                                       const DynamicSchemaSpec& spec) {
        auto res = spec.Register(host);
        if (!res) {
            return Result<void>::Fail(res.Status(), res.Message());
        }
        dynamicSchemas_.push_back(std::move(*res));
        return Result<void>::Success();
    }

    Result<void> RegisterConsumer(const HostContext& host, SchemaConsumerSpec spec) {
        const auto* api = host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA);
        if (!api || !api->register_schema_consumer) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        auto entry = std::make_unique<SchemaConsumerSpec>(std::move(spec));
        std::vector<const char*> consumedPtrs;
        consumedPtrs.reserve(entry->consumedProperties.size());
        for (const std::string& p : entry->consumedProperties) {
            consumedPtrs.push_back(p.c_str());
        }

        ClaySchemaConsumerDesc desc{};
        desc.struct_size = sizeof(ClaySchemaConsumerDesc);
        desc.kind = static_cast<uint32_t>(entry->kind);
        desc.consumed_property_count = static_cast<uint32_t>(consumedPtrs.size());
        desc.suppress_during_take_playback =
            entry->suppressDuringTakePlayback ? CLAY_TRUE : CLAY_FALSE;
        desc.schema_identifier = entry->schemaIdentifier.c_str();
        desc.type_id = entry->typeId.c_str();
        desc.display_name =
            entry->displayName.empty() ? nullptr : entry->displayName.c_str();
        desc.category = entry->category.empty() ? nullptr : entry->category.c_str();
        desc.enabled_property =
            entry->enabledProperty.empty() ? nullptr : entry->enabledProperty.c_str();
        desc.consumed_properties = consumedPtrs.empty() ? nullptr : consumedPtrs.data();
        desc.user_data = entry.get();
        desc.on_apply = entry->onApply ? &ConsumerOnApplyTrampoline : nullptr;
        desc.on_changed = entry->onChanged ? &ConsumerOnChangedTrampoline : nullptr;
        desc.get_status = entry->getStatus ? &ConsumerGetStatusTrampoline : nullptr;

        ErrorScope err;
        const ClayStatus st = api->register_schema_consumer(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register schema consumer.");
        }
        api_ = api;
        owner_ = host.Owner();
        consumers_.push_back(std::move(entry));
        return Result<void>::Success();
    }

    Result<void> RegisterUsdBindingConsumer(const HostContext& host,
                                            UsdBindingConsumerSpec spec) {
        const auto* api = host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA);
        if (!api || !api->register_usd_binding_consumer) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        auto entry = std::make_unique<UsdBindingConsumerSpec>(std::move(spec));
        std::vector<const char*> propPtrs;
        propPtrs.reserve(entry->ownedProperties.size());
        for (const std::string& p : entry->ownedProperties) {
            propPtrs.push_back(p.c_str());
        }
        std::vector<const char*> schemaPtrs;
        schemaPtrs.reserve(entry->ownedSchemas.size());
        for (const std::string& s : entry->ownedSchemas) {
            schemaPtrs.push_back(s.c_str());
        }

        ClayUsdBindingConsumerDesc desc{};
        desc.struct_size = sizeof(ClayUsdBindingConsumerDesc);
        desc.deformation_source = static_cast<uint32_t>(entry->deformationSource);
        desc.order = entry->order;
        desc.owned_property_count = static_cast<uint32_t>(propPtrs.size());
        desc.owned_schema_count = static_cast<uint32_t>(schemaPtrs.size());
        desc.schema_identifier = entry->schemaIdentifier.c_str();
        desc.type_id = entry->typeId.c_str();
        desc.display_name =
            entry->displayName.empty() ? nullptr : entry->displayName.c_str();
        desc.enabled_property = entry->enabledProperty.c_str();
        desc.owned_properties = propPtrs.empty() ? nullptr : propPtrs.data();
        desc.owned_schemas = schemaPtrs.empty() ? nullptr : schemaPtrs.data();
        desc.user_data = entry.get();
        desc.identify = entry->identify ? &BindingIdentifyTrampoline : nullptr;
        desc.get_status = entry->getStatus ? &BindingGetStatusTrampoline : nullptr;

        ErrorScope err;
        const ClayStatus st =
            api->register_usd_binding_consumer(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register USD binding consumer.");
        }
        api_ = api;
        owner_ = host.Owner();
        bindings_.push_back(std::move(entry));
        return Result<void>::Success();
    }

    Result<void> RegisterProperty(const HostContext& host,
                                  const SchemaPropertySpec& spec) {
        const auto* api = host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA);
        if (!api || !api->register_schema_property) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        std::vector<const char*> labelPtrs;
        labelPtrs.reserve(spec.enumLabels.size());
        for (const std::string& l : spec.enumLabels) {
            labelPtrs.push_back(l.c_str());
        }
        std::vector<const char*> valuePtrs;
        valuePtrs.reserve(spec.enumValues.size());
        for (const std::string& v : spec.enumValues) {
            valuePtrs.push_back(v.c_str());
        }

        ClaySchemaPropertyDesc desc{};
        desc.struct_size = sizeof(ClaySchemaPropertyDesc);
        desc.display_order = spec.displayOrder;
        desc.widget_hint = static_cast<uint32_t>(spec.widgetHint);
        desc.value_role = static_cast<uint32_t>(spec.valueRole);
        desc.has_min = spec.minValue.has_value() ? CLAY_TRUE : CLAY_FALSE;
        desc.has_max = spec.maxValue.has_value() ? CLAY_TRUE : CLAY_FALSE;
        desc.has_drag_speed = spec.dragSpeed.has_value() ? CLAY_TRUE : CLAY_FALSE;
        desc.keyable = spec.keyable ? CLAY_TRUE : CLAY_FALSE;
        desc.stepped = spec.stepped ? CLAY_TRUE : CLAY_FALSE;
        desc.editable = spec.editable ? CLAY_TRUE : CLAY_FALSE;
        desc.visible = spec.visible ? CLAY_TRUE : CLAY_FALSE;
        desc.min_value = spec.minValue.value_or(0.0);
        desc.max_value = spec.maxValue.value_or(0.0);
        desc.drag_speed = spec.dragSpeed.value_or(0.0);
        desc.schema_identifier = spec.schemaIdentifier.c_str();
        desc.property_id = spec.propertyId.c_str();
        desc.display_name = spec.displayName.empty() ? nullptr : spec.displayName.c_str();
        desc.section = spec.section.empty() ? nullptr : spec.section.c_str();
        desc.tooltip = spec.tooltip.empty() ? nullptr : spec.tooltip.c_str();
        desc.format = spec.format.empty() ? nullptr : spec.format.c_str();
        desc.enum_labels = labelPtrs.empty() ? nullptr : labelPtrs.data();
        desc.enum_label_count = static_cast<uint32_t>(labelPtrs.size());
        desc.enum_values = valuePtrs.empty() ? nullptr : valuePtrs.data();
        desc.enum_value_count = static_cast<uint32_t>(valuePtrs.size());

        ErrorScope err;
        const ClayStatus st = api->register_schema_property(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register schema property.");
        }
        api_ = api;
        owner_ = host.Owner();
        registeredProperties_.emplace_back(spec.schemaIdentifier, spec.propertyId);
        return Result<void>::Success();
    }

    Result<void> RegisterCategory(const HostContext& host,
                                  const SchemaCategorySpec& spec) {
        const auto* api = host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA);
        if (!api || !api->register_schema_category) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        ClaySchemaCategoryDesc desc{};
        desc.struct_size = sizeof(ClaySchemaCategoryDesc);
        desc.schema_identifier = spec.schemaIdentifier.c_str();
        desc.category = spec.category.c_str();
        desc.display_name =
            spec.displayName.empty() ? nullptr : spec.displayName.c_str();

        ErrorScope err;
        const ClayStatus st = api->register_schema_category(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register schema category.");
        }
        api_ = api;
        owner_ = host.Owner();
        registeredCategories_.push_back(spec.schemaIdentifier);
        return Result<void>::Success();
    }

    Result<void> RegisterUsdPropertyPolicy(const HostContext& host,
                                           const UsdPropertyPolicySpec& spec) {
        const auto* api = host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA);
        if (!api || !api->register_usd_property_policy) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        std::vector<const char*> propPtrs;
        propPtrs.reserve(spec.properties.size());
        for (const std::string& p : spec.properties) {
            propPtrs.push_back(p.c_str());
        }

        ClayUsdPropertyPolicyDesc desc{};
        desc.struct_size = sizeof(ClayUsdPropertyPolicyDesc);
        desc.property_count = static_cast<uint32_t>(propPtrs.size());
        desc.schema_identifier = spec.schemaIdentifier.c_str();
        desc.properties = propPtrs.empty() ? nullptr : propPtrs.data();
        desc.guidance = spec.guidance.c_str();

        ErrorScope err;
        const ClayStatus st =
            api->register_usd_property_policy(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register USD property policy.");
        }
        api_ = api;
        owner_ = host.Owner();
        registeredPolicies_.push_back(spec.schemaIdentifier);
        return Result<void>::Success();
    }

    Result<void> RegisterRelationshipSlotSync(const HostContext& host,
                                              const RelationshipSlotSyncSpec& spec) {
        const auto* api = host.QueryInterface<ClaySchemaApi>(CLAY_IFACE_SCHEMA);
        if (!api || !api->register_relationship_slot_sync) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.schema.");
        }
        ClayRelationshipSlotSyncDesc desc{};
        desc.struct_size = sizeof(ClayRelationshipSlotSyncDesc);
        desc.schema_identifier = spec.schemaIdentifier.c_str();
        desc.relationship_name = spec.relationshipName.c_str();
        desc.slots_attribute_name = spec.slotsAttributeName.c_str();

        ErrorScope err;
        const ClayStatus st =
            api->register_relationship_slot_sync(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register relationship slot sync.");
        }
        api_ = api;
        owner_ = host.Owner();
        registeredSlotSchemas_.push_back(spec.schemaIdentifier);
        return Result<void>::Success();
    }

    void Clear() noexcept {
        for (auto it = dynamicSchemas_.rbegin(); it != dynamicSchemas_.rend(); ++it) {
            it->Reset();
        }
        dynamicSchemas_.clear();
        if (api_ && owner_) {
            if (api_->unregister_relationship_slot_sync) {
                for (auto it = registeredSlotSchemas_.rbegin();
                     it != registeredSlotSchemas_.rend(); ++it) {
                    (void)api_->unregister_relationship_slot_sync(owner_, it->c_str());
                }
            }
            if (api_->unregister_usd_property_policy) {
                for (auto it = registeredPolicies_.rbegin();
                     it != registeredPolicies_.rend(); ++it) {
                    (void)api_->unregister_usd_property_policy(owner_, it->c_str());
                }
            }
            if (api_->unregister_schema_category) {
                for (auto it = registeredCategories_.rbegin();
                     it != registeredCategories_.rend(); ++it) {
                    (void)api_->unregister_schema_category(owner_, it->c_str());
                }
            }
            if (api_->unregister_schema_property) {
                for (auto it = registeredProperties_.rbegin();
                     it != registeredProperties_.rend(); ++it) {
                    (void)api_->unregister_schema_property(
                        owner_, it->first.c_str(), it->second.c_str());
                }
            }
            if (api_->unregister_usd_binding_consumer) {
                for (auto it = bindings_.rbegin(); it != bindings_.rend(); ++it) {
                    if (*it) {
                        (void)api_->unregister_usd_binding_consumer(
                            owner_, (*it)->typeId.c_str());
                    }
                }
            }
            if (api_->unregister_schema_consumer) {
                for (auto it = consumers_.rbegin(); it != consumers_.rend(); ++it) {
                    if (*it) {
                        (void)api_->unregister_schema_consumer(
                            owner_, (*it)->typeId.c_str());
                    }
                }
            }
        }
        registeredSlotSchemas_.clear();
        registeredPolicies_.clear();
        registeredCategories_.clear();
        registeredProperties_.clear();
        bindings_.clear();
        consumers_.clear();
        api_ = nullptr;
        owner_ = nullptr;
    }

private:
    static ClayStatus CLAY_EXT_CALL ConsumerOnApplyTrampoline(
        void* userData,
        ClayCommandContext* ctx,
        const char* hostPrimPath,
        const char* instanceName,
        ClayErrorBuffer* outError) {
        auto* entry = static_cast<SchemaConsumerSpec*>(userData);
        if (!entry || !entry->onApply) {
            return CLAY_OK;
        }
        try {
            auto res = entry->onApply(
                ctx, hostPrimPath ? hostPrimPath : "", instanceName ? instanceName : "");
            if (!res) {
                clay_write_error(
                    outError,
                    res.Message().empty() ? "Schema apply hook failed."
                                          : res.Message().c_str());
                return res.Status();
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in schema apply hook.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static void CLAY_EXT_CALL ConsumerOnChangedTrampoline(void* userData,
                                                          const char* identityPath) {
        auto* entry = static_cast<SchemaConsumerSpec*>(userData);
        if (!entry || !entry->onChanged) {
            return;
        }
        try {
            entry->onChanged(identityPath ? identityPath : "");
        } catch (...) {
        }
    }

    static ClayStatus CLAY_EXT_CALL ConsumerGetStatusTrampoline(
        void* userData,
        const char* hostPrimPath,
        const char* identityPath,
        uint32_t* outLevel,
        ClayByteWriter* outMessage) {
        auto* entry = static_cast<SchemaConsumerSpec*>(userData);
        if (!entry || !entry->getStatus || !outLevel) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            const SchemaStatusResult res = entry->getStatus(
                hostPrimPath ? hostPrimPath : "", identityPath ? identityPath : "");
            *outLevel = static_cast<uint32_t>(res.level);
            if (outMessage && outMessage->write && !res.message.empty()) {
                return clay_write_str(outMessage, res.message.data(),
                                      static_cast<uint64_t>(res.message.size()));
            }
            return CLAY_OK;
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL BindingIdentifyTrampoline(
        void* userData,
        const char* hostPrimPath,
        ClayByteWriter* outIdentityPath) {
        auto* entry = static_cast<UsdBindingConsumerSpec*>(userData);
        if (!entry || !entry->identify || !outIdentityPath) {
            return CLAY_ERR_NOT_FOUND;
        }
        try {
            const std::string id = entry->identify(hostPrimPath ? hostPrimPath : "");
            if (id.empty()) {
                return CLAY_ERR_NOT_FOUND;
            }
            return clay_write_str(outIdentityPath, id.data(),
                                  static_cast<uint64_t>(id.size()));
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL BindingGetStatusTrampoline(
        void* userData,
        const char* hostPrimPath,
        const char* identityPath,
        uint32_t* outLevel,
        ClayByteWriter* outMessage) {
        auto* entry = static_cast<UsdBindingConsumerSpec*>(userData);
        if (!entry || !entry->getStatus || !outLevel) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            const SchemaStatusResult res = entry->getStatus(
                hostPrimPath ? hostPrimPath : "", identityPath ? identityPath : "");
            *outLevel = static_cast<uint32_t>(res.level);
            if (outMessage && outMessage->write && !res.message.empty()) {
                return clay_write_str(outMessage, res.message.data(),
                                      static_cast<uint64_t>(res.message.size()));
            }
            return CLAY_OK;
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }

    const ClaySchemaApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<SchemaConsumerSpec>> consumers_;
    std::vector<std::unique_ptr<UsdBindingConsumerSpec>> bindings_;
    std::vector<std::pair<std::string, std::string>> registeredProperties_;
    std::vector<std::string> registeredCategories_;
    std::vector<std::string> registeredPolicies_;
    std::vector<std::string> registeredSlotSchemas_;
    std::vector<DynamicSchemaHandle> dynamicSchemas_;
};

} // namespace clay::ext
