/**
 * @file clay_ext/curves.hpp
 * @brief C++20 RAII wrapper over clay_abi/clay_curves.h
 *        ("clay.curves", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_curves.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"
#include "clay_ext/variant.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct BasisCurvesData {
    std::vector<int32_t> curveVertexCounts;
    std::vector<Vec3> points;
    std::vector<float> widths;
    std::vector<Vec3> normals;
    ClayCurveType curveType = CLAY_CURVE_TYPE_LINEAR;
    ClayCurveBasis basis = CLAY_CURVE_BASIS_CATMULL_ROM;
    ClayCurveWrap wrap = CLAY_CURVE_WRAP_NONPERIODIC;

    bool Empty() const noexcept {
        return curveVertexCounts.empty() || points.empty();
    }
};

struct CurveRailSamples {
    std::vector<Vec3> points;
    std::vector<Vec3> tangents;
    std::vector<Vec3> normals;
    std::vector<Vec3> binormals;
    std::vector<float> parameters;
    std::vector<float> distances;
    float totalLength = 0.0f;
};

struct CurveHit {
    bool hit = false;
    uint32_t curveIndex = CLAY_INVALID_INDEX;
    uint32_t segmentIndex = CLAY_INVALID_INDEX;
    float parameterT = 0.0f;
    float distance = 0.0f;
    Vec3 point{};
    Vec3 tangent{};

    static CurveHit FromRaw(const ClayCurveHit& raw) noexcept {
        return CurveHit{
            raw.hit != CLAY_FALSE,
            raw.curve_index,
            raw.segment_index,
            raw.parameter_t,
            raw.distance,
            Vec3(raw.point),
            Vec3(raw.tangent)
        };
    }
};

struct CurveCvHit {
    uint32_t curveIndex = CLAY_INVALID_INDEX;
    uint32_t cvIndex = CLAY_INVALID_INDEX;
    uint32_t flatPointIndex = CLAY_INVALID_INDEX;
    float distance = 0.0f;
    Vec3 position{};
};

namespace detail {

inline ClayStatus CLAY_EXT_CALL CopyBasisCurves(void* ud,
                                                const ClayBasisCurvesView* view) {
    auto* dst = static_cast<BasisCurvesData*>(ud);
    if (!dst || !view) {
        return CLAY_ERR_INVALID_ARGUMENT;
    }
    dst->curveType = static_cast<ClayCurveType>(view->curve_type);
    dst->basis = static_cast<ClayCurveBasis>(view->basis);
    dst->wrap = static_cast<ClayCurveWrap>(view->wrap);
    dst->curveVertexCounts.clear();
    if (view->curve_vertex_counts && view->curve_count > 0u) {
        dst->curveVertexCounts.assign(
            view->curve_vertex_counts, view->curve_vertex_counts + view->curve_count);
    }
    dst->points.clear();
    if (view->points && view->point_count > 0u) {
        dst->points.reserve(view->point_count);
        for (uint32_t i = 0; i < view->point_count; ++i) {
            dst->points.emplace_back(view->points[i]);
        }
    }
    dst->widths.clear();
    if (view->widths && view->width_count > 0u) {
        dst->widths.assign(view->widths, view->widths + view->width_count);
    }
    dst->normals.clear();
    if (view->normals && view->normal_count > 0u) {
        dst->normals.reserve(view->normal_count);
        for (uint32_t i = 0; i < view->normal_count; ++i) {
            dst->normals.emplace_back(view->normals[i]);
        }
    }
    return CLAY_OK;
}

} // namespace detail

/** Movable RAII handle for a live undo-tracked curve editing session. */
class CurveEditSession {
public:
    CurveEditSession() noexcept = default;
    CurveEditSession(const ClayCurvesApi* api,
                     ClayCurveEditSession* session) noexcept
        : api_(api), session_(session) {}

    ~CurveEditSession() { Cancel(); }

    CurveEditSession(const CurveEditSession&) = delete;
    CurveEditSession& operator=(const CurveEditSession&) = delete;

    CurveEditSession(CurveEditSession&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          session_(std::exchange(other.session_, nullptr)) {}

    CurveEditSession& operator=(CurveEditSession&& other) noexcept {
        if (this != &other) {
            Cancel();
            api_ = std::exchange(other.api_, nullptr);
            session_ = std::exchange(other.session_, nullptr);
        }
        return *this;
    }

    bool Valid() const noexcept { return session_ != nullptr; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayCurveEditSession* Raw() const noexcept { return session_; }

    Result<void> Commit() {
        if (!api_ || !api_->commit_edit_session || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "CurveEditSession is not active.");
        }
        ClayCurveEditSession* s = std::exchange(session_, nullptr);
        ErrorScope err;
        const ClayStatus st = api_->commit_edit_session(s, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to commit curve edit session.");
        }
        return Result<void>::Success();
    }

    void Cancel() noexcept {
        if (api_ && api_->cancel_edit_session && session_) {
            api_->cancel_edit_session(session_);
        }
        session_ = nullptr;
        api_ = nullptr;
    }

    Result<BasisCurvesData> ReadCurves() const {
        if (!api_ || !api_->session_read_curves || !session_) {
            return Result<BasisCurvesData>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        BasisCurvesData out;
        const ClayStatus st =
            api_->session_read_curves(session_, &out, &detail::CopyBasisCurves);
        if (st != CLAY_OK) {
            return Result<BasisCurvesData>::Fail(st, "Failed to read session curves.");
        }
        return Result<BasisCurvesData>::Success(std::move(out));
    }

    Result<void> SetPointsSparse(std::span<const uint32_t> flatPointIndices,
                                 std::span<const Vec3> positions) const {
        if (!api_ || !api_->session_set_points_sparse || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        const size_t n = std::min(flatPointIndices.size(), positions.size());
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            rawPos.push_back(positions[i]);
        }
        ErrorScope err;
        const ClayStatus st = api_->session_set_points_sparse(
            session_, flatPointIndices.data(), rawPos.data(),
            static_cast<uint64_t>(n), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to set curve CV positions.");
        }
        return Result<void>::Success();
    }

    Result<uint32_t> InsertCv(uint32_t curveIndex,
                              uint32_t segmentIndex,
                              float parameterT,
                              Vec3 position) const {
        if (!api_ || !api_->session_insert_cv || !session_) {
            return Result<uint32_t>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        uint32_t flatIdx = CLAY_INVALID_INDEX;
        ErrorScope err;
        const ClayStatus st = api_->session_insert_cv(
            session_, curveIndex, segmentIndex, parameterT, position, &flatIdx, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<uint32_t>(st, "Failed to insert curve CV.");
        }
        return Result<uint32_t>::Success(flatIdx);
    }

    Result<void> DeleteCvs(std::span<const uint32_t> flatPointIndices) const {
        if (!api_ || !api_->session_delete_cvs || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        ErrorScope err;
        const ClayStatus st = api_->session_delete_cvs(
            session_, flatPointIndices.data(),
            static_cast<uint64_t>(flatPointIndices.size()), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to delete curve CVs.");
        }
        return Result<void>::Success();
    }

    Result<uint32_t> AddCurve(std::span<const Vec3> points,
                              std::span<const float> widths = {}) const {
        if (!api_ || !api_->session_add_curve || !session_) {
            return Result<uint32_t>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        std::vector<ClayVec3> rawPts;
        rawPts.reserve(points.size());
        for (const Vec3& p : points) {
            rawPts.push_back(p);
        }
        uint32_t curveIdx = CLAY_INVALID_INDEX;
        ErrorScope err;
        const ClayStatus st = api_->session_add_curve(
            session_, rawPts.data(), static_cast<uint32_t>(rawPts.size()),
            widths.empty() ? nullptr : widths.data(), &curveIdx, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<uint32_t>(st, "Failed to add curve.");
        }
        return Result<uint32_t>::Success(curveIdx);
    }

    Result<void> RemoveCurves(std::span<const uint32_t> curveIndices) const {
        if (!api_ || !api_->session_remove_curves || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        ErrorScope err;
        const ClayStatus st = api_->session_remove_curves(
            session_, curveIndices.data(),
            static_cast<uint32_t>(curveIndices.size()), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to remove curves.");
        }
        return Result<void>::Success();
    }

    Result<void> ResampleCurve(uint32_t curveIndex, uint32_t targetCvCount) const {
        if (!api_ || !api_->session_resample_curve || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        ErrorScope err;
        const ClayStatus st = api_->session_resample_curve(
            session_, curveIndex, targetCvCount, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to resample curve.");
        }
        return Result<void>::Success();
    }

    Result<void> ReverseCurve(uint32_t curveIndex) const {
        if (!api_ || !api_->session_reverse_curve || !session_) {
            return Result<void>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        ErrorScope err;
        const ClayStatus st = api_->session_reverse_curve(session_, curveIndex, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to reverse curve.");
        }
        return Result<void>::Success();
    }

    Result<uint32_t> SplitCurve(uint32_t curveIndex, uint32_t splitCvIndex) const {
        if (!api_ || !api_->session_split_curve || !session_) {
            return Result<uint32_t>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        uint32_t newCurveIdx = CLAY_INVALID_INDEX;
        ErrorScope err;
        const ClayStatus st = api_->session_split_curve(
            session_, curveIndex, splitCvIndex, &newCurveIdx, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<uint32_t>(st, "Failed to split curve.");
        }
        return Result<uint32_t>::Success(newCurveIdx);
    }

    Result<uint32_t> JoinCurves(uint32_t curveA, uint32_t curveB) const {
        if (!api_ || !api_->session_join_curves || !session_) {
            return Result<uint32_t>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveEditSession.");
        }
        uint32_t joinedIdx = CLAY_INVALID_INDEX;
        ErrorScope err;
        const ClayStatus st = api_->session_join_curves(
            session_, curveA, curveB, &joinedIdx, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<uint32_t>(st, "Failed to join curves.");
        }
        return Result<uint32_t>::Success(joinedIdx);
    }

private:
    const ClayCurvesApi* api_ = nullptr;
    ClayCurveEditSession* session_ = nullptr;
};

/** Movable RAII handle for an acquired ClayCurveBvhHandle. */
class CurveBvh {
public:
    CurveBvh() noexcept = default;
    CurveBvh(const ClayCurvesApi* api,
             ClayOwnerToken owner,
             ClayCurveBvhHandle handle) noexcept
        : api_(api), owner_(owner), handle_(handle) {}

    ~CurveBvh() { Release(); }

    CurveBvh(const CurveBvh&) = delete;
    CurveBvh& operator=(const CurveBvh&) = delete;

    CurveBvh(CurveBvh&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    CurveBvh& operator=(CurveBvh&& other) noexcept {
        if (this != &other) {
            Release();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept { return handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayCurveBvhHandle Raw() const noexcept { return handle_; }

    void Release() noexcept {
        if (api_ && api_->release_curve_bvh && handle_ != CLAY_INVALID_HANDLE) {
            api_->release_curve_bvh(owner_, handle_);
        }
        handle_ = CLAY_INVALID_HANDLE;
        api_ = nullptr;
        owner_ = nullptr;
    }

    Result<CurveHit> ClosestPoint(
        Vec3 queryPoint,
        float maxDistance = std::numeric_limits<float>::max()) const {
        if (!api_ || !api_->bvh_closest_point || handle_ == CLAY_INVALID_HANDLE) {
            return Result<CurveHit>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveBvh.");
        }
        ClayCurveHit raw{};
        raw.struct_size = sizeof(ClayCurveHit);
        const ClayStatus st =
            api_->bvh_closest_point(handle_, queryPoint, maxDistance, &raw);
        if (st != CLAY_OK) {
            return Result<CurveHit>::Fail(st, "Curve BVH closest point query failed.");
        }
        return Result<CurveHit>::Success(CurveHit::FromRaw(raw));
    }

    Result<CurveHit> Raycast(const Ray& ray, float tubeRadius = 0.02f) const {
        if (!api_ || !api_->bvh_raycast || handle_ == CLAY_INVALID_HANDLE) {
            return Result<CurveHit>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveBvh.");
        }
        ClayCurveHit raw{};
        raw.struct_size = sizeof(ClayCurveHit);
        const ClayStatus st = api_->bvh_raycast(handle_, ray, tubeRadius, &raw);
        if (st != CLAY_OK) {
            return Result<CurveHit>::Fail(st, "Curve BVH raycast failed.");
        }
        return Result<CurveHit>::Success(CurveHit::FromRaw(raw));
    }

    Result<std::vector<CurveCvHit>> QueryCvsInSphere(Vec3 center, float radius) const {
        if (!api_ || !api_->bvh_query_cvs_in_sphere || handle_ == CLAY_INVALID_HANDLE) {
            return Result<std::vector<CurveCvHit>>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Invalid CurveBvh.");
        }
        std::vector<CurveCvHit> out;
        auto visitor = [](void* ud, const ClayCurveCvHit* hits, uint64_t count) -> ClayStatus {
            auto* dst = static_cast<std::vector<CurveCvHit>*>(ud);
            dst->clear();
            dst->reserve(static_cast<size_t>(count));
            for (uint64_t i = 0; i < count; ++i) {
                dst->push_back(CurveCvHit{
                    hits[i].curve_index,
                    hits[i].cv_index,
                    hits[i].flat_point_index,
                    hits[i].distance,
                    Vec3(hits[i].position)
                });
            }
            return CLAY_OK;
        };
        const ClayStatus st =
            api_->bvh_query_cvs_in_sphere(handle_, center, radius, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<std::vector<CurveCvHit>>::Fail(
                st, "Curve BVH sphere CV query failed.");
        }
        return Result<std::vector<CurveCvHit>>::Success(std::move(out));
    }

private:
    const ClayCurvesApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClayCurveBvhHandle handle_ = CLAY_INVALID_HANDLE;
};

/** Client wrapping ClayCurvesApi ("clay.curves"). */
class Curves {
public:
    Curves() noexcept = default;
    explicit Curves(const HostContext& host) noexcept
        : owner_(host.Owner()),
          api_(host.QueryInterface<ClayCurvesApi>(CLAY_IFACE_CURVES)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayCurvesApi* Raw() const noexcept { return api_; }

    Result<BasisCurvesData> ReadBasisCurves(
        ClayCommandContext* ctx,
        const char* primPath,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->read_basis_curves) {
            return Result<BasisCurvesData>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        BasisCurvesData out;
        ErrorScope err;
        const ClayStatus st = api_->read_basis_curves(
            ctx, primPath,
            timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
            timeCode.value_or(0.0),
            &out, &detail::CopyBasisCurves, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<BasisCurvesData>(st, "Failed to read basis curves.");
        }
        return Result<BasisCurvesData>::Success(std::move(out));
    }

    Result<void> WriteBasisCurves(
        ClayCommandContext* ctx,
        const char* primPath,
        const BasisCurvesData& curves,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->write_basis_curves) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        std::vector<ClayVec3> rawPts;
        std::vector<ClayVec3> rawNormals;
        const ClayBasisCurvesView view = BuildCurvesView(curves, rawPts, rawNormals);
        ErrorScope err;
        const ClayStatus st = api_->write_basis_curves(
            ctx, primPath, &view,
            timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
            timeCode.value_or(0.0), err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write basis curves.");
        }
        return Result<void>::Success();
    }

    Result<VariantValue> ReadCurvePrimvar(
        ClayCommandContext* ctx,
        const char* primPath,
        const char* primvarName,
        std::optional<double> timeCode = std::nullopt) const {
        if (!api_ || !api_->read_curve_primvar) {
            return Result<VariantValue>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        VariantValue out;
        auto visitor = [](void* ud, const ClayVariantView* val) -> ClayStatus {
            if (!ud || !val) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            *static_cast<VariantValue*>(ud) = VariantValue::FromView(*val);
            return CLAY_OK;
        };
        const ClayStatus st = api_->read_curve_primvar(
            ctx, primPath, primvarName,
            timeCode.has_value() ? CLAY_TRUE : CLAY_FALSE,
            timeCode.value_or(0.0),
            &out, +visitor);
        if (st != CLAY_OK) {
            return Result<VariantValue>::Fail(st, "Failed to read curve primvar.");
        }
        return Result<VariantValue>::Success(std::move(out));
    }

    Result<void> WriteCurvePrimvar(ClayCommandContext* ctx,
                                   const char* primPath,
                                   const char* primvarName,
                                   ClayPrimvarDomain domain,
                                   const VariantValue& value,
                                   uint32_t elementSize = 1u) const {
        if (!api_ || !api_->write_curve_primvar) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        ErrorScope err;
        const ClayStatus st = value.WithView([&](const ClayVariantView& view) {
            return api_->write_curve_primvar(
                ctx, primPath, primvarName,
                static_cast<uint32_t>(domain), elementSize, &view, err.Raw());
        });
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write curve primvar.");
        }
        return Result<void>::Success();
    }

    Result<void> PreviewBasisCurves(ClayCommandContext* ctx,
                                    const char* primPath,
                                    const BasisCurvesData& curves) const {
        if (!api_ || !api_->preview_basis_curves || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        std::vector<ClayVec3> rawPts;
        std::vector<ClayVec3> rawNormals;
        const ClayBasisCurvesView view = BuildCurvesView(curves, rawPts, rawNormals);
        ErrorScope err;
        const ClayStatus st =
            api_->preview_basis_curves(owner_, ctx, primPath, &view, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to publish curve preview.");
        }
        return Result<void>::Success();
    }

    Result<void> ClearBasisCurvesPreview(ClayCommandContext* ctx,
                                         const char* primPathOrNull = nullptr) const {
        if (!api_ || !api_->clear_basis_curves_preview || !owner_) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        const ClayStatus st =
            api_->clear_basis_curves_preview(owner_, ctx, primPathOrNull);
        return st == CLAY_OK
                   ? Result<void>::Success()
                   : Result<void>::Fail(st, "Failed to clear curve preview.");
    }

    Result<CurveEditSession> BeginEditSession(ClayCommandContext* ctx,
                                              const char* primPath,
                                              const char* editName) const {
        if (!api_ || !api_->begin_edit_session || !owner_) {
            return Result<CurveEditSession>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        ClayCurveEditSession* rawSession = nullptr;
        ErrorScope err;
        const ClayStatus st = api_->begin_edit_session(
            owner_, ctx, primPath, editName, &rawSession, err.Raw());
        if (st != CLAY_OK || !rawSession) {
            return err.FailResult<CurveEditSession>(
                st, "Failed to begin curve edit session.");
        }
        return Result<CurveEditSession>::Success(CurveEditSession(api_, rawSession));
    }

    Result<CurveRailSamples> SampleCurveRail(
        ClayCommandContext* ctx,
        const ClayCurveRailInput& rail,
        const ClayCurveRailSampling& sampling) const {
        if (!api_ || !api_->sample_curve_rail) {
            return Result<CurveRailSamples>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        CurveRailSamples out;
        auto visitor = [](void* ud, const ClayCurveSampleView* view) -> ClayStatus {
            auto* dst = static_cast<CurveRailSamples*>(ud);
            if (!dst || !view) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            dst->totalLength = view->total_length;
            const size_t n = static_cast<size_t>(view->count);
            dst->points.clear();
            dst->tangents.clear();
            dst->normals.clear();
            dst->binormals.clear();
            dst->parameters.clear();
            dst->distances.clear();
            if (view->points && n > 0u) {
                dst->points.reserve(n);
                for (size_t i = 0; i < n; ++i) {
                    dst->points.emplace_back(view->points[i]);
                }
            }
            if (view->tangents && n > 0u) {
                dst->tangents.reserve(n);
                for (size_t i = 0; i < n; ++i) {
                    dst->tangents.emplace_back(view->tangents[i]);
                }
            }
            if (view->normals && n > 0u) {
                dst->normals.reserve(n);
                for (size_t i = 0; i < n; ++i) {
                    dst->normals.emplace_back(view->normals[i]);
                }
            }
            if (view->binormals && n > 0u) {
                dst->binormals.reserve(n);
                for (size_t i = 0; i < n; ++i) {
                    dst->binormals.emplace_back(view->binormals[i]);
                }
            }
            if (view->parameters && n > 0u) {
                dst->parameters.assign(view->parameters, view->parameters + n);
            }
            if (view->distances && n > 0u) {
                dst->distances.assign(view->distances, view->distances + n);
            }
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->sample_curve_rail(
            ctx, &rail, &sampling, &out, +visitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<CurveRailSamples>(st, "Failed to sample curve rail.");
        }
        return Result<CurveRailSamples>::Success(std::move(out));
    }

    Result<CurveBvh> AcquireCurveBvh(ClayCommandContext* ctx,
                                     const char* primPath,
                                     bool worldSpace = true) const {
        if (!api_ || !api_->acquire_curve_bvh || !owner_) {
            return Result<CurveBvh>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.curves.");
        }
        ClayCurveBvhHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        const ClayStatus st = api_->acquire_curve_bvh(
            owner_, ctx, primPath, worldSpace ? CLAY_TRUE : CLAY_FALSE,
            &handle, err.Raw());
        if (st != CLAY_OK || handle == CLAY_INVALID_HANDLE) {
            return err.FailResult<CurveBvh>(st, "Failed to acquire curve BVH.");
        }
        return Result<CurveBvh>::Success(CurveBvh(api_, owner_, handle));
    }

    struct ResolvedPayloadRail {
        ClayCurveRailInterpolation interpolation = CLAY_CURVE_INTERP_LINEAR;
        bool closed = false;
        bool hasReferenceFrame = false;
        ClayCurveRailReferenceFrame referenceFrame{};
        std::vector<Vec3> controlPoints;
        std::string valueHash;
    };

    Result<ResolvedPayloadRail> ReadPayloadRail(ClayCommandContext* ctx,
                                                const char* payloadRef) const {
        if (!api_ || !api_->read_payload_rail) {
            return Result<ResolvedPayloadRail>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host clay.curves does not provide read_payload_rail.");
        }
        if (!payloadRef || !*payloadRef) {
            return Result<ResolvedPayloadRail>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "payloadRef must be non-empty.");
        }
        ResolvedPayloadRail out;
        auto visitor = [](void* ud, const ClayCurveRailView* view) -> ClayStatus {
            if (!ud || !view || view->struct_size < sizeof(ClayCurveRailView)) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            auto* dst = static_cast<ResolvedPayloadRail*>(ud);
            dst->interpolation = static_cast<ClayCurveRailInterpolation>(view->interpolation);
            dst->closed = view->closed != CLAY_FALSE;
            dst->hasReferenceFrame = view->has_reference_frame != CLAY_FALSE;
            dst->referenceFrame = view->reference_frame;
            dst->valueHash = view->value_hash_utf8 ? view->value_hash_utf8 : "";
            dst->controlPoints.clear();
            if (view->control_points && view->control_point_count > 0u) {
                dst->controlPoints.reserve(static_cast<size_t>(view->control_point_count));
                for (uint64_t i = 0u; i < view->control_point_count; ++i) {
                    dst->controlPoints.emplace_back(view->control_points[i]);
                }
            }
            return CLAY_OK;
        };
        ErrorScope err;
        const ClayStatus st = api_->read_payload_rail(ctx, payloadRef, &out, +visitor, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<ResolvedPayloadRail>(st, "read_payload_rail failed.");
        }
        return Result<ResolvedPayloadRail>::Success(std::move(out));
    }

private:
    static ClayBasisCurvesView BuildCurvesView(const BasisCurvesData& curves,
                                               std::vector<ClayVec3>& rawPts,
                                               std::vector<ClayVec3>& rawNormals) {
        rawPts.clear();
        rawPts.reserve(curves.points.size());
        for (const Vec3& p : curves.points) {
            rawPts.push_back(p);
        }
        rawNormals.clear();
        rawNormals.reserve(curves.normals.size());
        for (const Vec3& n : curves.normals) {
            rawNormals.push_back(n);
        }
        ClayBasisCurvesView view{};
        view.struct_size = sizeof(ClayBasisCurvesView);
        view.curve_vertex_counts =
            curves.curveVertexCounts.empty() ? nullptr : curves.curveVertexCounts.data();
        view.curve_count = static_cast<uint32_t>(curves.curveVertexCounts.size());
        view.points = rawPts.empty() ? nullptr : rawPts.data();
        view.point_count = static_cast<uint32_t>(rawPts.size());
        view.widths = curves.widths.empty() ? nullptr : curves.widths.data();
        view.width_count = static_cast<uint32_t>(curves.widths.size());
        view.normals = rawNormals.empty() ? nullptr : rawNormals.data();
        view.normal_count = static_cast<uint32_t>(rawNormals.size());
        view.curve_type = static_cast<uint32_t>(curves.curveType);
        view.basis = static_cast<uint32_t>(curves.basis);
        view.wrap = static_cast<uint32_t>(curves.wrap);
        return view;
    }

    ClayOwnerToken owner_ = nullptr;
    const ClayCurvesApi* api_ = nullptr;
};

} // namespace clay::ext
