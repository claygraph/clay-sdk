/**
 * @file jobs.hpp
 * @brief Header-only C++20 RAII wrapper for clay.jobs.v1 (ABI 1.10).
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_jobs.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace clay::ext {

class JobContextView {
public:
    explicit JobContextView(const ClayJobContext* raw) noexcept : raw_(raw) {}

    ClayJobHandle Handle() const noexcept { return raw_ ? raw_->job_handle : 0u; }

    bool IsCancelled() const noexcept {
        return raw_ && raw_->is_cancelled && raw_->is_cancelled(raw_->host_ctx) != 0;
    }

    void ReportProgress(float progress0To1, const char* messageUtf8 = "") const noexcept {
        if (raw_ && raw_->report_progress)
            raw_->report_progress(raw_->host_ctx, progress0To1, messageUtf8 ? messageUtf8 : "");
    }

    bool PostToMainThread(std::function<void()> fn) const {
        if (!raw_ || !raw_->post_main_thread || !fn)
            return false;
        auto* heapFn = new std::function<void()>(std::move(fn));
        const int32_t rc = raw_->post_main_thread(
            raw_->host_ctx,
            [](void* ud) {
                auto* f = static_cast<std::function<void()>*>(ud);
                if (f) {
                    try { (*f)(); } catch (...) {}
                }
            },
            heapFn,
            [](void* ud) { delete static_cast<std::function<void()>*>(ud); });
        if (rc != CLAY_STATUS_OK) {
            delete heapFn;
            return false;
        }
        return true;
    }

private:
    const ClayJobContext* raw_ = nullptr;
};

class JobsHandle {
public:
    JobsHandle() = default;
    ~JobsHandle() { CancelAll(); }

    JobsHandle(const JobsHandle&) = delete;
    JobsHandle& operator=(const JobsHandle&) = delete;

    ClayJobHandle Submit(const HostContext& host,
                         const std::string& name,
                         std::function<bool(const JobContextView&, std::string&)> work,
                         std::string& error) {
        const auto* api = host.QueryInterface<ClayJobsApiV1>(
            CLAY_IFACE_JOBS_V1, CLAY_IFACE_JOBS_V1_VERSION);
        if (!api || !api->submit_job) {
            error = "Host does not support clay.jobs.v1 (requires ABI 1.10+).";
            return 0u;
        }
        using WorkFn = std::function<bool(const JobContextView&, std::string&)>;
        auto* heapWork = new WorkFn(std::move(work));

        ClayJobSubmitDesc desc{};
        desc.struct_size = sizeof(ClayJobSubmitDesc);
        desc.name_utf8 = name.c_str();
        desc.user_data = heapWork;
        desc.work = [](void* ud, const ClayJobContext* ctx, ClayErrorBuffer* err) -> int32_t {
            auto* f = static_cast<WorkFn*>(ud);
            if (!f || !ctx)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                std::string msg;
                if (!(*f)(JobContextView(ctx), msg)) {
                    clay_abi_write_error(err, msg.empty() ? "Background job failed." : msg.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(err, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(err, "Unknown exception in background job.");
                return CLAY_STATUS_ERROR;
            }
        };
        desc.cleanup = [](void* ud) { delete static_cast<WorkFn*>(ud); };

        ClayJobHandle handle = 0u;
        char errText[512]{};
        ClayErrorBuffer errBuf{errText, sizeof(errText)};
        if (api->submit_job(host.Owner(), &desc, &handle, &errBuf) != CLAY_STATUS_OK) {
            delete heapWork;
            error = errText[0] ? errText : "submit_job failed.";
            return 0u;
        }
        api_ = api;
        owner_ = host.Owner();
        handles_.push_back(handle);
        return handle;
    }

    bool Cancel(ClayJobHandle handle) {
        if (!api_ || !api_->cancel_job || !owner_ || handle == 0u)
            return false;
        return api_->cancel_job(owner_, handle) == CLAY_STATUS_OK;
    }

    bool Query(ClayJobHandle handle, ClayJobStatusView& outStatus) const {
        if (!api_ || !api_->query_job || !owner_ || handle == 0u)
            return false;
        outStatus = {};
        outStatus.struct_size = sizeof(ClayJobStatusView);
        return api_->query_job(owner_, handle, &outStatus) == CLAY_STATUS_OK;
    }

    bool PostMainThread(const HostContext& host, std::function<void()> fn) {
        const auto* api = host.QueryInterface<ClayJobsApiV1>(
            CLAY_IFACE_JOBS_V1, CLAY_IFACE_JOBS_V1_VERSION);
        if (!api || !api->post_main_thread || !fn)
            return false;
        auto* heapFn = new std::function<void()>(std::move(fn));
        const int32_t rc = api->post_main_thread(
            host.Owner(),
            [](void* ud) {
                auto* f = static_cast<std::function<void()>*>(ud);
                if (f) {
                    try { (*f)(); } catch (...) {}
                }
            },
            heapFn,
            [](void* ud) { delete static_cast<std::function<void()>*>(ud); });
        if (rc != CLAY_STATUS_OK) {
            delete heapFn;
            return false;
        }
        return true;
    }

    void CancelAll() {
        if (api_ && api_->cancel_job && owner_) {
            for (ClayJobHandle h : handles_)
                api_->cancel_job(owner_, h);
        }
        handles_.clear();
    }

private:
    const ClayJobsApiV1* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<ClayJobHandle> handles_;
};

} // namespace clay::ext
