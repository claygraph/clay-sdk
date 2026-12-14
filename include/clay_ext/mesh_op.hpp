/**
 * @file clay_ext/mesh_op.hpp
 * @brief C++20 procedural mesh operator wrapper over clay_abi/clay_mesh_op.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_mesh_op.h"
#include "clay_ext/extension.hpp"

#include <cstring>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace clay::ext {

struct MeshBuffer {
    std::vector<ClayVec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;

    bool Empty() const noexcept { return positions.empty() || faceVertexCounts.empty(); }
    void Clear() noexcept {
        positions.clear();
        faceVertexCounts.clear();
        faceVertexIndices.clear();
    }
};

class MeshOpParams {
public:
    explicit MeshOpParams(ClayMeshOpParamReader reader) noexcept : reader_(reader) {}

    std::string String(const char* name, const char* fallback = "") const {
        if (!reader_.handle || !reader_.read_string)
            return fallback ? fallback : "";
        std::string out;
        auto writer = [](void* ud, const uint8_t* data, uint64_t len) -> int32_t {
            if (ud && data && len > 0)
                static_cast<std::string*>(ud)->append(reinterpret_cast<const char*>(data), static_cast<size_t>(len));
            return CLAY_STATUS_OK;
        };
        ClayByteWriter w{&out, +writer};
        if (reader_.read_string(reader_.handle, name, fallback, &w) != CLAY_STATUS_OK)
            return fallback ? fallback : "";
        return out;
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
            ? reader_.read_bool(reader_.handle, name, fallback ? 1 : 0) != 0
            : fallback;
    }

private:
    ClayMeshOpParamReader reader_{};
};

class MeshOpBuildView {
public:
    explicit MeshOpBuildView(const ClayMeshOpBuildContext& raw) noexcept : raw_(raw) {}

    std::string_view HostPrimPath() const noexcept {
        return raw_.host_prim_path ? std::string_view(raw_.host_prim_path) : std::string_view{};
    }
    std::string_view ConsumerPath() const noexcept {
        return raw_.consumer_path ? std::string_view(raw_.consumer_path) : std::string_view{};
    }
    double MetersPerUnit() const noexcept { return raw_.meters_per_unit; }
    double TimeSeconds() const noexcept { return raw_.time_seconds; }
    bool HasTimeCode() const noexcept { return raw_.has_time_code != 0; }
    MeshOpParams Params() const noexcept { return MeshOpParams(raw_.params); }

    bool ReadSceneMesh(const char* primPath, MeshBuffer& outMesh) const {
        outMesh.Clear();
        if (!raw_.host_context || !raw_.read_scene_mesh || !primPath)
            return false;
        auto visitor = [](void* ud, const ClayMeshReadView* view) -> int32_t {
            if (!ud || !view)
                return CLAY_STATUS_INVALID_ARGUMENT;
            auto* dst = static_cast<MeshBuffer*>(ud);
            dst->positions.assign(view->positions, view->positions + view->vertex_count);
            dst->faceVertexCounts.assign(
                view->face_vertex_counts, view->face_vertex_counts + view->face_count);
            dst->faceVertexIndices.assign(
                view->face_vertex_indices, view->face_vertex_indices + view->index_count);
            return CLAY_STATUS_OK;
        };
        return raw_.read_scene_mesh(raw_.host_context, primPath, &outMesh, visitor) == CLAY_STATUS_OK;
    }

    bool GetWorldTransform(const char* primPath, ClayMat4& outMatrix) const noexcept {
        if (!raw_.host_context || !raw_.get_world_transform || !primPath)
            return false;
        return raw_.get_world_transform(raw_.host_context, primPath, &outMatrix) == CLAY_STATUS_OK;
    }

private:
    const ClayMeshOpBuildContext& raw_;
};

class MeshOpDependencyCollector {
public:
    explicit MeshOpDependencyCollector(ClayMeshOpDependencySink& sink) noexcept : sink_(sink) {}

    void AddWorldTransform(const char* primPath) const noexcept {
        if (sink_.handle && sink_.add_world_transform_dep && primPath)
            sink_.add_world_transform_dep(sink_.handle, primPath);
    }

    void AddMeshGeometry(const char* primPath) const noexcept {
        if (sink_.handle && sink_.add_mesh_geometry_dep && primPath)
            sink_.add_mesh_geometry_dep(sink_.handle, primPath);
    }

private:
    ClayMeshOpDependencySink& sink_;
};

class MeshOpTaskHandle {
public:
    explicit MeshOpTaskHandle(ClayMeshOpTaskIo& io) noexcept : io_(io) {}

    bool ReadInput(MeshBuffer& outMesh) const {
        outMesh.Clear();
        if (!io_.handle || !io_.read_input_mesh)
            return false;
        auto visitor = [](void* ud, const ClayMeshReadView* view) -> int32_t {
            if (!ud || !view)
                return CLAY_STATUS_INVALID_ARGUMENT;
            auto* dst = static_cast<MeshBuffer*>(ud);
            dst->positions.assign(view->positions, view->positions + view->vertex_count);
            dst->faceVertexCounts.assign(
                view->face_vertex_counts, view->face_vertex_counts + view->face_count);
            dst->faceVertexIndices.assign(
                view->face_vertex_indices, view->face_vertex_indices + view->index_count);
            return CLAY_STATUS_OK;
        };
        return io_.read_input_mesh(io_.handle, &outMesh, visitor) == CLAY_STATUS_OK;
    }

    bool SetOutput(const MeshBuffer& mesh, std::string& error) const {
        if (!io_.handle || !io_.set_output_mesh) {
            error = "MeshOpTaskIo::set_output_mesh unavailable.";
            return false;
        }
        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        const int32_t st = io_.set_output_mesh(
            io_.handle,
            mesh.positions.data(),
            static_cast<uint64_t>(mesh.positions.size()),
            mesh.faceVertexCounts.data(),
            static_cast<uint64_t>(mesh.faceVertexCounts.size()),
            mesh.faceVertexIndices.data(),
            static_cast<uint64_t>(mesh.faceVertexIndices.size()),
            &err);
        if (st != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to write output mesh.";
            return false;
        }
        return true;
    }

    void ClearOutput() const noexcept {
        if (io_.handle && io_.clear_output_mesh)
            io_.clear_output_mesh(io_.handle);
    }

private:
    ClayMeshOpTaskIo& io_;
};

/** Typed C++20 mesh operator specification with immutable task payload TTask. */
template <typename TTask>
struct MeshOpSpec {
    std::string typeId;
    std::string schemaIdentifier;
    std::string displayName;
    std::string category = "Mesh";
    std::string enabledProperty;

    std::function<bool(const MeshOpBuildView&, TTask&, std::string&)> prepare;
    std::function<bool(const TTask&, const MeshOpTaskHandle&, std::string&)> execute;
    std::function<void(const MeshOpBuildView&, const MeshOpDependencyCollector&)> collectDependencies;
};

class MeshOpRegistryHandle {
public:
    template <typename TTask>
    bool Register(const HostContext& host, MeshOpSpec<TTask> spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayMeshOpApiV1>(
            CLAY_MESH_OP_INTERFACE_ID, CLAY_MESH_OP_INTERFACE_VERSION);
        if (!api || !api->register_mesh_op) {
            error = "Host does not provide clay.mesh_op.v1.";
            return false;
        }
        struct Holder final : IEntry {
            MeshOpSpec<TTask> spec;
            explicit Holder(MeshOpSpec<TTask> s) : spec(std::move(s)) {}
        };
        auto holder = std::make_unique<Holder>(std::move(spec));
        auto* raw = holder.get();

        ClayMeshOpDesc desc{};
        desc.struct_size = sizeof(ClayMeshOpDesc);
        desc.type_id = raw->spec.typeId.c_str();
        desc.schema_identifier = raw->spec.schemaIdentifier.empty()
            ? nullptr : raw->spec.schemaIdentifier.c_str();
        desc.display_name = raw->spec.displayName.empty()
            ? raw->spec.typeId.c_str() : raw->spec.displayName.c_str();
        desc.category = raw->spec.category.c_str();
        desc.enabled_property = raw->spec.enabledProperty.empty()
            ? nullptr : raw->spec.enabledProperty.c_str();
        desc.user_data = raw;
        desc.prepare_task = [](void* ud, const ClayMeshOpBuildContext* ctx,
                               void** outTask, ClayErrorBuffer* outErr) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !ctx || !outTask || !h->spec.prepare)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                auto task = std::make_unique<TTask>();
                std::string err;
                if (!h->spec.prepare(MeshOpBuildView(*ctx), *task, err)) {
                    clay_abi_write_error(outErr, err.empty() ? "Mesh op prepare failed." : err.c_str());
                    return CLAY_STATUS_ERROR;
                }
                *outTask = task.release();
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(outErr, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(outErr, "Unknown exception in mesh op prepare.");
                return CLAY_STATUS_ERROR;
            }
        };
        desc.execute_task = [](void* ud, const void* taskPtr,
                               ClayMeshOpTaskIo* io, ClayErrorBuffer* outErr) -> int32_t {
            auto* h = static_cast<Holder*>(ud);
            if (!h || !taskPtr || !io || !h->spec.execute)
                return CLAY_STATUS_INVALID_ARGUMENT;
            try {
                std::string err;
                if (!h->spec.execute(*static_cast<const TTask*>(taskPtr),
                                     MeshOpTaskHandle(*io), err)) {
                    clay_abi_write_error(outErr, err.empty() ? "Mesh op execute failed." : err.c_str());
                    return CLAY_STATUS_ERROR;
                }
                return CLAY_STATUS_OK;
            } catch (const std::exception& ex) {
                clay_abi_write_error(outErr, ex.what());
                return CLAY_STATUS_ERROR;
            } catch (...) {
                clay_abi_write_error(outErr, "Unknown exception in mesh op execute.");
                return CLAY_STATUS_ERROR;
            }
        };
        desc.destroy_task = [](void*, void* taskPtr) {
            delete static_cast<TTask*>(taskPtr);
        };
        if (raw->spec.collectDependencies) {
            desc.collect_dependencies = [](void* ud, const ClayMeshOpBuildContext* ctx,
                                           ClayMeshOpDependencySink* sink) {
                auto* h = static_cast<Holder*>(ud);
                if (!h || !ctx || !sink || !h->spec.collectDependencies)
                    return;
                try {
                    h->spec.collectDependencies(MeshOpBuildView(*ctx),
                                                MeshOpDependencyCollector(*sink));
                } catch (...) {}
            };
        }

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api->register_mesh_op(host.Owner(), &desc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? errBuf : "Failed to register mesh operator.";
            return false;
        }
        entries_.push_back(std::move(holder));
        return true;
    }

    void Clear() noexcept { entries_.clear(); }

private:
    struct IEntry { virtual ~IEntry() = default; };
    std::vector<std::unique_ptr<IEntry>> entries_;
};

} // namespace clay::ext
