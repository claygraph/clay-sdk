#include <clay_ext/extension.hpp>
#include <clay_ext/render.hpp>

#include <algorithm>
#include <cstdint>
#include <string>

namespace {

class AcmeRenderAovExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::RenderPostPassSpec pass;
        pass.passId = "acme.render-aov.exposure";
        pass.displayName = "Acme Exposure Boost";
        pass.targetAov = "beauty";
        pass.priority = 100;
        pass.process = [](const ClayRenderPostContext&,
                          ClayRenderAovPlaneView& plane,
                          std::string&) {
            if (!plane.bytes || plane.pixel_format != CLAY_RENDER_FMT_RGBA8)
                return true;
            for (uint64_t i = 0; i + 3u < plane.byte_size; i += 4u) {
                for (uint64_t c = 0; c < 3u; ++c) {
                    const uint32_t v = static_cast<uint32_t>(plane.bytes[i + c] * 1.15f);
                    plane.bytes[i + c] = static_cast<uint8_t>(std::min<uint32_t>(255u, v));
                }
            }
            return true;
        };
        return render_.RegisterPostPass(host, std::move(pass), error);
    }

    void Shutdown() override { render_.Clear(); }

private:
    clay::ext::RenderRegistryHandle render_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeRenderAovExtension)
