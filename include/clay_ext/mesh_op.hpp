/**
 * @file clay_ext/mesh_op.hpp
 * @brief C++20 RAII procedural mesh operator wrapper over clay_abi/clay_mesh_op.h
 *        ("clay.mesh_op", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_mesh_op.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"
#include "clay_ext/variant.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct MeshOpBuffer {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;

    bool Empty() const noexcept {
        return positions.empty() || faceVertexCounts.empty();
    }
    void Clear() noexcept {
        positions.clear();
        faceVertexCounts.clear();
        faceVertexIndices.clear();
    }
};

struct MeshOpUvSetData {
    std::string name = "st";
    std::vector<Vec2> values;
    std::vector<int32_t> loopIndices;
};

struct MeshOpPrimvarData {
    std::string name;
    ClayPrimvarDomain domain = CLAY_PRIMVAR_DOMAIN_VERTEX;
    ClayMeshOpPrimvarValueType valueType = CLAY_MESH_OP_PRIMVAR_FLOAT;
    uint32_t componentCount = 1u;
    std::vector<float> floatValues;
    std::vector<int32_t> intValues;
};

/** Full mesh payload including corner normals, colors, multi-UVs, and primvars. */
struct MeshOpRichMeshBuffer {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<Vec3> cornerNormals;
    std::vector<Vec4> colors;
    bool colorsFaceVarying = false;
    std::vector<MeshOpUvSetData> uvSets;
    std::vector<MeshOpPrimvarData> primvars;
};

struct MeshOpUvSetBuffer {
    std::string name;
    std::vector<Vec2> values;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<int32_t> loopIndices;

    bool Empty() const noexcept {
        return values.empty() || faceVertexCounts.empty();
    }
    void Clear() noexcept {
        name.clear();
        values.clear();
        faceVertexCounts.clear();
        loopIndices.clear();
    }
};

struct MeshOpCorrespondenceMesh {
    std::vector<Vec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;

    bool resetAttributes = false;
    bool updateNormals = true;
    bool recalculateSmoothNormals = false;
    float smoothNormalAngleDegrees = 180.0f;

    std::vector<uint32_t> vertexSourceOffsets;
    std::vector<ClayMeshOpWeightedSource> vertexSources;
    std::vector<int32_t> faceSources;
    std::vector<int32_t> cornerSources;
    std::vector<Mat4> faceTransforms;
    std::vector<Mat4> vertexTransforms;
};

class MeshOpParams {
public:
    explicit MeshOpParams(ClayMeshOpParamReader reader) noexcept : reader_(reader) {}

    std::string String(const char* name, const char* fallback = "") const {
        if (!reader_.handle || !reader_.read_string) {
            return fallback ? fallback : "";
        }
        StringByteWriter writer;
        if (reader_.read_string(reader_.handle, name, fallback, writer.Raw()) != CLAY_OK) {
            return fallback ? fallback : "";
        }
        return writer.Take();
    }

    double Number(const char* name, double fallback = 0.0) const noexcept {
        return (reader_.handle && reader_.read_number)
                   ? reader_.read_number(reader_.handle, name, fallback)
                   : fallback;
    }

    int64_t Int(const char* name, int64_t fallback = 0) const noexcept {
        return (reader_.handle && reader_.read_int)
                   ? reader_.read_int(reader_.handle, name, fallback)
                   : fallback;
    }

    bool Bool(const char* name, bool fallback = false) const noexcept {
        return (reader_.handle && reader_.read_bool)
                   ? reader_.read_bool(
                         reader_.handle, name, fallback ? CLAY_TRUE : CLAY_FALSE) !=
                         CLAY_FALSE
                   : fallback;
    }

    uint64_t ValueSignature() const noexcept {
        return (reader_.handle && reader_.get_value_signature)
                   ? reader_.get_value_signature(reader_.handle)
                   : 0u;
    }

    VariantValue ReadVariant(const char* name) const {
        VariantValue out;
        if (!reader_.handle || !reader_.read_variant || !name) {
            return out;
        }
        auto visitor = [](void* ud, const ClayVariantView* val) -> ClayStatus {
            if (ud && val) {
                *static_cast<VariantValue*>(ud) = VariantValue::FromView(*val);
            }
            return CLAY_OK;
        };
        (void)reader_.read_variant(reader_.handle, name, &out, +visitor);
        return out;
    }

    std::vector<std::string> StringArray(const char* name) const {
        const VariantValue v = ReadVariant(name);
        if (const auto* arr = v.TryAs<std::vector<std::string>>()) {
            return *arr;
        }
        return {};
    }

    std::vector<int32_t> IntArray(const char* name) const {
        const VariantValue v = ReadVariant(name);
        if (const auto* arr = v.TryAs<std::vector<int32_t>>()) {
            return *arr;
        }
        return {};
    }

    std::vector<float> FloatArray(const char* name) const {
        const VariantValue v = ReadVariant(name);
        if (const auto* arr = v.TryAs<std::vector<float>>()) {
            return *arr;
        }
        return {};
    }

    std::vector<uint8_t> BoolArray(const char* name) const {
        const VariantValue v = ReadVariant(name);
        if (const auto* arr = v.TryAs<std::vector<uint8_t>>()) {
            return *arr;
        }
        return {};
    }

    std::vector<std::string> RelationshipTargets(const char* relName) const {
        std::vector<std::string> out;
        if (!reader_.handle || !reader_.read_relationship_targets || !relName) {
            return out;
        }
        auto visitor = [](void* ud,
                          const char* const* items,
                          uint64_t n) -> ClayStatus {
            auto* dst = static_cast<std::vector<std::string>*>(ud);
            dst->reserve(static_cast<size_t>(n));
            for (uint64_t i = 0; i < n; ++i) {
                dst->emplace_back(items[i] ? items[i] : "");
            }
            return CLAY_OK;
        };
        (void)reader_.read_relationship_targets(
            reader_.handle, relName, &out, +visitor);
        return out;
    }

private:
    ClayMeshOpParamReader reader_{};
};

class MeshOpBuildView {
public:
    explicit MeshOpBuildView(const ClayMeshOpBuildContext& raw) noexcept : raw_(raw) {}

    std::string_view HostPrimPath() const noexcept {
        return raw_.host_prim_path ? std::string_view(raw_.host_prim_path)
                                   : std::string_view{};
    }
    std::string_view ConsumerPath() const noexcept {
        return raw_.consumer_path ? std::string_view(raw_.consumer_path)
                                  : std::string_view{};
    }
    double MetersPerUnit() const noexcept { return raw_.meters_per_unit; }
    double TimeSeconds() const noexcept { return raw_.time_seconds; }
    bool HasTimeCode() const noexcept { return raw_.has_time_code != CLAY_FALSE; }
    MeshOpParams Params() const noexcept { return MeshOpParams(raw_.params); }

    Result<MeshOpBuffer> ReadSceneMesh(const char* primPath) const {
        return ReadMeshVia(raw_.read_scene_mesh, primPath);
    }

    Result<MeshOpBuffer> ReadEvaluatedSceneMesh(const char* primPath) const {
        return ReadMeshVia(raw_.read_evaluated_scene_mesh, primPath);
    }

    Result<Mat4> GetWorldTransform(const char* primPath) const {
        if (!raw_.host_context || !raw_.get_world_transform || !primPath) {
            return Result<Mat4>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Cannot query world transform.");
        }
        ClayMat4 rawMat{};
        const ClayStatus st =
            raw_.get_world_transform(raw_.host_context, primPath, &rawMat);
        if (st != CLAY_OK) {
            return Result<Mat4>::Fail(st, "Failed to query prim world transform.");
        }
        return Result<Mat4>::Success(Mat4(rawMat));
    }

    int32_t HostActiveUvSetIndex() const noexcept {
        if (!raw_.host_context || !raw_.get_host_active_uv_set_index) {
            return 0;
        }
        return raw_.get_host_active_uv_set_index(raw_.host_context);
    }

private:
    Result<MeshOpBuffer> ReadMeshVia(
        ClayStatus (CLAY_EXT_CALL *fn)(const void*, const char*, void*, ClayMeshOpMeshVisitorFn),
        const char* primPath) const {
        if (!raw_.host_context || !fn || !primPath) {
            return Result<MeshOpBuffer>::Fail(
                CLAY_ERR_INVALID_ARGUMENT, "Cannot read scene mesh.");
        }
        MeshOpBuffer out;
        auto visitor = [](void* ud, const ClayMeshOpMeshView* view) -> ClayStatus {
            auto* dst = static_cast<MeshOpBuffer*>(ud);
            if (!dst || !view) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            if (view->positions && view->vertex_count > 0u) {
                dst->positions.reserve(static_cast<size_t>(view->vertex_count));
                for (uint64_t i = 0; i < view->vertex_count; ++i) {
                    dst->positions.emplace_back(view->positions[i]);
                }
            }
            if (view->face_vertex_counts && view->face_count > 0u) {
                dst->faceVertexCounts.assign(
                    view->face_vertex_counts,
                    view->face_vertex_counts + view->face_count);
            }
            if (view->face_vertex_indices && view->index_count > 0u) {
                dst->faceVertexIndices.assign(
                    view->face_vertex_indices,
                    view->face_vertex_indices + view->index_count);
            }
            return CLAY_OK;
        };
        const ClayStatus st = fn(raw_.host_context, primPath, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshOpBuffer>::Fail(st, "Failed to read scene mesh.");
        }
        return Result<MeshOpBuffer>::Success(std::move(out));
    }

    const ClayMeshOpBuildContext& raw_;
};

class MeshOpDependencyCollector {
public:
    explicit MeshOpDependencyCollector(ClayMeshOpDependencySink& sink) noexcept
        : sink_(sink) {}

    void AddWorldTransform(const char* primPath) const noexcept {
        if (sink_.handle && sink_.add_world_transform_dep && primPath) {
            sink_.add_world_transform_dep(sink_.handle, primPath);
        }
    }

    void AddMeshGeometry(const char* primPath) const noexcept {
        if (sink_.handle && sink_.add_mesh_geometry_dep && primPath) {
            sink_.add_mesh_geometry_dep(sink_.handle, primPath);
        }
    }

    void AddPrimvar(const char* primPath, const char* primvarName) const noexcept {
        if (sink_.handle && sink_.add_primvar_dep && primPath && primvarName) {
            sink_.add_primvar_dep(sink_.handle, primPath, primvarName);
        }
    }

    void AddRevision(const char* depKey, uint64_t revision) const noexcept {
        if (sink_.handle && sink_.add_revision_dep && depKey) {
            sink_.add_revision_dep(sink_.handle, depKey, revision);
        }
    }

private:
    ClayMeshOpDependencySink& sink_;
};

class MeshOpTaskIo {
public:
    explicit MeshOpTaskIo(ClayMeshOpTaskIo& io) noexcept : io_(io) {}

    Result<MeshOpBuffer> ReadInput() const {
        if (!io_.handle || !io_.read_input_mesh) {
            return Result<MeshOpBuffer>::Fail(
                CLAY_ERR_UNSUPPORTED, "MeshOpTaskIo::read_input_mesh unavailable.");
        }
        MeshOpBuffer out;
        auto visitor = [](void* ud, const ClayMeshOpMeshView* view) -> ClayStatus {
            auto* dst = static_cast<MeshOpBuffer*>(ud);
            if (!dst || !view) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            if (view->positions && view->vertex_count > 0u) {
                dst->positions.reserve(static_cast<size_t>(view->vertex_count));
                for (uint64_t i = 0; i < view->vertex_count; ++i) {
                    dst->positions.emplace_back(view->positions[i]);
                }
            }
            if (view->face_vertex_counts && view->face_count > 0u) {
                dst->faceVertexCounts.assign(
                    view->face_vertex_counts,
                    view->face_vertex_counts + view->face_count);
            }
            if (view->face_vertex_indices && view->index_count > 0u) {
                dst->faceVertexIndices.assign(
                    view->face_vertex_indices,
                    view->face_vertex_indices + view->index_count);
            }
            return CLAY_OK;
        };
        const ClayStatus st = io_.read_input_mesh(io_.handle, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshOpBuffer>::Fail(st, "Failed to read input mesh.");
        }
        return Result<MeshOpBuffer>::Success(std::move(out));
    }

    Result<void> SetOutput(const MeshOpBuffer& mesh) const {
        if (!io_.handle || !io_.set_output_mesh) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "MeshOpTaskIo::set_output_mesh unavailable.");
        }
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(mesh.positions.size());
        for (const Vec3& p : mesh.positions) {
            rawPos.push_back(p);
        }
        ErrorScope err;
        const ClayStatus st = io_.set_output_mesh(
            io_.handle,
            rawPos.empty() ? nullptr : rawPos.data(),
            static_cast<uint64_t>(rawPos.size()),
            mesh.faceVertexCounts.empty() ? nullptr : mesh.faceVertexCounts.data(),
            static_cast<uint64_t>(mesh.faceVertexCounts.size()),
            mesh.faceVertexIndices.empty() ? nullptr : mesh.faceVertexIndices.data(),
            static_cast<uint64_t>(mesh.faceVertexIndices.size()),
            err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write output mesh.");
        }
        return Result<void>::Success();
    }

    Result<void> SetOutputRich(const MeshOpRichMeshBuffer& mesh) const {
        if (!io_.handle || !io_.set_output_mesh_rich) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "MeshOpTaskIo::set_output_mesh_rich unavailable.");
        }
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(mesh.positions.size());
        for (const Vec3& p : mesh.positions) {
            rawPos.push_back(p);
        }
        std::vector<ClayVec3> rawNormals;
        rawNormals.reserve(mesh.cornerNormals.size());
        for (const Vec3& n : mesh.cornerNormals) {
            rawNormals.push_back(n);
        }
        std::vector<ClayVec4> rawColors;
        rawColors.reserve(mesh.colors.size());
        for (const Vec4& c : mesh.colors) {
            rawColors.push_back(c);
        }

        std::vector<std::vector<ClayVec2>> rawUvValues;
        rawUvValues.resize(mesh.uvSets.size());
        std::vector<ClayMeshOpUvSetInput> uvInputs;
        uvInputs.reserve(mesh.uvSets.size());
        for (size_t i = 0; i < mesh.uvSets.size(); ++i) {
            const auto& uv = mesh.uvSets[i];
            rawUvValues[i].reserve(uv.values.size());
            for (const Vec2& v : uv.values) {
                rawUvValues[i].push_back(v);
            }
            ClayMeshOpUvSetInput uvi{};
            uvi.struct_size = sizeof(ClayMeshOpUvSetInput);
            uvi.name = uv.name.c_str();
            uvi.values = rawUvValues[i].empty() ? nullptr : rawUvValues[i].data();
            uvi.value_count = static_cast<uint64_t>(rawUvValues[i].size());
            uvi.loop_indices = uv.loopIndices.empty() ? nullptr : uv.loopIndices.data();
            uvi.loop_index_count = static_cast<uint64_t>(uv.loopIndices.size());
            uvInputs.push_back(uvi);
        }

        std::vector<ClayMeshOpPrimvarInput> primvarInputs;
        primvarInputs.reserve(mesh.primvars.size());
        for (const auto& pv : mesh.primvars) {
            ClayMeshOpPrimvarInput pvi{};
            pvi.struct_size = sizeof(ClayMeshOpPrimvarInput);
            pvi.name = pv.name.c_str();
            pvi.domain = static_cast<uint32_t>(pv.domain);
            pvi.value_type = static_cast<uint32_t>(pv.valueType);
            pvi.component_count = pv.componentCount > 0u ? pv.componentCount : 1u;
            if (pv.valueType == CLAY_MESH_OP_PRIMVAR_INT) {
                pvi.values = pv.intValues.empty() ? nullptr : pv.intValues.data();
                pvi.element_count =
                    static_cast<uint64_t>(pv.intValues.size() / pvi.component_count);
            } else {
                pvi.values = pv.floatValues.empty() ? nullptr : pv.floatValues.data();
                pvi.element_count =
                    static_cast<uint64_t>(pv.floatValues.size() / pvi.component_count);
            }
            primvarInputs.push_back(pvi);
        }

        ClayMeshOpRichMeshInput in{};
        in.struct_size = sizeof(ClayMeshOpRichMeshInput);
        in.colors_are_face_varying = mesh.colorsFaceVarying ? CLAY_TRUE : CLAY_FALSE;
        in.positions = rawPos.empty() ? nullptr : rawPos.data();
        in.vertex_count = static_cast<uint64_t>(rawPos.size());
        in.face_vertex_counts =
            mesh.faceVertexCounts.empty() ? nullptr : mesh.faceVertexCounts.data();
        in.face_count = static_cast<uint64_t>(mesh.faceVertexCounts.size());
        in.face_vertex_indices =
            mesh.faceVertexIndices.empty() ? nullptr : mesh.faceVertexIndices.data();
        in.index_count = static_cast<uint64_t>(mesh.faceVertexIndices.size());
        in.corner_normals = rawNormals.empty() ? nullptr : rawNormals.data();
        in.corner_normal_count = static_cast<uint64_t>(rawNormals.size());
        in.colors = rawColors.empty() ? nullptr : rawColors.data();
        in.color_count = static_cast<uint64_t>(rawColors.size());
        in.uv_sets = uvInputs.empty() ? nullptr : uvInputs.data();
        in.uv_set_count = static_cast<uint64_t>(uvInputs.size());
        in.primvars = primvarInputs.empty() ? nullptr : primvarInputs.data();
        in.primvar_count = static_cast<uint64_t>(primvarInputs.size());

        ErrorScope err;
        const ClayStatus st = io_.set_output_mesh_rich(io_.handle, &in, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to write rich output mesh.");
        }
        return Result<void>::Success();
    }

    void ClearOutput() const noexcept {
        if (io_.handle && io_.clear_output_mesh) {
            io_.clear_output_mesh(io_.handle);
        }
    }

    bool IsCancelled() const noexcept {
        return io_.handle && io_.is_cancelled &&
               io_.is_cancelled(io_.handle) != CLAY_FALSE;
    }

    Result<MeshOpUvSetBuffer> ReadInputUvSet(int32_t activeUvSetIndex) const {
        if (!io_.handle || !io_.read_input_uv_set) {
            return Result<MeshOpUvSetBuffer>::Fail(
                CLAY_ERR_UNSUPPORTED, "MeshOpTaskIo::read_input_uv_set unavailable.");
        }
        MeshOpUvSetBuffer out;
        auto visitor = [](void* ud, const ClayMeshOpUvSetView* view) -> ClayStatus {
            auto* dst = static_cast<MeshOpUvSetBuffer*>(ud);
            if (!dst || !view) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            dst->name = view->name ? view->name : "";
            dst->values.clear();
            if (view->values && view->value_count > 0u) {
                dst->values.reserve(static_cast<size_t>(view->value_count));
                for (uint64_t i = 0; i < view->value_count; ++i) {
                    dst->values.emplace_back(view->values[i]);
                }
            }
            if (view->face_vertex_counts && view->face_count > 0u) {
                dst->faceVertexCounts.assign(
                    view->face_vertex_counts,
                    view->face_vertex_counts + view->face_count);
            }
            if (view->loop_indices && view->loop_index_count > 0u) {
                dst->loopIndices.assign(
                    view->loop_indices, view->loop_indices + view->loop_index_count);
            }
            return CLAY_OK;
        };
        const ClayStatus st =
            io_.read_input_uv_set(io_.handle, activeUvSetIndex, &out, +visitor);
        if (st != CLAY_OK) {
            return Result<MeshOpUvSetBuffer>::Fail(st, "Failed to read input UV set.");
        }
        return Result<MeshOpUvSetBuffer>::Success(std::move(out));
    }

    Result<void> SetOutputWithCorrespondence(
        const MeshOpCorrespondenceMesh& mesh) const {
        if (!io_.handle || !io_.set_output_mesh_with_correspondence) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED,
                "MeshOpTaskIo::set_output_mesh_with_correspondence unavailable.");
        }
        std::vector<ClayVec3> rawPos;
        rawPos.reserve(mesh.positions.size());
        for (const Vec3& p : mesh.positions) {
            rawPos.push_back(p);
        }
        std::vector<ClayMat4> rawFaceXforms;
        rawFaceXforms.reserve(mesh.faceTransforms.size());
        for (const Mat4& m : mesh.faceTransforms) {
            rawFaceXforms.push_back(m);
        }
        std::vector<ClayMat4> rawVertXforms;
        rawVertXforms.reserve(mesh.vertexTransforms.size());
        for (const Mat4& m : mesh.vertexTransforms) {
            rawVertXforms.push_back(m);
        }

        ClayMeshOpCorrespondenceMesh raw{};
        raw.struct_size = sizeof(ClayMeshOpCorrespondenceMesh);
        raw.reset_attributes = mesh.resetAttributes ? CLAY_TRUE : CLAY_FALSE;
        raw.update_normals = mesh.updateNormals ? CLAY_TRUE : CLAY_FALSE;
        raw.recalculate_smooth_normals =
            mesh.recalculateSmoothNormals ? CLAY_TRUE : CLAY_FALSE;
        raw.smooth_normal_angle_degrees = mesh.smoothNormalAngleDegrees;
        raw.positions = rawPos.empty() ? nullptr : rawPos.data();
        raw.vertex_count = static_cast<uint64_t>(rawPos.size());
        raw.face_vertex_counts =
            mesh.faceVertexCounts.empty() ? nullptr : mesh.faceVertexCounts.data();
        raw.face_count = static_cast<uint64_t>(mesh.faceVertexCounts.size());
        raw.face_vertex_indices =
            mesh.faceVertexIndices.empty() ? nullptr : mesh.faceVertexIndices.data();
        raw.index_count = static_cast<uint64_t>(mesh.faceVertexIndices.size());
        raw.vertex_source_offsets =
            mesh.vertexSourceOffsets.empty() ? nullptr : mesh.vertexSourceOffsets.data();
        raw.vertex_sources =
            mesh.vertexSources.empty() ? nullptr : mesh.vertexSources.data();
        raw.face_sources = mesh.faceSources.empty() ? nullptr : mesh.faceSources.data();
        raw.corner_sources =
            mesh.cornerSources.empty() ? nullptr : mesh.cornerSources.data();
        raw.face_transforms =
            rawFaceXforms.empty() ? nullptr : rawFaceXforms.data();
        raw.vertex_transforms =
            rawVertXforms.empty() ? nullptr : rawVertXforms.data();

        ErrorScope err;
        const ClayStatus st =
            io_.set_output_mesh_with_correspondence(io_.handle, &raw, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(
                st, "Failed to write output mesh with correspondence.");
        }
        return Result<void>::Success();
    }

    ClayMeshOpTaskIo& Raw() const noexcept { return io_; }

private:
    ClayMeshOpTaskIo& io_;
};

/** Typed C++20 procedural mesh operator specification with immutable task payload TTask. */
template <typename TTask>
struct MeshOpSpec {
    std::string typeId;
    std::string schemaIdentifier;
    std::string displayName;
    std::string category = "Mesh";
    std::string enabledProperty;

    std::function<Result<void>(const MeshOpBuildView&, TTask&)> prepare;
    std::function<Result<void>(const TTask&, const MeshOpTaskIo&)> execute;
    std::function<void(const MeshOpBuildView&, const MeshOpDependencyCollector&)>
        collectDependencies;
    std::function<Result<void>(ClayCommandContext*, std::string_view, std::string_view)>
        onApply;
};

/** Stateless client helper exposing raw ClayMeshOpApi availability. */
class MeshOp {
public:
    MeshOp() noexcept = default;
    explicit MeshOp(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayMeshOpApi>(CLAY_IFACE_MESH_OP)) {}

    bool Available() const noexcept { return api_ != nullptr; }
    explicit operator bool() const noexcept { return Available(); }
    const ClayMeshOpApi* Raw() const noexcept { return api_; }

private:
    const ClayMeshOpApi* api_ = nullptr;
};

/**
 * Movable, destructor-safe RAII registry owning procedural mesh operators.
 * Automatically unregisters every operator on destruction or Clear().
 */
class MeshOpRegistry {
public:
    MeshOpRegistry() noexcept = default;
    ~MeshOpRegistry() { Clear(); }

    MeshOpRegistry(const MeshOpRegistry&) = delete;
    MeshOpRegistry& operator=(const MeshOpRegistry&) = delete;

    MeshOpRegistry(MeshOpRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          entries_(std::move(other.entries_)) {}

    MeshOpRegistry& operator=(MeshOpRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            entries_ = std::move(other.entries_);
        }
        return *this;
    }

    template <typename TTask>
    Result<void> Register(const HostContext& host, MeshOpSpec<TTask> spec) {
        const auto* api = host.QueryInterface<ClayMeshOpApi>(CLAY_IFACE_MESH_OP);
        if (!api || !api->register_mesh_op) {
            return Result<void>::Fail(
                CLAY_ERR_UNSUPPORTED, "Host does not provide clay.mesh_op.");
        }
        struct Holder final : IEntry {
            MeshOpSpec<TTask> spec;
            explicit Holder(MeshOpSpec<TTask> s) : spec(std::move(s)) {}
            const std::string& TypeId() const noexcept override { return spec.typeId; }
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        ClayMeshOpDesc desc{};
        desc.struct_size = sizeof(ClayMeshOpDesc);
        desc.type_id = raw->spec.typeId.c_str();
        desc.schema_identifier = raw->spec.schemaIdentifier.empty()
                                     ? nullptr
                                     : raw->spec.schemaIdentifier.c_str();
        desc.display_name = raw->spec.displayName.empty()
                                ? raw->spec.typeId.c_str()
                                : raw->spec.displayName.c_str();
        desc.category = raw->spec.category.c_str();
        desc.enabled_property = raw->spec.enabledProperty.empty()
                                    ? nullptr
                                    : raw->spec.enabledProperty.c_str();
        desc.user_data = raw;
        desc.prepare_task = [](void* ud,
                               const ClayMeshOpBuildContext* ctx,
                               void** outTask,
                               ClayErrorBuffer* outErr) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !ctx || !outTask || !h->spec.prepare) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                auto task = std::make_unique<TTask>();
                auto res = h->spec.prepare(MeshOpBuildView(*ctx), *task);
                if (!res) {
                    clay_write_error(
                        outErr,
                        res.Message().empty() ? "Mesh op prepare failed."
                                              : res.Message().c_str());
                    return res.Status();
                }
                *outTask = task.release();
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(outErr, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(outErr, "Unknown exception in mesh op prepare.");
                return CLAY_ERR_UNKNOWN;
            }
        };
        desc.execute_task = [](void* ud,
                               const void* taskPtr,
                               ClayMeshOpTaskIo* io,
                               ClayErrorBuffer* outErr) -> ClayStatus {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !taskPtr || !io || !h->spec.execute) {
                return CLAY_ERR_INVALID_ARGUMENT;
            }
            try {
                auto res = h->spec.execute(
                    *static_cast<const TTask*>(taskPtr), MeshOpTaskIo(*io));
                if (!res) {
                    clay_write_error(
                        outErr,
                        res.Message().empty() ? "Mesh op execute failed."
                                              : res.Message().c_str());
                    return res.Status();
                }
                return CLAY_OK;
            } catch (const std::exception& ex) {
                clay_write_error(outErr, ex.what());
                return CLAY_ERR_UNKNOWN;
            } catch (...) {
                clay_write_error(outErr, "Unknown exception in mesh op execute.");
                return CLAY_ERR_UNKNOWN;
            }
        };
        desc.destroy_task = [](void*, void* taskPtr) {
            delete static_cast<TTask*>(taskPtr);
        };
        if (raw->spec.collectDependencies) {
            desc.collect_dependencies = [](void* ud,
                                           const ClayMeshOpBuildContext* ctx,
                                           ClayMeshOpDependencySink* sink) {
                auto* h = static_cast<Holder*>(ud);
                if (!h || !ctx || !sink || !h->spec.collectDependencies) {
                    return;
                }
                try {
                    h->spec.collectDependencies(
                        MeshOpBuildView(*ctx), MeshOpDependencyCollector(*sink));
                } catch (...) {
                }
            };
        }
        if (raw->spec.onApply) {
            desc.on_apply = [](void* ud,
                               ClayCommandContext* ctx,
                               const char* hostPrimPath,
                               const char* instanceName,
                               ClayErrorBuffer* outErr) -> ClayStatus {
                auto* h = static_cast<Holder*>(ud);
                if (!h || !h->spec.onApply) {
                    return CLAY_OK;
                }
                try {
                    auto res = h->spec.onApply(
                        ctx, hostPrimPath ? hostPrimPath : "",
                        instanceName ? instanceName : "");
                    if (!res) {
                        clay_write_error(
                            outErr,
                            res.Message().empty() ? "Mesh op on_apply failed."
                                                  : res.Message().c_str());
                        return res.Status();
                    }
                    return CLAY_OK;
                } catch (const std::exception& ex) {
                    clay_write_error(outErr, ex.what());
                    return CLAY_ERR_UNKNOWN;
                } catch (...) {
                    clay_write_error(outErr, "Unknown exception in mesh op on_apply.");
                    return CLAY_ERR_UNKNOWN;
                }
            };
        }

        ErrorScope err;
        const ClayStatus st = api->register_mesh_op(host.Owner(), &desc, err.Raw());
        if (st != CLAY_OK) {
            return err.FailResult<void>(st, "Failed to register mesh operator.");
        }
        api_ = api;
        owner_ = host.Owner();
        const std::string id = raw->spec.typeId;
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const auto& e) { return e && e->TypeId() == id; }),
            entries_.end());
        entries_.push_back(std::move(holder));
        return Result<void>::Success();
    }

    Result<void> Unregister(std::string_view typeId) {
        if (!api_ || !api_->unregister_mesh_op || !owner_) {
            return Result<void>::Fail(CLAY_ERR_NOT_FOUND, "MeshOpRegistry is empty.");
        }
        const std::string id(typeId);
        const ClayStatus st = api_->unregister_mesh_op(owner_, id.c_str());
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const auto& e) { return e && e->TypeId() == id; }),
            entries_.end());
        return st == CLAY_OK ? Result<void>::Success()
                             : Result<void>::Fail(st, "Failed to unregister mesh operator.");
    }

    void Clear() noexcept {
        if (api_ && api_->unregister_mesh_op && owner_) {
            for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
                if (*it && !(*it)->TypeId().empty()) {
                    (void)api_->unregister_mesh_op(owner_, (*it)->TypeId().c_str());
                }
            }
        }
        entries_.clear();
        api_ = nullptr;
        owner_ = nullptr;
    }

private:
    struct IEntry {
        virtual ~IEntry() = default;
        virtual const std::string& TypeId() const noexcept = 0;
    };

    const ClayMeshOpApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<IEntry>> entries_;
};

} // namespace clay::ext
