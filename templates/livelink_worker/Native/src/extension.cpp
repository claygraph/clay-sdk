/**
 * @file extension.cpp
 * @brief Acme Live-Link Worker — canonical Host ABI 1.0 template exercising:
 *   - `clay.jobs`: asynchronous worker job submission (`Jobs::Submit`),
 *     cooperative cancellation (`JobContext::IsCancelled`), progress reporting
 *     (`JobContext::ReportProgress`), and safe main-thread marshalling
 *     (`JobContext::PostMainThread`).
 *   - `clay.commands`: `acme.livelink-worker.sync` trigger & status command
 *     built with `clay::ext::Json` + `clay::ext::schema`.
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kSyncCommandId = "acme.livelink-worker.sync";

struct HotState {
    uint32_t magic = 0x4C4C5731u; // 'LLW1'
    uint32_t version = 1u;
    uint32_t completedSyncs = 0u;
    uint32_t lastSteps = 4u;
};

class AcmeLiveLinkWorkerExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        jobs_ = Jobs(host);
        if (!jobs_) {
            error = "Host does not provide clay.jobs.";
            return false;
        }

        CommandSpec spec;
        spec.id = kSyncCommandId;
        spec.displayName = "Start Live-Link Sync Job";
        spec.description = "Queues an asynchronous live-link worker job with progress updates and main-thread handoff.";
        spec.category = "Live-Link";
        spec.mutationKind = CLAY_COMMAND_MUTATION;
        spec.isRepeatable = true;
        spec.inputSchemaJson = schema::Object({
            {"steps", schema::Int(1, 32, "Number of simulated sync batches.")},
            {"stepDelayMs", schema::Int(0, 50, "Per-step simulated latency in milliseconds.")}
        }, {}).Dump();
        spec.resultSchemaJson = schema::Object({
            {"jobHandle", schema::Int(0)},
            {"steps", schema::Int(1, 32)},
            {"completedSyncs", schema::Int(0)}
        }, {"jobHandle", "steps", "completedSyncs"}).Dump();
        spec.sampleInputJson = Json::Object({
            {"steps", 4},
            {"stepDelayMs", 5}
        }).Dump();
        spec.sampleResultJson = Json::Object({
            {"jobHandle", 1},
            {"steps", 4},
            {"completedSyncs", 0}
        }).Dump();

        spec.execute = [this](ClayCommandContext*, std::string_view argsJson) -> CommandOutcome {
            Json args;
            std::string parseErr;
            if (!argsJson.empty() && !Json::Parse(argsJson, args, &parseErr)) {
                return CommandOutcome::Fail("Invalid JSON arguments: " + parseErr, "invalid_json");
            }
            const int32_t steps = static_cast<int32_t>(
                std::clamp<int64_t>(args.Int("steps", state_.lastSteps), 1, 32));
            const int32_t delayMs = static_cast<int32_t>(
                std::clamp<int64_t>(args.Int("stepDelayMs", 5), 0, 50));
            state_.lastSteps = static_cast<uint32_t>(steps);

            auto submitRes = jobs_.Submit(
                "Acme Live-Link Sync",
                [this, steps, delayMs](const JobContext& job) -> Result<void> {
                    for (int32_t i = 0; i < steps; ++i) {
                        if (job.IsCancelled()) {
                            return Result<void>::Fail(CLAY_ERR_CANCELLED, "Live-link sync cancelled.");
                        }
                        if (delayMs > 0) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
                        }
                        const float progress =
                            static_cast<float>(i + 1) / static_cast<float>(steps);
                        const std::string msg =
                            "Synced batch " + std::to_string(i + 1) + "/" + std::to_string(steps);
                        job.ReportProgress(progress, msg.c_str());
                    }

                    // Marshal final completion notification safely onto the main thread.
                    (void)job.PostMainThread([this, steps]() {
                        const uint32_t total =
                            completedSyncs_.fetch_add(1u, std::memory_order_relaxed) + 1u;
                        const std::string logMsg =
                            "Acme Live-Link Worker finished sync (" + std::to_string(steps) +
                            " batches; total completed: " + std::to_string(total) + ").";
                        host_.LogInfo(logMsg);
                    });
                    return Result<void>::Success();
                });

            if (!submitRes) {
                return CommandOutcome::Fail(submitRes.Message(), "job_submit_failed");
            }

            return CommandOutcome::OkJson(Json::Object({
                {"jobHandle", static_cast<uint64_t>(submitRes.Value())},
                {"steps", steps},
                {"completedSyncs", static_cast<int64_t>(completedSyncs_.load(std::memory_order_relaxed))}
            }));
        };

        auto res = commands_.Register(host, std::move(spec));
        if (!res) {
            error = res.Message();
            return false;
        }

        host.LogInfo("Acme Live-Link Worker ready (clay.jobs + clay.commands).");
        return true;
    }

    void Shutdown() override {
        commands_.Clear();
        jobs_.CancelAll();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotState snapshot = state_;
        snapshot.completedSyncs = completedSyncs_.load(std::memory_order_relaxed);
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
        completedSyncs_.store(restored.completedSyncs, std::memory_order_relaxed);
        return true;
    }

private:
    HostContext host_;
    Jobs jobs_;
    CommandRegistry commands_;
    HotState state_{};
    std::atomic<uint32_t> completedSyncs_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeLiveLinkWorkerExtension)
