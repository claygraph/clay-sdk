/**
 * @file extension.cpp
 * @brief Acme Panel UI — canonical Host ABI 1.0 template exercising:
 *   - `clay.ui`: registers a dockable panel (`RegisterPanel`) with immediate
 *     themed controls (`UiBuilder`), a top-bar menu action (`RegisterMenuItem`),
 *     and toast notifications (`PublishNotification`).
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`
 *     so panel slider/toggle/counter state survives live C++ recompilation.
 */
#include <clay_ext/clay_ext.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kPanelId  = "acme.panel-ui.panel";
constexpr const char* kMenuPath = "Extensions/Acme Panel UI";
constexpr const char* kToastId  = "acme.panel-ui.toast";

struct HotState {
    uint32_t magic = 0x504E4C31u; // 'PNL1'
    uint32_t version = 1u;
    float intensity = 0.65f;
    int32_t clickCount = 0;
    uint32_t autoNotify = 1u;
};

class AcmePanelUiExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;

        UiPanelSpec panel;
        panel.panelId = kPanelId;
        panel.displayName = "Acme Panel UI";
        panel.windowMenuSection = "Extensions";
        panel.menuOrder = 250;
        panel.dockPreference = CLAY_UI_DOCK_RIGHT;
        panel.visibleByDefault = false;
        panel.draw = [this](const UiBuilder& ui) {
            ui.Text("Acme Panel UI — Host ABI 1.0");
            ui.Separator();

            (void)ui.SliderFloat("Intensity", state_.intensity, 0.0f, 1.0f);
            bool notify = state_.autoNotify != 0u;
            if (ui.Checkbox("Notify on Trigger", notify)) {
                state_.autoNotify = notify ? 1u : 0u;
            }

            if (ui.Button("Trigger Action")) {
                ++state_.clickCount;
                if (state_.autoNotify != 0u) {
                    const std::string msg =
                        "Action triggered #" + std::to_string(state_.clickCount) +
                        " (intensity " + std::to_string(state_.intensity) + ").";
                    (void)ui_.PublishNotification(
                        host_, kToastId, "Acme Panel UI", msg.c_str(), CLAY_SEVERITY_INFO);
                }
            }

            ui.SameLine();
            const std::string countText = "Clicks: " + std::to_string(state_.clickCount);
            ui.TextDisabled(countText.c_str());
        };
        if (!ui_.RegisterPanel(host, std::move(panel), error)) {
            return false;
        }

        UiMenuItemSpec menuItem;
        menuItem.path = kMenuPath;
        menuItem.displayLabel = "Toggle Acme Panel UI";
        menuItem.section = "Extensions";
        menuItem.order = 250;
        menuItem.onClick = [this]() {
            const bool visible = ui_.IsPanelVisible(host_, kPanelId);
            (void)ui_.SetPanelVisible(host_, kPanelId, !visible);
        };
        menuItem.isChecked = [this]() {
            return ui_.IsPanelVisible(host_, kPanelId);
        };
        if (!ui_.RegisterMenuItem(host, std::move(menuItem), error)) {
            return false;
        }

        host.LogInfo("Acme Panel UI registered (panel + menu item + notifications).");
        return true;
    }

    void Shutdown() override {
        ui_.Clear();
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
    HostContext host_;
    UiRegistry ui_;
    HotState state_{};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmePanelUiExtension)
