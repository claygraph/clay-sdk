/**
 * @file extension.cpp
 * @brief Acme Texture Generator — canonical Host ABI 1.0 template exercising:
 *   - `clay.texturing`: registers a procedural tileable brick/checker generator
 *     (`RegisterGenerator`, `CLAY_PIXEL_FMT_RGBA8_UNORM`) and an image contrast
 *     filter (`RegisterFilter`) with cooperative cancellation and progress reporting.
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kGeneratorId = "acme.texture-generator.tiles";
constexpr const char* kFilterId    = "acme.texture-generator.contrast";

struct HotState {
    uint32_t magic = 0x54455831u; // 'TEX1'
    uint32_t version = 1u;
    uint32_t generatedCount = 0u;
    uint32_t filteredCount = 0u;
};

class AcmeTextureGeneratorExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        texturing_ = TexturingRegistry(host);
        if (!texturing_) {
            error = "Host does not provide clay.texturing.";
            return false;
        }

        // 1. Procedural tileable RGBA8 generator.
        TextureGeneratorSpec gen;
        gen.generatorId = kGeneratorId;
        gen.displayName = "Acme Procedural Tiles";
        gen.category = "Procedural";
        gen.defaultRole = "albedo";
        gen.requiresMesh = false;
        gen.outputFormat = CLAY_PIXEL_FMT_RGBA8_UNORM;
        gen.generateCpu = [this](const ClayTextureGenRequest& req,
                                 ClayTextureImageBuffer& out,
                                 std::string& err) -> bool {
            const uint64_t expectedBytes =
                static_cast<uint64_t>(req.width) * static_cast<uint64_t>(req.height) * 4u;
            if (!out.pixels || out.byte_size < expectedBytes) {
                err = "Output texture buffer is too small.";
                return false;
            }
            const int tiles = std::max(
                1, static_cast<int>(ReadTextureNumberParam(req.params, req.param_count, "tiles", 8.0)));
            const float mortar = Clamp(
                static_cast<float>(ReadTextureNumberParam(req.params, req.param_count, "mortar", 0.06)),
                0.0f, 0.25f);

            const Color4 colorA(0.76f, 0.42f, 0.28f, 1.0f);
            const Color4 colorB(0.58f, 0.30f, 0.20f, 1.0f);
            const Color4 grout(0.22f, 0.22f, 0.24f, 1.0f);

            for (uint32_t y = 0u; y < req.height; ++y) {
                if (req.is_cancelled && req.is_cancelled(req.host_ctx) != CLAY_FALSE) {
                    err = "Texture generation cancelled.";
                    return false;
                }
                const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(req.height);
                const float ty = v * static_cast<float>(tiles);
                const int row = static_cast<int>(std::floor(ty));
                const float fy = ty - std::floor(ty);
                const float rowOffset = (row & 1) ? 0.5f : 0.0f;

                for (uint32_t x = 0u; x < req.width; ++x) {
                    const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(req.width);
                    const float tx = u * static_cast<float>(tiles) + rowOffset;
                    const int col = static_cast<int>(std::floor(tx));
                    const float fx = tx - std::floor(tx);

                    const bool isMortar =
                        (fx < mortar || fx > 1.0f - mortar || fy < mortar || fy > 1.0f - mortar);
                    const Color4 c = isMortar ? grout : (((row + col) & 1) ? colorA : colorB);

                    const size_t idx = (static_cast<size_t>(y) * req.width + x) * 4u;
                    out.pixels[idx + 0u] = static_cast<uint8_t>(std::lround(c.r * 255.0f));
                    out.pixels[idx + 1u] = static_cast<uint8_t>(std::lround(c.g * 255.0f));
                    out.pixels[idx + 2u] = static_cast<uint8_t>(std::lround(c.b * 255.0f));
                    out.pixels[idx + 3u] = 255u;
                }
                if (req.report_progress && (y & 31u) == 0u && req.height > 0u) {
                    req.report_progress(req.host_ctx,
                                        static_cast<float>(y) / static_cast<float>(req.height),
                                        "Generating procedural tiles");
                }
            }

            generatedCount_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        };
        if (!texturing_.RegisterGenerator(std::move(gen), error)) {
            return false;
        }

        // 2. Brightness & contrast RGBA8 filter.
        TextureFilterSpec filter;
        filter.filterId = kFilterId;
        filter.displayName = "Acme Contrast Filter";
        filter.category = "Adjustments";
        filter.applyCpu = [this](const ClayTextureImageBuffer& in,
                                 const ClayTextureParamKV* params,
                                 uint64_t paramCount,
                                 ClayTextureImageBuffer& out,
                                 std::string& err) -> bool {
            if (in.format != CLAY_PIXEL_FMT_RGBA8_UNORM || !in.pixels || !out.pixels ||
                out.byte_size < in.byte_size) {
                err = "Acme Contrast Filter requires matching RGBA8_UNORM input/output buffers.";
                return false;
            }
            const float contrast = Clamp(
                static_cast<float>(ReadTextureNumberParam(params, paramCount, "contrast", 1.15)),
                0.1f, 4.0f);
            const float brightness = Clamp(
                static_cast<float>(ReadTextureNumberParam(params, paramCount, "brightness", 0.0)),
                -1.0f, 1.0f);

            const uint64_t pixelCount = static_cast<uint64_t>(in.width) * static_cast<uint64_t>(in.height);
            for (uint64_t i = 0u; i < pixelCount; ++i) {
                const size_t base = static_cast<size_t>(i * 4u);
                for (size_t c = 0u; c < 3u; ++c) {
                    const float v = static_cast<float>(in.pixels[base + c]) / 255.0f;
                    const float adj = Clamp((v - 0.5f) * contrast + 0.5f + brightness, 0.0f, 1.0f);
                    out.pixels[base + c] = static_cast<uint8_t>(std::lround(adj * 255.0f));
                }
                out.pixels[base + 3u] = in.pixels[base + 3u];
            }

            filteredCount_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        };
        if (!texturing_.RegisterFilter(std::move(filter), error)) {
            return false;
        }

        host.LogInfo("Acme Texture Generator registered (tiles generator + contrast filter).");
        return true;
    }

    void Shutdown() override {
        texturing_.Clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotState snapshot{};
        snapshot.generatedCount = generatedCount_.load(std::memory_order_relaxed);
        snapshot.filteredCount = filteredCount_.load(std::memory_order_relaxed);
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
        if (restored.magic != 0x54455831u || restored.version != 1u) {
            return false;
        }
        generatedCount_.store(restored.generatedCount, std::memory_order_relaxed);
        filteredCount_.store(restored.filteredCount, std::memory_order_relaxed);
        return true;
    }

private:
    HostContext host_;
    TexturingRegistry texturing_;
    std::atomic<uint32_t> generatedCount_{0u};
    std::atomic<uint32_t> filteredCount_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeTextureGeneratorExtension)
