/**
 * @file clay_ext/timeline.hpp
 * @brief C++20 RAII wrapper over clay_abi/clay_timeline.h
 *        ("clay.timeline", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_timeline.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct TimelineState {
    double currentFrame = 0.0;
    double currentTimeSeconds = 0.0;
    double startFrame = 0.0;
    double endFrame = 0.0;
    double fps = 24.0;
    double timeCodesPerSecond = 24.0;
    double deltaTimeSeconds = 0.0;
    uint64_t timelineRevision = 0u;
    uint32_t substepIndex = 0u;
    uint32_t substepCount = 1u;
    bool isPlaying = false;
    bool isScrubbing = false;
    bool isDiscontinuity = false;
    bool isOfflineRender = false;

    static TimelineState FromRaw(const ClayTimelineState& raw) noexcept {
        TimelineState out;
        out.currentFrame = raw.current_frame;
        out.currentTimeSeconds = raw.current_time_seconds;
        out.startFrame = raw.start_frame;
        out.endFrame = raw.end_frame;
        out.fps = raw.fps;
        out.timeCodesPerSecond = raw.time_codes_per_second;
        out.deltaTimeSeconds = raw.delta_time_seconds;
        out.timelineRevision = raw.timeline_revision;
        out.substepIndex = raw.substep_index;
        out.substepCount = raw.substep_count;
        out.isPlaying = raw.is_playing != CLAY_FALSE;
        out.isScrubbing = raw.is_scrubbing != CLAY_FALSE;
        out.isDiscontinuity = raw.is_discontinuity != CLAY_FALSE;
        out.isOfflineRender = raw.is_offline_render != CLAY_FALSE;
        return out;
    }
};

struct TimelineCacheRangeSpec {
    std::string cacheId;
    std::string displayName;
    int32_t startFrame = 0;
    int32_t endFrame = 0;
    std::vector<ClayTimelineFrameRange> validRanges;
    std::vector<uint8_t> validFrameBitmap;
    Color4 barColor{0.0f, 0.0f, 0.0f, 0.0f};
};

/** Movable RAII handle managing one reported simulation cache bar in the Timeline. */
class TimelineCacheBar {
public:
    TimelineCacheBar() noexcept = default;
    TimelineCacheBar(const ClayTimelineApi* api,
                     ClayOwnerToken owner,
                     std::string cacheId) noexcept
        : api_(api), owner_(owner), cacheId_(std::move(cacheId)) {}

    ~TimelineCacheBar() { Clear(); }

    TimelineCacheBar(const TimelineCacheBar&) = delete;
    TimelineCacheBar& operator=(const TimelineCacheBar&) = delete;

    TimelineCacheBar(TimelineCacheBar&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          cacheId_(std::move(other.cacheId_)) {}

    TimelineCacheBar& operator=(TimelineCacheBar&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            cacheId_ = std::move(other.cacheId_);
        }
        return *this;
    }

    bool Active() const noexcept { return api_ != nullptr && !cacheId_.empty(); }
    explicit operator bool() const noexcept { return Active(); }
    const std::string& CacheId() const noexcept { return cacheId_; }

    void Clear() noexcept {
        if (api_ && api_->clear_cache_range && owner_ && !cacheId_.empty()) {
            (void)api_->clear_cache_range(owner_, cacheId_.c_str());
        }
        cacheId_.clear();
        api_ = nullptr;
        owner_ = nullptr;
    }

private:
    const ClayTimelineApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::string cacheId_;
};

/** Client wrapping ClayTimelineApi ("clay.timeline"). */
class Timeline {
public:
    Timeline() noexcept = default;
    explicit Timeline(const HostContext& host) noexcept
        : owner_(host.Owner()),
          api_(host.QueryInterface<ClayTimelineApi>(CLAY_IFACE_TIMELINE)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayTimelineApi* Raw() const noexcept { return api_; }

    Result<TimelineState> GetState(ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->get_state) {
            return Result<TimelineState>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        ClayTimelineState raw{};
        raw.struct_size = sizeof(ClayTimelineState);
        const ClayStatus st = api_->get_state(ctx, &raw);
        if (st != CLAY_OK) {
            return Result<TimelineState>::Fail(st, "Failed to query timeline state.");
        }
        return Result<TimelineState>::Success(TimelineState::FromRaw(raw));
    }

    Result<void> SetFrame(double frame, ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->set_frame) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        const ClayStatus st = api_->set_frame(ctx, frame);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to set timeline frame.");
    }

    Result<void> SetRange(double startFrame,
                          double endFrame,
                          ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->set_range) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        const ClayStatus st = api_->set_range(ctx, startFrame, endFrame);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to set timeline range.");
    }

    Result<void> SetFps(double fps, ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->set_fps) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        const ClayStatus st = api_->set_fps(ctx, fps);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to set timeline FPS.");
    }

    Result<void> SetPlaying(bool playing, ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->set_playing) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        const ClayStatus st = api_->set_playing(ctx, playing ? CLAY_TRUE : CLAY_FALSE);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to update playback state.");
    }

    Result<void> StepFrames(double deltaFrames,
                            ClayCommandContext* ctx = nullptr) const {
        if (!api_ || !api_->step_frames) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        const ClayStatus st = api_->step_frames(ctx, deltaFrames);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to step timeline frames.");
    }

    Result<void> ReportCacheRange(const TimelineCacheRangeSpec& spec) const {
        if (!api_ || !api_->report_cache_range || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        ClayTimelineCacheRangeDesc desc{};
        desc.struct_size = sizeof(ClayTimelineCacheRangeDesc);
        desc.cache_id = spec.cacheId.c_str();
        desc.display_name =
            spec.displayName.empty() ? spec.cacheId.c_str() : spec.displayName.c_str();
        desc.start_frame = spec.startFrame;
        desc.end_frame = spec.endFrame;
        desc.valid_ranges =
            spec.validRanges.empty() ? nullptr : spec.validRanges.data();
        desc.valid_range_count = static_cast<uint32_t>(spec.validRanges.size());
        desc.valid_frame_bitmap =
            spec.validFrameBitmap.empty() ? nullptr : spec.validFrameBitmap.data();
        desc.valid_frame_bitmap_bytes =
            static_cast<uint64_t>(spec.validFrameBitmap.size());
        desc.bar_color = spec.barColor;

        ErrorScope err;
        const ClayStatus st = api_->report_cache_range(owner_, &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to report timeline cache range.");
        }
        return Result<void>::Success();
    }

    Result<TimelineCacheBar> AcquireCacheBar(const TimelineCacheRangeSpec& spec) const {
        auto res = ReportCacheRange(spec);
        if (!res) {
            return Result<TimelineCacheBar>::Fail(res.Error());
        }
        return Result<TimelineCacheBar>::Success(
            TimelineCacheBar(api_, owner_, spec.cacheId));
    }

    Result<void> ClearCacheRange(const char* cacheIdOrNull = nullptr) const {
        if (!api_ || !api_->clear_cache_range || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.timeline.");
        }
        const ClayStatus st = api_->clear_cache_range(owner_, cacheIdOrNull);
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to clear timeline cache range.");
    }

private:
    ClayOwnerToken owner_ = nullptr;
    const ClayTimelineApi* api_ = nullptr;
};

} // namespace clay::ext
