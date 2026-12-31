/**
 * @file extension.cpp
 * @brief Acme Render AOV Pass — canonical Host ABI 1.0 template exercising:
 *   - `clay.render_post`: registers a priority-ordered multi-AOV post-process
 *     pass targeting `CLAY_RENDER_POST_TARGET_VIEWPORT_RASTER |
 *     CLAY_RENDER_POST_TARGET_VIEWPORT_RAY | CLAY_RENDER_POST_TARGET_BATCH`.
 *   - GPU path (`processGpu`): dispatches Vulkan 1.3 compute shader
 *     `Shaders/post.comp` reading `beauty_in`, optional `depth_image`, and
 *     optional `normal_image`, writing `beauty_out` into the active host
 *     `ClayGpuBatch` (or a standalone `GpuBatch` fallback).
 *   - CPU batch fallback (`processCpu`): applies matching exposure, optional
 *     depth tint, and radial vignette across `CLAY_PIXEL_FMT_RGBA8_UNORM`,
 *     `CLAY_PIXEL_FMT_RGBA16F`, and `CLAY_PIXEL_FMT_RGBA32F` AOV planes.
 *   - `clay.commands`: live configuration command (`acme.render-aov.configure`)
 *     using `clay::ext::Json` + `clay::ext::schema`, preserved across hot-reload.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kPassId      = "acme.render-aov.pass";
constexpr const char* kConfigCmdId = "acme.render-aov.configure";

struct PostPushConstants {
    uint32_t width = 0u;
    uint32_t height = 0u;
    float exposure = 1.08f;
    float vignetteStrength = 0.25f;
    float depthTintStrength = 0.20f;
    float normalRimStrength = 0.15f;
    uint32_t hasDepth = 0u;
    uint32_t hasNormal = 0u;
};
static_assert(sizeof(PostPushConstants) == 32u);

struct HotState {
    uint32_t magic = 0x414F5631u; // 'AOV1'
    uint32_t version = 1u;
    float exposure = 1.08f;
    float vignetteStrength = 0.25f;
    float depthTintStrength = 0.20f;
    float normalRimStrength = 0.15f;
    uint32_t gpuDispatches = 0u;
    uint32_t cpuDispatches = 0u;
};

bool ReadBinaryFile(const std::filesystem::path& path, std::vector<uint8_t>& out) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }
    const std::streamsize size = file.tellg();
    if (size <= 0) {
        return false;
    }
    out.resize(static_cast<size_t>(size));
    file.seekg(0);
    return static_cast<bool>(file.read(reinterpret_cast<char*>(out.data()), size));
}

bool ReadTextFile(const std::filesystem::path& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return !out.empty();
}

float HalfToFloat(uint16_t h) noexcept {
    const uint32_t sign = (static_cast<uint32_t>(h & 0x8000u)) << 16u;
    const uint32_t exp  = (h >> 10u) & 0x1Fu;
    const uint32_t mant = h & 0x03FFu;
    uint32_t bits = 0u;
    if (exp == 0u) {
        if (mant == 0u) {
            bits = sign;
        } else {
            uint32_t m = mant;
            int32_t e = -14;
            while ((m & 0x0400u) == 0u) {
                m <<= 1u;
                --e;
            }
            m &= 0x03FFu;
            bits = sign | (static_cast<uint32_t>(e + 127) << 23u) | (m << 13u);
        }
    } else if (exp == 31u) {
        bits = sign | 0x7F800000u | (mant << 13u);
    } else {
        bits = sign | ((exp + 112u) << 23u) | (mant << 13u);
    }
    float out = 0.0f;
    std::memcpy(&out, &bits, sizeof(out));
    return out;
}

uint16_t FloatToHalf(float value) noexcept {
    uint32_t bits = 0u;
    std::memcpy(&bits, &value, sizeof(bits));
    const uint32_t sign = (bits >> 16u) & 0x8000u;
    const int32_t exp   = static_cast<int32_t>((bits >> 23u) & 0xFFu) - 127;
    const uint32_t mant = bits & 0x007FFFFFu;
    if (exp == 128) {
        return static_cast<uint16_t>(sign | 0x7C00u | (mant ? 0x0200u : 0u));
    }
    if (exp > 15) {
        return static_cast<uint16_t>(sign | 0x7BFFu);
    }
    if (exp < -14) {
        if (exp < -24) {
            return static_cast<uint16_t>(sign);
        }
        const uint32_t sub = (mant | 0x00800000u) >> static_cast<uint32_t>(-14 - exp + 13);
        return static_cast<uint16_t>(sign | sub);
    }
    return static_cast<uint16_t>(sign | (static_cast<uint32_t>(exp + 15) << 10u) | (mant >> 13u));
}

class AcmeRenderAovExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        post_ = RenderPostRegistry(host);
        if (!post_) {
            error = "Host does not provide clay.render_post.";
            return false;
        }
        gpu_ = GpuCompute(host);
        InitGpuPipelineIfAvailable(host);

        RenderPostPassSpec pass;
        pass.passId = kPassId;
        pass.displayName = "Acme Exposure & Multi-AOV Grade";
        pass.targetAov = "beauty";
        pass.targetMask =
            CLAY_RENDER_POST_TARGET_VIEWPORT_RASTER |
            CLAY_RENDER_POST_TARGET_VIEWPORT_RAY |
            CLAY_RENDER_POST_TARGET_BATCH;
        pass.priority = 120;
        pass.processGpu = [this](const ClayRenderPostGpuView& view, std::string& err) -> bool {
            return ExecuteGpuPass(view, err);
        };
        pass.processCpu = [this](ClayRenderPostCpuView& view, std::string& err) -> bool {
            return ExecuteCpuPass(view, err);
        };

        if (!post_.RegisterPostPass(std::move(pass), error)) {
            return false;
        }
        if (!RegisterConfigureCommand(host, error)) {
            return false;
        }

        host.LogInfo(
                 "Acme Render AOV Pass registered (GPU compute + CPU batch fallback).");
        return true;
    }

    void Shutdown() override {
        commands_.Clear();
        post_.Clear();
        postPipeline_.Reset();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotState snapshot = state_;
        snapshot.gpuDispatches = gpuDispatches_.load(std::memory_order_relaxed);
        snapshot.cpuDispatches = cpuDispatches_.load(std::memory_order_relaxed);
        outBytes.resize(sizeof(HotState));
        std::memcpy(outBytes.data(), &snapshot, sizeof(HotState));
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
        gpuDispatches_.store(restored.gpuDispatches, std::memory_order_relaxed);
        cpuDispatches_.store(restored.cpuDispatches, std::memory_order_relaxed);
        return true;
    }

private:
    void InitGpuPipelineIfAvailable(const HostContext& host) {
        if (!gpu_) {
            return;
        }
        ClayGpuDeviceInfo info{};
        if (!gpu_.GetDeviceInfo(info)) {
            return;
        }

        std::string compErr;
        std::string resolvedSpv;
        if (host.ResolvePackagePath("Shaders/compiled/post.comp.spv", resolvedSpv)) {
            std::vector<uint8_t> spvBytes;
            if (ReadBinaryFile(std::filesystem::path(resolvedSpv), spvBytes)) {
                postPipeline_ = gpu_.CreatePipelineFromSpv(spvBytes, compErr);
            }
        }
        if (!postPipeline_) {
            std::string resolvedGlsl;
            std::string glslSource;
            if (host.ResolvePackagePath("Shaders/post.comp", resolvedGlsl) &&
                ReadTextFile(std::filesystem::path(resolvedGlsl), glslSource)) {
                postPipeline_ = gpu_.CompileGlslCompute(glslSource.c_str(), compErr);
            }
        }
    }

    bool ExecuteGpuPass(const ClayRenderPostGpuView& view, std::string& error) {
        if (view.width == 0u || view.height == 0u ||
            view.beauty_in == CLAY_INVALID_HANDLE ||
            view.beauty_out == CLAY_INVALID_HANDLE) {
            return true;
        }
        if (!postPipeline_) {
            InitGpuPipelineIfAvailable(host_);
            if (!postPipeline_) {
                error = "GPU post-process pipeline is unavailable.";
                return false;
            }
        }

        PostPushConstants pc{};
        pc.width = view.width;
        pc.height = view.height;
        pc.exposure = state_.exposure;
        pc.vignetteStrength = state_.vignetteStrength;
        pc.depthTintStrength = state_.depthTintStrength;
        pc.normalRimStrength = state_.normalRimStrength;
        pc.hasDepth = (view.depth_image != CLAY_INVALID_HANDLE) ? 1u : 0u;
        pc.hasNormal = (view.normal_image != CLAY_INVALID_HANDLE) ? 1u : 0u;

        const ClayGpuImageHandle depthHandle =
            (view.depth_image != CLAY_INVALID_HANDLE) ? view.depth_image : view.beauty_in;
        const ClayGpuImageHandle normalHandle =
            (view.normal_image != CLAY_INVALID_HANDLE) ? view.normal_image : view.beauty_in;
        const uint32_t gx = (view.width + 7u) / 8u;
        const uint32_t gy = (view.height + 7u) / 8u;

        const GpuSampler linearSampler{};
        const ClayGpuSamplerDesc rawSampler = linearSampler.ToAbi();

        // Fast path: record directly into the host's active post-process GPU batch.
        if (view.gpu_batch && view.gpu_api &&
            view.gpu_api->cmd_bind_pipeline && view.gpu_api->cmd_bind_image &&
            view.gpu_api->cmd_push_constants && view.gpu_api->cmd_dispatch) {
            const ClayGpuComputeApi* api = view.gpu_api;
            ClayGpuBatch* batch = view.gpu_batch;
            if (api->cmd_bind_pipeline(batch, postPipeline_.Handle()) != CLAY_OK ||
                api->cmd_bind_image(batch, 0u, view.beauty_in, CLAY_GPU_ACCESS_READ, &rawSampler) != CLAY_OK ||
                api->cmd_bind_image(batch, 1u, view.beauty_out, CLAY_GPU_ACCESS_WRITE, nullptr) != CLAY_OK ||
                api->cmd_bind_image(batch, 2u, depthHandle, CLAY_GPU_ACCESS_READ, &rawSampler) != CLAY_OK ||
                api->cmd_bind_image(batch, 3u, normalHandle, CLAY_GPU_ACCESS_READ, &rawSampler) != CLAY_OK ||
                api->cmd_push_constants(batch, &pc, static_cast<uint32_t>(sizeof(pc))) != CLAY_OK ||
                api->cmd_dispatch(batch, gx, gy, 1u) != CLAY_OK) {
                error = "Failed to record GPU multi-AOV post-process dispatch.";
                return false;
            }
            if (api->cmd_barrier) {
                (void)api->cmd_barrier(batch);
            }
            gpuDispatches_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        }

        // Standalone batch fallback when host did not supply an open batch.
        GpuBatch batch = gpu_.BeginBatch(error);
        if (!batch) {
            return false;
        }
        if (!batch.BindPipeline(postPipeline_) ||
            !batch.BindImage(0u, view.beauty_in, CLAY_GPU_ACCESS_READ, &linearSampler) ||
            !batch.BindImage(1u, view.beauty_out, CLAY_GPU_ACCESS_WRITE, nullptr) ||
            !batch.BindImage(2u, depthHandle, CLAY_GPU_ACCESS_READ, &linearSampler) ||
            !batch.BindImage(3u, normalHandle, CLAY_GPU_ACCESS_READ, &linearSampler) ||
            !batch.PushConstants(pc) ||
            !batch.Dispatch(gx, gy, 1u) ||
            !batch.Submit(true, nullptr, error)) {
            if (error.empty()) {
                error = "Standalone GPU post-process batch submission failed.";
            }
            return false;
        }
        gpuDispatches_.fetch_add(1u, std::memory_order_relaxed);
        return true;
    }

    bool ExecuteCpuPass(ClayRenderPostCpuView& view, std::string&) {
        ClayRenderAovPlaneView* beauty = RenderPostRegistry::FindCpuAov(view, "beauty");
        if (!beauty || !beauty->bytes || beauty->width == 0u || beauty->height == 0u) {
            return true;
        }
        const ClayRenderAovPlaneView* depthAov = RenderPostRegistry::FindCpuAov(view, "depth");
        const bool hasDepth = depthAov && depthAov->bytes &&
                              depthAov->width == beauty->width &&
                              depthAov->height == beauty->height &&
                              depthAov->pixel_format == CLAY_PIXEL_FMT_R32F;

        const float exposure = state_.exposure;
        const float vigStrength = state_.vignetteStrength;
        const float depthStrength = state_.depthTintStrength;

        auto gradePixel = [&](uint32_t x, uint32_t y, Vec3& rgb) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(beauty->width);
            const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(beauty->height);
            rgb *= exposure;

            if (hasDepth && depthStrength > 0.0f) {
                const auto* row = reinterpret_cast<const float*>(
                    depthAov->bytes + static_cast<size_t>(y) * depthAov->row_stride_bytes);
                const float d = Clamp(row[x], 0.0f, 1.0f);
                rgb = Lerp(rgb, Vec3(0.08f, 0.12f, 0.18f), d * depthStrength * 0.35f);
            }

            const Vec2 c{u * 2.0f - 1.0f, v * 2.0f - 1.0f};
            const float vig = Clamp(1.0f - vigStrength * 0.45f * c.LengthSq(), 0.15f, 1.0f);
            rgb *= vig;
            rgb = Max(rgb, Vec3::Zero());
        };

        for (uint32_t y = 0u; y < beauty->height; ++y) {
            uint8_t* rowPtr = beauty->bytes + static_cast<size_t>(y) * beauty->row_stride_bytes;
            if (beauty->pixel_format == CLAY_PIXEL_FMT_RGBA32F) {
                auto* px = reinterpret_cast<float*>(rowPtr);
                for (uint32_t x = 0u; x < beauty->width; ++x) {
                    Vec3 rgb{px[x * 4u + 0u], px[x * 4u + 1u], px[x * 4u + 2u]};
                    gradePixel(x, y, rgb);
                    px[x * 4u + 0u] = rgb.x;
                    px[x * 4u + 1u] = rgb.y;
                    px[x * 4u + 2u] = rgb.z;
                }
            } else if (beauty->pixel_format == CLAY_PIXEL_FMT_RGBA16F) {
                auto* px = reinterpret_cast<uint16_t*>(rowPtr);
                for (uint32_t x = 0u; x < beauty->width; ++x) {
                    Vec3 rgb{
                        HalfToFloat(px[x * 4u + 0u]),
                        HalfToFloat(px[x * 4u + 1u]),
                        HalfToFloat(px[x * 4u + 2u])
                    };
                    gradePixel(x, y, rgb);
                    px[x * 4u + 0u] = FloatToHalf(rgb.x);
                    px[x * 4u + 1u] = FloatToHalf(rgb.y);
                    px[x * 4u + 2u] = FloatToHalf(rgb.z);
                }
            } else if (beauty->pixel_format == CLAY_PIXEL_FMT_RGBA8_UNORM) {
                for (uint32_t x = 0u; x < beauty->width; ++x) {
                    Vec3 rgb{
                        static_cast<float>(rowPtr[x * 4u + 0u]) / 255.0f,
                        static_cast<float>(rowPtr[x * 4u + 1u]) / 255.0f,
                        static_cast<float>(rowPtr[x * 4u + 2u]) / 255.0f
                    };
                    gradePixel(x, y, rgb);
                    rowPtr[x * 4u + 0u] = static_cast<uint8_t>(std::lround(Clamp(rgb.x, 0.0f, 1.0f) * 255.0f));
                    rowPtr[x * 4u + 1u] = static_cast<uint8_t>(std::lround(Clamp(rgb.y, 0.0f, 1.0f) * 255.0f));
                    rowPtr[x * 4u + 2u] = static_cast<uint8_t>(std::lround(Clamp(rgb.z, 0.0f, 1.0f) * 255.0f));
                }
            }
        }

        cpuDispatches_.fetch_add(1u, std::memory_order_relaxed);
        return true;
    }

    bool RegisterConfigureCommand(const HostContext& host, std::string& error) {
        CommandSpec spec;
        spec.id = kConfigCmdId;
        spec.displayName = "Configure Render AOV Pass";
        spec.description = "Updates exposure, vignette, depth tint, and normal rim grade parameters.";
        spec.category = "Render";
        spec.mutationKind = CLAY_COMMAND_MUTATION;
        spec.isRepeatable = true;
        spec.inputSchemaJson = schema::Object({
            {"exposure", schema::Number(0.05, 8.0, "Linear exposure multiplier.")},
            {"vignetteStrength", schema::Number(0.0, 1.0, "Radial vignette darkening amount.")},
            {"depthTintStrength", schema::Number(0.0, 1.0, "Depth AOV atmospheric tint strength.")},
            {"normalRimStrength", schema::Number(0.0, 2.0, "Normal AOV grazing rim accent.")}
        }, {}).Dump();
        spec.resultSchemaJson = schema::Object({
            {"exposure", schema::Number()},
            {"vignetteStrength", schema::Number()},
            {"depthTintStrength", schema::Number()},
            {"normalRimStrength", schema::Number()},
            {"gpuPipelineReady", schema::Bool()},
            {"gpuDispatches", schema::Int(0)},
            {"cpuDispatches", schema::Int(0)}
        }, {"exposure", "vignetteStrength", "depthTintStrength", "normalRimStrength",
            "gpuPipelineReady", "gpuDispatches", "cpuDispatches"}).Dump();
        spec.sampleInputJson = Json::Object({
            {"exposure", 1.15},
            {"vignetteStrength", 0.30}
        }).Dump();
        spec.sampleResultJson = Json::Object({
            {"exposure", 1.15},
            {"vignetteStrength", 0.30},
            {"depthTintStrength", 0.20},
            {"normalRimStrength", 0.15},
            {"gpuPipelineReady", true},
            {"gpuDispatches", 0},
            {"cpuDispatches", 0}
        }).Dump();

        spec.execute = [this](ClayCommandContext*, std::string_view argsJson) -> CommandOutcome {
            Json args;
            std::string parseErr;
            if (!argsJson.empty() && !Json::Parse(argsJson, args, &parseErr)) {
                return CommandOutcome::Fail("Invalid JSON arguments: " + parseErr, "invalid_json");
            }
            if (args.Has("exposure")) {
                state_.exposure = Clamp(static_cast<float>(args.Double("exposure", state_.exposure)), 0.05f, 8.0f);
            }
            if (args.Has("vignetteStrength")) {
                state_.vignetteStrength = Clamp(static_cast<float>(args.Double("vignetteStrength", state_.vignetteStrength)), 0.0f, 1.0f);
            }
            if (args.Has("depthTintStrength")) {
                state_.depthTintStrength = Clamp(static_cast<float>(args.Double("depthTintStrength", state_.depthTintStrength)), 0.0f, 1.0f);
            }
            if (args.Has("normalRimStrength")) {
                state_.normalRimStrength = Clamp(static_cast<float>(args.Double("normalRimStrength", state_.normalRimStrength)), 0.0f, 2.0f);
            }
            return CommandOutcome::OkJson(Json::Object({
                {"exposure", state_.exposure},
                {"vignetteStrength", state_.vignetteStrength},
                {"depthTintStrength", state_.depthTintStrength},
                {"normalRimStrength", state_.normalRimStrength},
                {"gpuPipelineReady", postPipeline_.Valid()},
                {"gpuDispatches", static_cast<int64_t>(gpuDispatches_.load(std::memory_order_relaxed))},
                {"cpuDispatches", static_cast<int64_t>(cpuDispatches_.load(std::memory_order_relaxed))}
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
    RenderPostRegistry post_;
    GpuCompute gpu_;
    GpuPipeline postPipeline_;
    CommandRegistry commands_;
    HotState state_{};
    std::atomic<uint32_t> gpuDispatches_{0u};
    std::atomic<uint32_t> cpuDispatches_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeRenderAovExtension)
