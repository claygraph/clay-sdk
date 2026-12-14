/**
 * @file clay_ext/deformer.hpp
 * @brief C++20 GPU/CPU deformer registration wrapper over clay_abi/clay_deformer.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_deformer.h"
#include "clay_ext/extension.hpp"

#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct StreamRef {
    ClayDeformationStream stream = CLAY_DEFORM_STREAM_CUSTOM;
    ClayDeformationSpace space = CLAY_DEFORM_SPACE_MESH_LOCAL;
    std::string name;
};

struct KernelBinding {
    ClayDeformationStream stream = CLAY_DEFORM_STREAM_CUSTOM;
    std::string name;
    uint32_t descriptorBinding = 0;
    ClayDeformationBindingAccess access = CLAY_DEFORM_ACCESS_READ;
    std::string shaderInputName;
    uint32_t descriptorSet = 0;
};

struct ResourceLayout {
    ClayDeformationStream stream = CLAY_DEFORM_STREAM_CUSTOM;
    std::string name;
    ClayDeformationResourceCardinality cardinality = CLAY_DEFORM_CARDINALITY_VERTEX_COUNT;
    uint64_t fixedElementCount = 0;
    uint32_t elementStrideBytes = 0;
    ClayDeformationResourceRefreshClass refreshClass = CLAY_DEFORM_REFRESH_STATIC;
    bool requiresInitialPayload = true;
};

struct PrimvarRequirement {
    std::string name;
    ClayDeformationPrimvarDomain domain = CLAY_DEFORM_PRIMVAR_VERTEX;
    ClayDeformationPrimvarValueType valueType = CLAY_DEFORM_VALUE_FLOAT;
    uint32_t elementSize = 1;
    bool required = true;
    bool retargetable = false;
};

struct KernelSpec {
    ClayDeformationKernelAdapter adapter = CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE;
    std::string shaderSpvPath;
    std::string entryPoint = "main";
    uint32_t workgroupSizeX = 64;
    ClayDeformationDispatchCardinality dispatchCardinality =
        CLAY_DEFORM_DISPATCH_VERTEX_AND_FACE_VARYING_COUNT;
    std::vector<KernelBinding> bindings;
};

struct KernelManifestSpec {
    std::string operationId;
    int32_t operationVersion = 1;
    std::string displayName;
    KernelSpec kernel;
    std::vector<StreamRef> inputs;
    std::vector<StreamRef> outputs;
    std::vector<PrimvarRequirement> requiredPrimvars;
    std::vector<ResourceLayout> resourceLayouts;
    std::vector<std::string> featureFlags;
};

class BoundsEvaluator {
public:
    virtual ~BoundsEvaluator() = default;
    virtual bool Evaluate(const ClayBBox3& input,
                          std::span<const ClayDeformerPayloadSlice> payloads,
                          ClayBBox3& outBounds,
                          uint64_t& outWorkItems) const = 0;

    template <typename T>
    static bool ReadPayloadValue(std::span<const ClayDeformerPayloadSlice> payloads,
                                 uint64_t index,
                                 size_t byteOffset,
                                 T& outValue) noexcept {
        if (index == UINT64_MAX || index >= payloads.size())
            return false;
        const ClayDeformerPayloadSlice& slice = payloads[static_cast<size_t>(index)];
        if (!slice.data || byteOffset + sizeof(T) > slice.size)
            return false;
        std::memcpy(&outValue, slice.data + byteOffset, sizeof(T));
        return true;
    }
};

struct BoundsCompileHelper {
    const ClayDeformerBoundsCompileQuery* raw = nullptr;

    uint64_t FindPayloadIndex(ClayDeformationStream stream,
                              const char* name) const noexcept {
        return (raw && raw->find_payload_index)
            ? raw->find_payload_index(raw->host_ctx, static_cast<uint32_t>(stream), name)
            : UINT64_MAX;
    }
};

struct ParamSnapshot {
    const ClayDeformerParamReader* raw = nullptr;

    bool IsComplete() const noexcept {
        return raw && raw->is_complete && raw->is_complete(raw->host_ctx) != 0;
    }

    std::optional<double> FindNumber(const char* name) const noexcept {
        double value = 0.0;
        if (raw && raw->find_number && raw->find_number(raw->host_ctx, name, &value) != 0)
            return value;
        return std::nullopt;
    }

    std::optional<std::string> FindString(const char* name) const {
        ClayStringView view{};
        if (raw && raw->find_string && raw->find_string(raw->host_ctx, name, &view) != 0)
            return std::string(detail::FromView(view));
        return std::nullopt;
    }

    std::optional<bool> FindBool(const char* name) const noexcept {
        int32_t value = 0;
        if (raw && raw->find_bool && raw->find_bool(raw->host_ctx, name, &value) != 0)
            return value != 0;
        return std::nullopt;
    }
};

struct OperationSpec {
    std::string operationId;
    int32_t operationVersion = 1;
    std::string displayName;
    std::string sourceSuffix;
    std::string sourceDisplayName;
    std::string nodeSuffix;
    std::vector<StreamRef> inputs;
    std::vector<StreamRef> outputs;
    std::vector<PrimvarRequirement> requiredPrimvars;
    std::vector<KernelSpec> kernels;
    std::vector<uint8_t> parameterData;
    uint32_t dirtyDependencies = 0;
    std::function<std::unique_ptr<BoundsEvaluator>(const BoundsCompileHelper&)> boundsCompiler;
};

using PayloadBuildCallback = std::function<bool(
    const ClayDeformerPayloadQuery&, std::vector<uint8_t>&, std::string&)>;

using OperationBuildCallback = std::function<bool(
    const ParamSnapshot&, OperationSpec&, std::string&)>;

class DeformerRegistryHandle {
public:
    bool RegisterKernel(const HostContext& host,
                        const KernelManifestSpec& spec,
                        std::string& error) const {
        const auto* api = host.QueryInterface<ClayDeformerApiV1>(
            CLAY_DEFORMER_INTERFACE_ID, CLAY_DEFORMER_INTERFACE_VERSION);
        if (!api || !api->register_kernel) {
            error = "Host does not provide clay.deformer.v1.";
            return false;
        }
        std::vector<ClayDeformerKernelBinding> bindings;
        bindings.reserve(spec.kernel.bindings.size());
        for (const auto& b : spec.kernel.bindings) {
            bindings.push_back(ClayDeformerKernelBinding{
                static_cast<uint32_t>(b.stream),
                b.name.c_str(),
                b.shaderInputName.empty() ? nullptr : b.shaderInputName.c_str(),
                b.descriptorSet,
                b.descriptorBinding,
                static_cast<uint32_t>(b.access),
            });
        }
        std::vector<ClayDeformerStreamRef> inputs = PackStreams(spec.inputs);
        std::vector<ClayDeformerStreamRef> outputs = PackStreams(spec.outputs);
        std::vector<ClayDeformerPrimvarReq> primvars = PackPrimvars(spec.requiredPrimvars);
        std::vector<ClayDeformerResourceLayout> layouts;
        layouts.reserve(spec.resourceLayouts.size());
        for (const auto& l : spec.resourceLayouts) {
            layouts.push_back(ClayDeformerResourceLayout{
                static_cast<uint32_t>(l.stream),
                l.name.c_str(),
                static_cast<uint32_t>(l.cardinality),
                l.fixedElementCount,
                l.elementStrideBytes,
                l.requiresInitialPayload ? 1u : 0u,
                static_cast<uint32_t>(l.refreshClass),
            });
        }
        std::vector<const char*> flags;
        flags.reserve(spec.featureFlags.size());
        for (const auto& f : spec.featureFlags)
            flags.push_back(f.c_str());

        ClayDeformerKernelManifestDesc desc{};
        desc.struct_size = sizeof(ClayDeformerKernelManifestDesc);
        desc.operation_id = spec.operationId.c_str();
        desc.operation_version = spec.operationVersion;
        desc.display_name = spec.displayName.c_str();
        desc.kernel.struct_size = sizeof(ClayDeformerKernelDesc);
        desc.kernel.adapter = static_cast<uint32_t>(spec.kernel.adapter);
        desc.kernel.shader_spv_path = spec.kernel.shaderSpvPath.c_str();
        desc.kernel.entry_point = spec.kernel.entryPoint.c_str();
        desc.kernel.workgroup_size_x = spec.kernel.workgroupSizeX;
        desc.kernel.dispatch_cardinality = static_cast<uint32_t>(spec.kernel.dispatchCardinality);
        desc.kernel.bindings = bindings.data();
        desc.kernel.binding_count = static_cast<uint64_t>(bindings.size());
        desc.inputs = inputs.data();
        desc.input_count = static_cast<uint64_t>(inputs.size());
        desc.outputs = outputs.data();
        desc.output_count = static_cast<uint64_t>(outputs.size());
        desc.required_primvars = primvars.data();
        desc.required_primvar_count = static_cast<uint64_t>(primvars.size());
        desc.resource_layouts = layouts.data();
        desc.resource_layout_count = static_cast<uint64_t>(layouts.size());
        desc.feature_flags = flags.data();
        desc.feature_flag_count = static_cast<uint64_t>(flags.size());

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_kernel(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register deformer kernel.";
            return false;
        }
        return true;
    }

    bool RegisterPayloadProvider(const HostContext& host,
                                 std::string operationId,
                                 int32_t operationVersion,
                                 ClayDeformationStream stream,
                                 std::string name,
                                 PayloadBuildCallback callback,
                                 std::string& error) {
        const auto* api = host.QueryInterface<ClayDeformerApiV1>(
            CLAY_DEFORMER_INTERFACE_ID, CLAY_DEFORMER_INTERFACE_VERSION);
        if (!api || !api->register_payload_provider) {
            error = "Host does not provide clay.deformer.v1.";
            return false;
        }
        auto entry = std::make_unique<PayloadBuildCallback>(std::move(callback));
        ClayDeformerPayloadProviderDesc desc{};
        desc.struct_size = sizeof(ClayDeformerPayloadProviderDesc);
        desc.operation_id = operationId.c_str();
        desc.operation_version = operationVersion;
        desc.stream = static_cast<uint32_t>(stream);
        desc.name = name.c_str();
        desc.user_data = entry.get();
        desc.build_payload = &BuildPayloadTrampoline;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_payload_provider(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register deformer payload provider.";
            return false;
        }
        payloadProviders_.push_back(std::move(entry));
        return true;
    }

    bool RegisterOperationBuilder(const HostContext& host,
                                  std::string typeId,
                                  OperationBuildCallback callback,
                                  std::string& error) {
        const auto* api = host.QueryInterface<ClayDeformerApiV1>(
            CLAY_DEFORMER_INTERFACE_ID, CLAY_DEFORMER_INTERFACE_VERSION);
        if (!api || !api->register_operation_builder) {
            error = "Host does not provide clay.deformer.v1.";
            return false;
        }
        auto entry = std::make_unique<OpEntry>();
        entry->callback = std::move(callback);
        ClayDeformerOperationBuilderDesc desc{};
        desc.struct_size = sizeof(ClayDeformerOperationBuilderDesc);
        desc.type_id = typeId.c_str();
        desc.user_data = entry.get();
        desc.build_operation = &BuildOperationTrampoline;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_operation_builder(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register deformer operation builder.";
            return false;
        }
        opBuilders_.push_back(std::move(entry));
        return true;
    }

    void Clear() noexcept {
        payloadProviders_.clear();
        opBuilders_.clear();
    }

private:
    struct OpEntry {
        OperationBuildCallback callback;
        std::function<std::unique_ptr<BoundsEvaluator>(const BoundsCompileHelper&)> boundsCompiler;
    };

    static std::vector<ClayDeformerStreamRef> PackStreams(const std::vector<StreamRef>& src) {
        std::vector<ClayDeformerStreamRef> out;
        out.reserve(src.size());
        for (const auto& s : src) {
            out.push_back(ClayDeformerStreamRef{
                static_cast<uint32_t>(s.stream),
                static_cast<uint32_t>(s.space),
                s.name.c_str(),
            });
        }
        return out;
    }

    static std::vector<ClayDeformerPrimvarReq> PackPrimvars(const std::vector<PrimvarRequirement>& src) {
        std::vector<ClayDeformerPrimvarReq> out;
        out.reserve(src.size());
        for (const auto& p : src) {
            out.push_back(ClayDeformerPrimvarReq{
                p.name.c_str(),
                static_cast<uint32_t>(p.domain),
                static_cast<uint32_t>(p.valueType),
                p.elementSize,
                p.required ? 1u : 0u,
                p.retargetable ? 1u : 0u,
            });
        }
        return out;
    }

    static int32_t CLAY_EXT_CALL BuildPayloadTrampoline(void* userData,
                                                        const ClayDeformerPayloadQuery* query,
                                                        ClayByteWriter* outBytes,
                                                        ClayErrorBuffer* outError) {
        auto* fn = static_cast<PayloadBuildCallback*>(userData);
        if (!fn || !*fn || !query || !outBytes || !outBytes->write)
            return CLAY_STATUS_INVALID_ARGUMENT;
        try {
            std::vector<uint8_t> bytes;
            std::string error;
            if (!(*fn)(*query, bytes, error)) {
                clay_abi_write_error(
                    outError, error.empty() ? "Payload build failed." : error.c_str());
                return CLAY_STATUS_ERROR;
            }
            if (!bytes.empty()) {
                return outBytes->write(outBytes->user_data, bytes.data(),
                                       static_cast<uint64_t>(bytes.size()));
            }
            return CLAY_STATUS_OK;
        } catch (const std::exception& ex) {
            clay_abi_write_error(outError, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outError, "Unknown exception in payload provider.");
            return CLAY_STATUS_ERROR;
        }
    }

    static void* CLAY_EXT_CALL CompileBoundsTrampoline(void* userData,
                                                       const ClayDeformerBoundsCompileQuery* query) {
        auto* entry = static_cast<OpEntry*>(userData);
        if (!entry || !entry->boundsCompiler)
            return nullptr;
        try {
            return entry->boundsCompiler(BoundsCompileHelper{query}).release();
        } catch (...) {
            return nullptr;
        }
    }

    static int32_t CLAY_EXT_CALL EvaluateBoundsTrampoline(
        void* instance,
        const ClayBBox3* inputBounds,
        const ClayDeformerPayloadSlice* payloads,
        uint64_t payloadCount,
        ClayBBox3* outBounds,
        uint64_t* outWorkItems) {
        auto* eval = static_cast<BoundsEvaluator*>(instance);
        if (!eval || !inputBounds || !outBounds)
            return 0;
        try {
            uint64_t work = 0;
            std::span<const ClayDeformerPayloadSlice> span =
                (payloads && payloadCount > 0)
                    ? std::span<const ClayDeformerPayloadSlice>(payloads, static_cast<size_t>(payloadCount))
                    : std::span<const ClayDeformerPayloadSlice>{};
            const bool ok = eval->Evaluate(*inputBounds, span, *outBounds, work);
            if (outWorkItems)
                *outWorkItems = work;
            return ok ? 1 : 0;
        } catch (...) {
            return 0;
        }
    }

    static void CLAY_EXT_CALL DestroyBoundsTrampoline(void* instance) {
        delete static_cast<BoundsEvaluator*>(instance);
    }

    static int32_t CLAY_EXT_CALL BuildOperationTrampoline(void* userData,
                                                          const ClayDeformerParamReader* params,
                                                          const ClayDeformerOperationSink* sink,
                                                          ClayErrorBuffer* outError) {
        auto* entry = static_cast<OpEntry*>(userData);
        if (!entry || !entry->callback || !params || !sink || !sink->set_operation)
            return CLAY_STATUS_INVALID_ARGUMENT;
        try {
            OperationSpec op;
            std::string error;
            if (!entry->callback(ParamSnapshot{params}, op, error)) {
                clay_abi_write_error(
                    outError, error.empty() ? "Deformer operation build failed." : error.c_str());
                return CLAY_STATUS_ERROR;
            }
            if (op.boundsCompiler)
                entry->boundsCompiler = std::move(op.boundsCompiler);

            std::vector<ClayDeformerStreamRef> inputs = PackStreams(op.inputs);
            std::vector<ClayDeformerStreamRef> outputs = PackStreams(op.outputs);
            std::vector<ClayDeformerPrimvarReq> primvars = PackPrimvars(op.requiredPrimvars);
            std::vector<std::vector<ClayDeformerKernelBinding>> perKernelBindings;
            std::vector<ClayDeformerKernelDesc> kernels;
            perKernelBindings.reserve(op.kernels.size());
            kernels.reserve(op.kernels.size());
            for (const auto& k : op.kernels) {
                std::vector<ClayDeformerKernelBinding> bindings;
                bindings.reserve(k.bindings.size());
                for (const auto& b : k.bindings) {
                    bindings.push_back(ClayDeformerKernelBinding{
                        static_cast<uint32_t>(b.stream),
                        b.name.c_str(),
                        b.shaderInputName.empty() ? nullptr : b.shaderInputName.c_str(),
                        b.descriptorSet,
                        b.descriptorBinding,
                        static_cast<uint32_t>(b.access),
                    });
                }
                perKernelBindings.push_back(std::move(bindings));
                const auto& stored = perKernelBindings.back();
                ClayDeformerKernelDesc kd{};
                kd.struct_size = sizeof(ClayDeformerKernelDesc);
                kd.adapter = static_cast<uint32_t>(k.adapter);
                kd.shader_spv_path = k.shaderSpvPath.c_str();
                kd.entry_point = k.entryPoint.c_str();
                kd.workgroup_size_x = k.workgroupSizeX;
                kd.dispatch_cardinality = static_cast<uint32_t>(k.dispatchCardinality);
                kd.bindings = stored.data();
                kd.binding_count = static_cast<uint64_t>(stored.size());
                kernels.push_back(kd);
            }

            ClayDeformerBoundsCallbacks boundsCb{};
            if (entry->boundsCompiler) {
                boundsCb.struct_size = sizeof(ClayDeformerBoundsCallbacks);
                boundsCb.user_data = entry;
                boundsCb.compile = &CompileBoundsTrampoline;
                boundsCb.evaluate = &EvaluateBoundsTrampoline;
                boundsCb.destroy = &DestroyBoundsTrampoline;
            }

            ClayDeformerOperationSpec spec{};
            spec.struct_size = sizeof(ClayDeformerOperationSpec);
            spec.operation_id = op.operationId.c_str();
            spec.operation_version = op.operationVersion;
            spec.display_name = op.displayName.c_str();
            spec.source_suffix = op.sourceSuffix.c_str();
            spec.source_display_name = op.sourceDisplayName.c_str();
            spec.node_suffix = op.nodeSuffix.c_str();
            spec.inputs = inputs.data();
            spec.input_count = static_cast<uint64_t>(inputs.size());
            spec.outputs = outputs.data();
            spec.output_count = static_cast<uint64_t>(outputs.size());
            spec.required_primvars = primvars.data();
            spec.required_primvar_count = static_cast<uint64_t>(primvars.size());
            spec.kernels = kernels.data();
            spec.kernel_count = static_cast<uint64_t>(kernels.size());
            spec.parameter_data = op.parameterData.data();
            spec.parameter_data_size = static_cast<uint64_t>(op.parameterData.size());
            spec.dirty_dependencies = op.dirtyDependencies;
            spec.bounds_callbacks = entry->boundsCompiler ? &boundsCb : nullptr;

            return sink->set_operation(sink->host_ctx, &spec, outError);
        } catch (const std::exception& ex) {
            clay_abi_write_error(outError, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outError, "Unknown exception building deformer operation.");
            return CLAY_STATUS_ERROR;
        }
    }

    std::vector<std::unique_ptr<PayloadBuildCallback>> payloadProviders_;
    std::vector<std::unique_ptr<OpEntry>> opBuilders_;
};

} // namespace clay::ext
