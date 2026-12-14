#include <clay_ext/commands.hpp>
#include <clay_ext/extension.hpp>
#include <clay_ext/scene.hpp>

#include <cstring>
#include <string>
#include <vector>

namespace {

class CommandTemplateExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        host_ = &host;

        clay::ext::CommandSpec ping;
        ping.id = "acme.command-extension.ping";
        ping.name = "Acme Ping";
        ping.description = "Returns extension status and invocation counter (preserved across hot-reload).";
        ping.category = "Extensions";
        ping.kind = CLAY_COMMAND_QUERY;
        ping.undoable = false;
        ping.inputSchemaJson = R"({"type":"object","properties":{},"additionalProperties":false})";
        ping.resultSchemaJson =
            R"({"type":"object","properties":{"status":{"type":"string"},"calls":{"type":"integer","minimum":1,"maximum":2147483647}},"required":["status","calls"],"additionalProperties":false})";
        ping.exampleArgsJson = R"({})";
        ping.exampleResultJson = R"({"status":"ok","calls":1})";
        ping.execute = [this](ClayCommandContext*, std::string_view) {
            ++callCount_;
            return clay::ext::CommandOutcome::Ok(
                std::string(R"({"status":"ok","calls":)") + std::to_string(callCount_) + "}");
        };
        if (!commands_.Register(host, std::move(ping), error))
            return false;

        host.LogInfo("Acme Command Extension initialized.");
        return true;
    }

    std::vector<uint8_t> SerializeHotState() override {
        std::vector<uint8_t> bytes(sizeof(callCount_));
        std::memcpy(bytes.data(), &callCount_, sizeof(callCount_));
        return bytes;
    }

    void DeserializeHotState(std::span<const uint8_t> bytes) override {
        if (bytes.size() == sizeof(callCount_))
            std::memcpy(&callCount_, bytes.data(), sizeof(callCount_));
    }

    void Shutdown() override {
        commands_.Clear();
    }

private:
    const clay::ext::HostContext* host_ = nullptr;
    clay::ext::CommandRegistryHandle commands_;
    uint64_t callCount_ = 0;
};

} // namespace

CLAY_REGISTER_EXTENSION(CommandTemplateExtension)
