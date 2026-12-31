/**
 * @file clay_ext/jobs.hpp
 * @brief C++20 RAII background jobs wrapper over clay_abi/clay_jobs.h
 *        ("clay.jobs", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_jobs.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/result.hpp"

#include <cstdint>
#include <exception>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct JobStatus {
    ClayJobHandle handle = CLAY_INVALID_HANDLE;
    ClayJobState state = CLAY_JOB_UNKNOWN;
    float progress = 0.0f;
    std::string message;
};

/** Borrowed view of ClayJobContext inside a running worker job. */
class JobContext {
public:
    explicit JobContext(const ClayJobContext* raw) noexcept : raw_(raw) {}

    bool Valid() const noexcept {
        return raw_ != nullptr && raw_->struct_size >= sizeof(ClayJobContext);
    }

    ClayJobHandle Handle() const noexcept {
        return Valid() ? raw_->job_handle : CLAY_INVALID_HANDLE;
    }

    bool IsCancelled() const noexcept {
        return Valid() && raw_->is_cancelled &&
               raw_->is_cancelled(raw_->host_ctx) != CLAY_FALSE;
    }

    void ReportProgress(float progress0To1,
                        const char* messageUtf8 = "") const noexcept {
        if (Valid() && raw_->report_progress) {
            raw_->report_progress(
                raw_->host_ctx, progress0To1, messageUtf8 ? messageUtf8 : "");
        }
    }

    Result<void> PostMainThread(std::function<void()> fn) const {
        if (!Valid() || !raw_->post_main_thread) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "JobContext::post_main_thread unavailable.");
        }
        if (!fn) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Main-thread callback must be non-empty.");
        }
        auto* heapFn = new std::function<void()>(std::move(fn));
        const ClayStatus st = raw_->post_main_thread(
            raw_->host_ctx,
            [](void* ud) {
                auto* f = static_cast<std::function<void()>*>(ud);
                if (f) {
                    try {
                        (*f)();
                    } catch (...) {
                    }
                }
            },
            heapFn,
            [](void* ud) { delete static_cast<std::function<void()>*>(ud); });
        if (st != CLAY_OK) {
            delete heapFn;
            return Result<void>::Fail(st, "Failed to post main-thread callback.");
        }
        return Result<void>::Success();
    }

private:
    const ClayJobContext* raw_ = nullptr;
};

/**
 * Movable RAII client for ClayJobsApi ("clay.jobs").
 * Tracks submitted job handles and requests cancellation on destruction.
 */
class Jobs {
public:
    Jobs() noexcept = default;
    explicit Jobs(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayJobsApi>(CLAY_IFACE_JOBS)),
          owner_(host.Owner()) {}

    ~Jobs() { CancelAll(); }

    Jobs(const Jobs&) = delete;
    Jobs& operator=(const Jobs&) = delete;

    Jobs(Jobs&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handles_(std::move(other.handles_)) {}

    Jobs& operator=(Jobs&& other) noexcept {
        if (this != &other) {
            CancelAll();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handles_ = std::move(other.handles_);
        }
        return *this;
    }

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayJobsApi* Raw() const noexcept { return api_; }

    Result<ClayJobHandle> Submit(
        const std::string& name,
        std::function<Result<void>(const JobContext&)> work) {
        if (!api_ || !api_->submit || !owner_) {
            return Result<ClayJobHandle>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.jobs.");
        }
        if (!work) {
            return Result<ClayJobHandle>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Job work callback must be non-empty.");
        }
        using WorkFn = std::function<Result<void>(const JobContext&)>;
        auto* heapWork = new WorkFn(std::move(work));

        ClayJobSubmitDesc desc{};
        desc.struct_size = sizeof(ClayJobSubmitDesc);
        desc.name_utf8 = name.c_str();
        desc.user_data = heapWork;
        desc.work = [](void* ud,
                       const ClayJobContext* ctx,
                       ClayErrorBuffer* err) -> ClayStatus {
            auto* f = static_cast<WorkFn*>(ud);
            if (!f || !ctx) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                auto res = (*f)(JobContext(ctx));
                if (!res) {
                    clay_write_error(
                        err,
                        res.Message().empty() ? "Background job failed."
                                              : res.Message().c_str());
                    return res.Status();
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(err, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(err, "Unknown exception in background job.");
                return CLAY_ERR_UNKNOWN;
            }
        };
        desc.cleanup = [](void* ud) { delete static_cast<WorkFn*>(ud); };

        ClayJobHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        const ClayStatus st = api_->submit(owner_, &desc, &handle, err.Raw());
        if (st != CLAY_OK) {
            delete heapWork;
            return err.FailResult<ClayJobHandle>(st, "Failed to submit background job.");
        }
        handles_.push_back(handle);
        return Result<ClayJobHandle>::Success(handle);
    }

    Result<void> Cancel(ClayJobHandle handle) const {
        if (!api_ || !api_->cancel || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.jobs.");
        }
        if (handle == CLAY_INVALID_HANDLE) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid job handle.");
        }
        const ClayStatus st = api_->cancel(owner_, handle);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to cancel job.");
    }

    Result<JobStatus> QueryStatus(ClayJobHandle handle) const {
        if (!api_ || !api_->query_status || !owner_) {
            return Result<JobStatus>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.jobs.");
        }
        if (handle == CLAY_INVALID_HANDLE) {
            return Result<JobStatus>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid job handle.");
        }
        ClayJobStatusView raw{};
        raw.struct_size = sizeof(ClayJobStatusView);
        StringByteWriter msgWriter;
        const ClayStatus st = api_->query_status(owner_, handle, &raw, msgWriter.Raw());
        if (st != CLAY_OK) {
            return Result<JobStatus>::Fail(st, "Failed to query job status.");
        }
        return Result<JobStatus>::Success(JobStatus{
            raw.handle,
            static_cast<ClayJobState>(raw.state),
            raw.progress,
            msgWriter.Take()
        });
    }

    bool IsCancelled(ClayJobHandle handle) const noexcept {
        if (!api_ || !api_->is_cancelled || !owner_ || handle == CLAY_INVALID_HANDLE) {
            return false;
        }
        ClayBool cancelled = CLAY_FALSE;
        return api_->is_cancelled(owner_, handle, &cancelled) == CLAY_OK &&
               cancelled != CLAY_FALSE;
    }

    Result<void> ReportProgress(ClayJobHandle handle,
                                float progress0To1,
                                const char* messageUtf8 = "") const {
        if (!api_ || !api_->report_progress || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.jobs.");
        }
        const ClayStatus st = api_->report_progress(
            owner_, handle, progress0To1, messageUtf8 ? messageUtf8 : "");
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to report job progress.");
    }

    Result<void> PostMainThread(std::function<void()> fn) const {
        if (!api_ || !api_->post_main_thread || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.jobs.");
        }
        if (!fn) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Main-thread callback must be non-empty.");
        }
        auto* heapFn = new std::function<void()>(std::move(fn));
        const ClayStatus st = api_->post_main_thread(
            owner_,
            [](void* ud) {
                auto* f = static_cast<std::function<void()>*>(ud);
                if (f) {
                    try {
                        (*f)();
                    } catch (...) {
                    }
                }
            },
            heapFn,
            [](void* ud) { delete static_cast<std::function<void()>*>(ud); });
        if (st != CLAY_OK) {
            delete heapFn;
            return Result<void>::Fail(st, "Failed to post main-thread callback.");
        }
        return Result<void>::Success();
    }

    Result<bool> Wait(ClayJobHandle handle,
                      uint32_t timeoutMs = 0xFFFFFFFFu) const {
        if (!api_ || !api_->wait || !owner_) {
            return Result<bool>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.jobs::wait.");
        }
        ClayBool finished = CLAY_FALSE;
        const ClayStatus st = api_->wait(owner_, handle, timeoutMs, &finished);
        if (st != CLAY_OK) {
            return Result<bool>::Fail(st, "Failed to wait for job.");
        }
        return Result<bool>::Success(finished != CLAY_FALSE);
    }

    void CancelAll() noexcept {
        if (api_ && api_->cancel && owner_) {
            for (ClayJobHandle h : handles_) {
                if (h != CLAY_INVALID_HANDLE) {
                    (void)api_->cancel(owner_, h);
                }
            }
        }
        handles_.clear();
    }

private:
    const ClayJobsApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<ClayJobHandle> handles_;
};

} // namespace clay::ext
