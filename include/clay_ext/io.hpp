/**
 * @file clay_ext/io.hpp
 * @brief Header-only C++20 RAII wrappers over clay_abi/clay_io.h ("clay.io.v1").
 *
 * Licensed under the MIT License.
 */
#pragma once

#include "clay_abi/clay_io.h"
#include "clay_ext/extension.hpp"

#include <exception>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clay::ext {

struct IoMeshData {
    std::string name;
    std::vector<ClayVec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<ClayVec3> normals;
    std::vector<ClayVec2> uvs;
};

class IoImportBuilder {
public:
    explicit IoImportBuilder(const ClayIoImportSink* sink) noexcept : sink_(sink) {}

    bool AddMesh(const IoMeshData& mesh, std::string& error) const {
        if (!sink_ || !sink_->add_mesh) {
            error = "Import sink unavailable.";
            return false;
        }
        ClayIoMeshView view{};
        view.struct_size = sizeof(ClayIoMeshView);
        view.name = mesh.name.c_str();
        view.positions = mesh.positions.empty() ? nullptr : mesh.positions.data();
        view.vertex_count = static_cast<uint64_t>(mesh.positions.size());
        view.face_vertex_counts = mesh.faceVertexCounts.empty() ? nullptr : mesh.faceVertexCounts.data();
        view.face_count = static_cast<uint64_t>(mesh.faceVertexCounts.size());
        view.face_vertex_indices = mesh.faceVertexIndices.empty() ? nullptr : mesh.faceVertexIndices.data();
        view.index_count = static_cast<uint64_t>(mesh.faceVertexIndices.size());
        view.normals = mesh.normals.empty() ? nullptr : mesh.normals.data();
        view.normal_count = static_cast<uint64_t>(mesh.normals.size());
        view.uvs = mesh.uvs.empty() ? nullptr : mesh.uvs.data();
        view.uv_count = static_cast<uint64_t>(mesh.uvs.size());

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (sink_->add_mesh(sink_->ctx, &view, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "Failed to emit imported mesh.";
            return false;
        }
        return true;
    }

private:
    const ClayIoImportSink* sink_ = nullptr;
};

struct IoFormatSpec {
    std::string formatId;
    std::string displayName;
    std::vector<std::string> importExtensions;
    std::vector<std::string> exportExtensions;
    std::function<bool(const std::string&, const IoImportBuilder&, std::string&)> importFile;
    std::function<bool(const std::string&, std::span<const ClayIoMeshView>, std::string&)> exportMeshes;
};

struct IoUriResolverSpec {
    std::string resolverId;
    std::string scheme;
    int32_t priority = 100;
    std::function<bool(std::string_view uri, std::string_view anchor, std::string& outResolvedPath, std::string& outError)> resolve;
};

class PipelineHookReply {
public:
    explicit PipelineHookReply(const ClayPipelineHookResponse* raw) noexcept : raw_(raw) {}

    void AddDiagnostic(ClayPipelineDiagnosticSeverity severity,
                       const char* ruleId,
                       const char* primPath,
                       const char* message) const noexcept {
        if (raw_ && raw_->add_diagnostic) {
            raw_->add_diagnostic(
                raw_->ctx, static_cast<uint32_t>(severity), ruleId, primPath, message);
        }
    }

    void Veto(const char* reason) const noexcept {
        if (raw_ && raw_->veto) raw_->veto(raw_->ctx, reason);
    }

private:
    const ClayPipelineHookResponse* raw_ = nullptr;
};

struct PipelineHookSpec {
    std::string hookId;
    std::string displayName;
    uint32_t eventMask = 0;
    int32_t priority = 100;
    std::function<bool(const ClayPipelineEventView&, const PipelineHookReply&)> onEvent;
};

constexpr uint32_t PipelineEventBit(ClayPipelineEventKind kind) noexcept {
    return 1u << static_cast<uint32_t>(kind);
}

class IoRegistryHandle {
public:
    IoRegistryHandle() = default;
    ~IoRegistryHandle() { Clear(); }
    IoRegistryHandle(const IoRegistryHandle&) = delete;
    IoRegistryHandle& operator=(const IoRegistryHandle&) = delete;

    bool RegisterFormat(const HostContext& host, IoFormatSpec spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayIoApiV1>(
            CLAY_IO_INTERFACE_ID, CLAY_IO_INTERFACE_VERSION);
        if (!api || !api->register_format) {
            error = "Host does not expose clay.io.v1.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();

        auto entry = std::make_unique<FormatEntry>();
        entry->spec = std::move(spec);

        std::vector<const char*> impExts;
        for (const auto& s : entry->spec.importExtensions) impExts.push_back(s.c_str());
        std::vector<const char*> expExts;
        for (const auto& s : entry->spec.exportExtensions) expExts.push_back(s.c_str());

        ClayIoFormatDesc cDesc{};
        cDesc.struct_size = sizeof(ClayIoFormatDesc);
        cDesc.format_id = entry->spec.formatId.c_str();
        cDesc.display_name = entry->spec.displayName.c_str();
        cDesc.import_extensions = impExts.empty() ? nullptr : impExts.data();
        cDesc.import_extension_count = static_cast<uint32_t>(impExts.size());
        cDesc.export_extensions = expExts.empty() ? nullptr : expExts.data();
        cDesc.export_extension_count = static_cast<uint32_t>(expExts.size());
        cDesc.user_data = entry.get();
        cDesc.import_file = entry->spec.importFile ? &ImportTrampoline : nullptr;
        cDesc.export_meshes = entry->spec.exportMeshes ? &ExportTrampoline : nullptr;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->register_format(owner_, &cDesc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "register_format failed.";
            return false;
        }
        formats_.push_back(std::move(entry));
        return true;
    }

    bool RegisterUriResolver(const HostContext& host, IoUriResolverSpec spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayIoApiV1>(
            CLAY_IO_INTERFACE_ID, CLAY_IO_INTERFACE_VERSION);
        if (!api || !api->register_uri_resolver) {
            error = "Host does not expose clay.io.v1.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();

        auto entry = std::make_unique<UriEntry>();
        entry->spec = std::move(spec);

        ClayIoUriResolverDesc cDesc{};
        cDesc.struct_size = sizeof(ClayIoUriResolverDesc);
        cDesc.resolver_id = entry->spec.resolverId.c_str();
        cDesc.scheme = entry->spec.scheme.c_str();
        cDesc.priority = entry->spec.priority;
        cDesc.user_data = entry.get();
        cDesc.resolve = &ResolveUriTrampoline;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->register_uri_resolver(owner_, &cDesc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "register_uri_resolver failed.";
            return false;
        }
        resolvers_.push_back(std::move(entry));
        return true;
    }

    bool RegisterPipelineHook(const HostContext& host, PipelineHookSpec spec, std::string& error) {
        const auto* api = host.QueryInterface<ClayIoApiV1>(
            CLAY_IO_INTERFACE_ID, CLAY_IO_INTERFACE_VERSION);
        if (!api || !api->register_pipeline_hook) {
            error = "Host does not expose clay.io.v1.";
            return false;
        }
        api_ = api;
        owner_ = host.Owner();

        auto entry = std::make_unique<HookEntry>();
        entry->spec = std::move(spec);

        ClayPipelineHookDesc cDesc{};
        cDesc.struct_size = sizeof(ClayPipelineHookDesc);
        cDesc.hook_id = entry->spec.hookId.c_str();
        cDesc.display_name = entry->spec.displayName.c_str();
        cDesc.event_mask = entry->spec.eventMask;
        cDesc.priority = entry->spec.priority;
        cDesc.user_data = entry.get();
        cDesc.on_event = &PipelineHookTrampoline;

        char errBuf[512]{};
        ClayErrorBuffer err{errBuf, sizeof(errBuf)};
        if (api_->register_pipeline_hook(owner_, &cDesc, &err) != CLAY_STATUS_OK) {
            error = errBuf[0] ? std::string(errBuf) : "register_pipeline_hook failed.";
            return false;
        }
        hooks_.push_back(std::move(entry));
        return true;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            for (const auto& f : formats_) {
                if (api_->unregister_format) api_->unregister_format(owner_, f->spec.formatId.c_str());
            }
            for (const auto& r : resolvers_) {
                if (api_->unregister_uri_resolver) api_->unregister_uri_resolver(owner_, r->spec.resolverId.c_str());
            }
            for (const auto& h : hooks_) {
                if (api_->unregister_pipeline_hook) api_->unregister_pipeline_hook(owner_, h->spec.hookId.c_str());
            }
        }
        formats_.clear();
        resolvers_.clear();
        hooks_.clear();
    }

private:
    struct FormatEntry { IoFormatSpec spec; };
    struct UriEntry { IoUriResolverSpec spec; };
    struct HookEntry { PipelineHookSpec spec; };

    static int32_t CLAY_EXT_CALL ImportTrampoline(void* ud,
                                                  const char* path,
                                                  const ClayIoImportSink* sink,
                                                  ClayErrorBuffer* outErr) {
        auto* e = static_cast<FormatEntry*>(ud);
        if (!e || !e->spec.importFile || !path) return CLAY_STATUS_INVALID_ARGUMENT;
        try {
            std::string err;
            if (!e->spec.importFile(std::string(path), IoImportBuilder(sink), err)) {
                clay_abi_write_error(outErr, err.empty() ? "Import failed." : err.c_str());
                return CLAY_STATUS_ERROR;
            }
            return CLAY_STATUS_OK;
        } catch (const std::exception& ex) {
            clay_abi_write_error(outErr, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outErr, "Unknown exception during import.");
            return CLAY_STATUS_ERROR;
        }
    }

    static int32_t CLAY_EXT_CALL ExportTrampoline(void* ud,
                                                  const char* path,
                                                  const ClayIoMeshView* meshes,
                                                  uint64_t count,
                                                  ClayErrorBuffer* outErr) {
        auto* e = static_cast<FormatEntry*>(ud);
        if (!e || !e->spec.exportMeshes || !path) return CLAY_STATUS_INVALID_ARGUMENT;
        try {
            std::string err;
            if (!e->spec.exportMeshes(std::string(path),
                                      std::span<const ClayIoMeshView>(meshes, static_cast<size_t>(count)),
                                      err)) {
                clay_abi_write_error(outErr, err.empty() ? "Export failed." : err.c_str());
                return CLAY_STATUS_ERROR;
            }
            return CLAY_STATUS_OK;
        } catch (const std::exception& ex) {
            clay_abi_write_error(outErr, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outErr, "Unknown exception during export.");
            return CLAY_STATUS_ERROR;
        }
    }

    static int32_t CLAY_EXT_CALL ResolveUriTrampoline(void* ud,
                                                      const char* uri,
                                                      const char* anchor,
                                                      ClayByteWriter* outPath,
                                                      ClayErrorBuffer* outErr) {
        auto* e = static_cast<UriEntry*>(ud);
        if (!e || !e->spec.resolve || !uri || !outPath || !outPath->write)
            return CLAY_STATUS_INVALID_ARGUMENT;
        try {
            std::string resolved;
            std::string err;
            if (!e->spec.resolve(std::string_view(uri),
                                 anchor ? std::string_view(anchor) : std::string_view{},
                                 resolved, err)) {
                if (!err.empty()) clay_abi_write_error(outErr, err.c_str());
                return CLAY_STATUS_NOT_FOUND;
            }
            return outPath->write(outPath->user_data,
                                  reinterpret_cast<const uint8_t*>(resolved.data()),
                                  static_cast<uint64_t>(resolved.size()));
        } catch (const std::exception& ex) {
            clay_abi_write_error(outErr, ex.what());
            return CLAY_STATUS_ERROR;
        } catch (...) {
            clay_abi_write_error(outErr, "Unknown exception resolving URI.");
            return CLAY_STATUS_ERROR;
        }
    }

    static int32_t CLAY_EXT_CALL PipelineHookTrampoline(void* ud,
                                                        const ClayPipelineEventView* ev,
                                                        const ClayPipelineHookResponse* resp) {
        auto* e = static_cast<HookEntry*>(ud);
        if (!e || !e->spec.onEvent || !ev || !resp) return CLAY_STATUS_INVALID_ARGUMENT;
        try {
            return e->spec.onEvent(*ev, PipelineHookReply(resp)) ? CLAY_STATUS_OK : CLAY_STATUS_ERROR;
        } catch (...) {
            return CLAY_STATUS_ERROR;
        }
    }

    const ClayIoApiV1* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<FormatEntry>> formats_;
    std::vector<std::unique_ptr<UriEntry>> resolvers_;
    std::vector<std::unique_ptr<HookEntry>> hooks_;
};

} // namespace clay::ext
