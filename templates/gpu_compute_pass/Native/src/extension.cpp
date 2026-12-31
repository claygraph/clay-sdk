/**
 * @file extension.cpp
 * @brief Acme GPU Compute Pass — canonical Host ABI 1.0 template exercising:
 *   - `clay.gpu_compute`: runtime Vulkan 1.3 GLSL compute compilation, SSBO
 *     allocation/upload, `GpuBatch` recording & fence-synced readback, with
 *     graceful CPU fallback when running headless without Vulkan.
 *   - `clay.deformer`: registers a compiled Vulkan 1.3 compute kernel
 *     (`Shaders/compiled/pass.comp.spv`) and stateful operation builder via
 *     `DeformerRegistry`.
 *   - `clay.commands`: exposes `acme.gpu-compute-pass.run` using
 *     `clay::ext::Json` + `clay::ext::schema`, plus hot-reload state preservation.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kOpId    = "acme.gpu-compute-pass.deform";
constexpr const char* kTypeId  = "acme.gpu-compute-pass.type";
constexpr const char* kRunCmd  = "acme.gpu-compute-pass.run";

constexpr const char* kScaleKernelGlsl = R"GLSL(
#version 460
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

layout(std430, set = 0, binding = 0) readonly buffer InValues {
    float inVals[];
};
layout(std430, set = 0, binding = 1) writeonly buffer OutValues {
    float outVals[];
};

layout(push_constant) uniform ScalePush {
    uint count;
    float gain;
    float bias;
    float pad0;
} pc;

void main() {
    const uint idx = gl_GlobalInvocationID.x;
    if (idx < pc.count) {
        outVals[idx] = inVals[idx] * pc.gain + pc.bias;
    }
}
)GLSL";

struct ScalePushConstants {
    uint32_t count = 0u;
    float gain = 2.0f;
    float bias = 0.5f;
    float pad0 = 0.0f;
};
static_assert(sizeof(ScalePushConstants) == 16u);

struct alignas(16) PassParams {
    float scale = 1.0f;
    float biasY = 0.0f;
    float phase = 0.0f;
    float reserved = 0.0f;
};
static_assert(sizeof(PassParams) == 16u);

struct HotState {
    uint32_t magic = 0x47435031u; // 'GCP1'
    uint32_t version = 1u;
    float lastGain = 2.0f;
    float lastBias = 0.5f;
    uint32_t runCount = 0u;
};

class AcmeGpuComputePassExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        gpu_ = GpuCompute(host);
        if (!host.ResolvePackagePath("Shaders/compiled/pass.comp.spv", shaderSpvPath_)) {
            error = "Failed to resolve Shaders/compiled/pass.comp.spv from extension package.";
            return false;
        }

        // 1. Register compiled Vulkan 1.3 deformer compute kernel via clay.deformer.
        KernelManifestSpec manifest;
        manifest.operationId = kOpId;
        manifest.operationVersion = 1;
        manifest.displayName = "Acme GPU Compute Pass";
        manifest.inputs = {
            {CLAY_DEFORM_STREAM_INPUT_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, {}},
            {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, CLAY_DEFORM_SPACE_MESH_LOCAL, "pass_params"}
        };
        manifest.outputs = {
            {CLAY_DEFORM_STREAM_EVALUATED_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, {}}
        };
        manifest.kernel.adapter = CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE;
        manifest.kernel.shaderSpvPath = shaderSpvPath_;
        manifest.kernel.entryPoint = "main";
        manifest.kernel.workgroupSizeX = 64u;
        manifest.kernel.dispatchMode = CLAY_DEFORM_DISPATCH_VERTEX_COUNT;
        manifest.kernel.prependCountsToPushConstants = true;
        manifest.kernel.pushConstantSize = 8u; // float timeCode, float dtSeconds
        manifest.kernel.bindings = {
            {CLAY_DEFORM_STREAM_INPUT_POINTS, {}, 0u, CLAY_DEFORM_ACCESS_READ, "inputPoints"},
            {CLAY_DEFORM_STREAM_EVALUATED_POINTS, {}, 1u, CLAY_DEFORM_ACCESS_WRITE, "outputPoints"},
            {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "pass_params", 2u, CLAY_DEFORM_ACCESS_READ, "passParams"}
        };
        if (!deformers_.RegisterKernel(host, manifest, error)) {
            return false;
        }

        if (!deformers_.RegisterOperationBuilder(
                host,
                kTypeId,
                [this](const ParamSnapshot& params,
                       const ClayDeformerBuildContext&,
                       OperationSpec& outOp,
                       std::string&) -> bool {
                    PassParams pp{};
                    pp.scale = static_cast<float>(params.FindNumber("scale").value_or(1.0));
                    pp.biasY = static_cast<float>(params.FindNumber("biasY").value_or(0.0));
                    pp.phase = static_cast<float>(params.FindNumber("phase").value_or(0.0));

                    outOp.operationId = kOpId;
                    outOp.operationVersion = 1;
                    outOp.displayName = "Acme GPU Pass";
                    outOp.sourceType = CLAY_DEFORM_SOURCE_SCHEMA_DEFORMER;
                    outOp.runtimePacketKind = CLAY_DEFORM_PACKET_CUSTOM;
                    outOp.sourceSuffix = "acmeGpuPass";
                    outOp.sourceDisplayName = "Acme GPU Pass";
                    outOp.nodeSuffix = "gpuPass";
                    outOp.inputs = {
                        {CLAY_DEFORM_STREAM_INPUT_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, {}},
                        {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, CLAY_DEFORM_SPACE_MESH_LOCAL, "pass_params"}
                    };
                    outOp.outputs = {
                        {CLAY_DEFORM_STREAM_EVALUATED_POINTS, CLAY_DEFORM_SPACE_MESH_LOCAL, {}}
                    };
                    outOp.parameterData.resize(sizeof(PassParams));
                    std::memcpy(outOp.parameterData.data(), &pp, sizeof(PassParams));

                    KernelSpec k;
                    k.adapter = CLAY_DEFORM_ADAPTER_VULKAN_COMPUTE;
                    k.shaderSpvPath = shaderSpvPath_;
                    k.entryPoint = "main";
                    k.workgroupSizeX = 64u;
                    k.dispatchMode = CLAY_DEFORM_DISPATCH_VERTEX_COUNT;
                    k.prependCountsToPushConstants = true;
                    k.pushConstantSize = 8u;
                    k.pushConstantData.assign(8u, 0u);
                    k.bindings = {
                        {CLAY_DEFORM_STREAM_INPUT_POINTS, {}, 0u, CLAY_DEFORM_ACCESS_READ, "inputPoints"},
                        {CLAY_DEFORM_STREAM_EVALUATED_POINTS, {}, 1u, CLAY_DEFORM_ACCESS_WRITE, "outputPoints"},
                        {CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "pass_params", 2u, CLAY_DEFORM_ACCESS_READ, "passParams"}
                    };
                    outOp.kernels.push_back(std::move(k));

                    StatefulDeformerHooks hooks;
                    hooks.substepCount = 1u;
                    hooks.onTimelineStep = [](const ClayDeformerStepInfo& step,
                                              std::span<uint8_t> pushBytes) {
                        if (pushBytes.size() >= 8u) {
                            const float vals[2] = {
                                static_cast<float>(step.time_code),
                                static_cast<float>(step.substep_dt_seconds)
                            };
                            std::memcpy(pushBytes.data(), vals, sizeof(vals));
                        }
                    };
                    outOp.statefulHooks = std::move(hooks);
                    return true;
                },
                error)) {
            return false;
        }

        // 2. Pre-compile runtime GLSL compute pipeline when a Vulkan device is available.
        InitComputePipelineIfAvailable();

        // 3. Register interactive compute verification command.
        if (!RegisterRunCommand(host, error)) {
            return false;
        }

        host.LogInfo("Acme GPU Compute Pass ready (clay.gpu_compute + clay.deformer).");
        return true;
    }

    void Shutdown() override {
        commands_.Clear();
        deformers_.Clear();
        scalePipeline_.Reset();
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
    void InitComputePipelineIfAvailable() {
        if (!gpu_) {
            return;
        }
        ClayGpuDeviceInfo info{};
        if (!gpu_.GetDeviceInfo(info)) {
            return;
        }
        std::string compErr;
        scalePipeline_ = gpu_.CompileGlslCompute(kScaleKernelGlsl, compErr);
    }

    bool RegisterRunCommand(const HostContext& host, std::string& error) {
        CommandSpec spec;
        spec.id = kRunCmd;
        spec.displayName = "Run Acme GPU Compute Pass";
        spec.description = "Dispatches a Vulkan 1.3 compute SSBO transform and returns the readback sum.";
        spec.category = "Compute";
        spec.mutationKind = CLAY_COMMAND_QUERY;
        spec.isQuery = true;
        spec.inputSchemaJson = schema::Object({
            {"count", schema::Int(1, 65536, "Number of float elements to process.")},
            {"gain", schema::Number(-100.0, 100.0, "Linear gain multiplier.")},
            {"bias", schema::Number(-100.0, 100.0, "Additive bias.")}
        }, {}).Dump();
        spec.resultSchemaJson = schema::Object({
            {"executedOnGpu", schema::Bool()},
            {"count", schema::Int(1, 65536)},
            {"sum", schema::Number()},
            {"runCount", schema::Int(0)}
        }, {"executedOnGpu", "count", "sum", "runCount"}).Dump();
        spec.sampleInputJson = Json::Object({
            {"count", 256},
            {"gain", 2.0},
            {"bias", 0.5}
        }).Dump();
        spec.sampleResultJson = Json::Object({
            {"executedOnGpu", true},
            {"count", 256},
            {"sum", 65408.0},
            {"runCount", 1}
        }).Dump();

        spec.execute = [this](ClayCommandContext*, std::string_view argsJson) -> CommandOutcome {
            Json args;
            std::string parseErr;
            if (!argsJson.empty() && !Json::Parse(argsJson, args, &parseErr)) {
                return CommandOutcome::Fail("Invalid JSON arguments: " + parseErr, "invalid_json");
            }
            const uint32_t count = static_cast<uint32_t>(
                std::clamp<int64_t>(args.Int("count", 256), 1, 65536));
            const float gain = static_cast<float>(args.Double("gain", state_.lastGain));
            const float bias = static_cast<float>(args.Double("bias", state_.lastBias));

            std::vector<float> input(count);
            for (uint32_t i = 0u; i < count; ++i) {
                input[i] = static_cast<float>(i);
            }

            std::vector<float> output(count, 0.0f);
            bool executedOnGpu = false;

            if (!scalePipeline_) {
                InitComputePipelineIfAvailable();
            }
            if (gpu_ && scalePipeline_) {
                std::string gpuErr;
                const uint64_t bytes = static_cast<uint64_t>(count) * sizeof(float);
                GpuBuffer inBuf = gpu_.CreateBuffer(
                    bytes,
                    CLAY_GPU_BUFFER_USAGE_STORAGE | CLAY_GPU_BUFFER_USAGE_TRANSFER_DST,
                    gpuErr);
                GpuBuffer outBuf = gpu_.CreateBuffer(
                    bytes,
                    CLAY_GPU_BUFFER_USAGE_STORAGE | CLAY_GPU_BUFFER_USAGE_TRANSFER_SRC,
                    gpuErr);
                if (inBuf && outBuf && inBuf.Upload(0u, input.data(), bytes, gpuErr)) {
                    GpuBatch batch = gpu_.BeginBatch(gpuErr);
                    ScalePushConstants pc{count, gain, bias, 0.0f};
                    if (batch &&
                        batch.BindPipeline(scalePipeline_) &&
                        batch.BindBuffer(0u, inBuf, CLAY_GPU_ACCESS_READ) &&
                        batch.BindBuffer(1u, outBuf, CLAY_GPU_ACCESS_WRITE) &&
                        batch.PushConstants(pc) &&
                        batch.Dispatch((count + 63u) / 64u, 1u, 1u) &&
                        batch.Submit(true, nullptr, gpuErr) &&
                        outBuf.ReadbackSync(0u, bytes, output.data(), gpuErr)) {
                        executedOnGpu = true;
                    }
                }
            }

            if (!executedOnGpu) {
                for (uint32_t i = 0u; i < count; ++i) {
                    output[i] = input[i] * gain + bias;
                }
            }

            double sum = 0.0;
            for (float v : output) {
                sum += static_cast<double>(v);
            }
            state_.lastGain = gain;
            state_.lastBias = bias;
            ++state_.runCount;

            return CommandOutcome::OkJson(Json::Object({
                {"executedOnGpu", executedOnGpu},
                {"count", static_cast<int64_t>(count)},
                {"sum", sum},
                {"runCount", static_cast<int64_t>(state_.runCount)}
            }));
        };

        auto res = commands_.Register(host, std::move(spec));
        if (!res) {
            error = res.Message();
            return false;
        }
        return true;
    }

    HostContext host_;
    GpuCompute gpu_;
    GpuPipeline scalePipeline_;
    DeformerRegistry deformers_;
    CommandRegistry commands_;
    std::string shaderSpvPath_;
    HotState state_{};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeGpuComputePassExtension)
