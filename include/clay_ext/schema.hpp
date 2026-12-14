/**
 * @file clay_ext/schema.hpp
 * @brief C++20 declarative USD schema registration over clay_abi/clay_schema.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_schema.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace clay::ext {

struct SchemaPropertySpec {
    std::string schemaIdentifier;
    std::string propertyId;
    std::string displayName;
    int32_t displayOrder = 0;
    std::optional<double> minValue;
    std::optional<double> maxValue;
    bool keyable = false;
};

struct SchemaConsumerSpec {
    std::string schemaIdentifier;
    std::string typeId;
    std::string displayName;
    std::string category;
    std::string enabledProperty;
    ClaySchemaConsumerKind kind = CLAY_SCHEMA_CONSUMER_DEFORMER;
    std::function<bool(ClayCommandContext*, std::string_view, std::string_view, std::string&)> onApply;
};

class SchemaRegistryHandle {
public:
    bool RegisterProperty(const HostContext& host,
                          const SchemaPropertySpec& spec,
                          std::string& error) const {
        const auto* api = host.QueryInterface<ClaySchemaApiV1>(
            CLAY_SCHEMA_INTERFACE_ID, CLAY_SCHEMA_INTERFACE_VERSION);
        if (!api || !api->register_schema_property) {
            error = "Host does not provide clay.schema.v1.";
            return false;
        }
        ClaySchemaPropertyDesc desc{};
        desc.struct_size = sizeof(ClaySchemaPropertyDesc);
        desc.schema_identifier = spec.schemaIdentifier.c_str();
        desc.property_id = spec.propertyId.c_str();
        desc.display_name = spec.displayName.empty() ? nullptr : spec.displayName.c_str();
        desc.display_order = spec.displayOrder;
        desc.has_min = spec.minValue.has_value() ? 1u : 0u;
        desc.min_value = spec.minValue.value_or(0.0);
        desc.has_max = spec.maxValue.has_value() ? 1u : 0u;
        desc.max_value = spec.maxValue.value_or(0.0);
        desc.keyable = spec.keyable ? 1u : 0u;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_schema_property(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register schema property.";
            return false;
        }
        return true;
    }

    bool RegisterConsumer(const HostContext& host,
                          SchemaConsumerSpec spec,
                          std::string& error) {
        const auto* api = host.QueryInterface<ClaySchemaApiV1>(
            CLAY_SCHEMA_INTERFACE_ID, CLAY_SCHEMA_INTERFACE_VERSION);
        if (!api || !api->register_schema_consumer) {
            error = "Host does not provide clay.schema.v1.";
            return false;
        }
        auto entry = std::make_unique<SchemaConsumerSpec>(std::move(spec));
        ClaySchemaConsumerDesc desc{};
        desc.struct_size = sizeof(ClaySchemaConsumerDesc);
        desc.schema_identifier = entry->schemaIdentifier.c_str();
        desc.type_id = entry->typeId.c_str();
        desc.display_name = entry->displayName.c_str();
        desc.category = entry->category.c_str();
        desc.enabled_property = entry->enabledProperty.c_str();
        desc.kind = static_cast<uint32_t>(entry->kind);
        desc.user_data = entry.get();
        desc.on_apply = entry->onApply ? &OnApplyTrampoline : nullptr;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_schema_consumer(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register schema consumer.";
            return false;
        }
        consumers_.push_back(std::move(entry));
        return true;
    }

    void Clear() noexcept { consumers_.clear(); }

private:
    static int32_t CLAY_EXT_CALL OnApplyTrampoline(void* userData,
                                                   ClayCommandContext* ctx,
                                                   const char* hostPrimPath,
                                                   const char* instanceName,
                                                   ClayErrorBuffer* outError) {
        auto* entry = static_cast<SchemaConsumerSpec*>(userData);
        if (!entry || !entry->onApply)
            return CLAY_STATUS_OK;
        try {
            std::string error;
            if (!entry->onApply(ctx, hostPrimPath ? hostPrimPath : "",
                                instanceName ? instanceName : "", error)) {
                clay_abi_write_error(
                    outError, error.empty() ? "Schema apply hook failed." : error.c_str());
                return CLAY_STATUS_ERROR;
            }
            return CLAY_STATUS_OK;
        } catch (const std::exception& ex) {
            clay_abi_write_error(outError, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outError, "Unknown exception in schema apply hook.");
            return CLAY_STATUS_ERROR;
        }
    }

    std::vector<std::unique_ptr<SchemaConsumerSpec>> consumers_;
};

} // namespace clay::ext
