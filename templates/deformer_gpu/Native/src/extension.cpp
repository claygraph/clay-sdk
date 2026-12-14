#include <clay_ext/deformer.hpp>
#include <clay_ext/extension.hpp>
#include <clay_ext/schema.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr const char* kSchemaId = "AcmeWaveAPI";
constexpr const char* kConsumerTypeId = "acme.deform.wave";
constexpr const char* kOperationId = "acme.wave";

struct WaveParamsBlock {
    float amplitude = 0.25f;
    float frequency = 2.0f;
};

clay::ext::KernelSpec BuildWaveKernel(const std::string& spvPath) {
    clay::ext::KernelSpec k;
    k.adapter = CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE;
    k.shaderSpvPath = spvPath;
    k.entryPoint = "main";
    k.workgroupSizeX = 64;
    k.dispatchCardinality = CLAY_DEFORM_DISPATCH_VERTEX_AND_FACE_VARYING_COUNT;
    k.bindings = {
        {CLAY_DEFORM_STREAM_INPUT_POINTS, "inputPoints", 0, CLAY_DEFORM_ACCESS_READ},
        {CLAY_DEFORM_STREAM_REST_POINTS, "restPoints", 1, CLAY_DEFORM_ACCESS_READ},
        {CLAY_DEFORM_STREAM_TOPOLOGY, "topology", 2, CLAY_DEFORM_ACCESS_READ},
        {CLAY_DEFORM_STREAM_INPUT_NORMALS, "inputNormals", 3, CLAY_DEFORM_ACCESS_READ},
        {CLAY_DEFORM_STREAM_INPUT_TANGENT_FRAMES, "inputTangentFrames", 4, CLAY_DEFORM_ACCESS_READ},
        {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "waveParameters", 5, CLAY_DEFORM_ACCESS_READ},
        {CLAY_DEFORM_STREAM_EVALUATED_POINTS, "points", 6, CLAY_DEFORM_ACCESS_WRITE},
        {CLAY_DEFORM_STREAM_EVALUATED_NORMALS, "normals", 7, CLAY_DEFORM_ACCESS_WRITE},
        {CLAY_DEFORM_STREAM_EVALUATED_TANGENT_FRAMES, "tangentFrames", 8, CLAY_DEFORM_ACCESS_WRITE},
    };
    return k;
}

class WaveBoundsEvaluator final : public clay::ext::BoundsEvaluator {
public:
    explicit WaveBoundsEvaluator(uint64_t paramIdx) : paramIdx_(paramIdx) {}

    bool Evaluate(const ClayBBox3& input,
                  std::span<const ClayDeformerPayloadSlice> payloads,
                  ClayBBox3& outBounds,
                  uint64_t& outWorkItems) const override {
        WaveParamsBlock params{};
        if (!ReadPayloadValue(payloads, paramIdx_, 0, params) ||
            !std::isfinite(params.amplitude)) {
            return false;
        }
        const float pad = std::abs(params.amplitude);
        outBounds = input;
        outBounds.min.y -= pad;
        outBounds.max.y += pad;
        outWorkItems = 1;
        return true;
    }

private:
    uint64_t paramIdx_ = UINT64_MAX;
};

class WaveDeformerExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        std::string spvPath;
        if (!host.ResolvePackagePath("Shaders/compiled/wave.comp.spv", spvPath)) {
            error = "Missing compiled wave.comp.spv shader.";
            return false;
        }
        spvPath_ = std::move(spvPath);

        clay::ext::KernelManifestSpec manifest;
        manifest.operationId = kOperationId;
        manifest.operationVersion = 1;
        manifest.displayName = "Wave";
        manifest.kernel = BuildWaveKernel(spvPath_);
        manifest.inputs = {
            {CLAY_DEFORM_STREAM_INPUT_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputPoints"},
            {CLAY_DEFORM_STREAM_REST_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "restPoints"},
            {CLAY_DEFORM_STREAM_TOPOLOGY, CLAY_DEFORM_SPACE_MESH_LOCAL, "topology"},
            {CLAY_DEFORM_STREAM_INPUT_NORMALS, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputNormals"},
            {CLAY_DEFORM_STREAM_INPUT_TANGENT_FRAMES, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputTangentFrames"},
            {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, CLAY_DEFORM_SPACE_UNKNOWN, "waveParameters"},
        };
        manifest.outputs = {
            {CLAY_DEFORM_STREAM_EVALUATED_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "points"},
            {CLAY_DEFORM_STREAM_EVALUATED_NORMALS, CLAY_DEFORM_SPACE_MESH_LOCAL, "normals"},
            {CLAY_DEFORM_STREAM_EVALUATED_TANGENT_FRAMES, CLAY_DEFORM_SPACE_MESH_LOCAL, "tangentFrames"},
        };
        manifest.resourceLayouts = {
            {CLAY_DEFORM_STREAM_TOPOLOGY, "topology", CLAY_DEFORM_CARDINALITY_FACE_VARYING_COUNT, 0, sizeof(uint32_t)},
            {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "waveParameters", CLAY_DEFORM_CARDINALITY_FIXED_COUNT, 1,
             sizeof(float) * 4, CLAY_DEFORM_REFRESH_DYNAMIC, true},
        };
        if (!deformers_.RegisterKernel(host, manifest, error))
            return false;

        if (!deformers_.RegisterPayloadProvider(
                host, kOperationId, 1, CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "waveParameters",
                [](const ClayDeformerPayloadQuery& q, std::vector<uint8_t>& out, std::string&) {
                    out.assign(static_cast<size_t>(q.slot_byte_size), 0);
                    const size_t copyBytes = std::min(out.size(), static_cast<size_t>(q.node_parameter_size));
                    if (copyBytes > 0 && q.node_parameter_data)
                        std::memcpy(out.data(), q.node_parameter_data, copyBytes);
                    return true;
                },
                error)) {
            return false;
        }

        clay::ext::SchemaPropertySpec ampProp;
        ampProp.schemaIdentifier = kSchemaId;
        ampProp.propertyId = "acme:wave:__INSTANCE_NAME__:amplitude";
        ampProp.minValue = -10.0;
        ampProp.maxValue = 10.0;
        ampProp.keyable = true;
        if (!schemas_.RegisterProperty(host, ampProp, error))
            return false;

        clay::ext::SchemaPropertySpec freqProp;
        freqProp.schemaIdentifier = kSchemaId;
        freqProp.propertyId = "acme:wave:__INSTANCE_NAME__:frequency";
        freqProp.displayOrder = 1;
        freqProp.minValue = 0.0;
        freqProp.maxValue = 50.0;
        freqProp.keyable = true;
        if (!schemas_.RegisterProperty(host, freqProp, error))
            return false;

        clay::ext::SchemaConsumerSpec consumer;
        consumer.schemaIdentifier = kSchemaId;
        consumer.typeId = kConsumerTypeId;
        consumer.displayName = "Wave";
        consumer.category = "Deformer";
        consumer.enabledProperty = "acme:wave:__INSTANCE_NAME__:enabled";
        consumer.kind = CLAY_SCHEMA_CONSUMER_DEFORMER;
        if (!schemas_.RegisterConsumer(host, std::move(consumer), error))
            return false;

        if (!deformers_.RegisterOperationBuilder(
                host, kConsumerTypeId,
                [this](const clay::ext::ParamSnapshot& params,
                       clay::ext::OperationSpec& op,
                       std::string& err) {
                    if (!params.IsComplete()) {
                        err = "Wave schema parameters unavailable.";
                        return false;
                    }
                    WaveParamsBlock block;
                    block.amplitude = static_cast<float>(params.FindNumber("amplitude").value_or(0.25));
                    block.frequency = static_cast<float>(params.FindNumber("frequency").value_or(2.0));
                    op.operationId = kOperationId;
                    op.operationVersion = 1;
                    op.displayName = "Wave";
                    op.sourceSuffix = "waveInputs";
                    op.sourceDisplayName = "Wave Inputs";
                    op.nodeSuffix = "acmeWave";
                    op.inputs = {
                        {CLAY_DEFORM_STREAM_INPUT_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputPoints"},
                        {CLAY_DEFORM_STREAM_REST_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "restPoints"},
                        {CLAY_DEFORM_STREAM_TOPOLOGY, CLAY_DEFORM_SPACE_MESH_LOCAL, "topology"},
                        {CLAY_DEFORM_STREAM_INPUT_NORMALS, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputNormals"},
                        {CLAY_DEFORM_STREAM_INPUT_TANGENT_FRAMES, CLAY_DEFORM_SPACE_MESH_LOCAL, "inputTangentFrames"},
                        {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, CLAY_DEFORM_SPACE_UNKNOWN, "waveParameters"},
                    };
                    op.outputs = {
                        {CLAY_DEFORM_STREAM_EVALUATED_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, "points"},
                        {CLAY_DEFORM_STREAM_EVALUATED_NORMALS, CLAY_DEFORM_SPACE_MESH_LOCAL, "normals"},
                        {CLAY_DEFORM_STREAM_EVALUATED_TANGENT_FRAMES, CLAY_DEFORM_SPACE_MESH_LOCAL, "tangentFrames"},
                    };
                    op.kernels = {BuildWaveKernel(spvPath_)};
                    op.parameterData.resize(sizeof(block));
                    std::memcpy(op.parameterData.data(), &block, sizeof(block));
                    op.dirtyDependencies =
                        CLAY_DEFORM_DIRTY_REST_POSITIONS | CLAY_DEFORM_DIRTY_NODE_PARAMETERS;
                    op.boundsCompiler = [](const clay::ext::BoundsCompileHelper& helper) {
                        return std::make_unique<WaveBoundsEvaluator>(
                            helper.FindPayloadIndex(CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "waveParameters"));
                    };
                    return true;
                },
                error)) {
            return false;
        }
        return true;
    }

    void Shutdown() override {
        deformers_.Clear();
        schemas_.Clear();
    }

private:
    std::string spvPath_;
    clay::ext::DeformerRegistryHandle deformers_;
    clay::ext::SchemaRegistryHandle schemas_;
};

} // namespace

CLAY_REGISTER_EXTENSION(WaveDeformerExtension)
