/**
 * @file clay_ext/deformer.hpp
 * @brief Canonical C++20 RAII wrappers over clay_abi/clay_deformer.h
 *        ("clay.deformer", "clay.deformer.skel_data",
 *         "clay.deformer.blendshape_data", Host ABI 1.0).
 *
 * Fixes multi-instance callback overwrites via per-operation instance ownership
 * and provides full move semantics + destructor-safe RAII.
 */
#pragma once

#include "clay_abi/clay_deformer.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/schema.hpp"

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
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
    uint32_t descriptorBinding = 0u;
    ClayDeformationBindingAccess access = CLAY_DEFORM_ACCESS_READ;
    std::string shaderInputName;
    uint32_t descriptorSet = 0u;
};

struct ResourceLayout {
    ClayDeformationStream stream = CLAY_DEFORM_STREAM_CUSTOM;
    std::string name;
    ClayDeformationResourceCardinality cardinality = CLAY_DEFORM_CARDINALITY_VERTEX_COUNT;
    uint64_t fixedElementCount = 0u;
    uint32_t elementStrideBytes = 0u;
    bool requiresInitialPayload = true;
    bool transient = false;
    bool readable = false;
    ClayDeformationResourceRefreshClass refreshClass = CLAY_DEFORM_REFRESH_STATIC;
    ClayDeformationResourceShareScope shareScope = CLAY_DEFORM_SHARE_LOCAL;
};

struct PrimvarRequirement {
    std::string name;
    ClayPrimvarDomain domain = CLAY_PRIMVAR_DOMAIN_VERTEX;
    ClayDeformationPrimvarValueType valueType = CLAY_DEFORM_VALUE_FLOAT;
    uint32_t elementSize = 1u;
    bool required = true;
    bool retargetable = false;
};

struct ColliderInputSpec {
    std::string colliderPrimPath;
    std::string streamPrefix;
    uint32_t flags = CLAY_DEFORM_COLLIDER_POSITIONS | CLAY_DEFORM_COLLIDER_NORMALS;
    ClayDeformationSpace space = CLAY_DEFORM_SPACE_WORLD;
};

struct KernelSpec {
    ClayDeformationKernelAdapter adapter = CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE;
    std::string shaderSpvPath;
    std::string entryPoint = "main";
    uint32_t workgroupSizeX = 64u;
    uint32_t workgroupSizeY = 1u;
    uint32_t workgroupSizeZ = 1u;
    ClayDeformerDispatchMode dispatchMode = CLAY_DEFORM_DISPATCH_VERTEX_AND_CORNER;
    uint64_t customWorkItemCount = 0u;
    std::string indirectBufferStream;
    uint64_t indirectBufferOffsetBytes = 0u;
    bool allowInPlace = false;
    bool prependCountsToPushConstants = true;
    bool runPerSubstep = true;
    uint32_t pushConstantSize = 0u;
    std::vector<uint8_t> pushConstantData;
    std::vector<KernelBinding> bindings;
    std::string inlineGlslSource;
    std::vector<uint32_t> inlineSpirvWords;
    std::function<bool(ClayDeformerCpuEvalView&, std::string&)> cpuEval;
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
    bool allowMissingShaderPath = false;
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
        if (index == CLAY_INVALID_INDEX64 || index >= payloads.size()) {
            return false;
        }
        const ClayDeformerPayloadSlice& slice = payloads[static_cast<size_t>(index)];
        if (!slice.data || byteOffset + sizeof(T) > slice.size) {
            return false;
        }
        std::memcpy(&outValue, slice.data + byteOffset, sizeof(T));
        return true;
    }
};

struct BoundsCompileHelper {
    const ClayDeformerBoundsCompileQuery* raw = nullptr;

    std::span<const float> SourcePositions() const noexcept {
        return (raw && raw->source_positions && raw->source_vertex_count > 0u)
                   ? std::span<const float>(
                         raw->source_positions,
                         static_cast<size_t>(raw->source_vertex_count * 3u))
                   : std::span<const float>{};
    }

    uint64_t SourceVertexCount() const noexcept {
        return raw ? raw->source_vertex_count : 0u;
    }

    std::span<const ClayDeformerPayloadSlice> Payloads() const noexcept {
        return (raw && raw->payloads && raw->payload_count > 0u)
                   ? std::span<const ClayDeformerPayloadSlice>(
                         raw->payloads, static_cast<size_t>(raw->payload_count))
                   : std::span<const ClayDeformerPayloadSlice>{};
    }

    bool SourceInput() const noexcept {
        return raw && raw->source_input != CLAY_FALSE;
    }

    uint64_t FindPayloadIndex(ClayDeformationStream stream,
                              const char* name) const noexcept {
        return (raw && raw->find_payload_index)
                   ? raw->find_payload_index(raw->host_ctx, static_cast<uint32_t>(stream), name)
                   : CLAY_INVALID_INDEX64;
    }

    template <typename T>
    bool ReadStaticPayloadValue(uint64_t index,
                                size_t byteOffset,
                                T& outValue) const noexcept {
        return BoundsEvaluator::ReadPayloadValue<T>(Payloads(), index, byteOffset, outValue);
    }

    void AddStaticWork(uint64_t workItems) const noexcept {
        if (raw && raw->add_static_work) {
            raw->add_static_work(raw->host_ctx, workItems);
        }
    }
};

struct ParamSnapshot {
    const ClayDeformerParamReader* raw = nullptr;

    bool IsComplete() const noexcept {
        return raw && raw->is_complete && raw->is_complete(raw->host_ctx) != CLAY_FALSE;
    }

    std::optional<double> FindNumber(const char* name) const noexcept {
        double value = 0.0;
        if (raw && raw->find_number &&
            raw->find_number(raw->host_ctx, name, &value) != CLAY_FALSE) {
            return value;
        }
        return std::nullopt;
    }

    std::optional<std::string> FindString(const char* name) const {
        ClayStringView view{};
        if (raw && raw->find_string &&
            raw->find_string(raw->host_ctx, name, &view) != CLAY_FALSE) {
            return std::string(detail::FromView(view));
        }
        return std::nullopt;
    }

    std::optional<bool> FindBool(const char* name) const noexcept {
        ClayBool value = CLAY_FALSE;
        if (raw && raw->find_bool &&
            raw->find_bool(raw->host_ctx, name, &value) != CLAY_FALSE) {
            return value != CLAY_FALSE;
        }
        return std::nullopt;
    }

    std::optional<int64_t> FindInt(const char* name) const noexcept {
        if (const auto n = FindNumber(name)) {
            return static_cast<int64_t>(std::llround(*n));
        }
        return std::nullopt;
    }

    std::optional<float> FindFloat(const char* name) const noexcept {
        if (const auto n = FindNumber(name)) {
            return static_cast<float>(*n);
        }
        return std::nullopt;
    }

    std::optional<Vec3> FindVec3(const char* name) const noexcept {
        if (!raw ||
            static_cast<size_t>(raw->struct_size) <
                offsetof(ClayDeformerParamReader, find_vec3) + sizeof(raw->find_vec3) ||
            !raw->find_vec3) {
            return std::nullopt;
        }
        ClayVec3 value{};
        if (raw->find_vec3(raw->host_ctx, name, &value) != CLAY_FALSE) {
            return Vec3(value);
        }
        return std::nullopt;
    }

    std::vector<std::string> FindRelationshipTargets(const char* name) const {
        std::vector<std::string> out;
        if (!raw || !name ||
            static_cast<size_t>(raw->struct_size) <
                offsetof(ClayDeformerParamReader, find_relationship_targets) +
                    sizeof(raw->find_relationship_targets) ||
            !raw->find_relationship_targets) {
            return out;
        }
        auto visitor = [](void* ud, const char* const* strings, uint32_t count) -> ClayStatus {
            auto* dst = static_cast<std::vector<std::string>*>(ud);
            if (!dst) return CLAY_ERR_INVALID_ARGUMENT;
            dst->clear();
            dst->reserve(count);
            for (uint32_t i = 0u; i < count; ++i) {
                if (strings && strings[i] && *strings[i]) {
                    dst->emplace_back(strings[i]);
                }
            }
            return CLAY_OK;
        };
        (void)raw->find_relationship_targets(raw->host_ctx, name, &out, +visitor);
        return out;
    }
};

struct StatefulDeformerHooks {
    uint32_t substepCount = 1u;
    std::function<void(std::string_view primPath, std::string_view consumerPath)> onResetState;
    std::function<void(const ClayDeformerStepInfo& step,
                       std::span<uint8_t> inOutPushConstants)> onTimelineStep;
};

struct OperationSpec {
    std::string operationId;
    int32_t operationVersion = 1;
    std::string displayName;
    ClayDeformationSourceType sourceType = CLAY_DEFORM_SOURCE_SCHEMA_DEFORMER;
    ClayDeformationRuntimePacketKind runtimePacketKind = CLAY_DEFORM_PACKET_CUSTOM;
    std::string sourceSuffix;
    std::string sourceDisplayName;
    std::string nodeSuffix;
    std::vector<StreamRef> inputs;
    std::vector<StreamRef> outputs;
    std::vector<PrimvarRequirement> requiredPrimvars;
    std::vector<ColliderInputSpec> colliderInputs;
    std::vector<KernelSpec> kernels;
    std::vector<uint8_t> parameterData;
    uint32_t dirtyDependencies = 0u;
    uint64_t contentSignature = 0u;
    std::function<std::unique_ptr<BoundsEvaluator>(const BoundsCompileHelper&)> boundsCompiler;
    std::optional<StatefulDeformerHooks> statefulHooks;
};

struct PayloadProviderSpec {
    std::string operationId;
    int32_t operationVersion = 1;
    bool adapterSpecific = false;
    ClayDeformationKernelAdapter adapter = CLAY_DEFORM_ADAPTER_GENERIC_GPU;
    ClayDeformationStream stream = CLAY_DEFORM_STREAM_CUSTOM;
    std::string name;
    bool requiresSourceSnapshot = false;
    std::string cacheScopeId;
    std::function<bool(const ClayDeformerPayloadQuery&, std::vector<uint8_t>&, std::string&)> buildPayload;
    std::function<bool(const ClayDeformerPayloadQuery&, ClayDeformerSharedBufferView&, std::string&)> buildSharedBuffer;
    std::function<bool(const ClayDeformerPayloadQuery&, const ClayDeformerDependencyStampSink&)> buildDependencyStamp;
    std::function<void*()> createCache;
    std::function<void(void*)> destroyCache;
};

using OperationBuildCallback = std::function<bool(
    const ParamSnapshot&, const ClayDeformerBuildContext&, OperationSpec&, std::string&)>;

using UsdOperationBuildCallback = std::function<bool(
    const ClayDeformerBuildContext&, OperationSpec&, std::string&)>;

/**
 * Movable, destructor-safe RAII registry over `ClayDeformerApi` ("clay.deformer").
 * Each emitted operation instance receives its own independent bounds/stateful
 * callback box, eliminating multi-instance callback overwrites.
 */
class DeformerRegistry {
public:
    DeformerRegistry() noexcept = default;
    DeformerRegistry(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }
    explicit DeformerRegistry(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }
    ~DeformerRegistry() { Clear(); }

    DeformerRegistry(const DeformerRegistry&) = delete;
    DeformerRegistry& operator=(const DeformerRegistry&) = delete;

    DeformerRegistry(DeformerRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          registeredKernels_(std::move(other.registeredKernels_)),
          registeredPayloads_(std::move(other.registeredPayloads_)),
          registeredOpBuilders_(std::move(other.registeredOpBuilders_)),
          registeredUsdBuilders_(std::move(other.registeredUsdBuilders_)),
          payloadProviders_(std::move(other.payloadProviders_)),
          opEntries_(std::move(other.opEntries_)),
          manifestCpuInstances_(std::move(other.manifestCpuInstances_)) {}

    DeformerRegistry& operator=(DeformerRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            registeredKernels_ = std::move(other.registeredKernels_);
            registeredPayloads_ = std::move(other.registeredPayloads_);
            registeredOpBuilders_ = std::move(other.registeredOpBuilders_);
            registeredUsdBuilders_ = std::move(other.registeredUsdBuilders_);
            payloadProviders_ = std::move(other.payloadProviders_);
            opEntries_ = std::move(other.opEntries_);
            manifestCpuInstances_ = std::move(other.manifestCpuInstances_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayDeformerApi) &&
               owner_ != nullptr;
    }
    explicit operator bool() const noexcept { return Valid(); }
    const ClayDeformerApi* RawApi() const noexcept { return api_; }

    bool RegisterKernel(const HostContext& host,
                        const KernelManifestSpec& spec,
                        std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_kernel) return false;

        std::vector<ClayDeformerKernelBinding> bindings = PackBindings(spec.kernel.bindings);
        std::vector<ClayDeformerStreamRef> inputs = PackStreams(spec.inputs);
        std::vector<ClayDeformerStreamRef> outputs = PackStreams(spec.outputs);
        std::vector<ClayDeformerPrimvarReq> primvars = PackPrimvars(spec.requiredPrimvars);
        std::vector<ClayDeformerResourceLayout> layouts;
        layouts.reserve(spec.resourceLayouts.size());
        for (const auto& l : spec.resourceLayouts) {
            ClayDeformerResourceLayout c{};
            c.struct_size = sizeof(ClayDeformerResourceLayout);
            c.stream = static_cast<uint32_t>(l.stream);
            c.name = l.name.c_str();
            c.cardinality = static_cast<uint32_t>(l.cardinality);
            c.element_stride_bytes = l.elementStrideBytes;
            c.fixed_element_count = l.fixedElementCount;
            c.requires_initial_payload = l.requiresInitialPayload ? CLAY_TRUE : CLAY_FALSE;
            c.transient = l.transient ? CLAY_TRUE : CLAY_FALSE;
            c.readable = l.readable ? CLAY_TRUE : CLAY_FALSE;
            c.refresh_class = static_cast<uint32_t>(l.refreshClass);
            c.share_scope = static_cast<uint32_t>(l.shareScope);
            layouts.push_back(c);
        }
        std::vector<const char*> flags;
        flags.reserve(spec.featureFlags.size());
        for (const auto& f : spec.featureFlags) flags.push_back(f.c_str());

        std::unique_ptr<CpuEvalInstance> manifestCpuBox;
        if (spec.kernel.cpuEval) {
            manifestCpuBox = std::make_unique<CpuEvalInstance>();
            manifestCpuBox->owner = nullptr;
            manifestCpuBox->evalFn = spec.kernel.cpuEval;
        }

        ClayDeformerKernelManifestDesc desc{};
        desc.struct_size = sizeof(ClayDeformerKernelManifestDesc);
        desc.operation_id = spec.operationId.c_str();
        desc.operation_version = spec.operationVersion;
        desc.allow_missing_shader_path = spec.allowMissingShaderPath ? CLAY_TRUE : CLAY_FALSE;
        desc.display_name = spec.displayName.c_str();
        desc.kernel = PackKernel(spec.kernel, bindings, manifestCpuBox.get());
        desc.inputs = inputs.empty() ? nullptr : inputs.data();
        desc.input_count = static_cast<uint64_t>(inputs.size());
        desc.outputs = outputs.empty() ? nullptr : outputs.data();
        desc.output_count = static_cast<uint64_t>(outputs.size());
        desc.required_primvars = primvars.empty() ? nullptr : primvars.data();
        desc.required_primvar_count = static_cast<uint64_t>(primvars.size());
        desc.resource_layouts = layouts.empty() ? nullptr : layouts.data();
        desc.resource_layout_count = static_cast<uint64_t>(layouts.size());
        desc.feature_flags = flags.empty() ? nullptr : flags.data();
        desc.feature_flag_count = static_cast<uint64_t>(flags.size());

        ErrorScope err;
        if (api->register_kernel(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_kernel failed.");
            return false;
        }
        if (manifestCpuBox) {
            manifestCpuInstances_.push_back(std::move(manifestCpuBox));
        }
        registeredKernels_.push_back(
            {spec.operationId, spec.operationVersion, static_cast<uint32_t>(spec.kernel.adapter)});
        return true;
    }

    bool RegisterPayloadProvider(const HostContext& host,
                                 PayloadProviderSpec spec,
                                 std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_payload_provider) return false;

        auto entry = std::make_unique<PayloadProviderSpec>(std::move(spec));
        ClayDeformerPayloadProviderDesc desc{};
        desc.struct_size = sizeof(ClayDeformerPayloadProviderDesc);
        desc.operation_id = entry->operationId.empty() ? nullptr : entry->operationId.c_str();
        desc.operation_version = entry->operationVersion;
        desc.adapter_specific = entry->adapterSpecific ? CLAY_TRUE : CLAY_FALSE;
        desc.requires_source_snapshot = entry->requiresSourceSnapshot ? CLAY_TRUE : CLAY_FALSE;
        desc.adapter = static_cast<uint32_t>(entry->adapter);
        desc.stream = static_cast<uint32_t>(entry->stream);
        desc.name = entry->name.c_str();
        desc.cache_scope_id = entry->cacheScopeId.empty() ? nullptr : entry->cacheScopeId.c_str();
        desc.user_data = entry.get();
        if (entry->buildPayload) desc.build_payload = &BuildPayloadTrampoline;
        if (entry->buildSharedBuffer) desc.build_shared_buffer = &BuildSharedBufferTrampoline;
        if (entry->buildDependencyStamp) desc.build_dependency_stamp = &BuildDepStampTrampoline;
        if (entry->createCache) desc.create_cache = &CreateCacheTrampoline;
        if (entry->destroyCache) desc.destroy_cache = &DestroyCacheTrampoline;

        ErrorScope err;
        if (api->register_payload_provider(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_payload_provider failed.");
            return false;
        }
        registeredPayloads_.push_back({
            entry->operationId,
            entry->operationVersion,
            entry->adapterSpecific ? CLAY_TRUE : CLAY_FALSE,
            static_cast<uint32_t>(entry->adapter),
            static_cast<uint32_t>(entry->stream),
            entry->name,
        });
        payloadProviders_.push_back(std::move(entry));
        return true;
    }

    bool RegisterOperationBuilder(const HostContext& host,
                                  std::string typeId,
                                  OperationBuildCallback callback,
                                  std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_operation_builder) return false;

        auto entry = std::make_unique<OpEntry>();
        entry->schemaCallback = std::move(callback);
        ClayDeformerOperationBuilderDesc desc{};
        desc.struct_size = sizeof(ClayDeformerOperationBuilderDesc);
        desc.type_id = typeId.c_str();
        desc.user_data = entry.get();
        desc.build_operation = &BuildSchemaOpTrampoline;

        ErrorScope err;
        if (api->register_operation_builder(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_operation_builder failed.");
            return false;
        }
        registeredOpBuilders_.push_back(std::move(typeId));
        opEntries_.push_back(std::move(entry));
        return true;
    }

    bool RegisterUsdOperationBuilder(const HostContext& host,
                                     ClayDeformationUsdSource usdSource,
                                     UsdOperationBuildCallback callback,
                                     std::string& error) {
        const auto* api = QueryApi(host, error);
        if (!api || !api->register_usd_operation_builder) return false;

        auto entry = std::make_unique<OpEntry>();
        entry->usdCallback = std::move(callback);
        ClayDeformerUsdOperationBuilderDesc desc{};
        desc.struct_size = sizeof(ClayDeformerUsdOperationBuilderDesc);
        desc.usd_source = static_cast<uint32_t>(usdSource);
        desc.user_data = entry.get();
        desc.build_operation = &BuildUsdOpTrampoline;

        ErrorScope err;
        if (api->register_usd_operation_builder(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_usd_operation_builder failed.");
            return false;
        }
        registeredUsdBuilders_.push_back(static_cast<uint32_t>(usdSource));
        opEntries_.push_back(std::move(entry));
        return true;
    }

    bool RequestPersistentStateReset(const HostContext& host,
                                     const char* primPathOrNull = nullptr) const noexcept {
        const auto* api = host.QueryInterface<ClayDeformerApi>(
            CLAY_IFACE_DEFORMER, CLAY_ABI_VERSION);
        return api && api->request_persistent_state_reset &&
               api->request_persistent_state_reset(host.Owner(), primPathOrNull) == CLAY_OK;
    }

    bool DeclareColliderInputs(const HostContext& host,
                               const char* hostPrimPath,
                               const char* consumerPath,
                               std::span<const ColliderInputSpec> colliders,
                               std::string& error) const {
        const auto* api = host.QueryInterface<ClayDeformerApi>(
            CLAY_IFACE_DEFORMER, CLAY_ABI_VERSION);
        if (!api || !api->declare_collider_inputs) {
            error = "Host does not provide clay.deformer::declare_collider_inputs.";
            return false;
        }
        std::vector<ClayDeformerColliderInput> cColliders = PackColliders(colliders);
        ErrorScope err;
        if (api->declare_collider_inputs(
                host.Owner(), hostPrimPath, consumerPath,
                cColliders.empty() ? nullptr : cColliders.data(),
                static_cast<uint64_t>(cColliders.size()), err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "declare_collider_inputs failed.");
            return false;
        }
        return true;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_usd_operation_builder) {
                for (uint32_t src : registeredUsdBuilders_) {
                    (void)api_->unregister_usd_operation_builder(owner_, src);
                }
            }
            if (api_->unregister_operation_builder) {
                for (const auto& id : registeredOpBuilders_) {
                    (void)api_->unregister_operation_builder(owner_, id.c_str());
                }
            }
            if (api_->unregister_payload_provider) {
                for (const auto& p : registeredPayloads_) {
                    (void)api_->unregister_payload_provider(
                        owner_, p.opId.empty() ? nullptr : p.opId.c_str(),
                        p.opVersion, p.adapterSpecific, p.adapter, p.stream, p.name.c_str());
                }
            }
            if (api_->unregister_kernel) {
                for (const auto& k : registeredKernels_) {
                    (void)api_->unregister_kernel(owner_, k.opId.c_str(), k.opVersion, k.adapter);
                }
            }
        }
        registeredUsdBuilders_.clear();
        registeredOpBuilders_.clear();
        registeredPayloads_.clear();
        registeredKernels_.clear();
        payloadProviders_.clear();
        opEntries_.clear();
        manifestCpuInstances_.clear();
    }

private:
    struct KernelRegKey { std::string opId; int32_t opVersion; uint32_t adapter; };
    struct PayloadRegKey {
        std::string opId;
        int32_t opVersion;
        ClayBool adapterSpecific;
        uint32_t adapter;
        uint32_t stream;
        std::string name;
    };

    struct OpEntry;

    /** Unique per-emitted-operation callback owner (never overwritten across instances). */
    struct BoundsFactoryInstance {
        OpEntry* owner = nullptr;
        std::function<std::unique_ptr<BoundsEvaluator>(const BoundsCompileHelper&)> compiler;
    };

    struct StatefulInstance {
        OpEntry* owner = nullptr;
        StatefulDeformerHooks hooks;
    };

    struct CpuEvalInstance {
        OpEntry* owner = nullptr;
        std::function<bool(ClayDeformerCpuEvalView&, std::string&)> evalFn;
    };

    struct OpEntry {
        OperationBuildCallback schemaCallback;
        UsdOperationBuildCallback usdCallback;
        std::mutex instanceMutex;
        std::unordered_map<void*, std::unique_ptr<BoundsFactoryInstance>> boundsInstances;
        std::unordered_map<void*, std::unique_ptr<StatefulInstance>> statefulInstances;
        std::unordered_map<void*, std::unique_ptr<CpuEvalInstance>> cpuEvalInstances;
    };

    const ClayDeformerApi* QueryApi(const HostContext& host, std::string& error) {
        const auto* api = host.QueryInterface<ClayDeformerApi>(
            CLAY_IFACE_DEFORMER, CLAY_ABI_VERSION);
        if (!api || api->struct_size < sizeof(ClayDeformerApi)) {
            error = "Host does not provide clay.deformer.";
            return nullptr;
        }
        api_ = api;
        owner_ = host.Owner();
        return api_;
    }

    static std::vector<ClayDeformerKernelBinding> PackBindings(
        const std::vector<KernelBinding>& src) {
        std::vector<ClayDeformerKernelBinding> out;
        out.reserve(src.size());
        for (const auto& b : src) {
            ClayDeformerKernelBinding c{};
            c.struct_size = sizeof(ClayDeformerKernelBinding);
            c.stream = static_cast<uint32_t>(b.stream);
            c.name = b.name.c_str();
            c.shader_input_name = b.shaderInputName.empty() ? nullptr : b.shaderInputName.c_str();
            c.descriptor_set = b.descriptorSet;
            c.descriptor_binding = b.descriptorBinding;
            c.access = static_cast<uint32_t>(b.access);
            out.push_back(c);
        }
        return out;
    }

    static ClayDeformerKernelDesc PackKernel(
        const KernelSpec& k,
        const std::vector<ClayDeformerKernelBinding>& bindings,
        CpuEvalInstance* cpuInst = nullptr) noexcept {
        ClayDeformerKernelDesc kd{};
        kd.struct_size = sizeof(ClayDeformerKernelDesc);
        kd.adapter = static_cast<uint32_t>(k.adapter);
        kd.shader_spv_path = k.shaderSpvPath.empty() ? nullptr : k.shaderSpvPath.c_str();
        kd.entry_point = k.entryPoint.c_str();
        kd.workgroup_size_x = k.workgroupSizeX;
        kd.workgroup_size_y = k.workgroupSizeY;
        kd.workgroup_size_z = k.workgroupSizeZ;
        kd.dispatch_mode = static_cast<uint32_t>(k.dispatchMode);
        kd.custom_work_item_count = k.customWorkItemCount;
        kd.indirect_buffer_stream =
            k.indirectBufferStream.empty() ? nullptr : k.indirectBufferStream.c_str();
        kd.indirect_buffer_offset_bytes = k.indirectBufferOffsetBytes;
        kd.allow_in_place = k.allowInPlace ? CLAY_TRUE : CLAY_FALSE;
        kd.prepend_counts_to_push_constants =
            k.prependCountsToPushConstants ? CLAY_TRUE : CLAY_FALSE;
        kd.run_per_substep = k.runPerSubstep ? CLAY_TRUE : CLAY_FALSE;
        kd.push_constant_size = k.pushConstantSize;
        kd.push_constant_data = k.pushConstantData.empty() ? nullptr : k.pushConstantData.data();
        kd.bindings = bindings.empty() ? nullptr : bindings.data();
        kd.binding_count = static_cast<uint64_t>(bindings.size());
        kd.inline_glsl_utf8 = k.inlineGlslSource.empty() ? nullptr : k.inlineGlslSource.c_str();
        kd.inline_spirv_words = k.inlineSpirvWords.empty() ? nullptr : k.inlineSpirvWords.data();
        kd.inline_spirv_word_count = static_cast<uint64_t>(k.inlineSpirvWords.size());
        if (cpuInst) {
            kd.cpu_user_data = cpuInst;
            kd.cpu_eval = &CpuEvalTrampoline;
            kd.cpu_destroy = cpuInst->owner ? &DestroyCpuEvalTrampoline : nullptr;
        }
        return kd;
    }

    static std::vector<ClayDeformerStreamRef> PackStreams(const std::vector<StreamRef>& src) {
        std::vector<ClayDeformerStreamRef> out;
        out.reserve(src.size());
        for (const auto& s : src) {
            ClayDeformerStreamRef c{};
            c.struct_size = sizeof(ClayDeformerStreamRef);
            c.stream = static_cast<uint32_t>(s.stream);
            c.space = static_cast<uint32_t>(s.space);
            c.name = s.name.c_str();
            out.push_back(c);
        }
        return out;
    }

    static std::vector<ClayDeformerPrimvarReq> PackPrimvars(
        const std::vector<PrimvarRequirement>& src) {
        std::vector<ClayDeformerPrimvarReq> out;
        out.reserve(src.size());
        for (const auto& p : src) {
            ClayDeformerPrimvarReq c{};
            c.struct_size = sizeof(ClayDeformerPrimvarReq);
            c.name = p.name.c_str();
            c.domain = static_cast<uint32_t>(p.domain);
            c.value_type = static_cast<uint32_t>(p.valueType);
            c.element_size = p.elementSize;
            c.required = p.required ? CLAY_TRUE : CLAY_FALSE;
            c.retargetable = p.retargetable ? CLAY_TRUE : CLAY_FALSE;
            out.push_back(c);
        }
        return out;
    }

    static std::vector<ClayDeformerColliderInput> PackColliders(
        std::span<const ColliderInputSpec> src) {
        std::vector<ClayDeformerColliderInput> out;
        out.reserve(src.size());
        for (const auto& c : src) {
            ClayDeformerColliderInput d{};
            d.struct_size = sizeof(ClayDeformerColliderInput);
            d.collider_prim_path = c.colliderPrimPath.c_str();
            d.stream_prefix = c.streamPrefix.c_str();
            d.flags = c.flags;
            d.space = static_cast<uint32_t>(c.space);
            out.push_back(d);
        }
        return out;
    }

    static ClayStatus CLAY_EXT_CALL BuildPayloadTrampoline(
        void* ud,
        const ClayDeformerPayloadQuery* q,
        ClayByteWriter* outBytes,
        ClayErrorBuffer* outErr) {
        auto* spec = static_cast<PayloadProviderSpec*>(ud);
        if (!spec || !spec->buildPayload || !q || !outBytes || !outBytes->write) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            std::vector<uint8_t> bytes;
            std::string err;
            if (!spec->buildPayload(*q, bytes, err)) {
                clay_write_error(outErr, err.empty() ? "Payload build failed." : err.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            if (!bytes.empty()) {
                return outBytes->write(
                    outBytes->user_data, bytes.data(), static_cast<uint64_t>(bytes.size()));
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outErr, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outErr, "Unknown exception in deformer payload provider.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL BuildSharedBufferTrampoline(
        void* ud,
        const ClayDeformerPayloadQuery* q,
        ClayDeformerSharedBufferView* outBuf,
        ClayErrorBuffer* outErr) {
        auto* spec = static_cast<PayloadProviderSpec*>(ud);
        if (!spec || !spec->buildSharedBuffer || !q || !outBuf) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            std::string err;
            if (!spec->buildSharedBuffer(*q, *outBuf, err)) {
                clay_write_error(outErr, err.empty() ? "Shared payload build failed." : err.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outErr, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outErr, "Unknown exception in shared payload provider.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayBool CLAY_EXT_CALL BuildDepStampTrampoline(
        void* ud,
        const ClayDeformerPayloadQuery* q,
        const ClayDeformerDependencyStampSink* sink) {
        auto* spec = static_cast<PayloadProviderSpec*>(ud);
        if (!spec || !spec->buildDependencyStamp || !q || !sink) return CLAY_FALSE;
        try {
            return spec->buildDependencyStamp(*q, *sink) ? CLAY_TRUE : CLAY_FALSE;
        } catch (...) {
            return CLAY_FALSE;
        }
    }

    static void* CLAY_EXT_CALL CreateCacheTrampoline(void* ud) {
        auto* spec = static_cast<PayloadProviderSpec*>(ud);
        if (!spec || !spec->createCache) return nullptr;
        try { return spec->createCache(); } catch (...) { return nullptr; }
    }

    static void CLAY_EXT_CALL DestroyCacheTrampoline(void* ud, void* inst) {
        auto* spec = static_cast<PayloadProviderSpec*>(ud);
        if (!spec || !spec->destroyCache || !inst) return;
        try { spec->destroyCache(inst); } catch (...) {}
    }

    static void* CLAY_EXT_CALL CompileBoundsTrampoline(
        void* ud,
        const ClayDeformerBoundsCompileQuery* q) {
        auto* inst = static_cast<BoundsFactoryInstance*>(ud);
        if (!inst || !inst->compiler) return nullptr;
        try { return inst->compiler(BoundsCompileHelper{q}).release(); }
        catch (...) { return nullptr; }
    }

    static ClayBool CLAY_EXT_CALL EvaluateBoundsTrampoline(
        void* instance,
        const ClayBBox3* inputBounds,
        const ClayDeformerPayloadSlice* payloads,
        uint64_t payloadCount,
        ClayBBox3* outBounds,
        uint64_t* outWorkItems) {
        auto* eval = static_cast<BoundsEvaluator*>(instance);
        if (!eval || !inputBounds || !outBounds) return CLAY_FALSE;
        try {
            uint64_t work = 0u;
            const std::span<const ClayDeformerPayloadSlice> span =
                (payloads && payloadCount > 0u)
                    ? std::span<const ClayDeformerPayloadSlice>(
                          payloads, static_cast<size_t>(payloadCount))
                    : std::span<const ClayDeformerPayloadSlice>{};
            const bool ok = eval->Evaluate(*inputBounds, span, *outBounds, work);
            if (outWorkItems) *outWorkItems = work;
            return ok ? CLAY_TRUE : CLAY_FALSE;
        } catch (...) {
            return CLAY_FALSE;
        }
    }

    static void CLAY_EXT_CALL DestroyBoundsTrampoline(void* instance) {
        delete static_cast<BoundsEvaluator*>(instance);
    }

    static void CLAY_EXT_CALL DestroyBoundsFactoryTrampoline(void* ud) {
        auto* inst = static_cast<BoundsFactoryInstance*>(ud);
        if (!inst || !inst->owner) return;
        OpEntry* owner = inst->owner;
        std::lock_guard<std::mutex> lock(owner->instanceMutex);
        owner->boundsInstances.erase(ud);
    }

    static void CLAY_EXT_CALL OnResetStateTrampoline(
        void* ud,
        const char* primPath,
        const char* consumerPath) {
        auto* inst = static_cast<StatefulInstance*>(ud);
        if (!inst || !inst->hooks.onResetState) return;
        try {
            inst->hooks.onResetState(
                primPath ? std::string_view(primPath) : std::string_view{},
                consumerPath ? std::string_view(consumerPath) : std::string_view{});
        } catch (...) {}
    }

    static void CLAY_EXT_CALL OnTimelineStepTrampoline(
        void* ud,
        const ClayDeformerStepInfo* step,
        uint8_t* pcBytes,
        uint32_t pcSize) {
        auto* inst = static_cast<StatefulInstance*>(ud);
        if (!inst || !step || !inst->hooks.onTimelineStep) return;
        try {
            const std::span<uint8_t> pc =
                (pcBytes && pcSize > 0u) ? std::span<uint8_t>(pcBytes, pcSize)
                                         : std::span<uint8_t>{};
            inst->hooks.onTimelineStep(*step, pc);
        } catch (...) {}
    }

    static void CLAY_EXT_CALL DestroyStatefulTrampoline(void* ud) {
        auto* inst = static_cast<StatefulInstance*>(ud);
        if (!inst || !inst->owner) return;
        OpEntry* owner = inst->owner;
        std::lock_guard<std::mutex> lock(owner->instanceMutex);
        owner->statefulInstances.erase(ud);
    }

    static ClayStatus CLAY_EXT_CALL CpuEvalTrampoline(
        void* ud,
        ClayDeformerCpuEvalView* evalView,
        ClayErrorBuffer* outErr) {
        auto* inst = static_cast<CpuEvalInstance*>(ud);
        if (!inst || !inst->evalFn || !evalView) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            std::string err;
            if (!inst->evalFn(*evalView, err)) {
                clay_write_error(
                    outErr, err.empty() ? "CPU deformer evaluation failed." : err.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outErr, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outErr, "Unknown exception in CPU deformer evaluation.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static void CLAY_EXT_CALL DestroyCpuEvalTrampoline(void* ud) {
        auto* inst = static_cast<CpuEvalInstance*>(ud);
        if (!inst || !inst->owner) return;
        OpEntry* owner = inst->owner;
        std::lock_guard<std::mutex> lock(owner->instanceMutex);
        owner->cpuEvalInstances.erase(ud);
    }

    static ClayStatus EmitOperation(OpEntry* entry,
                                    OperationSpec& op,
                                    const ClayDeformerOperationSink* sink,
                                    ClayErrorBuffer* outError) {
        std::vector<ClayDeformerStreamRef> inputs = PackStreams(op.inputs);
        std::vector<ClayDeformerStreamRef> outputs = PackStreams(op.outputs);
        std::vector<ClayDeformerPrimvarReq> primvars = PackPrimvars(op.requiredPrimvars);
        std::vector<ClayDeformerColliderInput> colliders = PackColliders(op.colliderInputs);

        std::vector<std::vector<ClayDeformerKernelBinding>> perKernelBindings;
        std::vector<ClayDeformerKernelDesc> kernels;
        std::vector<CpuEvalInstance*> createdCpuInsts;
        perKernelBindings.reserve(op.kernels.size());
        kernels.reserve(op.kernels.size());
        for (auto& k : op.kernels) {
            CpuEvalInstance* cpuInst = nullptr;
            if (k.cpuEval) {
                auto box = std::make_unique<CpuEvalInstance>();
                box->owner = entry;
                box->evalFn = std::move(k.cpuEval);
                cpuInst = box.get();
                {
                    std::lock_guard<std::mutex> lock(entry->instanceMutex);
                    entry->cpuEvalInstances.emplace(cpuInst, std::move(box));
                }
                createdCpuInsts.push_back(cpuInst);
            }
            perKernelBindings.push_back(PackBindings(k.bindings));
            kernels.push_back(PackKernel(k, perKernelBindings.back(), cpuInst));
        }

        BoundsFactoryInstance* boundsInst = nullptr;
        ClayDeformerBoundsCallbacks boundsCb{};
        if (op.boundsCompiler) {
            auto box = std::make_unique<BoundsFactoryInstance>();
            box->owner = entry;
            box->compiler = std::move(op.boundsCompiler);
            boundsInst = box.get();
            {
                std::lock_guard<std::mutex> lock(entry->instanceMutex);
                entry->boundsInstances.emplace(boundsInst, std::move(box));
            }
            boundsCb.struct_size = sizeof(ClayDeformerBoundsCallbacks);
            boundsCb.user_data = boundsInst;
            boundsCb.compile = &CompileBoundsTrampoline;
            boundsCb.evaluate = &EvaluateBoundsTrampoline;
            boundsCb.destroy = &DestroyBoundsTrampoline;
            boundsCb.destroy_factory = &DestroyBoundsFactoryTrampoline;
        }

        StatefulInstance* statefulInst = nullptr;
        ClayDeformerStatefulCallbacks statefulCb{};
        if (op.statefulHooks) {
            auto box = std::make_unique<StatefulInstance>();
            box->owner = entry;
            box->hooks = std::move(*op.statefulHooks);
            statefulInst = box.get();
            {
                std::lock_guard<std::mutex> lock(entry->instanceMutex);
                entry->statefulInstances.emplace(statefulInst, std::move(box));
            }
            statefulCb.struct_size = sizeof(ClayDeformerStatefulCallbacks);
            statefulCb.substep_count = statefulInst->hooks.substepCount;
            statefulCb.user_data = statefulInst;
            if (statefulInst->hooks.onResetState) {
                statefulCb.on_reset_state = &OnResetStateTrampoline;
            }
            if (statefulInst->hooks.onTimelineStep) {
                statefulCb.on_timeline_step = &OnTimelineStepTrampoline;
            }
            statefulCb.on_destroy = &DestroyStatefulTrampoline;
        }

        ClayDeformerOperationSpec spec{};
        spec.struct_size = sizeof(ClayDeformerOperationSpec);
        spec.operation_id = op.operationId.c_str();
        spec.operation_version = op.operationVersion;
        spec.display_name = op.displayName.c_str();
        spec.source_type = static_cast<uint32_t>(op.sourceType);
        spec.runtime_packet_kind = static_cast<uint32_t>(op.runtimePacketKind);
        spec.source_suffix = op.sourceSuffix.c_str();
        spec.source_display_name = op.sourceDisplayName.c_str();
        spec.node_suffix = op.nodeSuffix.c_str();
        spec.inputs = inputs.empty() ? nullptr : inputs.data();
        spec.input_count = static_cast<uint64_t>(inputs.size());
        spec.outputs = outputs.empty() ? nullptr : outputs.data();
        spec.output_count = static_cast<uint64_t>(outputs.size());
        spec.required_primvars = primvars.empty() ? nullptr : primvars.data();
        spec.required_primvar_count = static_cast<uint64_t>(primvars.size());
        spec.collider_inputs = colliders.empty() ? nullptr : colliders.data();
        spec.collider_input_count = static_cast<uint64_t>(colliders.size());
        spec.kernels = kernels.empty() ? nullptr : kernels.data();
        spec.kernel_count = static_cast<uint64_t>(kernels.size());
        spec.parameter_data = op.parameterData.empty() ? nullptr : op.parameterData.data();
        spec.parameter_data_size = static_cast<uint64_t>(op.parameterData.size());
        spec.dirty_dependencies = op.dirtyDependencies;
        spec.content_signature = op.contentSignature;
        spec.bounds_callbacks = boundsInst ? &boundsCb : nullptr;
        spec.stateful_callbacks = statefulInst ? &statefulCb : nullptr;

        const ClayStatus st = sink->set_operation(sink->host_ctx, &spec, outError);
        if (st != CLAY_OK) {
            std::lock_guard<std::mutex> lock(entry->instanceMutex);
            if (boundsInst) entry->boundsInstances.erase(boundsInst);
            if (statefulInst) entry->statefulInstances.erase(statefulInst);
            for (CpuEvalInstance* ci : createdCpuInsts) {
                entry->cpuEvalInstances.erase(ci);
            }
        }
        return st;
    }

    static ClayStatus CLAY_EXT_CALL BuildSchemaOpTrampoline(
        void* ud,
        const ClayDeformerParamReader* params,
        const ClayDeformerBuildContext* buildCtx,
        const ClayDeformerOperationSink* sink,
        ClayErrorBuffer* outError) {
        auto* entry = static_cast<OpEntry*>(ud);
        if (!entry || !entry->schemaCallback || !params || !buildCtx || !sink || !sink->set_operation) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            OperationSpec op;
            std::string error;
            if (!entry->schemaCallback(ParamSnapshot{params}, *buildCtx, op, error)) {
                clay_write_error(outError, error.empty() ? "Deformer build failed." : error.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            return EmitOperation(entry, op, sink, outError);
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in deformer operation builder.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL BuildUsdOpTrampoline(
        void* ud,
        const ClayDeformerBuildContext* buildCtx,
        const ClayDeformerOperationSink* sink,
        ClayErrorBuffer* outError) {
        auto* entry = static_cast<OpEntry*>(ud);
        if (!entry || !entry->usdCallback || !buildCtx || !sink || !sink->set_operation) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            OperationSpec op;
            std::string error;
            if (!entry->usdCallback(*buildCtx, op, error)) {
                clay_write_error(outError, error.empty() ? "USD deformer build failed." : error.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            return EmitOperation(entry, op, sink, outError);
        } catch (const std::exception& ex) {
            clay_write_error(outError, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outError, "Unknown exception in USD deformer operation builder.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayDeformerApi*>(
                host->query_interface(host, CLAY_IFACE_DEFORMER, CLAY_ABI_VERSION));
        }
    }

    const ClayDeformerApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<KernelRegKey> registeredKernels_;
    std::vector<PayloadRegKey> registeredPayloads_;
    std::vector<std::string> registeredOpBuilders_;
    std::vector<uint32_t> registeredUsdBuilders_;
    std::vector<std::unique_ptr<PayloadProviderSpec>> payloadProviders_;
    std::vector<std::unique_ptr<OpEntry>> opEntries_;
    std::vector<std::unique_ptr<CpuEvalInstance>> manifestCpuInstances_;
};

/* ========================================================================= */
/* Explicit-Context USD Skin & Blendshape Data Provider C++20 Clients        */
/* ========================================================================= */

struct UsdSkelSkinInfo {
    bool primExists = false;
    bool isMesh = false;
    bool executionEnabled = false;
    bool hasSkinLayerStack = false;
    bool skinEnabled = false;
    bool hasSkelBindingApi = false;
    bool skeletonExists = false;
    bool skeletonIsUsdSkel = false;
    bool hasJointIndices = false;
    bool hasJointWeights = false;
    bool hasGeomBindTransform = false;
    bool sharedSkelRoot = false;
    int32_t jointIndicesElementSize = 0;
    int32_t jointWeightsElementSize = 0;
    ClayDeformerBindingStatusLevel statusLevel = CLAY_DEFORM_BINDING_DISABLED;
    uint64_t vertexCount = 0u;
    uint64_t geomBindSignature = 0u;
    Mat4 geomBindTransform = Mat4::Identity();
    std::string skeletonPath;
    std::string meshSkelRootPath;
    std::string skeletonSkelRootPath;
    std::string jointWeightsAttrPath;
    std::string skinningMethod;
    std::string statusMessage;
    std::vector<int32_t> lockedJointIndices;
};

class DeformerSkelData {
public:
    DeformerSkelData() noexcept = default;
    explicit DeformerSkelData(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayDeformerSkelDataApi>(
              CLAY_IFACE_DEFORMER_SKEL_DATA, CLAY_ABI_VERSION)) {}

    bool Valid() const noexcept {
        return api_ != nullptr && api_->struct_size >= sizeof(ClayDeformerSkelDataApi);
    }
    explicit operator bool() const noexcept { return Valid(); }
    const ClayDeformerSkelDataApi* Raw() const noexcept { return api_; }

    static ClaySkelDataQuery MakeQuery(const char* hostPrimPath,
                                       const void* hostEvalCtx = nullptr,
                                       ClayCommandContext* cmdCtx = nullptr) noexcept {
        ClaySkelDataQuery q{};
        q.struct_size = sizeof(ClaySkelDataQuery);
        q.cmd_ctx = cmdCtx;
        q.host_eval_ctx = hostEvalCtx;
        q.host_prim_path = hostPrimPath;
        return q;
    }

    bool QuerySkinInfo(const ClaySkelDataQuery& query,
                       UsdSkelSkinInfo& outInfo,
                       std::string* outError = nullptr) const {
        outInfo = {};
        if (!Valid() || !api_->query_skin_info) {
            if (outError) *outError = "Host does not provide clay.deformer.skel_data.";
            return false;
        }
        ErrorScope err;
        auto visitor = [](void* ud, const ClayUsdSkelSkinInfo* src) -> ClayStatus {
            auto* dst = static_cast<UsdSkelSkinInfo*>(ud);
            if (!dst || !src) return CLAY_ERR_INVALID_ARGUMENT;
            dst->primExists = src->prim_exists != CLAY_FALSE;
            dst->isMesh = src->is_mesh != CLAY_FALSE;
            dst->executionEnabled = src->execution_enabled != CLAY_FALSE;
            dst->hasSkinLayerStack = src->has_skin_layer_stack != CLAY_FALSE;
            dst->skinEnabled = src->skin_enabled != CLAY_FALSE;
            dst->hasSkelBindingApi = src->has_skel_binding_api != CLAY_FALSE;
            dst->skeletonExists = src->skeleton_exists != CLAY_FALSE;
            dst->skeletonIsUsdSkel = src->skeleton_is_usd_skel != CLAY_FALSE;
            dst->hasJointIndices = src->has_joint_indices != CLAY_FALSE;
            dst->hasJointWeights = src->has_joint_weights != CLAY_FALSE;
            dst->hasGeomBindTransform = src->has_geom_bind_transform != CLAY_FALSE;
            dst->sharedSkelRoot = src->shared_skel_root != CLAY_FALSE;
            dst->jointIndicesElementSize = src->joint_indices_element_size;
            dst->jointWeightsElementSize = src->joint_weights_element_size;
            dst->statusLevel = static_cast<ClayDeformerBindingStatusLevel>(src->status_level);
            dst->vertexCount = src->vertex_count;
            dst->geomBindSignature = src->geom_bind_signature;
            dst->geomBindTransform = src->geom_bind_transform;
            dst->skeletonPath = src->skeleton_path ? src->skeleton_path : "";
            dst->meshSkelRootPath = src->mesh_skel_root_path ? src->mesh_skel_root_path : "";
            dst->skeletonSkelRootPath = src->skeleton_skel_root_path ? src->skeleton_skel_root_path : "";
            dst->jointWeightsAttrPath = src->joint_weights_attr_path ? src->joint_weights_attr_path : "";
            dst->skinningMethod = src->skinning_method ? src->skinning_method : "";
            dst->statusMessage = src->status_message ? src->status_message : "";
            if (src->locked_joint_indices && src->locked_joint_count > 0u) {
                dst->lockedJointIndices.assign(
                    src->locked_joint_indices,
                    src->locked_joint_indices + src->locked_joint_count);
            }
            return CLAY_OK;
        };
        if (api_->query_skin_info(&query, &outInfo, +visitor, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "query_skin_info failed.");
            return false;
        }
        return true;
    }

    bool SetSkinSkeleton(ClayCommandContext* cmdCtx,
                         const char* hostPrimPath,
                         const char* skeletonPathOrNull,
                         bool& outChanged,
                         std::string* outError = nullptr) const {
        outChanged = false;
        if (!Valid() || !api_->set_skin_skeleton) {
            if (outError) *outError = "Host does not provide clay.deformer.skel_data.";
            return false;
        }
        ClayBool changed = CLAY_FALSE;
        ErrorScope err;
        if (api_->set_skin_skeleton(
                cmdCtx, hostPrimPath, skeletonPathOrNull, &changed, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "set_skin_skeleton failed.");
            return false;
        }
        outChanged = changed != CLAY_FALSE;
        return true;
    }

    bool AcquireSkinPoseBuffer(const ClaySkelDataQuery& query,
                               ClayDeformerSharedBufferView& outBuffer,
                               ClaySkelPoseMeta* outMeta = nullptr,
                               std::string* outError = nullptr) const {
        outBuffer = {};
        outBuffer.struct_size = sizeof(ClayDeformerSharedBufferView);
        if (outMeta) {
            *outMeta = {};
            outMeta->struct_size = sizeof(ClaySkelPoseMeta);
        }
        if (!Valid() || !api_->acquire_skin_pose_buffer) {
            if (outError) *outError = "Host does not provide clay.deformer.skel_data.";
            return false;
        }
        ErrorScope err;
        if (api_->acquire_skin_pose_buffer(&query, &outBuffer, outMeta, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "acquire_skin_pose_buffer failed.");
            return false;
        }
        return true;
    }

    bool QuerySkinPoseMeta(const ClaySkelDataQuery& query,
                           ClaySkelPoseMeta& outMeta) const noexcept {
        outMeta = {};
        outMeta.struct_size = sizeof(ClaySkelPoseMeta);
        return Valid() && api_->query_skin_pose_meta &&
               api_->query_skin_pose_meta(&query, &outMeta) == CLAY_OK;
    }

    bool QuerySkinMeshFromSkeleton(const ClaySkelDataQuery& query,
                                   Mat4* outMatrix = nullptr,
                                   uint64_t* outStampSupplemental = nullptr,
                                   bool* outHasSupplemental = nullptr,
                                   std::string* outError = nullptr) const {
        if (!Valid() || !api_->query_skin_mesh_from_skeleton) {
            if (outError) *outError = "Host does not provide clay.deformer.skel_data.";
            return false;
        }
        ClayMat4 rawMat{};
        ClayBool hasSupp = CLAY_FALSE;
        ErrorScope err;
        if (api_->query_skin_mesh_from_skeleton(
                &query,
                outMatrix ? &rawMat : nullptr,
                outStampSupplemental,
                outHasSupplemental ? &hasSupp : nullptr,
                err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "query_skin_mesh_from_skeleton failed.");
            return false;
        }
        if (outMatrix) *outMatrix = rawMat;
        if (outHasSupplemental) *outHasSupplemental = hasSupp != CLAY_FALSE;
        return true;
    }

    bool QuerySkinPacket(const ClaySkelDataQuery& query,
                         ClaySkelPacketInfo& outInfo,
                         std::span<int32_t> outJointPalette = {}) const noexcept {
        outInfo = {};
        outInfo.struct_size = sizeof(ClaySkelPacketInfo);
        return Valid() && api_->query_skin_packet &&
               api_->query_skin_packet(
                   &query, &outInfo,
                   outJointPalette.empty() ? nullptr : outJointPalette.data(),
                   static_cast<uint32_t>(outJointPalette.size())) == CLAY_OK;
    }

private:
    const ClayDeformerSkelDataApi* api_ = nullptr;
};

struct UsdBlendshapeInfo {
    bool primExists = false;
    bool isMesh = false;
    bool hasTargets = false;
    bool validCounts = false;
    bool timeDependent = false;
    bool followsSkeleton = false;
    bool appliedTake = false;
    bool writable = false;
    bool activeClip = false;
    bool composedPlayback = false;
    bool canBind = false;
    bool canKey = false;
    uint32_t nameCount = 0u;
    uint32_t targetPathCount = 0u;
    ClayDeformerBindingStatusLevel statusLevel = CLAY_DEFORM_BINDING_DISABLED;
    uint64_t targetContentSignature = 0u;
    std::string targetsRelPath;
    std::string skeletonPath;
    std::string skeletonName;
    std::string animationPath;
    std::string animationName;
    std::string statusMessage;
    std::vector<std::string> blendshapeNames;
    std::vector<float> evaluatedWeights;
};

class DeformerBlendshapeData {
public:
    DeformerBlendshapeData() noexcept = default;
    explicit DeformerBlendshapeData(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayDeformerBlendshapeDataApi>(
              CLAY_IFACE_DEFORMER_BLENDSHAPE_DATA, CLAY_ABI_VERSION)) {}

    bool Valid() const noexcept {
        return api_ != nullptr && api_->struct_size >= sizeof(ClayDeformerBlendshapeDataApi);
    }
    explicit operator bool() const noexcept { return Valid(); }
    const ClayDeformerBlendshapeDataApi* Raw() const noexcept { return api_; }

    static ClayBlendshapeDataQuery MakeQuery(const char* hostPrimPath,
                                             uint32_t queryFlags = CLAY_BLENDSHAPE_QUERY_NONE,
                                             const void* hostEvalCtx = nullptr,
                                             ClayCommandContext* cmdCtx = nullptr) noexcept {
        ClayBlendshapeDataQuery q{};
        q.struct_size = sizeof(ClayBlendshapeDataQuery);
        q.query_flags = queryFlags;
        q.cmd_ctx = cmdCtx;
        q.host_eval_ctx = hostEvalCtx;
        q.host_prim_path = hostPrimPath;
        return q;
    }

    bool QueryInfo(const ClayBlendshapeDataQuery& query,
                   UsdBlendshapeInfo& outInfo,
                   std::string* outError = nullptr) const {
        outInfo = {};
        if (!Valid() || !api_->query_blendshape_info) {
            if (outError) *outError = "Host does not provide clay.deformer.blendshape_data.";
            return false;
        }
        ErrorScope err;
        auto visitor = [](void* ud, const ClayUsdBlendshapeInfo* src) -> ClayStatus {
            auto* dst = static_cast<UsdBlendshapeInfo*>(ud);
            if (!dst || !src) return CLAY_ERR_INVALID_ARGUMENT;
            dst->primExists = src->prim_exists != CLAY_FALSE;
            dst->isMesh = src->is_mesh != CLAY_FALSE;
            dst->hasTargets = src->has_targets != CLAY_FALSE;
            dst->validCounts = src->valid_counts != CLAY_FALSE;
            dst->timeDependent = src->time_dependent != CLAY_FALSE;
            dst->followsSkeleton = src->follows_skeleton != CLAY_FALSE;
            dst->appliedTake = src->applied_take != CLAY_FALSE;
            dst->writable = src->writable != CLAY_FALSE;
            dst->activeClip = src->active_clip != CLAY_FALSE;
            dst->composedPlayback = src->composed_playback != CLAY_FALSE;
            dst->canBind = src->can_bind != CLAY_FALSE;
            dst->canKey = src->can_key != CLAY_FALSE;
            dst->nameCount = src->name_count;
            dst->targetPathCount = src->target_path_count;
            dst->statusLevel = static_cast<ClayDeformerBindingStatusLevel>(src->status_level);
            dst->targetContentSignature = src->target_content_signature;
            dst->targetsRelPath = src->targets_rel_path ? src->targets_rel_path : "";
            dst->skeletonPath = src->skeleton_path ? src->skeleton_path : "";
            dst->skeletonName = src->skeleton_name ? src->skeleton_name : "";
            dst->animationPath = src->animation_path ? src->animation_path : "";
            dst->animationName = src->animation_name ? src->animation_name : "";
            dst->statusMessage = src->status_message ? src->status_message : "";
            if (src->blendshape_names && src->name_count > 0u) {
                dst->blendshapeNames.reserve(src->name_count);
                for (uint32_t i = 0u; i < src->name_count; ++i) {
                    dst->blendshapeNames.emplace_back(
                        src->blendshape_names[i] ? src->blendshape_names[i] : "");
                }
            }
            if (src->evaluated_weights && src->evaluated_weight_count > 0u) {
                dst->evaluatedWeights.assign(
                    src->evaluated_weights,
                    src->evaluated_weights + src->evaluated_weight_count);
            }
            return CLAY_OK;
        };
        if (api_->query_blendshape_info(&query, &outInfo, +visitor, err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "query_blendshape_info failed.");
            return false;
        }
        return true;
    }

    bool PackDeltas(const ClayBlendshapeDataQuery& query,
                    uint64_t vertexCount,
                    std::vector<uint8_t>& outRanges,
                    std::vector<uint8_t>& outPointDeltas,
                    std::vector<uint8_t>& outNormalDeltas,
                    std::string* outError = nullptr) const {
        outRanges.clear();
        outPointDeltas.clear();
        outNormalDeltas.clear();
        if (!Valid() || !api_->pack_blendshape_deltas) {
            if (outError) *outError = "Host does not provide clay.deformer.blendshape_data.";
            return false;
        }
        BytesByteWriter wRanges(outRanges);
        BytesByteWriter wPts(outPointDeltas);
        BytesByteWriter wNorms(outNormalDeltas);
        ErrorScope err;
        if (api_->pack_blendshape_deltas(
                &query, vertexCount, wRanges.Raw(), wPts.Raw(), wNorms.Raw(),
                err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "pack_blendshape_deltas failed.");
            return false;
        }
        return true;
    }

    bool QueryTargetCacheKey(const ClayBlendshapeDataQuery& query,
                             uint64_t& outAuthoredRev,
                             uint64_t& outTargetSig) const noexcept {
        return Valid() && api_->query_target_cache_key &&
               api_->query_target_cache_key(&query, &outAuthoredRev, &outTargetSig) == CLAY_OK;
    }

    bool StampTargets(const ClayBlendshapeDataQuery& query,
                      const ClayDeformerDependencyStampSink& sink) const noexcept {
        return Valid() && api_->stamp_targets &&
               api_->stamp_targets(&query, &sink) == CLAY_OK;
    }

    void* CreateWeightCache() const noexcept {
        return (Valid() && api_->create_weight_cache) ? api_->create_weight_cache() : nullptr;
    }

    void DestroyWeightCache(void* cache) const noexcept {
        if (Valid() && api_->destroy_weight_cache && cache) {
            api_->destroy_weight_cache(cache);
        }
    }

    bool EvaluateWeights(const ClayBlendshapeDataQuery& query,
                         void* cache,
                         std::vector<uint8_t>& outWeightsF32,
                         std::string* outError = nullptr) const {
        outWeightsF32.clear();
        if (!Valid() || !api_->evaluate_weights) {
            if (outError) *outError = "Host does not provide clay.deformer.blendshape_data.";
            return false;
        }
        BytesByteWriter writer(outWeightsF32);
        ErrorScope err;
        if (api_->evaluate_weights(&query, cache, writer.Raw(), err.Raw()) != CLAY_OK) {
            err.AssignTo(outError, "evaluate_weights failed.");
            return false;
        }
        return true;
    }

    bool StampWeights(const ClayBlendshapeDataQuery& query,
                      void* cache,
                      const ClayDeformerDependencyStampSink& sink) const noexcept {
        return Valid() && api_->stamp_weights &&
               api_->stamp_weights(&query, cache, &sink) == CLAY_OK;
    }

    bool EditClip(const char* clipPath, const char* skeletonPath) const noexcept {
        return Valid() && api_->edit_clip &&
               api_->edit_clip(clipPath, skeletonPath) == CLAY_OK;
    }

private:
    const ClayDeformerBlendshapeDataApi* api_ = nullptr;
};

/* ========================================================================= */
/* High-Level Unified Declarative DeformerSpec & DeformerHandle              */
/* ========================================================================= */

namespace detail {

inline constexpr const char* kDefaultWeightFallbackStream =
    "__clay_default_weights_one__";

struct PackedParamField {
    std::string name;
    ClayDynamicParamType type = CLAY_DYNAMIC_PARAM_FLOAT;
    size_t byteOffset = 0u;
    size_t byteSize = 0u;
    bool packed = false;
    bool defaultBool = false;
    int64_t defaultInt = 0;
    double defaultDouble = 0.0;
    ::clay::ext::Vec3 defaultVec3{};
    std::string defaultString;
    std::vector<std::string> enumValues;
};

struct DeformerParamLayout {
    std::vector<PackedParamField> fields;
    size_t totalByteSize = 16u;

    const PackedParamField* Find(std::string_view name) const noexcept {
        for (const PackedParamField& f : fields) {
            if (f.name == name) {
                return &f;
            }
        }
        return nullptr;
    }

    static int32_t FindEnumIndex(const std::vector<std::string>& values,
                                 std::string_view token,
                                 int32_t fallback = 0) noexcept {
        for (size_t i = 0u; i < values.size(); ++i) {
            if (values[i] == token) {
                return static_cast<int32_t>(i);
            }
        }
        return fallback;
    }
};

inline size_t AlignUpBytes(size_t value, size_t alignment) noexcept {
    return (value + alignment - 1u) & ~(alignment - 1u);
}

inline DeformerParamLayout BuildDeformerParamLayout(
    const std::vector<DynamicParamSpec>& params) {
    DeformerParamLayout layout;
    layout.fields.reserve(params.size());
    size_t offset = 0u;

    for (const DynamicParamSpec& p : params) {
        PackedParamField f;
        f.name = p.name;
        f.type = p.paramType;
        f.defaultBool = p.defaultBool;
        f.defaultInt = p.defaultInt;
        f.defaultDouble = p.defaultDouble;
        f.defaultVec3 = ::clay::ext::Vec3(
            static_cast<float>(p.defaultVec3[0]),
            static_cast<float>(p.defaultVec3[1]),
            static_cast<float>(p.defaultVec3[2]));
        f.defaultString = p.defaultString;
        f.enumValues = p.enumValues;

        switch (p.paramType) {
            case CLAY_DYNAMIC_PARAM_FLOAT:
            case CLAY_DYNAMIC_PARAM_DOUBLE:
            case CLAY_DYNAMIC_PARAM_INT:
            case CLAY_DYNAMIC_PARAM_BOOL:
            case CLAY_DYNAMIC_PARAM_ENUM:
                offset = AlignUpBytes(offset, 4u);
                f.byteOffset = offset;
                f.byteSize = 4u;
                f.packed = true;
                offset += 4u;
                break;
            case CLAY_DYNAMIC_PARAM_VEC3:
            case CLAY_DYNAMIC_PARAM_COLOR3:
                offset = AlignUpBytes(offset, 16u);
                f.byteOffset = offset;
                f.byteSize = 12u;
                f.packed = true;
                offset += 12u;
                break;
            default:
                f.packed = false;
                break;
        }
        layout.fields.push_back(std::move(f));
    }

    const size_t aligned = AlignUpBytes(offset, 16u);
    layout.totalByteSize = aligned > 16u ? aligned : 16u;
    return layout;
}

inline std::string DeriveSchemaIdentifier(std::string_view id) {
    std::string out;
    out.reserve(id.size() + 8u);
    bool capNext = true;
    for (char ch : id) {
        const unsigned char uch = static_cast<unsigned char>(ch);
        if (std::isalnum(uch)) {
            if (capNext) {
                out.push_back(static_cast<char>(std::toupper(uch)));
                capNext = false;
            } else {
                out.push_back(ch);
            }
        } else {
            capNext = true;
        }
    }
    if (out.empty()) {
        out = "ClayDeformer";
    } else if (!std::isalpha(static_cast<unsigned char>(out.front()))) {
        out.insert(0u, "Clay");
    }
    if (out.size() < 3u || out.compare(out.size() - 3u, 3u, "API") != 0) {
        out.append("API");
    }
    return out;
}

} // namespace detail

/**
 * Typed parameter reader passed to `DeformerSpec::PackParams(...)` during
 * operation graph builds. Falls back automatically to declared defaults.
 */
class DeformerParamReader {
public:
    explicit DeformerParamReader(
        ParamSnapshot snapshot,
        const detail::DeformerParamLayout* layout = nullptr) noexcept
        : snapshot_(snapshot), layout_(layout) {}

    bool IsComplete() const noexcept { return snapshot_.IsComplete(); }
    const ParamSnapshot& Snapshot() const noexcept { return snapshot_; }

    float Float(std::string_view name, float fallback) const {
        const std::string key(name);
        if (const auto v = snapshot_.FindNumber(key.c_str())) {
            return static_cast<float>(*v);
        }
        return fallback;
    }

    float Float(std::string_view name) const {
        float fallback = 0.0f;
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = static_cast<float>(f->defaultDouble);
            }
        }
        return Float(name, fallback);
    }

    double Double(std::string_view name, double fallback) const {
        const std::string key(name);
        if (const auto v = snapshot_.FindNumber(key.c_str())) {
            return *v;
        }
        return fallback;
    }

    double Double(std::string_view name) const {
        double fallback = 0.0;
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = f->defaultDouble;
            }
        }
        return Double(name, fallback);
    }

    int32_t Int(std::string_view name, int32_t fallback) const {
        const std::string key(name);
        if (const auto v = snapshot_.FindInt(key.c_str())) {
            return static_cast<int32_t>(*v);
        }
        return fallback;
    }

    int32_t Int(std::string_view name) const {
        int32_t fallback = 0;
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = static_cast<int32_t>(f->defaultInt);
            }
        }
        return Int(name, fallback);
    }

    bool Bool(std::string_view name, bool fallback) const {
        const std::string key(name);
        if (const auto v = snapshot_.FindBool(key.c_str())) {
            return *v;
        }
        return fallback;
    }

    bool Bool(std::string_view name) const {
        bool fallback = false;
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = f->defaultBool;
            }
        }
        return Bool(name, fallback);
    }

    ::clay::ext::Vec3 Vec3(std::string_view name,
                           ::clay::ext::Vec3 fallback) const {
        const std::string key(name);
        if (const auto v = snapshot_.FindVec3(key.c_str())) {
            return *v;
        }
        return fallback;
    }

    ::clay::ext::Vec3 Vec3(std::string_view name) const {
        ::clay::ext::Vec3 fallback{};
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = f->defaultVec3;
            }
        }
        return Vec3(name, fallback);
    }

    ::clay::ext::Vec3 Color3(std::string_view name,
                             ::clay::ext::Vec3 fallback) const {
        return Vec3(name, fallback);
    }

    ::clay::ext::Vec3 Color3(std::string_view name) const {
        return Vec3(name);
    }

    std::string String(std::string_view name, std::string_view fallback) const {
        const std::string key(name);
        if (const auto v = snapshot_.FindString(key.c_str())) {
            return *v;
        }
        return std::string(fallback);
    }

    std::string String(std::string_view name) const {
        std::string_view fallback{};
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = f->defaultString;
            }
        }
        return String(name, fallback);
    }

    int32_t EnumIndex(std::string_view name, int32_t fallback = 0) const {
        if (!layout_) {
            return fallback;
        }
        const auto* f = layout_->Find(name);
        if (!f || f->enumValues.empty()) {
            return fallback;
        }
        const std::string val = String(name, f->defaultString);
        return detail::DeformerParamLayout::FindEnumIndex(f->enumValues, val, fallback);
    }

    std::vector<std::string> RelationshipTargets(std::string_view name) const {
        const std::string key(name);
        return snapshot_.FindRelationshipTargets(key.c_str());
    }

    std::string TransformTarget(std::string_view name) const {
        const auto targets = RelationshipTargets(name);
        return targets.empty() ? std::string{} : targets.front();
    }

private:
    ParamSnapshot snapshot_;
    const detail::DeformerParamLayout* layout_ = nullptr;
};

/**
 * Zero-allocation typed view over a deformer's packed std430 parameter block,
 * used inside CPU deformer callbacks (via `CpuDeformContext`).
 */
class DeformerParamsView {
public:
    DeformerParamsView() noexcept = default;
    DeformerParamsView(std::span<const uint8_t> bytes,
                       const detail::DeformerParamLayout* layout) noexcept
        : bytes_(bytes), layout_(layout) {}

    std::span<const uint8_t> RawBytes() const noexcept { return bytes_; }

    template <typename T>
    bool ReadBlock(T& outValue, size_t byteOffset = 0u) const noexcept {
        static_assert(std::is_trivially_copyable_v<T>,
                      "DeformerParamsView::ReadBlock requires a trivially copyable type.");
        if (byteOffset + sizeof(T) > bytes_.size()) {
            return false;
        }
        std::memcpy(&outValue, bytes_.data() + byteOffset, sizeof(T));
        return true;
    }

    float Float(std::string_view name, float fallback) const noexcept {
        if (!layout_) {
            return fallback;
        }
        const auto* f = layout_->Find(name);
        if (!f || !f->packed) {
            return fallback;
        }
        if (f->type == CLAY_DYNAMIC_PARAM_FLOAT || f->type == CLAY_DYNAMIC_PARAM_DOUBLE) {
            float v = fallback;
            return ReadBlock(v, f->byteOffset) ? v : fallback;
        }
        if (f->type == CLAY_DYNAMIC_PARAM_INT) {
            int32_t v = 0;
            return ReadBlock(v, f->byteOffset) ? static_cast<float>(v) : fallback;
        }
        return fallback;
    }

    float Float(std::string_view name) const noexcept {
        float fallback = 0.0f;
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = static_cast<float>(f->defaultDouble);
            }
        }
        return Float(name, fallback);
    }

    int32_t Int(std::string_view name, int32_t fallback) const noexcept {
        if (!layout_) {
            return fallback;
        }
        const auto* f = layout_->Find(name);
        if (!f || !f->packed) {
            return fallback;
        }
        if (f->type == CLAY_DYNAMIC_PARAM_INT || f->type == CLAY_DYNAMIC_PARAM_ENUM) {
            int32_t v = fallback;
            return ReadBlock(v, f->byteOffset) ? v : fallback;
        }
        if (f->type == CLAY_DYNAMIC_PARAM_FLOAT || f->type == CLAY_DYNAMIC_PARAM_DOUBLE) {
            float v = 0.0f;
            return ReadBlock(v, f->byteOffset) ? static_cast<int32_t>(std::llround(v)) : fallback;
        }
        return fallback;
    }

    int32_t Int(std::string_view name) const noexcept {
        int32_t fallback = 0;
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = static_cast<int32_t>(f->defaultInt);
            }
        }
        return Int(name, fallback);
    }

    bool Bool(std::string_view name, bool fallback) const noexcept {
        if (!layout_) {
            return fallback;
        }
        const auto* f = layout_->Find(name);
        if (!f || !f->packed || f->type != CLAY_DYNAMIC_PARAM_BOOL) {
            return fallback;
        }
        uint32_t v = 0u;
        return ReadBlock(v, f->byteOffset) ? (v != 0u) : fallback;
    }

    bool Bool(std::string_view name) const noexcept {
        bool fallback = false;
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = f->defaultBool;
            }
        }
        return Bool(name, fallback);
    }

    ::clay::ext::Vec3 Vec3(std::string_view name,
                           ::clay::ext::Vec3 fallback) const noexcept {
        if (!layout_) {
            return fallback;
        }
        const auto* f = layout_->Find(name);
        if (!f || !f->packed ||
            (f->type != CLAY_DYNAMIC_PARAM_VEC3 && f->type != CLAY_DYNAMIC_PARAM_COLOR3)) {
            return fallback;
        }
        float arr[3]{};
        if (!ReadBlock(arr, f->byteOffset)) {
            return fallback;
        }
        return ::clay::ext::Vec3(arr[0], arr[1], arr[2]);
    }

    ::clay::ext::Vec3 Vec3(std::string_view name) const noexcept {
        ::clay::ext::Vec3 fallback{};
        if (layout_) {
            if (const auto* f = layout_->Find(name)) {
                fallback = f->defaultVec3;
            }
        }
        return Vec3(name, fallback);
    }

    ::clay::ext::Vec3 Color3(std::string_view name,
                             ::clay::ext::Vec3 fallback) const noexcept {
        return Vec3(name, fallback);
    }

    ::clay::ext::Vec3 Color3(std::string_view name) const noexcept {
        return Vec3(name);
    }

    int32_t EnumIndex(std::string_view name, int32_t fallback = 0) const noexcept {
        return Int(name, fallback);
    }

    std::string_view Enum(std::string_view name,
                          std::string_view fallback = {}) const noexcept {
        if (!layout_) {
            return fallback;
        }
        const auto* f = layout_->Find(name);
        if (!f || f->type != CLAY_DYNAMIC_PARAM_ENUM || f->enumValues.empty()) {
            return fallback;
        }
        const int32_t idx = Int(name, 0);
        if (idx >= 0 && static_cast<size_t>(idx) < f->enumValues.size()) {
            return std::string_view(f->enumValues[static_cast<size_t>(idx)]);
        }
        return fallback.empty() ? std::string_view(f->defaultString) : fallback;
    }

private:
    std::span<const uint8_t> bytes_;
    const detail::DeformerParamLayout* layout_ = nullptr;
};

/**
 * Clean C++20 evaluation context passed into `DeformerSpec::CpuEval(...)`.
 */
class CpuDeformContext {
public:
    static_assert(sizeof(::clay::ext::Vec4) == sizeof(float) * 4u,
                  "clay::ext::Vec4 must be 16 bytes tightly packed.");
    static_assert(std::is_standard_layout_v<::clay::ext::Vec4>,
                  "clay::ext::Vec4 must be standard-layout.");
    static_assert(std::is_trivially_copyable_v<::clay::ext::Vec4>,
                  "clay::ext::Vec4 must be trivially copyable.");

    CpuDeformContext(ClayDeformerCpuEvalView& rawView,
                     const DeformerParamsView& params,
                     std::string* outError = nullptr) noexcept
        : view_(rawView), params_(params), outError_(outError) {}

    uint32_t VertexCount() const noexcept { return view_.vertex_count; }
    uint32_t CornerCount() const noexcept { return view_.corner_count; }

    std::string_view PrimPath() const noexcept {
        return view_.prim_path ? std::string_view(view_.prim_path) : std::string_view{};
    }
    std::string_view ConsumerPath() const noexcept {
        return view_.consumer_path ? std::string_view(view_.consumer_path) : std::string_view{};
    }

    std::span<const ::clay::ext::Vec4> InPoints() const noexcept {
        return (view_.in_points_vec4 && view_.vertex_count > 0u)
                   ? std::span<const ::clay::ext::Vec4>(
                         reinterpret_cast<const ::clay::ext::Vec4*>(view_.in_points_vec4),
                         static_cast<size_t>(view_.vertex_count))
                   : std::span<const ::clay::ext::Vec4>{};
    }

    std::span<::clay::ext::Vec4> OutPoints() const noexcept {
        return (view_.out_points_vec4 && view_.vertex_count > 0u)
                   ? std::span<::clay::ext::Vec4>(
                         reinterpret_cast<::clay::ext::Vec4*>(view_.out_points_vec4),
                         static_cast<size_t>(view_.vertex_count))
                   : std::span<::clay::ext::Vec4>{};
    }

    std::span<const ::clay::ext::Vec4> RestPoints() const noexcept {
        return (view_.rest_points_vec4 && view_.vertex_count > 0u)
                   ? std::span<const ::clay::ext::Vec4>(
                         reinterpret_cast<const ::clay::ext::Vec4*>(view_.rest_points_vec4),
                         static_cast<size_t>(view_.vertex_count))
                   : std::span<const ::clay::ext::Vec4>{};
    }

    std::span<const ::clay::ext::Vec4> InNormals() const noexcept {
        return (view_.in_normals_vec4 && view_.corner_count > 0u)
                   ? std::span<const ::clay::ext::Vec4>(
                         reinterpret_cast<const ::clay::ext::Vec4*>(view_.in_normals_vec4),
                         static_cast<size_t>(view_.corner_count))
                   : std::span<const ::clay::ext::Vec4>{};
    }

    std::span<::clay::ext::Vec4> OutNormals() const noexcept {
        return (view_.out_normals_vec4 && view_.corner_count > 0u)
                   ? std::span<::clay::ext::Vec4>(
                         reinterpret_cast<::clay::ext::Vec4*>(view_.out_normals_vec4),
                         static_cast<size_t>(view_.corner_count))
                   : std::span<::clay::ext::Vec4>{};
    }

    std::span<const ::clay::ext::Vec4> InTangents() const noexcept {
        return (view_.in_tangents_vec4 && view_.corner_count > 0u)
                   ? std::span<const ::clay::ext::Vec4>(
                         reinterpret_cast<const ::clay::ext::Vec4*>(view_.in_tangents_vec4),
                         static_cast<size_t>(view_.corner_count))
                   : std::span<const ::clay::ext::Vec4>{};
    }

    std::span<::clay::ext::Vec4> OutTangents() const noexcept {
        return (view_.out_tangents_vec4 && view_.corner_count > 0u)
                   ? std::span<::clay::ext::Vec4>(
                         reinterpret_cast<::clay::ext::Vec4*>(view_.out_tangents_vec4),
                         static_cast<size_t>(view_.corner_count))
                   : std::span<::clay::ext::Vec4>{};
    }

    std::span<const float> InPointsRaw() const noexcept {
        return (view_.in_points_vec4 && view_.vertex_count > 0u)
                   ? std::span<const float>(
                         view_.in_points_vec4,
                         static_cast<size_t>(view_.vertex_count) * 4u)
                   : std::span<const float>{};
    }

    std::span<float> OutPointsRaw() const noexcept {
        return (view_.out_points_vec4 && view_.vertex_count > 0u)
                   ? std::span<float>(
                         view_.out_points_vec4,
                         static_cast<size_t>(view_.vertex_count) * 4u)
                   : std::span<float>{};
    }

    std::span<const float> RestPointsRaw() const noexcept {
        return (view_.rest_points_vec4 && view_.vertex_count > 0u)
                   ? std::span<const float>(
                         view_.rest_points_vec4,
                         static_cast<size_t>(view_.vertex_count) * 4u)
                   : std::span<const float>{};
    }

    std::span<const uint32_t> TopologyCorners() const noexcept {
        return (view_.topology_corners && view_.corner_count > 0u)
                   ? std::span<const uint32_t>(
                         view_.topology_corners,
                         static_cast<size_t>(view_.corner_count))
                   : std::span<const uint32_t>{};
    }

    std::span<const float> Weights() const noexcept {
        return (view_.weights && view_.vertex_count > 0u)
                   ? std::span<const float>(
                         view_.weights,
                         static_cast<size_t>(view_.vertex_count))
                   : std::span<const float>{};
    }

    ::clay::ext::Vec3 InPos(uint32_t vertexIndex) const noexcept {
        if (!view_.in_points_vec4 || vertexIndex >= view_.vertex_count) {
            return {};
        }
        const size_t base = static_cast<size_t>(vertexIndex) * 4u;
        return ::clay::ext::Vec3(
            view_.in_points_vec4[base + 0u],
            view_.in_points_vec4[base + 1u],
            view_.in_points_vec4[base + 2u]);
    }

    ::clay::ext::Vec3 RestPos(uint32_t vertexIndex) const noexcept {
        if (!view_.rest_points_vec4 || vertexIndex >= view_.vertex_count) {
            return InPos(vertexIndex);
        }
        const size_t base = static_cast<size_t>(vertexIndex) * 4u;
        return ::clay::ext::Vec3(
            view_.rest_points_vec4[base + 0u],
            view_.rest_points_vec4[base + 1u],
            view_.rest_points_vec4[base + 2u]);
    }

    void SetPos(uint32_t vertexIndex, ::clay::ext::Vec3 position) const noexcept {
        if (!view_.out_points_vec4 || vertexIndex >= view_.vertex_count) {
            return;
        }
        const size_t base = static_cast<size_t>(vertexIndex) * 4u;
        view_.out_points_vec4[base + 0u] = position.x;
        view_.out_points_vec4[base + 1u] = position.y;
        view_.out_points_vec4[base + 2u] = position.z;
        view_.out_points_vec4[base + 3u] = 1.0f;
    }

    float Weight(uint32_t vertexIndex) const noexcept {
        if (!view_.weights || vertexIndex >= view_.vertex_count) {
            return 1.0f;
        }
        return Saturate(view_.weights[vertexIndex]);
    }

    void SetNormal(uint32_t cornerIndex, ::clay::ext::Vec3 normal) noexcept {
        if (!view_.out_normals_vec4 || cornerIndex >= view_.corner_count) {
            return;
        }
        const size_t base = static_cast<size_t>(cornerIndex) * 4u;
        view_.out_normals_vec4[base + 0u] = normal.x;
        view_.out_normals_vec4[base + 1u] = normal.y;
        view_.out_normals_vec4[base + 2u] = normal.z;
        view_.out_normals_vec4[base + 3u] = 0.0f;
        view_.wrote_normals = CLAY_TRUE;
    }

    void MarkWroteNormals(bool wrote = true) noexcept {
        view_.wrote_normals = wrote ? CLAY_TRUE : CLAY_FALSE;
    }

    void MarkWroteTangents(bool wrote = true) noexcept {
        view_.wrote_tangents = wrote ? CLAY_TRUE : CLAY_FALSE;
    }

    const ClayDeformerStepInfo& StepInfo() const noexcept { return view_.step; }
    double TimeCode() const noexcept { return view_.step.time_code; }
    double DeltaTime() const noexcept { return view_.step.frame_dt_seconds; }
    double SubstepDeltaTime() const noexcept { return view_.step.substep_dt_seconds; }
    bool IsReset() const noexcept { return view_.step.is_reset != CLAY_FALSE; }

    std::span<const uint8_t> PushConstants() const noexcept {
        return (view_.push_constant_data && view_.push_constant_size > 0u)
                   ? std::span<const uint8_t>(
                         view_.push_constant_data,
                         static_cast<size_t>(view_.push_constant_size))
                   : std::span<const uint8_t>{};
    }

    std::span<const ClayDeformerCpuBufferView> BoundBuffers() const noexcept {
        return (view_.bound_buffers && view_.bound_buffer_count > 0u)
                   ? std::span<const ClayDeformerCpuBufferView>(
                         view_.bound_buffers,
                         static_cast<size_t>(view_.bound_buffer_count))
                   : std::span<const ClayDeformerCpuBufferView>{};
    }

    const ClayDeformerCpuBufferView* FindBoundBuffer(
        ClayDeformationStream stream,
        std::string_view name = {}) const noexcept {
        for (const ClayDeformerCpuBufferView& buf : BoundBuffers()) {
            if (buf.stream != static_cast<uint32_t>(stream)) {
                continue;
            }
            if (name.empty() || (buf.name && std::string_view(buf.name) == name)) {
                return &buf;
            }
        }
        return nullptr;
    }

    const DeformerParamsView& Params() const noexcept { return params_; }

    float Float(std::string_view name) const noexcept { return params_.Float(name); }
    float Float(std::string_view name, float fallback) const noexcept {
        return params_.Float(name, fallback);
    }

    int32_t Int(std::string_view name) const noexcept { return params_.Int(name); }
    int32_t Int(std::string_view name, int32_t fallback) const noexcept {
        return params_.Int(name, fallback);
    }

    bool Bool(std::string_view name) const noexcept { return params_.Bool(name); }
    bool Bool(std::string_view name, bool fallback) const noexcept {
        return params_.Bool(name, fallback);
    }

    ::clay::ext::Vec3 Vec3(std::string_view name) const noexcept {
        return params_.Vec3(name);
    }
    ::clay::ext::Vec3 Vec3(std::string_view name,
                           ::clay::ext::Vec3 fallback) const noexcept {
        return params_.Vec3(name, fallback);
    }

    ::clay::ext::Vec3 Color3(std::string_view name) const noexcept {
        return params_.Color3(name);
    }
    ::clay::ext::Vec3 Color3(std::string_view name,
                             ::clay::ext::Vec3 fallback) const noexcept {
        return params_.Color3(name, fallback);
    }

    int32_t EnumIndex(std::string_view name, int32_t fallback = 0) const noexcept {
        return params_.EnumIndex(name, fallback);
    }

    std::string_view Enum(std::string_view name,
                          std::string_view fallback = {}) const noexcept {
        return params_.Enum(name, fallback);
    }

    std::span<const uint8_t> RawParameterBytes() const noexcept {
        return params_.RawBytes();
    }

    template <typename T>
    bool ReadParams(T& outValue, size_t byteOffset = 0u) const noexcept {
        return params_.ReadBlock<T>(outValue, byteOffset);
    }

    void SetError(std::string message) {
        if (outError_) {
            *outError_ = std::move(message);
        }
    }

    ClayDeformerCpuEvalView& Raw() noexcept { return view_; }
    const ClayDeformerCpuEvalView& Raw() const noexcept { return view_; }

private:
    ClayDeformerCpuEvalView& view_;
    const DeformerParamsView& params_;
    std::string* outError_ = nullptr;
};

namespace detail {

struct DeformerSpecRuntime {
    std::string id;
    std::string displayName;
    int32_t operationVersion = 1;
    bool hasGpu = false;
    bool hasCpu = false;
    std::string gpuGlslSource;
    std::string gpuSpvPath;
    std::vector<uint32_t> gpuSpirvWords;
    std::string gpuEntryPoint = "main";
    uint32_t workgroupSizeX = 64u;
    uint32_t workgroupSizeY = 1u;
    uint32_t workgroupSizeZ = 1u;
    ClayDeformerDispatchMode dispatchMode = CLAY_DEFORM_DISPATCH_VERTEX_AND_CORNER;
    uint32_t substeps = 1u;
    bool timeDependent = false;
    uint32_t extraDirtyDependencies = 0u;
    DeformerParamLayout paramLayout;
    std::string weightMapParamName;
    std::string weightMapDefaultPrimvar;
    bool hasWeightMap = false;
    std::vector<std::string> colliderParamNames;
    std::function<void(const DeformerParamReader&, std::vector<uint8_t>&)> packParams;
    std::function<bool(CpuDeformContext&)> cpuEval;
    std::function<void(std::string_view, std::string_view)> onResetState;
    std::function<void(const ClayDeformerStepInfo&, std::span<uint8_t>)> onTimelineStep;
    std::function<std::unique_ptr<BoundsEvaluator>(const BoundsCompileHelper&)> boundsCompiler;
};

inline void AutoPackDeformerParams(const DeformerParamLayout& layout,
                                   const DeformerParamReader& reader,
                                   std::vector<uint8_t>& outBytes) {
    outBytes.assign(layout.totalByteSize, 0u);
    for (const PackedParamField& f : layout.fields) {
        if (!f.packed || f.byteOffset + f.byteSize > outBytes.size()) {
            continue;
        }
        switch (f.type) {
            case CLAY_DYNAMIC_PARAM_FLOAT:
            case CLAY_DYNAMIC_PARAM_DOUBLE: {
                const float v = reader.Float(f.name, static_cast<float>(f.defaultDouble));
                std::memcpy(outBytes.data() + f.byteOffset, &v, sizeof(float));
                break;
            }
            case CLAY_DYNAMIC_PARAM_INT: {
                const int32_t v = reader.Int(f.name, static_cast<int32_t>(f.defaultInt));
                std::memcpy(outBytes.data() + f.byteOffset, &v, sizeof(int32_t));
                break;
            }
            case CLAY_DYNAMIC_PARAM_BOOL: {
                const uint32_t v = reader.Bool(f.name, f.defaultBool) ? 1u : 0u;
                std::memcpy(outBytes.data() + f.byteOffset, &v, sizeof(uint32_t));
                break;
            }
            case CLAY_DYNAMIC_PARAM_ENUM: {
                const int32_t idx = reader.EnumIndex(f.name, 0);
                std::memcpy(outBytes.data() + f.byteOffset, &idx, sizeof(int32_t));
                break;
            }
            case CLAY_DYNAMIC_PARAM_VEC3:
            case CLAY_DYNAMIC_PARAM_COLOR3: {
                const ::clay::ext::Vec3 v = reader.Vec3(f.name, f.defaultVec3);
                const float arr[3] = {v.x, v.y, v.z};
                std::memcpy(outBytes.data() + f.byteOffset, arr, sizeof(arr));
                break;
            }
            default:
                break;
        }
    }
}

inline void PopulateStandardDeformerStreams(
    bool hasWeightMap,
    const std::string& weightPrimvarName,
    std::vector<StreamRef>& outInputs,
    std::vector<StreamRef>& outOutputs,
    std::vector<KernelBinding>& outBindings,
    std::vector<PrimvarRequirement>& outPrimvars) {
    outInputs = {
        {CLAY_DEFORM_STREAM_INPUT_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputPoints"},
        {CLAY_DEFORM_STREAM_REST_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "restPoints"},
        {CLAY_DEFORM_STREAM_TOPOLOGY, CLAY_DEFORM_SPACE_MESH_LOCAL, "topology"},
        {CLAY_DEFORM_STREAM_INPUT_NORMALS, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputNormals"},
        {CLAY_DEFORM_STREAM_INPUT_TANGENT_FRAMES, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputTangentFrames"},
        {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, CLAY_DEFORM_SPACE_UNKNOWN, "params"},
    };
    outOutputs = {
        {CLAY_DEFORM_STREAM_EVALUATED_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "evaluatedPoints"},
        {CLAY_DEFORM_STREAM_EVALUATED_NORMALS, CLAY_DEFORM_SPACE_MESH_LOCAL, "evaluatedNormals"},
        {CLAY_DEFORM_STREAM_EVALUATED_TANGENT_FRAMES, CLAY_DEFORM_SPACE_MESH_LOCAL, "evaluatedTangentFrames"},
    };
    outBindings = {
        {CLAY_DEFORM_STREAM_INPUT_POINTS, "inputPoints", 0u, CLAY_DEFORM_ACCESS_READ, "clayInputPoints", 0u},
        {CLAY_DEFORM_STREAM_REST_POINTS, "restPoints", 1u, CLAY_DEFORM_ACCESS_READ, "clayRestPoints", 0u},
        {CLAY_DEFORM_STREAM_TOPOLOGY, "topology", 2u, CLAY_DEFORM_ACCESS_READ, "clayTopology", 0u},
        {CLAY_DEFORM_STREAM_INPUT_NORMALS, "inputNormals", 3u, CLAY_DEFORM_ACCESS_READ, "clayInputNormals", 0u},
        {CLAY_DEFORM_STREAM_INPUT_TANGENT_FRAMES, "inputTangentFrames", 4u, CLAY_DEFORM_ACCESS_READ, "clayInputTangentFrames", 0u},
        {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "params", 5u, CLAY_DEFORM_ACCESS_READ, "clayParams", 0u},
        {CLAY_DEFORM_STREAM_EVALUATED_POINTS, "evaluatedPoints", 6u, CLAY_DEFORM_ACCESS_WRITE, "clayOutputPoints", 0u},
        {CLAY_DEFORM_STREAM_EVALUATED_NORMALS, "evaluatedNormals", 7u, CLAY_DEFORM_ACCESS_WRITE, "clayOutputNormals", 0u},
        {CLAY_DEFORM_STREAM_EVALUATED_TANGENT_FRAMES, "evaluatedTangentFrames", 8u, CLAY_DEFORM_ACCESS_WRITE, "clayOutputTangentFrames", 0u},
    };
    outPrimvars.clear();

    if (hasWeightMap) {
        const std::string resolvedWeightName =
            weightPrimvarName.empty()
                ? std::string(kDefaultWeightFallbackStream)
                : weightPrimvarName;
        outInputs.push_back(
            {CLAY_DEFORM_STREAM_PRIMVAR_BUFFER, CLAY_DEFORM_SPACE_MESH_LOCAL, resolvedWeightName});
        outBindings.push_back(
            {CLAY_DEFORM_STREAM_PRIMVAR_BUFFER, resolvedWeightName, 9u,
             CLAY_DEFORM_ACCESS_READ, "clayWeights", 0u});
        if (!weightPrimvarName.empty() &&
            weightPrimvarName != kDefaultWeightFallbackStream) {
            outPrimvars.push_back(
                {weightPrimvarName, CLAY_PRIMVAR_DOMAIN_VERTEX,
                 CLAY_DEFORM_VALUE_FLOAT, 1u, false, true});
        }
    }
}

} // namespace detail

class DeformerSpec;

/**
 * Movable RAII handle owning a complete deformer registration created by
 * `DeformerSpec::Register(host, outError)`. Automatically unregisters the
 * operation builder, payload providers, kernels, and dynamic USD schema on
 * destruction or `Reset()`.
 */
class DeformerHandle {
public:
    DeformerHandle() noexcept = default;
    ~DeformerHandle() { Reset(); }

    DeformerHandle(const DeformerHandle&) = delete;
    DeformerHandle& operator=(const DeformerHandle&) = delete;

    DeformerHandle(DeformerHandle&& other) noexcept = default;
    DeformerHandle& operator=(DeformerHandle&& other) noexcept = default;

    bool Valid() const noexcept { return state_ != nullptr && state_->valid; }
    explicit operator bool() const noexcept { return Valid(); }

    const std::string& Id() const noexcept {
        static const std::string kEmpty;
        return state_ ? state_->id : kEmpty;
    }

    const std::string& SchemaIdentifier() const noexcept {
        static const std::string kEmpty;
        return state_ ? state_->schemaIdentifier : kEmpty;
    }

    void Reset() noexcept { state_.reset(); }

private:
    friend class DeformerSpec;

    struct State {
        bool valid = false;
        std::string id;
        std::string schemaIdentifier;
        /* Member destruction order is reverse of declaration order:
         * 1. deformerRegistry unregisters op builder, payload providers, kernels
         * 2. dynamicSchema unregisters the dynamic USD schema
         * 3. runtime outlives both while callbacks could still be invoked */
        std::shared_ptr<detail::DeformerSpecRuntime> runtime;
        DynamicSchemaHandle dynamicSchema;
        DeformerRegistry deformerRegistry;
    };

    explicit DeformerHandle(std::unique_ptr<State> state) noexcept
        : state_(std::move(state)) {}

    std::unique_ptr<State> state_;
};

/**
 * Batteries-included declarative C++20 deformer builder.
 *
 * Registers a zero-restart USD applied API schema, Inspector metadata, std430
 * parameter packing, weight-map & collider wiring, and GPU (inline GLSL / SPIR-V)
 * and/or CPU execution in a single fluent specification.
 *
 * Example:
 * @code
 *   handle_ = clay::ext::DeformerSpec("acme.deform.wave", "Wave")
 *       .Float("amplitude", "Amplitude", 0.5, 0.0, 10.0)
 *       .Float("frequency", "Frequency", 3.0, 0.1, 20.0)
 *       .WeightMap("weightPrimvar", "Weight Map")
 *       .GpuShaderGlsl(kWaveGlsl)
 *       .Register(host, error);
 * @endcode
 */
class DeformerSpec {
public:
    DeformerSpec(std::string id, std::string displayName)
        : id_(std::move(id)),
          displayName_(std::move(displayName)) {}

    DeformerSpec& Category(std::string category) {
        category_ = std::move(category);
        return *this;
    }

    DeformerSpec& PropertyNamespace(std::string ns) {
        propertyNamespace_ = std::move(ns);
        return *this;
    }

    DeformerSpec& SchemaIdentifier(std::string schemaId) {
        schemaIdentifier_ = std::move(schemaId);
        return *this;
    }

    DeformerSpec& UseExistingSchema(std::string schemaId) {
        schemaIdentifier_ = std::move(schemaId);
        useExistingSchema_ = true;
        return *this;
    }

    DeformerSpec& OperationVersion(int32_t version) {
        operationVersion_ = version > 0 ? version : 1;
        return *this;
    }

    DeformerSpec& MultiApply(bool enabled) {
        multiApply_ = enabled;
        return *this;
    }

    DeformerSpec& CanOnlyApplyTo(std::string primType) {
        if (!primType.empty()) {
            canOnlyApplyTo_.push_back(std::move(primType));
        }
        return *this;
    }

    DeformerSpec& CanOnlyApplyTo(std::vector<std::string> primTypes) {
        canOnlyApplyTo_ = std::move(primTypes);
        return *this;
    }

    /* --- Declarative Parameters (auto-wired to DynamicSchemaSpec + std430 packing) --- */

    DeformerSpec& Float(std::string paramName,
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
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_FLOAT_DRAG;
        p.keyable = true;
        p.defaultDouble = defaultVal;
        p.minValue = minVal;
        p.maxValue = maxVal;
        params_.push_back(std::move(p));
        return *this;
    }

    DeformerSpec& Int(std::string paramName,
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
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_INT_DRAG;
        p.keyable = true;
        p.defaultInt = defaultVal;
        if (minVal) p.minValue = static_cast<double>(*minVal);
        if (maxVal) p.maxValue = static_cast<double>(*maxVal);
        params_.push_back(std::move(p));
        return *this;
    }

    DeformerSpec& Bool(std::string paramName,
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
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_BOOL;
        p.keyable = true;
        p.defaultBool = defaultVal;
        params_.push_back(std::move(p));
        return *this;
    }

    DeformerSpec& Vec3(std::string paramName,
                       std::string label,
                       ::clay::ext::Vec3 defaultVal,
                       std::string tip = {},
                       std::string sec = {}) {
        return Vec3(std::move(paramName), std::move(label),
                    static_cast<double>(defaultVal.x),
                    static_cast<double>(defaultVal.y),
                    static_cast<double>(defaultVal.z),
                    std::move(tip), std::move(sec));
    }

    DeformerSpec& Vec3(std::string paramName,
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
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_VEC3;
        p.keyable = true;
        p.defaultVec3[0] = x;
        p.defaultVec3[1] = y;
        p.defaultVec3[2] = z;
        params_.push_back(std::move(p));
        return *this;
    }

    DeformerSpec& Color3(std::string paramName,
                         std::string label,
                         ::clay::ext::Vec3 defaultVal,
                         std::string tip = {},
                         std::string sec = {}) {
        return Color3(std::move(paramName), std::move(label),
                      static_cast<double>(defaultVal.x),
                      static_cast<double>(defaultVal.y),
                      static_cast<double>(defaultVal.z),
                      std::move(tip), std::move(sec));
    }

    DeformerSpec& Color3(std::string paramName,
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
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_COLOR3;
        p.valueRole = CLAY_VALUE_ROLE_COLOR;
        p.keyable = true;
        p.defaultVec3[0] = r;
        p.defaultVec3[1] = g;
        p.defaultVec3[2] = b;
        params_.push_back(std::move(p));
        return *this;
    }

    DeformerSpec& Enum(std::string paramName,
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
        p.displayOrder = static_cast<int32_t>(params_.size());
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
        params_.push_back(std::move(p));
        return *this;
    }

    DeformerSpec& String(std::string paramName,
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
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_TEXT;
        p.keyable = false;
        p.defaultString = std::move(defaultVal);
        params_.push_back(std::move(p));
        return *this;
    }

    DeformerSpec& WeightMap(std::string paramName,
                            std::string label = {},
                            std::string defaultPrimvarName = {},
                            std::string tip = {},
                            std::string sec = {}) {
        DynamicParamSpec p;
        p.name = paramName;
        p.paramType = CLAY_DYNAMIC_PARAM_WEIGHT_MAP;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_TEXT;
        p.keyable = false;
        p.defaultString = defaultPrimvarName;
        params_.push_back(std::move(p));
        if (!hasWeightMap_) {
            hasWeightMap_ = true;
            weightMapParamName_ = std::move(paramName);
            weightMapDefaultPrimvar_ = std::move(defaultPrimvarName);
        }
        return *this;
    }

    DeformerSpec& ColliderRef(std::string paramName,
                              std::string label = {},
                              std::string tip = {},
                              std::string sec = {}) {
        DynamicParamSpec p;
        p.name = paramName;
        p.paramType = CLAY_DYNAMIC_PARAM_COLLIDER_REF;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_OBJECT_REF;
        p.keyable = false;
        params_.push_back(std::move(p));
        colliderParamNames_.push_back(std::move(paramName));
        return *this;
    }

    DeformerSpec& TransformRef(std::string paramName,
                               std::string label = {},
                               std::string tip = {},
                               std::string sec = {}) {
        DynamicParamSpec p;
        p.name = std::move(paramName);
        p.paramType = CLAY_DYNAMIC_PARAM_TRANSFORM_REF;
        p.displayName = std::move(label);
        p.tooltip = std::move(tip);
        p.section = std::move(sec);
        p.displayOrder = static_cast<int32_t>(params_.size());
        p.widgetHint = CLAY_WIDGET_OBJECT_REF;
        p.keyable = false;
        params_.push_back(std::move(p));
        return *this;
    }

    /* --- Fluent Modifiers Applying to the Most Recently Declared Parameter --- */

    DeformerSpec& Tooltip(std::string tip) {
        if (!params_.empty()) params_.back().tooltip = std::move(tip);
        return *this;
    }

    DeformerSpec& Section(std::string sec) {
        if (!params_.empty()) params_.back().section = std::move(sec);
        return *this;
    }

    DeformerSpec& Format(std::string fmt) {
        if (!params_.empty()) params_.back().format = std::move(fmt);
        return *this;
    }

    DeformerSpec& DragSpeed(double speed) {
        if (!params_.empty()) params_.back().dragSpeed = speed;
        return *this;
    }

    DeformerSpec& Keyable(bool allowKey) {
        if (!params_.empty()) params_.back().keyable = allowKey;
        return *this;
    }

    DeformerSpec& ValueRole(ClayPropertyValueRole role) {
        if (!params_.empty()) params_.back().valueRole = role;
        return *this;
    }

    /* --- Execution Modes & Runtime Options --- */

    DeformerSpec& GpuShaderGlsl(std::string glslSource,
                                std::string entryPoint = "main") {
        hasGpu_ = true;
        gpuGlslSource_ = std::move(glslSource);
        gpuSpvPath_.clear();
        gpuSpirvWords_.clear();
        gpuEntryPoint_ = entryPoint.empty() ? std::string("main") : std::move(entryPoint);
        return *this;
    }

    DeformerSpec& GpuShaderSpv(std::string spvPath,
                               std::string entryPoint = "main") {
        hasGpu_ = true;
        gpuSpvPath_ = std::move(spvPath);
        gpuGlslSource_.clear();
        gpuSpirvWords_.clear();
        gpuEntryPoint_ = entryPoint.empty() ? std::string("main") : std::move(entryPoint);
        return *this;
    }

    DeformerSpec& GpuShaderSpirv(std::vector<uint32_t> spirvWords,
                                 std::string entryPoint = "main") {
        hasGpu_ = true;
        gpuSpirvWords_ = std::move(spirvWords);
        gpuGlslSource_.clear();
        gpuSpvPath_.clear();
        gpuEntryPoint_ = entryPoint.empty() ? std::string("main") : std::move(entryPoint);
        return *this;
    }

    DeformerSpec& CpuEval(std::function<bool(CpuDeformContext&)> fn) {
        hasCpu_ = static_cast<bool>(fn);
        cpuEval_ = std::move(fn);
        return *this;
    }

    DeformerSpec& Substeps(uint32_t count) {
        substeps_ = count > 1u ? count : 1u;
        if (substeps_ > 1u) {
            timeDependent_ = true;
        }
        return *this;
    }

    DeformerSpec& TimeDependent(bool enabled = true) {
        timeDependent_ = enabled;
        return *this;
    }

    DeformerSpec& WorkgroupSize(uint32_t x, uint32_t y = 1u, uint32_t z = 1u) {
        workgroupSizeX_ = x > 0u ? x : 64u;
        workgroupSizeY_ = y > 0u ? y : 1u;
        workgroupSizeZ_ = z > 0u ? z : 1u;
        return *this;
    }

    DeformerSpec& DispatchMode(ClayDeformerDispatchMode mode) {
        dispatchMode_ = mode;
        return *this;
    }

    DeformerSpec& DirtyDependencies(uint32_t extraFlags) {
        extraDirtyDependencies_ |= extraFlags;
        return *this;
    }

    DeformerSpec& ParameterBlockSize(uint32_t byteSize) {
        parameterBlockSizeOverride_ = byteSize;
        return *this;
    }

    DeformerSpec& PackParams(
        std::function<void(const DeformerParamReader&, std::vector<uint8_t>&)> fn) {
        packParams_ = std::move(fn);
        return *this;
    }

    DeformerSpec& OnApply(
        std::function<Result<void>(ClayCommandContext*, std::string_view, std::string_view)> fn) {
        onApply_ = std::move(fn);
        return *this;
    }

    DeformerSpec& OnChanged(std::function<void(std::string_view)> fn) {
        onChanged_ = std::move(fn);
        return *this;
    }

    DeformerSpec& GetStatus(
        std::function<SchemaStatusResult(std::string_view, std::string_view)> fn) {
        getStatus_ = std::move(fn);
        return *this;
    }

    DeformerSpec& OnResetState(
        std::function<void(std::string_view, std::string_view)> fn) {
        onResetState_ = std::move(fn);
        return *this;
    }

    DeformerSpec& OnTimelineStep(
        std::function<void(const ClayDeformerStepInfo&, std::span<uint8_t>)> fn) {
        onTimelineStep_ = std::move(fn);
        return *this;
    }

    DeformerSpec& BoundsCompiler(
        std::function<std::unique_ptr<BoundsEvaluator>(const BoundsCompileHelper&)> fn) {
        boundsCompiler_ = std::move(fn);
        return *this;
    }

    /**
     * Registers the dynamic USD schema (unless `.UseExistingSchema(...)` was set),
     * parameter/weight payload providers, GPU and/or CPU kernel manifests, and
     * operation builder, returning a movable RAII `DeformerHandle`.
     */
    DeformerHandle Register(const HostContext& host, std::string& outError) const {
        outError.clear();
        if (id_.empty()) {
            outError = "DeformerSpec requires a non-empty deformer id.";
            return {};
        }
        if (!hasGpu_ && !hasCpu_) {
            outError = "DeformerSpec '" + id_ +
                       "' requires at least one execution mode "
                       "(.GpuShaderGlsl, .GpuShaderSpv, .GpuShaderSpirv, or .CpuEval).";
            return {};
        }
        if (hasGpu_ && gpuGlslSource_.empty() && gpuSpvPath_.empty() && gpuSpirvWords_.empty()) {
            outError = "DeformerSpec '" + id_ + "' has an empty GPU shader source/path.";
            return {};
        }
        if (hasCpu_ && !cpuEval_) {
            outError = "DeformerSpec '" + id_ + "' has a null CpuEval callback.";
            return {};
        }

        const std::string resolvedDisplayName =
            displayName_.empty() ? id_ : displayName_;
        const std::string resolvedSchemaId =
            schemaIdentifier_.empty() ? detail::DeriveSchemaIdentifier(id_) : schemaIdentifier_;

        auto rt = std::make_shared<detail::DeformerSpecRuntime>();
        rt->id = id_;
        rt->displayName = resolvedDisplayName;
        rt->operationVersion = operationVersion_;
        rt->hasGpu = hasGpu_;
        rt->hasCpu = hasCpu_;
        rt->gpuGlslSource = gpuGlslSource_;
        rt->gpuSpvPath = gpuSpvPath_;
        rt->gpuSpirvWords = gpuSpirvWords_;
        rt->gpuEntryPoint = gpuEntryPoint_;
        rt->workgroupSizeX = workgroupSizeX_;
        rt->workgroupSizeY = workgroupSizeY_;
        rt->workgroupSizeZ = workgroupSizeZ_;
        rt->dispatchMode = dispatchMode_;
        rt->substeps = substeps_;
        rt->timeDependent = timeDependent_;
        rt->extraDirtyDependencies = extraDirtyDependencies_;
        rt->paramLayout = detail::BuildDeformerParamLayout(params_);
        rt->weightMapParamName = weightMapParamName_;
        rt->weightMapDefaultPrimvar = weightMapDefaultPrimvar_;
        rt->hasWeightMap = hasWeightMap_;
        rt->colliderParamNames = colliderParamNames_;
        rt->packParams = packParams_;
        rt->cpuEval = cpuEval_;
        rt->onResetState = onResetState_;
        rt->onTimelineStep = onTimelineStep_;
        rt->boundsCompiler = boundsCompiler_;

        size_t paramBlockByteSize = rt->paramLayout.totalByteSize;
        if (parameterBlockSizeOverride_ > 0u) {
            const size_t aligned = detail::AlignUpBytes(
                static_cast<size_t>(parameterBlockSizeOverride_), 16u);
            paramBlockByteSize = aligned > 16u ? aligned : 16u;
        } else if (rt->packParams) {
            try {
                std::vector<uint8_t> probed;
                DeformerParamReader defaultReader(ParamSnapshot{}, &rt->paramLayout);
                rt->packParams(defaultReader, probed);
                if (!probed.empty()) {
                    const size_t aligned = detail::AlignUpBytes(probed.size(), 16u);
                    paramBlockByteSize = aligned > 16u ? aligned : 16u;
                }
            } catch (...) {
            }
        }

        auto state = std::make_unique<DeformerHandle::State>();
        state->id = id_;
        state->schemaIdentifier = resolvedSchemaId;
        state->runtime = rt;

        /* 1. Register zero-restart dynamic USD schema (unless opting into an existing schema). */
        if (!useExistingSchema_) {
            DynamicSchemaSpec schemaSpec(
                resolvedSchemaId, id_, resolvedDisplayName, CLAY_SCHEMA_CONSUMER_DEFORMER);
            schemaSpec.Category(category_.empty() ? std::string("Deformer") : category_);
            schemaSpec.MultiApply(multiApply_);
            if (!propertyNamespace_.empty()) {
                schemaSpec.PropertyNamespace(propertyNamespace_);
            }
            if (canOnlyApplyTo_.empty()) {
                schemaSpec.CanOnlyApplyTo("Mesh");
            } else {
                schemaSpec.CanOnlyApplyTo(canOnlyApplyTo_);
            }
            for (const DynamicParamSpec& p : params_) {
                schemaSpec.Param(p);
            }
            if (onApply_) schemaSpec.OnApply(onApply_);
            if (onChanged_) schemaSpec.OnChanged(onChanged_);
            if (getStatus_) schemaSpec.GetStatus(getStatus_);

            auto schemaRes = schemaSpec.Register(host);
            if (!schemaRes) {
                outError = schemaRes.Message().empty()
                               ? "Failed to register dynamic USD schema for deformer."
                               : schemaRes.Message();
                return {};
            }
            state->dynamicSchema = std::move(*schemaRes);
        }

        /* 2. Register automatic parameter-block (and default-weight fallback) payload providers. */
        {
            PayloadProviderSpec paramProvider;
            paramProvider.operationId = id_;
            paramProvider.operationVersion = operationVersion_;
            paramProvider.stream = CLAY_DEFORM_STREAM_PARAMETER_BLOCK;
            paramProvider.name = "params";
            paramProvider.buildPayload = [](const ClayDeformerPayloadQuery& q,
                                            std::vector<uint8_t>& outBytes,
                                            std::string&) -> bool {
                const uint64_t targetBytes =
                    q.slot_byte_size > q.node_parameter_size
                        ? q.slot_byte_size
                        : q.node_parameter_size;
                outBytes.assign(static_cast<size_t>(targetBytes > 0u ? targetBytes : 16u), 0u);
                if (q.node_parameter_data && q.node_parameter_size > 0u) {
                    const size_t copyBytes =
                        outBytes.size() < static_cast<size_t>(q.node_parameter_size)
                            ? outBytes.size()
                            : static_cast<size_t>(q.node_parameter_size);
                    std::memcpy(outBytes.data(), q.node_parameter_data, copyBytes);
                }
                return true;
            };
            if (!state->deformerRegistry.RegisterPayloadProvider(
                    host, std::move(paramProvider), outError)) {
                return {};
            }
        }

        if (rt->hasWeightMap) {
            PayloadProviderSpec defaultWeightProvider;
            defaultWeightProvider.operationId = id_;
            defaultWeightProvider.operationVersion = operationVersion_;
            defaultWeightProvider.stream = CLAY_DEFORM_STREAM_PRIMVAR_BUFFER;
            defaultWeightProvider.name = detail::kDefaultWeightFallbackStream;
            defaultWeightProvider.buildPayload = [](const ClayDeformerPayloadQuery& q,
                                                    std::vector<uint8_t>& outBytes,
                                                    std::string&) -> bool {
                const uint64_t vertCount =
                    q.slot_element_count > 0u
                        ? q.slot_element_count
                        : (q.vertex_count > 0u ? q.vertex_count : 1u);
                const size_t byteSize = static_cast<size_t>(vertCount * sizeof(float));
                const size_t allocBytes =
                    byteSize > static_cast<size_t>(q.slot_byte_size)
                        ? byteSize
                        : static_cast<size_t>(q.slot_byte_size);
                outBytes.assign(allocBytes, 0u);
                auto* dst = reinterpret_cast<float*>(outBytes.data());
                const size_t floatCount = allocBytes / sizeof(float);
                for (size_t i = 0u; i < floatCount; ++i) {
                    dst[i] = 1.0f;
                }
                return true;
            };
            if (!state->deformerRegistry.RegisterPayloadProvider(
                    host, std::move(defaultWeightProvider), outError)) {
                return {};
            }
        }

        /* 3. Register GPU and/or CPU kernel manifests with canonical resource layouts. */
        std::vector<StreamRef> manifestInputs;
        std::vector<StreamRef> manifestOutputs;
        std::vector<KernelBinding> manifestBindings;
        std::vector<PrimvarRequirement> manifestPrimvars;
        detail::PopulateStandardDeformerStreams(
            rt->hasWeightMap,
            rt->weightMapDefaultPrimvar,
            manifestInputs,
            manifestOutputs,
            manifestBindings,
            manifestPrimvars);

        std::vector<ResourceLayout> manifestLayouts = {
            {CLAY_DEFORM_STREAM_TOPOLOGY,
             "topology",
             CLAY_DEFORM_CARDINALITY_FACE_VARYING_COUNT,
             0u,
             static_cast<uint32_t>(sizeof(uint32_t)),
             true,
             false,
             false,
             CLAY_DEFORM_REFRESH_STATIC,
             CLAY_DEFORM_SHARE_LOCAL},
            {CLAY_DEFORM_STREAM_PARAMETER_BLOCK,
             "params",
             CLAY_DEFORM_CARDINALITY_FIXED_COUNT,
             1u,
             static_cast<uint32_t>(paramBlockByteSize),
             true,
             false,
             false,
             CLAY_DEFORM_REFRESH_DYNAMIC,
             CLAY_DEFORM_SHARE_LOCAL},
        };
        if (rt->hasWeightMap) {
            manifestLayouts.push_back(
                {CLAY_DEFORM_STREAM_PRIMVAR_BUFFER,
                 detail::kDefaultWeightFallbackStream,
                 CLAY_DEFORM_CARDINALITY_VERTEX_COUNT,
                 0u,
                 static_cast<uint32_t>(sizeof(float)),
                 true,
                 false,
                 false,
                 CLAY_DEFORM_REFRESH_STATIC,
                 CLAY_DEFORM_SHARE_LOCAL});
        }

        if (rt->hasGpu) {
            KernelManifestSpec gpuManifest;
            gpuManifest.operationId = id_;
            gpuManifest.operationVersion = operationVersion_;
            gpuManifest.displayName = resolvedDisplayName;
            gpuManifest.allowMissingShaderPath =
                !rt->gpuGlslSource.empty() || !rt->gpuSpirvWords.empty();
            gpuManifest.kernel.adapter = CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE;
            gpuManifest.kernel.shaderSpvPath = rt->gpuSpvPath;
            gpuManifest.kernel.inlineGlslSource = rt->gpuGlslSource;
            gpuManifest.kernel.inlineSpirvWords = rt->gpuSpirvWords;
            gpuManifest.kernel.entryPoint = rt->gpuEntryPoint;
            gpuManifest.kernel.workgroupSizeX = rt->workgroupSizeX;
            gpuManifest.kernel.workgroupSizeY = rt->workgroupSizeY;
            gpuManifest.kernel.workgroupSizeZ = rt->workgroupSizeZ;
            gpuManifest.kernel.dispatchMode = rt->dispatchMode;
            gpuManifest.kernel.prependCountsToPushConstants = true;
            gpuManifest.kernel.runPerSubstep = true;
            gpuManifest.kernel.bindings = manifestBindings;
            gpuManifest.inputs = manifestInputs;
            gpuManifest.outputs = manifestOutputs;
            gpuManifest.requiredPrimvars = manifestPrimvars;
            gpuManifest.resourceLayouts = manifestLayouts;
            if (!state->deformerRegistry.RegisterKernel(host, gpuManifest, outError)) {
                return {};
            }
        }

        if (rt->hasCpu) {
            KernelManifestSpec cpuManifest;
            cpuManifest.operationId = id_;
            cpuManifest.operationVersion = operationVersion_;
            cpuManifest.displayName = resolvedDisplayName;
            cpuManifest.allowMissingShaderPath = true;
            cpuManifest.kernel.adapter = CLAY_DEFORM_ADAPTER_CPU_REFERENCE;
            cpuManifest.kernel.entryPoint = "main";
            cpuManifest.kernel.workgroupSizeX = rt->workgroupSizeX;
            cpuManifest.kernel.workgroupSizeY = rt->workgroupSizeY;
            cpuManifest.kernel.workgroupSizeZ = rt->workgroupSizeZ;
            cpuManifest.kernel.dispatchMode = rt->dispatchMode;
            cpuManifest.kernel.prependCountsToPushConstants = true;
            cpuManifest.kernel.runPerSubstep = true;
            cpuManifest.kernel.bindings = manifestBindings;
            cpuManifest.inputs = manifestInputs;
            cpuManifest.outputs = manifestOutputs;
            cpuManifest.requiredPrimvars = manifestPrimvars;
            cpuManifest.resourceLayouts = manifestLayouts;
            if (!state->deformerRegistry.RegisterKernel(host, cpuManifest, outError)) {
                return {};
            }
        }

        /* 4. Register operation builder auto-packing parameters, weights, colliders & kernels. */
        const bool opOk = state->deformerRegistry.RegisterOperationBuilder(
            host,
            id_,
            [rt](const ParamSnapshot& params,
                 const ClayDeformerBuildContext&,
                 OperationSpec& op,
                 std::string&) -> bool {
                DeformerParamReader reader(params, &rt->paramLayout);

                std::string weightPrimvar;
                if (rt->hasWeightMap) {
                    weightPrimvar =
                        reader.String(rt->weightMapParamName, rt->weightMapDefaultPrimvar);
                }

                std::vector<KernelBinding> bindings;
                detail::PopulateStandardDeformerStreams(
                    rt->hasWeightMap,
                    weightPrimvar,
                    op.inputs,
                    op.outputs,
                    bindings,
                    op.requiredPrimvars);

                op.operationId = rt->id;
                op.operationVersion = rt->operationVersion;
                op.displayName = rt->displayName;
                op.sourceType = CLAY_DEFORM_SOURCE_SCHEMA_DEFORMER;
                op.runtimePacketKind = CLAY_DEFORM_PACKET_CUSTOM;
                op.sourceSuffix = "inputs";
                op.sourceDisplayName = rt->displayName + " Inputs";
                op.nodeSuffix = "deformer";

                if (rt->packParams) {
                    op.parameterData.clear();
                    rt->packParams(reader, op.parameterData);
                } else {
                    detail::AutoPackDeformerParams(rt->paramLayout, reader, op.parameterData);
                }

                for (const std::string& colParam : rt->colliderParamNames) {
                    const auto targets = reader.RelationshipTargets(colParam);
                    for (size_t i = 0u; i < targets.size(); ++i) {
                        if (targets[i].empty()) {
                            continue;
                        }
                        ColliderInputSpec col;
                        col.colliderPrimPath = targets[i];
                        col.streamPrefix = colParam + std::to_string(i);
                        col.flags = CLAY_DEFORM_COLLIDER_POSITIONS |
                                    CLAY_DEFORM_COLLIDER_NORMALS |
                                    CLAY_DEFORM_COLLIDER_TOPOLOGY;
                        col.space = CLAY_DEFORM_SPACE_WORLD;
                        op.colliderInputs.push_back(std::move(col));
                    }
                }

                op.dirtyDependencies =
                    CLAY_DEFORM_DIRTY_REST_POSITIONS |
                    CLAY_DEFORM_DIRTY_NODE_PARAMETERS |
                    rt->extraDirtyDependencies;
                if (rt->hasWeightMap) {
                    op.dirtyDependencies |= CLAY_DEFORM_DIRTY_WEIGHTS;
                }
                if (rt->timeDependent || rt->substeps > 1u) {
                    op.dirtyDependencies |= CLAY_DEFORM_DIRTY_TIME;
                }
                if (!rt->colliderParamNames.empty()) {
                    op.dirtyDependencies |= CLAY_DEFORM_DIRTY_COLLIDERS;
                }

                if (rt->hasGpu) {
                    KernelSpec gpuKernel;
                    gpuKernel.adapter = CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE;
                    gpuKernel.shaderSpvPath = rt->gpuSpvPath;
                    gpuKernel.inlineGlslSource = rt->gpuGlslSource;
                    gpuKernel.inlineSpirvWords = rt->gpuSpirvWords;
                    gpuKernel.entryPoint = rt->gpuEntryPoint;
                    gpuKernel.workgroupSizeX = rt->workgroupSizeX;
                    gpuKernel.workgroupSizeY = rt->workgroupSizeY;
                    gpuKernel.workgroupSizeZ = rt->workgroupSizeZ;
                    gpuKernel.dispatchMode = rt->dispatchMode;
                    gpuKernel.prependCountsToPushConstants = true;
                    gpuKernel.runPerSubstep = true;
                    gpuKernel.bindings = bindings;
                    op.kernels.push_back(std::move(gpuKernel));
                }

                if (rt->hasCpu) {
                    KernelSpec cpuKernel;
                    cpuKernel.adapter = CLAY_DEFORM_ADAPTER_CPU_REFERENCE;
                    cpuKernel.entryPoint = "main";
                    cpuKernel.workgroupSizeX = rt->workgroupSizeX;
                    cpuKernel.workgroupSizeY = rt->workgroupSizeY;
                    cpuKernel.workgroupSizeZ = rt->workgroupSizeZ;
                    cpuKernel.dispatchMode = rt->dispatchMode;
                    cpuKernel.prependCountsToPushConstants = true;
                    cpuKernel.runPerSubstep = true;
                    cpuKernel.bindings = bindings;
                    cpuKernel.cpuEval = [rt](ClayDeformerCpuEvalView& rawView,
                                             std::string& evalErr) -> bool {
                        const std::span<const uint8_t> paramBytes =
                            (rawView.parameter_bytes && rawView.parameter_byte_size > 0u)
                                ? std::span<const uint8_t>(
                                      rawView.parameter_bytes,
                                      static_cast<size_t>(rawView.parameter_byte_size))
                                : std::span<const uint8_t>{};
                        DeformerParamsView paramsView(paramBytes, &rt->paramLayout);
                        CpuDeformContext ctx(rawView, paramsView, &evalErr);
                        return rt->cpuEval(ctx);
                    };
                    op.kernels.push_back(std::move(cpuKernel));
                }

                if (rt->substeps > 1u || rt->onResetState || rt->onTimelineStep) {
                    StatefulDeformerHooks hooks;
                    hooks.substepCount = rt->substeps;
                    hooks.onResetState = rt->onResetState;
                    hooks.onTimelineStep = rt->onTimelineStep;
                    op.statefulHooks = std::move(hooks);
                }

                if (rt->boundsCompiler) {
                    op.boundsCompiler = rt->boundsCompiler;
                }

                return true;
            },
            outError);

        if (!opOk) {
            return {};
        }

        state->valid = true;
        return DeformerHandle(std::move(state));
    }

private:
    std::string id_;
    std::string displayName_;
    std::string category_ = "Deformer";
    std::string propertyNamespace_;
    std::string schemaIdentifier_;
    bool useExistingSchema_ = false;
    int32_t operationVersion_ = 1;
    bool multiApply_ = true;
    std::vector<std::string> canOnlyApplyTo_;
    std::vector<DynamicParamSpec> params_;
    bool hasWeightMap_ = false;
    std::string weightMapParamName_;
    std::string weightMapDefaultPrimvar_;
    std::vector<std::string> colliderParamNames_;

    bool hasGpu_ = false;
    bool hasCpu_ = false;
    std::string gpuGlslSource_;
    std::string gpuSpvPath_;
    std::vector<uint32_t> gpuSpirvWords_;
    std::string gpuEntryPoint_ = "main";
    uint32_t workgroupSizeX_ = 64u;
    uint32_t workgroupSizeY_ = 1u;
    uint32_t workgroupSizeZ_ = 1u;
    ClayDeformerDispatchMode dispatchMode_ = CLAY_DEFORM_DISPATCH_VERTEX_AND_CORNER;
    uint32_t substeps_ = 1u;
    bool timeDependent_ = false;
    uint32_t extraDirtyDependencies_ = 0u;
    uint32_t parameterBlockSizeOverride_ = 0u;

    std::function<void(const DeformerParamReader&, std::vector<uint8_t>&)> packParams_;
    std::function<bool(CpuDeformContext&)> cpuEval_;
    std::function<Result<void>(ClayCommandContext*, std::string_view, std::string_view)> onApply_;
    std::function<void(std::string_view)> onChanged_;
    std::function<SchemaStatusResult(std::string_view, std::string_view)> getStatus_;
    std::function<void(std::string_view, std::string_view)> onResetState_;
    std::function<void(const ClayDeformerStepInfo&, std::span<uint8_t>)> onTimelineStep_;
    std::function<std::unique_ptr<BoundsEvaluator>(const BoundsCompileHelper&)> boundsCompiler_;
};

} // namespace clay::ext
