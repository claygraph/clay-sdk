/**
 * @file extension.cpp
 * @brief Acme Wave Deformer — canonical Host ABI 1.0 GPU compute deformer
 *        using declarative `DeformerSpec`, zero-restart dynamic USD schemas,
 *        `#include "clay_deformer.glsl"` (`Shaders/wave.comp`), analytical
 *        bounds, and live hot-reload state preservation.
 */
#include <clay_ext/clay_ext.hpp>

#include <cmath>
#include <cstring>

namespace {
using namespace clay::ext;

struct HotState {
    uint32_t magic = 0x57415631u; // 'WAV1'
    uint32_t version = 1u;
    float defaultAmplitude = 0.25f;
    float defaultFrequency = 3.0f;
};

class WaveBoundsEvaluator final : public BoundsEvaluator {
public:
    explicit WaveBoundsEvaluator(uint64_t paramIdx) : paramIdx_(paramIdx) {}
    bool Evaluate(const ClayBBox3& input,
                  std::span<const ClayDeformerPayloadSlice> payloads,
                  ClayBBox3& outBounds,
                  uint64_t& outWorkItems) const override {
        float amplitude = 0.0f;
        if (!ReadPayloadValue(payloads, paramIdx_, 0u, amplitude)) return false;
        const float pad = std::fabs(amplitude);
        BBox3 expanded(input);
        expanded.min.y -= pad;
        expanded.max.y += pad;
        outBounds = expanded;
        outWorkItems = 1u;
        return true;
    }
private:
    uint64_t paramIdx_ = CLAY_INVALID_INDEX64;
};

class AcmeWaveDeformerExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        std::string shaderSpvPath;
        if (!host.ResolvePackagePath("Shaders/compiled/wave.comp.spv", shaderSpvPath)) {
            error = "Failed to resolve Shaders/compiled/wave.comp.spv from extension package.";
            return false;
        }
        deformer_ = DeformerSpec("acme.wave-deformer", "Acme Wave Deformer")
            .Category("Deformers")
            .Float("amplitude", "Amplitude", state_.defaultAmplitude, -5.0, 5.0).Section("Wave").DragSpeed(0.02)
            .Float("frequency", "Frequency", state_.defaultFrequency, 0.1, 20.0).Section("Wave").DragSpeed(0.05)
            .WeightMap("weightMap", "Weight Map").Section("Wave")
            .GpuShaderSpv(shaderSpvPath)
            .BoundsCompiler([](const BoundsCompileHelper& h) {
                return std::make_unique<WaveBoundsEvaluator>(
                    h.FindPayloadIndex(CLAY_DEFORM_STREAM_PARAMETER_BLOCK, "params"));
            })
            .Register(host, error);
        if (!deformer_) return false;
        host.LogInfo("Acme Wave Deformer ready (DeformerSpec + clay_deformer.glsl + dynamic schema).");
        return true;
    }

    void Shutdown() override { deformer_.Reset(); }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        outBytes.resize(sizeof(HotState));
        std::memcpy(outBytes.data(), &state_, sizeof(HotState));
        return true;
    }

    bool DeserializeHotState(std::span<const uint8_t> bytes) override {
        HotState restored{};
        if (bytes.size() != sizeof(HotState)) return false;
        std::memcpy(&restored, bytes.data(), sizeof(HotState));
        if (restored.magic != state_.magic || restored.version != state_.version) return false;
        state_ = restored;
        return true;
    }

private:
    DeformerHandle deformer_;
    HotState state_{};
};
} // namespace

CLAY_REGISTER_EXTENSION(AcmeWaveDeformerExtension)
