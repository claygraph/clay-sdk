/**
 * @file clay_ext/io.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.io" (Host ABI 1.0).
 *
 * Wraps 100% of ClayIoApi: custom import/export formats, studio asset URI
 * resolvers, and pipeline lifecycle/QC hooks with full move semantics and
 * destructor-safe RAII cleanup.
 */
#pragma once

#include "clay_abi/clay_io.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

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

struct IoUvSetData {
    std::string name = "st";
    std::vector<ClayVec2> values;
    std::vector<int32_t> loopIndices;
};

struct IoPrimvarData {
    std::string name;
    ClayPrimvarDomain domain = CLAY_PRIMVAR_DOMAIN_VERTEX;
    ClayIoPrimvarValueType valueType = CLAY_IO_PRIMVAR_FLOAT;
    ClayIoPrimvarRole role = CLAY_IO_PRIMVAR_ROLE_GENERIC;
    uint32_t componentCount = 1u;
    uint64_t elementCount = 0u;
    std::vector<ClayBool> assigned;
    std::vector<float> floatValues;
    std::vector<int32_t> intValues;
};

struct IoTextureData {
    std::string name;
    std::string sourceUri;
    std::string resolvedUri;
    std::vector<uint8_t> embeddedData;
    std::string mimeType;
};

struct IoMaterialData {
    std::string name;
    std::string sourceObjectId;
    ClayIoMaterialModel model = CLAY_IO_MATERIAL_MODEL_PBR;
    ClayVec4 baseColorRgba{60.0f / 255.0f, 40.0f / 255.0f, 30.0f / 255.0f, 1.0f};
    float metallic = 0.0f;
    float roughness = 0.5f;
    ClayVec3 emissiveRgb{0.0f, 0.0f, 0.0f};
    float emissiveStrength = 1.0f;
    ClayVec3 specularRgb{1.0f, 1.0f, 1.0f};
    bool hasSpecularColor = false;
    float shininess = 32.0f;
    float ior = 1.5f;
    std::string albedoTexturePath;
    std::string normalTexturePath;
    std::string emissiveTexturePath;
    std::string roughnessTexturePath;
    std::string metallicTexturePath;
    int32_t albedoTexIndex = -1;
    int32_t normalTexIndex = -1;
    int32_t emissiveTexIndex = -1;
    int32_t roughnessTexIndex = -1;
    int32_t metallicTexIndex = -1;
};

struct IoMeshData {
    std::string name;
    std::string sourceObjectId;
    ClayMat4 worldTransform = Mat4::Identity();
    std::vector<ClayVec3> positions;
    std::vector<uint32_t> faceVertexCounts;
    std::vector<uint32_t> faceVertexIndices;
    std::vector<ClayVec3> cornerNormals;
    std::vector<ClayVec3> vertexNormals;
    std::vector<IoUvSetData> uvSets;
    std::vector<ClayVec4> colors;
    bool colorsFaceVarying = false;
    std::string defaultMaterialName;
    int32_t defaultMaterialIndex = -1;
    std::vector<ClayVec3> cornerNormalValues;
    std::vector<int32_t> cornerNormalLoopIndices;
    std::vector<int32_t> faceMaterialIndices;
    std::vector<uint32_t> edgeVertexIndices; /* Dense edge pairs: 2 * edgeCount */
    std::vector<IoPrimvarData> primvars;
};

class IoImportBuilder {
public:
    explicit IoImportBuilder(const ClayIoImportSink* sink) noexcept : sink_(sink) {}

    bool AddTexture(const IoTextureData& tex, int32_t& outIndex, std::string& error) const {
        outIndex = -1;
        if (!sink_ || !sink_->add_texture) {
            error = "Import sink does not support add_texture.";
            return false;
        }
        ClayIoTextureView view{};
        view.struct_size = sizeof(ClayIoTextureView);
        view.name = tex.name.empty() ? nullptr : tex.name.c_str();
        view.source_uri = tex.sourceUri.empty() ? nullptr : tex.sourceUri.c_str();
        view.resolved_uri = tex.resolvedUri.empty() ? nullptr : tex.resolvedUri.c_str();
        view.embedded_data = tex.embeddedData.empty() ? nullptr : tex.embeddedData.data();
        view.embedded_size = static_cast<uint64_t>(tex.embeddedData.size());
        view.mime_type = tex.mimeType.empty() ? nullptr : tex.mimeType.c_str();

        ErrorScope err;
        if (sink_->add_texture(sink_->ctx, &view, &outIndex, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "Failed to emit imported texture.");
            return false;
        }
        return true;
    }

    bool AddMaterial(const IoMaterialData& mat, int32_t& outIndex, std::string& error) const {
        outIndex = -1;
        if (!sink_ || !sink_->add_material) {
            error = "Import sink does not support add_material.";
            return false;
        }
        ClayIoMaterialView view{};
        view.struct_size = sizeof(ClayIoMaterialView);
        view.name = mat.name.empty() ? nullptr : mat.name.c_str();
        view.source_object_id = mat.sourceObjectId.empty() ? nullptr : mat.sourceObjectId.c_str();
        view.base_color_rgba = mat.baseColorRgba;
        view.metallic = mat.metallic;
        view.roughness = mat.roughness;
        view.albedo_texture_path = mat.albedoTexturePath.empty() ? nullptr : mat.albedoTexturePath.c_str();
        view.material_model = static_cast<uint32_t>(mat.model);
        view.has_specular_color = mat.hasSpecularColor ? CLAY_TRUE : CLAY_FALSE;
        view.emissive_rgb = mat.emissiveRgb;
        view.emissive_strength = mat.emissiveStrength;
        view.specular_rgb = mat.specularRgb;
        view.shininess = mat.shininess;
        view.ior = mat.ior;
        view.normal_texture_path = mat.normalTexturePath.empty() ? nullptr : mat.normalTexturePath.c_str();
        view.emissive_texture_path = mat.emissiveTexturePath.empty() ? nullptr : mat.emissiveTexturePath.c_str();
        view.roughness_texture_path = mat.roughnessTexturePath.empty() ? nullptr : mat.roughnessTexturePath.c_str();
        view.metallic_texture_path = mat.metallicTexturePath.empty() ? nullptr : mat.metallicTexturePath.c_str();
        view.albedo_tex_index = mat.albedoTexIndex;
        view.normal_tex_index = mat.normalTexIndex;
        view.emissive_tex_index = mat.emissiveTexIndex;
        view.roughness_tex_index = mat.roughnessTexIndex;
        view.metallic_tex_index = mat.metallicTexIndex;

        ErrorScope err;
        if (sink_->add_material(sink_->ctx, &view, &outIndex, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "Failed to emit imported material.");
            return false;
        }
        return true;
    }

    bool AddMesh(const IoMeshData& mesh, std::string& error) const {
        if (!sink_ || !sink_->add_mesh) {
            error = "Import sink unavailable.";
            return false;
        }
        std::vector<ClayIoUvSetView> uvViews;
        uvViews.reserve(mesh.uvSets.size());
        for (const auto& uv : mesh.uvSets) {
            ClayIoUvSetView uvView{};
            uvView.struct_size = sizeof(ClayIoUvSetView);
            uvView.name = uv.name.c_str();
            uvView.values = uv.values.empty() ? nullptr : uv.values.data();
            uvView.value_count = static_cast<uint64_t>(uv.values.size());
            uvView.loop_indices = uv.loopIndices.empty() ? nullptr : uv.loopIndices.data();
            uvView.loop_index_count = static_cast<uint64_t>(uv.loopIndices.size());
            uvViews.push_back(uvView);
        }

        std::vector<ClayIoPrimvarView> primvarViews;
        primvarViews.reserve(mesh.primvars.size());
        for (const auto& pv : mesh.primvars) {
            ClayIoPrimvarView pvView{};
            pvView.struct_size = sizeof(ClayIoPrimvarView);
            pvView.name = pv.name.c_str();
            pvView.domain = static_cast<uint32_t>(pv.domain);
            pvView.value_type = static_cast<uint32_t>(pv.valueType);
            pvView.role = static_cast<uint32_t>(pv.role);
            pvView.component_count = pv.componentCount;
            pvView.element_count = pv.elementCount;
            pvView.assigned = pv.assigned.empty() ? nullptr : pv.assigned.data();
            pvView.float_values = pv.floatValues.empty() ? nullptr : pv.floatValues.data();
            pvView.int_values = pv.intValues.empty() ? nullptr : pv.intValues.data();
            primvarViews.push_back(pvView);
        }

        ClayIoMeshView view{};
        view.struct_size = sizeof(ClayIoMeshView);
        view.name = mesh.name.c_str();
        view.source_object_id = mesh.sourceObjectId.empty() ? nullptr : mesh.sourceObjectId.c_str();
        view.world_transform = mesh.worldTransform;
        view.positions = mesh.positions.empty() ? nullptr : mesh.positions.data();
        view.vertex_count = static_cast<uint64_t>(mesh.positions.size());
        view.face_vertex_counts = mesh.faceVertexCounts.empty() ? nullptr : mesh.faceVertexCounts.data();
        view.face_count = static_cast<uint64_t>(mesh.faceVertexCounts.size());
        view.face_vertex_indices = mesh.faceVertexIndices.empty() ? nullptr : mesh.faceVertexIndices.data();
        view.index_count = static_cast<uint64_t>(mesh.faceVertexIndices.size());
        view.corner_normals = mesh.cornerNormals.empty() ? nullptr : mesh.cornerNormals.data();
        view.corner_normal_count = static_cast<uint64_t>(mesh.cornerNormals.size());
        view.vertex_normals = mesh.vertexNormals.empty() ? nullptr : mesh.vertexNormals.data();
        view.vertex_normal_count = static_cast<uint64_t>(mesh.vertexNormals.size());
        view.uv_sets = uvViews.empty() ? nullptr : uvViews.data();
        view.uv_set_count = static_cast<uint64_t>(uvViews.size());
        view.colors = mesh.colors.empty() ? nullptr : mesh.colors.data();
        view.color_count = static_cast<uint64_t>(mesh.colors.size());
        view.colors_are_face_varying = mesh.colorsFaceVarying ? CLAY_TRUE : CLAY_FALSE;
        view.default_material_index = mesh.defaultMaterialIndex;
        view.default_material_name =
            mesh.defaultMaterialName.empty() ? nullptr : mesh.defaultMaterialName.c_str();
        view.corner_normal_values =
            mesh.cornerNormalValues.empty() ? nullptr : mesh.cornerNormalValues.data();
        view.corner_normal_value_count = static_cast<uint64_t>(mesh.cornerNormalValues.size());
        view.corner_normal_loop_indices =
            mesh.cornerNormalLoopIndices.empty() ? nullptr : mesh.cornerNormalLoopIndices.data();
        view.corner_normal_loop_index_count = static_cast<uint64_t>(mesh.cornerNormalLoopIndices.size());
        view.face_material_indices =
            mesh.faceMaterialIndices.empty() ? nullptr : mesh.faceMaterialIndices.data();
        view.face_material_index_count = static_cast<uint64_t>(mesh.faceMaterialIndices.size());
        view.edge_vertex_indices =
            mesh.edgeVertexIndices.empty() ? nullptr : mesh.edgeVertexIndices.data();
        view.edge_count = static_cast<uint64_t>(mesh.edgeVertexIndices.size() / 2u);
        view.primvars = primvarViews.empty() ? nullptr : primvarViews.data();
        view.primvar_count = static_cast<uint64_t>(primvarViews.size());

        ErrorScope err;
        if (sink_->add_mesh(sink_->ctx, &view, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "Failed to emit imported mesh.");
            return false;
        }
        return true;
    }

    void ReportProgress(float progress, const char* status) const noexcept {
        if (sink_ && sink_->report_progress) {
            sink_->report_progress(sink_->ctx, progress, status ? status : "");
        }
    }

private:
    const ClayIoImportSink* sink_ = nullptr;
};

struct IoFormatSpec {
    std::string formatId;
    std::string displayName;
    std::string pickerLabel;
    std::string filterDescription;
    std::string optionsHeading;
    std::vector<std::string> importExtensions;
    std::vector<std::string> exportExtensions;
    std::vector<std::string> sidecarExtensions;
    std::string optionsSchemaJson;
    std::string metadataJson;
    uint32_t capabilitiesFlags =
        CLAY_IO_CAP_MESHES | CLAY_IO_CAP_CORNER_NORMALS | CLAY_IO_CAP_MULTI_UV;
    ClayUpAxis defaultUpAxis = CLAY_UP_AXIS_Y;
    double defaultMetersPerUnit = 0.01;
    bool workerSafe = true;

    std::function<bool(const std::string& path,
                       const std::string& optionsJson,
                       const IoImportBuilder&,
                       std::string& err)> importFile;
    std::function<bool(const std::string& path,
                       const std::string& optionsJson,
                       const ClayIoSceneView& scene,
                       const std::function<void(float, const char*)>& progress,
                       std::string& err)> exportScene;
};

struct IoUriResolverSpec {
    std::string resolverId;
    std::string scheme;
    int32_t priority = 100;
    std::function<bool(std::string_view uri,
                       std::string_view anchor,
                       std::string& outResolvedPath,
                       std::string& outError)> resolve;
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
        if (raw_ && raw_->veto) {
            raw_->veto(raw_->ctx, reason);
        }
    }

private:
    const ClayPipelineHookResponse* raw_ = nullptr;
};

struct PipelineHookSpec {
    std::string hookId;
    std::string displayName;
    uint32_t eventMask = 0u;
    int32_t priority = 100;
    std::function<bool(const ClayPipelineEventView&, const PipelineHookReply&)> onEvent;
};

constexpr uint32_t PipelineEventBit(ClayPipelineEventKind kind) noexcept {
    return 1u << static_cast<uint32_t>(kind);
}

/** Movable, destructor-safe RAII registry for IO formats, URI resolvers, and pipeline hooks. */
class IoRegistry {
public:
    IoRegistry() = default;

    IoRegistry(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit IoRegistry(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~IoRegistry() { Clear(); }

    IoRegistry(const IoRegistry&) = delete;
    IoRegistry& operator=(const IoRegistry&) = delete;

    IoRegistry(IoRegistry&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          formats_(std::move(other.formats_)),
          resolvers_(std::move(other.resolvers_)),
          hooks_(std::move(other.hooks_)) {}

    IoRegistry& operator=(IoRegistry&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            formats_ = std::move(other.formats_);
            resolvers_ = std::move(other.resolvers_);
            hooks_ = std::move(other.hooks_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayIoApi) &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayIoApi* RawApi() const noexcept { return api_; }

    bool RegisterFormat(IoFormatSpec spec, std::string& error) {
        if (!Valid() || !api_->register_format) {
            error = "Host does not provide clay.io.";
            return false;
        }
        if (spec.formatId.empty()) {
            error = "IoFormatSpec requires non-empty formatId.";
            return false;
        }

        auto entry = std::make_unique<FormatEntry>();
        entry->spec = std::move(spec);

        std::vector<const char*> impExts;
        std::vector<const char*> expExts;
        std::vector<const char*> sidecarExts;
        for (const auto& s : entry->spec.importExtensions) {
            impExts.push_back(s.c_str());
        }
        for (const auto& s : entry->spec.exportExtensions) {
            expExts.push_back(s.c_str());
        }
        for (const auto& s : entry->spec.sidecarExtensions) {
            sidecarExts.push_back(s.c_str());
        }

        ClayIoFormatDesc cDesc{};
        cDesc.struct_size = sizeof(ClayIoFormatDesc);
        cDesc.format_id = entry->spec.formatId.c_str();
        cDesc.display_name = entry->spec.displayName.empty()
                                 ? entry->spec.formatId.c_str()
                                 : entry->spec.displayName.c_str();
        cDesc.picker_label = entry->spec.pickerLabel.empty() ? nullptr : entry->spec.pickerLabel.c_str();
        cDesc.filter_description =
            entry->spec.filterDescription.empty() ? nullptr : entry->spec.filterDescription.c_str();
        cDesc.options_heading =
            entry->spec.optionsHeading.empty() ? nullptr : entry->spec.optionsHeading.c_str();
        cDesc.import_extensions = impExts.empty() ? nullptr : impExts.data();
        cDesc.import_extension_count = static_cast<uint32_t>(impExts.size());
        cDesc.export_extensions = expExts.empty() ? nullptr : expExts.data();
        cDesc.export_extension_count = static_cast<uint32_t>(expExts.size());
        cDesc.sidecar_extensions = sidecarExts.empty() ? nullptr : sidecarExts.data();
        cDesc.sidecar_extension_count = static_cast<uint32_t>(sidecarExts.size());
        cDesc.options_schema_json =
            entry->spec.optionsSchemaJson.empty() ? nullptr : entry->spec.optionsSchemaJson.c_str();
        cDesc.metadata_json =
            entry->spec.metadataJson.empty() ? nullptr : entry->spec.metadataJson.c_str();
        cDesc.capabilities_flags = entry->spec.capabilitiesFlags;
        cDesc.default_up_axis = static_cast<uint32_t>(entry->spec.defaultUpAxis);
        cDesc.default_meters_per_unit = entry->spec.defaultMetersPerUnit;
        cDesc.worker_safe = entry->spec.workerSafe ? CLAY_TRUE : CLAY_FALSE;
        cDesc.user_data = entry.get();
        cDesc.import_file = entry->spec.importFile ? &ImportTrampoline : nullptr;
        cDesc.export_scene = entry->spec.exportScene ? &ExportTrampoline : nullptr;

        ErrorScope err;
        if (api_->register_format(owner_, &cDesc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_format failed.");
            return false;
        }
        formats_.push_back(std::move(entry));
        return true;
    }

    bool RegisterFormat(const HostContext& host, IoFormatSpec spec, std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterFormat(std::move(spec), error);
    }

    bool UnregisterFormat(std::string_view formatId) noexcept {
        if (!Valid() || !api_->unregister_format || formatId.empty()) {
            return false;
        }
        const std::string idStr(formatId);
        const ClayStatus status = api_->unregister_format(owner_, idStr.c_str());
        formats_.erase(
            std::remove_if(formats_.begin(), formats_.end(),
                           [&](const std::unique_ptr<FormatEntry>& e) {
                               return e && e->spec.formatId == idStr;
                           }),
            formats_.end());
        return status == CLAY_OK;
    }

    bool RegisterUriResolver(IoUriResolverSpec spec, std::string& error) {
        if (!Valid() || !api_->register_uri_resolver) {
            error = "Host does not provide clay.io.";
            return false;
        }
        if (spec.resolverId.empty() || spec.scheme.empty() || !spec.resolve) {
            error = "IoUriResolverSpec requires resolverId, scheme, and resolve callback.";
            return false;
        }

        auto entry = std::make_unique<UriEntry>();
        entry->spec = std::move(spec);

        ClayIoUriResolverDesc cDesc{};
        cDesc.struct_size = sizeof(ClayIoUriResolverDesc);
        cDesc.resolver_id = entry->spec.resolverId.c_str();
        cDesc.scheme = entry->spec.scheme.c_str();
        cDesc.priority = entry->spec.priority;
        cDesc.user_data = entry.get();
        cDesc.resolve = &ResolveUriTrampoline;

        ErrorScope err;
        if (api_->register_uri_resolver(owner_, &cDesc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_uri_resolver failed.");
            return false;
        }
        resolvers_.push_back(std::move(entry));
        return true;
    }

    bool RegisterUriResolver(const HostContext& host, IoUriResolverSpec spec, std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterUriResolver(std::move(spec), error);
    }

    bool UnregisterUriResolver(std::string_view resolverId) noexcept {
        if (!Valid() || !api_->unregister_uri_resolver || resolverId.empty()) {
            return false;
        }
        const std::string idStr(resolverId);
        const ClayStatus status = api_->unregister_uri_resolver(owner_, idStr.c_str());
        resolvers_.erase(
            std::remove_if(resolvers_.begin(), resolvers_.end(),
                           [&](const std::unique_ptr<UriEntry>& e) {
                               return e && e->spec.resolverId == idStr;
                           }),
            resolvers_.end());
        return status == CLAY_OK;
    }

    bool RegisterPipelineHook(PipelineHookSpec spec, std::string& error) {
        if (!Valid() || !api_->register_pipeline_hook) {
            error = "Host does not provide clay.io.";
            return false;
        }
        if (spec.hookId.empty() || !spec.onEvent) {
            error = "PipelineHookSpec requires hookId and onEvent callback.";
            return false;
        }

        auto entry = std::make_unique<HookEntry>();
        entry->spec = std::move(spec);

        ClayPipelineHookDesc cDesc{};
        cDesc.struct_size = sizeof(ClayPipelineHookDesc);
        cDesc.hook_id = entry->spec.hookId.c_str();
        cDesc.display_name = entry->spec.displayName.empty()
                                 ? entry->spec.hookId.c_str()
                                 : entry->spec.displayName.c_str();
        cDesc.event_mask = entry->spec.eventMask;
        cDesc.priority = entry->spec.priority;
        cDesc.user_data = entry.get();
        cDesc.on_event = &PipelineHookTrampoline;

        ErrorScope err;
        if (api_->register_pipeline_hook(owner_, &cDesc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_pipeline_hook failed.");
            return false;
        }
        hooks_.push_back(std::move(entry));
        return true;
    }

    bool RegisterPipelineHook(const HostContext& host, PipelineHookSpec spec, std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterPipelineHook(std::move(spec), error);
    }

    bool UnregisterPipelineHook(std::string_view hookId) noexcept {
        if (!Valid() || !api_->unregister_pipeline_hook || hookId.empty()) {
            return false;
        }
        const std::string idStr(hookId);
        const ClayStatus status = api_->unregister_pipeline_hook(owner_, idStr.c_str());
        hooks_.erase(
            std::remove_if(hooks_.begin(), hooks_.end(),
                           [&](const std::unique_ptr<HookEntry>& e) {
                               return e && e->spec.hookId == idStr;
                           }),
            hooks_.end());
        return status == CLAY_OK;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unregister_pipeline_hook) {
                for (auto it = hooks_.rbegin(); it != hooks_.rend(); ++it) {
                    if (*it) {
                        (void)api_->unregister_pipeline_hook(owner_, (*it)->spec.hookId.c_str());
                    }
                }
            }
            if (api_->unregister_uri_resolver) {
                for (auto it = resolvers_.rbegin(); it != resolvers_.rend(); ++it) {
                    if (*it) {
                        (void)api_->unregister_uri_resolver(owner_, (*it)->spec.resolverId.c_str());
                    }
                }
            }
            if (api_->unregister_format) {
                for (auto it = formats_.rbegin(); it != formats_.rend(); ++it) {
                    if (*it) {
                        (void)api_->unregister_format(owner_, (*it)->spec.formatId.c_str());
                    }
                }
            }
        }
        hooks_.clear();
        resolvers_.clear();
        formats_.clear();
    }

private:
    struct FormatEntry {
        IoFormatSpec spec;
    };
    struct UriEntry {
        IoUriResolverSpec spec;
    };
    struct HookEntry {
        PipelineHookSpec spec;
    };

    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayIoApi*>(
                host->query_interface(host, CLAY_IFACE_IO, CLAY_ABI_VERSION));
        }
    }

    static ClayStatus CLAY_EXT_CALL ImportTrampoline(void* ud,
                                                     const char* path,
                                                     const char* optionsJson,
                                                     const ClayIoImportSink* sink,
                                                     ClayErrorBuffer* outErr) {
        auto* e = static_cast<FormatEntry*>(ud);
        if (!e || !e->spec.importFile || !path) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            std::string err;
            if (!e->spec.importFile(std::string(path),
                                    optionsJson ? std::string(optionsJson) : std::string{},
                                    IoImportBuilder(sink),
                                    err)) {
                clay_write_error(outErr, err.empty() ? "Import failed." : err.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outErr, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outErr, "Unknown exception during import.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL ExportTrampoline(void* ud,
                                                     const char* path,
                                                     const char* optionsJson,
                                                     const ClayIoSceneView* scene,
                                                     void* progressCtx,
                                                     ClayIoProgressFn progressCb,
                                                     ClayErrorBuffer* outErr) {
        auto* e = static_cast<FormatEntry*>(ud);
        if (!e || !e->spec.exportScene || !path || !scene) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            std::string err;
            auto prog = [progressCtx, progressCb](float p, const char* msg) {
                if (progressCb) {
                    progressCb(progressCtx, p, msg ? msg : "");
                }
            };
            if (!e->spec.exportScene(std::string(path),
                                     optionsJson ? std::string(optionsJson) : std::string{},
                                     *scene,
                                     prog,
                                     err)) {
                clay_write_error(outErr, err.empty() ? "Export failed." : err.c_str());
                return CLAY_ERR_UNKNOWN;
            }
            return CLAY_OK;
        } catch (const std::exception& ex) {
            clay_write_error(outErr, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outErr, "Unknown exception during export.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL ResolveUriTrampoline(void* ud,
                                                         const char* uri,
                                                         const char* anchor,
                                                         ClayByteWriter* outPath,
                                                         ClayErrorBuffer* outErr) {
        auto* e = static_cast<UriEntry*>(ud);
        if (!e || !e->spec.resolve || !uri || !outPath || !outPath->write) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            std::string resolved;
            std::string err;
            if (!e->spec.resolve(std::string_view(uri),
                                 anchor ? std::string_view(anchor) : std::string_view{},
                                 resolved,
                                 err)) {
                if (!err.empty()) {
                    clay_write_error(outErr, err.c_str());
                }
                return CLAY_ERR_NOT_FOUND;
            }
            return clay_write_str(outPath, resolved.data(), static_cast<uint64_t>(resolved.size()));
        } catch (const std::exception& ex) {
            clay_write_error(outErr, ex.what());
            return CLAY_ERR_UNKNOWN;
        } catch (...) {
            clay_write_error(outErr, "Unknown exception resolving URI.");
            return CLAY_ERR_UNKNOWN;
        }
    }

    static ClayStatus CLAY_EXT_CALL PipelineHookTrampoline(void* ud,
                                                           const ClayPipelineEventView* ev,
                                                           const ClayPipelineHookResponse* resp) {
        auto* e = static_cast<HookEntry*>(ud);
        if (!e || !e->spec.onEvent || !ev || !resp) {
            return CLAY_ERR_INVALID_ARGUMENT;
        }
        try {
            return e->spec.onEvent(*ev, PipelineHookReply(resp)) ? CLAY_OK : CLAY_ERR_UNKNOWN;
        } catch (...) {
            return CLAY_ERR_UNKNOWN;
        }
    }

    const ClayIoApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::unique_ptr<FormatEntry>> formats_;
    std::vector<std::unique_ptr<UriEntry>> resolvers_;
    std::vector<std::unique_ptr<HookEntry>> hooks_;
};

} // namespace clay::ext
