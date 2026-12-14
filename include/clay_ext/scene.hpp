/**
 * @file clay_ext/scene.hpp
 * @brief C++20 scene query/edit wrapper over clay_abi/clay_scene.h.
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_scene.h"
#include "clay_ext/extension.hpp"

#include <string>
#include <vector>

namespace clay::ext {

class Scene {
public:
    explicit Scene(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClaySceneApiV1>(
              CLAY_SCENE_INTERFACE_ID, CLAY_SCENE_INTERFACE_VERSION)) {}

    bool Available() const noexcept { return api_ != nullptr; }

    bool FindPrim(ClayCommandContext* ctx,
                  const char* primPath,
                  ClayPrimHandle& outHandle) const noexcept {
        return api_ && api_->find_prim_by_path &&
               api_->find_prim_by_path(ctx, primPath, &outHandle) == CLAY_STATUS_OK;
    }

    bool GetPrimPath(ClayCommandContext* ctx,
                     ClayPrimHandle handle,
                     std::string& outPath) const {
        outPath.clear();
        if (!api_ || !api_->get_prim_path)
            return false;
        ClayByteWriter writer = detail::StringWriter(outPath);
        return api_->get_prim_path(ctx, handle, &writer) == CLAY_STATUS_OK;
    }

    bool GetPrimTypeId(ClayCommandContext* ctx,
                       ClayPrimHandle handle,
                       std::string& outTypeId) const {
        outTypeId.clear();
        if (!api_ || !api_->get_prim_type_id)
            return false;
        ClayByteWriter writer = detail::StringWriter(outTypeId);
        return api_->get_prim_type_id(ctx, handle, &writer) == CLAY_STATUS_OK;
    }

    std::vector<ClayPrimHandle> GetSelectedPrims(ClayCommandContext* ctx) const {
        if (!api_ || !api_->get_selected_prims)
            return {};
        uint64_t count = 0;
        if (api_->get_selected_prims(ctx, nullptr, 0, &count) != CLAY_STATUS_OK ||
            count == 0) {
            return {};
        }
        std::vector<ClayPrimHandle> result(static_cast<size_t>(count));
        uint64_t written = 0;
        if (api_->get_selected_prims(ctx, result.data(), count, &written) != CLAY_STATUS_OK)
            return {};
        result.resize(static_cast<size_t>(written));
        return result;
    }

    bool HasSourceMesh(ClayCommandContext* ctx, const char* primPath) const noexcept {
        return api_ && api_->prim_has_source_mesh &&
               api_->prim_has_source_mesh(ctx, primPath) != 0;
    }

    bool HasVertexPrimvar(ClayCommandContext* ctx,
                          const char* primPath,
                          const char* primvarName) const noexcept {
        return api_ && api_->prim_has_vertex_primvar &&
               api_->prim_has_vertex_primvar(ctx, primPath, primvarName) != 0;
    }

    bool GetLocalTranslation(ClayCommandContext* ctx,
                             const char* primPath,
                             ClayVec3& outTranslation) const noexcept {
        return api_ && api_->get_local_translation &&
               api_->get_local_translation(ctx, primPath, &outTranslation) == CLAY_STATUS_OK;
    }

    bool SetLocalTranslation(ClayCommandContext* ctx,
                             const char* primPath,
                             ClayVec3 translation,
                             std::string* outError = nullptr) const {
        if (!api_ || !api_->set_local_translation) {
            if (outError)
                *outError = "Host does not provide clay.scene.v1.";
            return false;
        }
        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->set_local_translation(ctx, primPath, translation, &err) != CLAY_STATUS_OK) {
            if (outError)
                *outError = errBuf[0] ? errBuf : "Failed to set local translation.";
            return false;
        }
        return true;
    }

private:
    const ClaySceneApiV1* api_ = nullptr;
};

} // namespace clay::ext
