#include <clay_ext/commands.hpp>
#include <clay_ext/extension.hpp>
#include <clay_ext/jobs.hpp>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>

namespace {

class AcmeLiveLinkWorkerExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        const ClayJobHandle job = jobs_.Submit(
            host,
            "acme.livelink-worker.stream",
            [this](const clay::ext::JobContextView& ctx, std::string&) {
                for (int i = 0; i < 4 && !ctx.IsCancelled(); ++i) {
                    ctx.ReportProgress(static_cast<float>(i + 1) / 4.0f, "Streaming packet");
                    ctx.PostToMainThread([this]() { packetsDelivered_.fetch_add(1, std::memory_order_relaxed); });
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                return true;
            },
            error);
        if (job == 0u)
            return false;

        clay::ext::CommandSpec cmd;
        cmd.id = "acme.livelink-worker.stats";
        cmd.name = "Acme Live-Link Stats";
        cmd.description = "Query delivered Live-Link packet count.";
        cmd.category = "Extensions";
        cmd.kind = CLAY_COMMAND_QUERY;
        cmd.undoable = false;
        cmd.inputSchemaJson = R"({"type":"object","properties":{},"additionalProperties":false})";
        cmd.resultSchemaJson = R"({"type":"object","properties":{"packets":{"type":"integer","minimum":0,"maximum":1000000}},"required":["packets"],"additionalProperties":false})";
        cmd.exampleArgsJson = "{}";
        cmd.exampleResultJson = R"({"packets":0})";
        cmd.execute = [this](ClayCommandContext*, std::string_view) {
            return clay::ext::CommandOutcome::Ok(
                "{\"packets\":" + std::to_string(packetsDelivered_.load()) + "}");
        };
        return commands_.Register(host, std::move(cmd), error);
    }

    void Shutdown() override {
        jobs_.CancelAll();
        commands_.Clear();
    }

private:
    clay::ext::JobsHandle jobs_;
    clay::ext::CommandRegistryHandle commands_;
    std::atomic<uint64_t> packetsDelivered_{0};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeLiveLinkWorkerExtension)
