#include <clay_ext/extension.hpp>
#include <clay_ext/ui.hpp>

#include <string>

namespace {

class AcmePanelUiExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::UiPanelSpec panel;
        panel.panelId = "acme.panel-ui.main";
        panel.displayName = "Acme Panel";
        panel.windowMenuSection = "Extensions";
        panel.draw = [this, host](const clay::ext::UiBuilder& ui) {
            ui.Text("Hot-reloadable native C++20 panel (clay.ui.v1)");
            ui.Separator();
            ui.SliderFloat("Intensity", intensity_, 0.0f, 1.0f);
            ui.Checkbox("Live Preview", livePreview_);
            if (ui.Button("Notify")) {
                ui_.PublishNotification(
                    host, "acme.panel-ui.ping", "Acme Panel",
                    "Button clicked inside native extension panel.");
            }
        };
        if (!ui_.RegisterPanel(host, std::move(panel), error))
            return false;

        clay::ext::UiMenuItemSpec item;
        item.path = "Extensions/Acme Panel/Ping";
        item.onClick = [this, host]() {
            ui_.PublishNotification(
                host, "acme.panel-ui.menu", "Acme Panel", "Triggered from menu.");
        };
        if (!ui_.RegisterMenuItem(host, std::move(item), error))
            return false;

        host.LogInfo("Loaded acme.panel-ui.");
        return true;
    }

    void Shutdown() override { ui_.Clear(); }

private:
    clay::ext::UiRegistryHandle ui_;
    float intensity_ = 0.5f;
    bool livePreview_ = true;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmePanelUiExtension)
