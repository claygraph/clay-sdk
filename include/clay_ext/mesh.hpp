/**
 * @file clay_ext/mesh.hpp
 * @brief C++20 zero-copy mesh inspection and editing over clay_abi/clay_mesh.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_mesh.h"
#include "clay_ext/extension.hpp"

#include <functional>
#include <span>
#include <string>

namespace clay::ext {

struct MeshView {
    std::span<const ClayVec3> positions;
    std::span<const uint32_t> faceVertexCounts;
    std::span<const uint32_t> faceVertexIndices;
};

class MeshAccess {
public:
    explicit MeshAccess(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayMeshApiV1>(
              CLAY_MESH_INTERFACE_ID, CLAY_MESH_INTERFACE_VERSION)) {}

    bool Available() const noexcept { return api_ != nullptr; }

    template <typename Visitor>
    bool ReadSourceMesh(ClayCommandContext* ctx,
                        const char* primPath,
                        Visitor&& visitor,
                        std::string* outError = nullptr) const {
        if (!api_ || !api_->read_source_mesh) {
            if (outError)
                *outError = "Host does not provide clay.mesh.v1.";
            return false;
        }
        struct State {
            Visitor* fn;
        } state{&visitor};

        auto trampoline = [](void* userData, const ClayMeshReadView* raw) -> int32_t {
            if (!userData || !raw)
                return CLAY_STATUS_INVALID_ARGUMENT;
            MeshView view{
                raw->positions ? std::span<const ClayVec3>(raw->positions, static_cast<size_t>(raw->vertex_count))
                               : std::span<const ClayVec3>{},
                raw->face_vertex_counts ? std::span<const uint32_t>(raw->face_vertex_counts, static_cast<size_t>(raw->face_count))
                                        : std::span<const uint32_t>{},
                raw->face_vertex_indices ? std::span<const uint32_t>(raw->face_vertex_indices, static_cast<size_t>(raw->index_count))
                                         : std::span<const uint32_t>{},
            };
            return (*static_cast<State*>(userData)->fn)(view) ? CLAY_STATUS_OK : CLAY_STATUS_ERROR;
        };

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        const int32_t status =
            api_->read_source_mesh(ctx, primPath, &state, trampoline, &err);
        if (status != CLAY_STATUS_OK) {
            if (outError)
                *outError = errBuf[0] ? errBuf : "Failed to read source mesh.";
            return false;
        }
        return true;
    }

    bool SetSourceMeshPositions(ClayCommandContext* ctx,
                                const char* primPath,
                                std::span<const ClayVec3> positions,
                                std::string* outError = nullptr) const {
        if (!api_ || !api_->set_source_mesh_positions) {
            if (outError)
                *outError = "Host does not provide clay.mesh.v1.";
            return false;
        }
        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        const int32_t status = api_->set_source_mesh_positions(
            ctx, primPath, positions.data(),
            static_cast<uint64_t>(positions.size()), &err);
        if (status != CLAY_STATUS_OK) {
            if (outError)
                *outError = errBuf[0] ? errBuf : "Failed to write mesh positions.";
            return false;
        }
        return true;
    }

private:
    const ClayMeshApiV1* api_ = nullptr;
};

} // namespace clay::ext
