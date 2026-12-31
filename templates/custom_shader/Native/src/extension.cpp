/**
 * @file extension.cpp
 * @brief Acme Custom Shader — canonical Host ABI 1.0 template exercising:
 *   - `clay.shader`: registers a Tier 1 unified OpenPBR surface shader
 *     (`Shaders/surface.glsl`) for both ClayRaster and ClayRay using
 *     `clay::ext::ShaderBuilder` and `clay::ext::ShaderParam`, with grouped
 *     Material Inspector metadata and a bindless 2D detail texture parameter.
 *   - `clay.gpu_compute`: creates and uploads a procedural tileable RGBA8 GPU
 *     detail texture registered as a bindless shader texture (gracefully falls
 *     back to `CLAY_INVALID_INDEX` in headless environments).
 *   - `clay.commands`: exposes `acme.custom-shader.apply` via `clay::ext::CmdParams`,
 *     plus hot-reload state preservation.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kShaderId   = "acme.custom-shader.marble";
constexpr const char* kApplyCmdId = "acme.custom-shader.apply";

struct alignas(4) MarbleParams {
    float scale = 3.5f;
    float veinSharpness = 4.0f;
    float textureBlend = 0.35f;
    uint32_t detailTexId = CLAY_INVALID_INDEX;
    float baseColor[3] = {0.92f, 0.90f, 0.86f};
    float veinColor[3] = {0.18f, 0.24f, 0.30f};
    float roughness = 0.22f;
    float clearcoat = 0.35f;
};
static_assert(sizeof(MarbleParams) == 48u, "MarbleParams must be 12 packed 32-bit words.");

struct HotStateHeader {
    uint32_t magic = 0x53484431u; // 'SHD1'
    uint32_t version = 1u;
    MarbleParams lastParams{};
    uint32_t pathLen = 0u;
};

class AcmeCustomShaderExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        shaders_ = Shader(host);
        if (!shaders_) {
            error = "Host does not provide clay.shader.";
            return false;
        }

        // 1. Register a procedural tileable RGBA8 bindless detail texture when GPU is available.
        CreateAndRegisterDetailTexture(host);
        lastParams_.detailTexId = detailTexId_;

        // 2. Register unified OpenPBR shader with grouped Material Inspector parameters.
        const bool registered = ShaderBuilder(kShaderId, "Acme Procedural Marble (OpenPBR)")
            .Domain(CLAY_SHADER_TIER_SURFACE_OPENPBR)
            .BlendPreset(CLAY_SHADER_BLEND_OPAQUE)
            .DoubleSided(false)
            .WritesDepth(true)
            .GlslPackageFile(host, "Shaders/surface.glsl")
            .Param(ShaderParam::Float("scale", "Pattern Scale", 3.5f, 0.25f, 32.0f, "Pattern", 0.25f,
                                      "Spatial frequency of procedural marble veining."))
            .Param(ShaderParam::Float("veinSharpness", "Vein Sharpness", 4.0f, 0.5f, 12.0f, "Pattern", 0.1f,
                                      "Exponent controlling marble vein crispness."))
            .Param(ShaderParam::Float("textureBlend", "Detail Texture Blend", 0.35f, 0.0f, 1.0f, "Texture", 0.05f,
                                      "Blend weight of the bindless 2D micro-grain texture."))
            .Param(ShaderParam::Texture2D("detailTexture", "Detail Texture", detailTexId_, "Texture",
                                          "Bindless 2D texture modulated into the procedural marble albedo."))
            .Param(ShaderParam::Color3("baseColor", "Base Color", {0.92f, 0.90f, 0.86f}, "Color",
                                       "Primary marble stone albedo."))
            .Param(ShaderParam::Color3("veinColor", "Vein Color", {0.18f, 0.24f, 0.30f}, "Color",
                                       "Mineral vein color."))
            .Param(ShaderParam::Float("roughness", "Base Roughness", 0.22f, 0.04f, 1.0f, "Surface", 0.02f,
                                      "Base GGX specular roughness."))
            .Param(ShaderParam::Float("clearcoat", "Clearcoat Weight", 0.35f, 0.0f, 1.0f, "Surface", 0.02f,
                                      "Polished surface lacquer coat strength."))
            .Register(host, shaders_, error);
        if (!registered) {
            return false;
        }

        // Re-apply last bound material across hot-reload if one was active.
        if (!lastMaterialPath_.empty()) {
            std::string rebindErr;
            if (shaders_.BindMaterialShader(lastMaterialPath_, kShaderId, rebindErr)) {
                (void)shaders_.SetMaterialShaderParamsStruct(lastMaterialPath_, lastParams_, rebindErr);
            }
        }

        if (!RegisterApplyCommand(host, error)) {
            return false;
        }

        host.LogInfo(
            "Acme Custom Shader registered with bindless 2D texture and grouped inspector params.");
        return true;
    }

    void Shutdown() override {
        commands_.Clear();
        if (detailTexId_ != CLAY_INVALID_INDEX) {
            (void)shaders_.UnregisterShaderTexture(detailTexId_);
            detailTexId_ = CLAY_INVALID_INDEX;
        }
        shaders_.Clear();
        detailTextureImage_.Reset();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotStateHeader hdr{};
        hdr.lastParams = lastParams_;
        hdr.pathLen = static_cast<uint32_t>(lastMaterialPath_.size());
        outBytes.resize(sizeof(HotStateHeader) + lastMaterialPath_.size());
        std::memcpy(outBytes.data(), &hdr, sizeof(HotStateHeader));
        if (!lastMaterialPath_.empty()) {
            std::memcpy(outBytes.data() + sizeof(HotStateHeader),
                        lastMaterialPath_.data(),
                        lastMaterialPath_.size());
        }
        return true;
    }

    bool DeserializeHotState(std::span<const uint8_t> bytes) override {
        if (bytes.size() < sizeof(HotStateHeader)) {
            return false;
        }
        HotStateHeader hdr{};
        std::memcpy(&hdr, bytes.data(), sizeof(HotStateHeader));
        if (hdr.magic != 0x53484431u || hdr.version != 1u ||
            bytes.size() != sizeof(HotStateHeader) + hdr.pathLen) {
            return false;
        }
        lastParams_ = hdr.lastParams;
        lastMaterialPath_.assign(
            reinterpret_cast<const char*>(bytes.data() + sizeof(HotStateHeader)),
            hdr.pathLen);
        return true;
    }

private:
    void CreateAndRegisterDetailTexture(const HostContext& host) {
        GpuCompute gpu(host);
        ClayGpuDeviceInfo info{};
        if (!gpu || !gpu.GetDeviceInfo(info)) {
            return;
        }

        constexpr uint32_t kSize = 64u;
        std::string texErr;
        detailTextureImage_ = gpu.CreateImage2D(
            kSize, kSize, CLAY_PIXEL_FMT_RGBA8_UNORM,
            CLAY_GPU_IMAGE_USAGE_SAMPLED | CLAY_GPU_IMAGE_USAGE_TRANSFER_DST,
            texErr);
        if (!detailTextureImage_) {
            return;
        }

        std::vector<uint8_t> pixels(static_cast<size_t>(kSize) * kSize * 4u, 255u);
        for (uint32_t y = 0u; y < kSize; ++y) {
            for (uint32_t x = 0u; x < kSize; ++x) {
                const float u = static_cast<float>(x) / static_cast<float>(kSize);
                const float v = static_cast<float>(y) / static_cast<float>(kSize);
                const float grain =
                    0.82f + 0.12f * std::sin(u * kTwoPi * 4.0f) * std::cos(v * kTwoPi * 4.0f) +
                    0.06f * std::sin((u + v) * kTwoPi * 8.0f);
                const uint8_t c = static_cast<uint8_t>(std::lround(Clamp(grain, 0.0f, 1.0f) * 255.0f));
                const size_t idx = (static_cast<size_t>(y) * kSize + x) * 4u;
                pixels[idx + 0u] = c;
                pixels[idx + 1u] = c;
                pixels[idx + 2u] = static_cast<uint8_t>((std::min)(255, static_cast<int>(c) + 4));
                pixels[idx + 3u] = 255u;
            }
        }

        uint32_t texId = CLAY_INVALID_INDEX;
        if (detailTextureImage_.Upload(pixels.data(), pixels.size(), texErr) &&
            shaders_.RegisterShaderTexture(detailTextureImage_.Handle(), texId, texErr, true, true)) {
            detailTexId_ = texId;
        } else {
            detailTextureImage_.Reset();
        }
    }

    bool RegisterApplyCommand(const HostContext& host, std::string& error) {
        const auto applyParams = CmdParams()
            .PrimPath("materialPath", "/World/Looks/Material", true, "Target USD Material prim path.")
            .Float("scale", 3.5, 0.25, 32.0, false, "Procedural marble scale.")
            .Float("veinSharpness", 4.0, 0.5, 12.0, false, "Vein sharpness exponent.")
            .Float("textureBlend", 0.35, 0.0, 1.0, false, "Bindless detail texture blend weight.")
            .Float("roughness", 0.22, 0.04, 1.0, false, "Base GGX roughness.")
            .Float("clearcoat", 0.35, 0.0, 1.0, false, "Clearcoat weight.");

        CommandSpec cmd;
        cmd.id = kApplyCmdId;
        cmd.displayName = "Apply Acme Procedural Marble Shader";
        cmd.description = "Binds the procedural OpenPBR marble shader and parameters to a USD material prim.";
        cmd.category = "Materials";
        cmd.mutationKind = CLAY_COMMAND_MUTATION;
        cmd.isRepeatable = true;
        applyParams.ApplyTo(cmd);
        cmd.resultSchemaJson = schema::Object({
            {"materialPath", schema::String()},
            {"shaderId", schema::String()},
            {"detailTextureBound", schema::Bool()},
            {"compileStatus", schema::Int(0, 2)}
        }, {"materialPath", "shaderId", "detailTextureBound", "compileStatus"}).Dump();
        cmd.sampleResultJson = Json::Object({
            {"materialPath", "/World/Looks/Material"},
            {"shaderId", kShaderId},
            {"detailTextureBound", true},
            {"compileStatus", static_cast<int>(CLAY_SHADER_COMPILE_READY)}
        }).Dump();

        cmd.execute = [this, applyParams](ClayCommandContext*, std::string_view argsJson) -> CommandOutcome {
            ParsedCmdArgs args;
            std::string parseErr;
            std::string errPath;
            if (!applyParams.Parse(argsJson, args, &parseErr, &errPath)) {
                return CommandOutcome::Fail(parseErr, "invalid_argument", errPath);
            }

            const std::string materialPath = args.String("materialPath");
            MarbleParams params = lastParams_;
            params.detailTexId = detailTexId_;
            if (args.Has("scale")) params.scale = args.Float("scale");
            if (args.Has("veinSharpness")) params.veinSharpness = args.Float("veinSharpness");
            if (args.Has("textureBlend")) params.textureBlend = args.Float("textureBlend");
            if (args.Has("roughness")) params.roughness = args.Float("roughness");
            if (args.Has("clearcoat")) params.clearcoat = args.Float("clearcoat");

            std::string err;
            if (!shaders_.BindMaterialShader(materialPath, kShaderId, err)) {
                return CommandOutcome::Fail(err, "shader_bind_failed");
            }
            if (!shaders_.SetMaterialShaderParamsStruct(materialPath, params, err)) {
                return CommandOutcome::Fail(err, "shader_params_failed");
            }

            lastMaterialPath_ = materialPath;
            lastParams_ = params;

            ClayShaderCompileStatus status = CLAY_SHADER_COMPILE_PENDING;
            (void)shaders_.QueryShaderStatus(kShaderId, status);

            return CommandOutcome::OkJson(Json::Object({
                {"materialPath", materialPath},
                {"shaderId", kShaderId},
                {"detailTextureBound", detailTexId_ != CLAY_INVALID_INDEX},
                {"compileStatus", static_cast<int>(status)}
            }));
        };

        auto res = commands_.Register(host, std::move(cmd));
        if (!res) {
            error = res.Message();
            return false;
        }
        return true;
    }

    HostContext host_;
    Shader shaders_;
    CommandRegistry commands_;
    GpuImage detailTextureImage_;
    uint32_t detailTexId_ = CLAY_INVALID_INDEX;
    std::string lastMaterialPath_;
    MarbleParams lastParams_{};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeCustomShaderExtension)
