#include <clay_ext/extension.hpp>
#include <clay_ext/texturing.hpp>

#include <algorithm>
#include <cstdint>
#include <string>

namespace {

class AcmeTextureGeneratorExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::TextureGeneratorSpec gen;
        gen.generatorId = "acme.texture-generator.checker";
        gen.displayName = "Acme Checker Pattern";
        gen.category = "Pattern";
        gen.defaultRole = "albedo";
        gen.outputFormat = CLAY_TEX_FMT_RGBA8;
        gen.generate = [](const ClayTextureGenRequest& req,
                          ClayTextureImageBuffer& out,
                          std::string&) {
            const uint32_t tiles = static_cast<uint32_t>(
                std::clamp(clay::ext::ReadTextureNumberParam(req.params, req.param_count, "tiles", 8.0), 1.0, 256.0));
            for (uint32_t y = 0; y < out.height; ++y) {
                for (uint32_t x = 0; x < out.width; ++x) {
                    const uint32_t cx = (x * tiles) / std::max(1u, out.width);
                    const uint32_t cy = (y * tiles) / std::max(1u, out.height);
                    const uint8_t v = ((cx + cy) & 1u) ? 230u : 45u;
                    const size_t idx = (static_cast<size_t>(y) * out.width + x) * 4u;
                    if (idx + 3u < out.byte_size) {
                        out.pixels[idx + 0u] = v;
                        out.pixels[idx + 1u] = v;
                        out.pixels[idx + 2u] = v;
                        out.pixels[idx + 3u] = 255u;
                    }
                }
            }
            return true;
        };
        return tex_.RegisterGenerator(host, std::move(gen), error);
    }

    void Shutdown() override { tex_.Clear(); }

private:
    clay::ext::TexturingRegistryHandle tex_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeTextureGeneratorExtension)
