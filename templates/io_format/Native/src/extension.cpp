/**
 * @file extension.cpp
 * @brief Acme I/O Format — canonical Host ABI 1.0 template exercising:
 *   - `clay.io`: custom `.acme` ASCII mesh format importer (`importFile`) and
 *     exporter (`exportScene`) with options schema via `clay::ext::schema`,
 *     plus a pre-export pipeline validation hook (`RegisterPipelineHook`).
 *   - Hot-reload state preservation via `SerializeHotState` / `DeserializeHotState`.
 */
#include <clay_ext/clay_ext.hpp>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kFormatId = "acme.io-format.acme";
constexpr const char* kHookId   = "acme.io-format.pre_export_qc";

struct HotState {
    uint32_t magic = 0x494F4631u; // 'IOF1'
    uint32_t version = 1u;
    uint32_t importCount = 0u;
    uint32_t exportCount = 0u;
    uint32_t hookRuns = 0u;
};

class AcmeIoFormatExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        io_ = IoRegistry(host);
        if (!io_) {
            error = "Host does not provide clay.io.";
            return false;
        }

        IoFormatSpec fmt;
        fmt.formatId = kFormatId;
        fmt.displayName = "Acme Mesh (.acme)";
        fmt.pickerLabel = "Acme Mesh";
        fmt.filterDescription = "Acme Mesh Files (*.acme)";
        fmt.optionsHeading = "Acme Format Options";
        fmt.importExtensions = {".acme"};
        fmt.exportExtensions = {".acme"};
        Json scaleOpt = schema::Number(0.001, 1000.0, "Uniform import/export scale factor.");
        scaleOpt.Set("default", 1.0);
        fmt.optionsSchemaJson = schema::Object({
            {"scale", std::move(scaleOpt)}
        }, {}).Dump();
        fmt.capabilitiesFlags = CLAY_IO_CAP_MESHES | CLAY_IO_CAP_CORNER_NORMALS;
        fmt.defaultUpAxis = CLAY_UP_AXIS_Y;
        fmt.defaultMetersPerUnit = 1.0;
        fmt.workerSafe = true;

        fmt.importFile = [this](const std::string& path,
                                const std::string& optionsJson,
                                const IoImportBuilder& builder,
                                std::string& err) -> bool {
            std::ifstream in(path);
            if (!in) {
                err = "Unable to open input file: " + path;
                return false;
            }
            float scale = 1.0f;
            Json opts;
            if (!optionsJson.empty() && Json::Parse(optionsJson, opts)) {
                scale = static_cast<float>(opts.Double("scale", 1.0));
            }

            IoMeshData mesh;
            mesh.name = "AcmeImportedMesh";

            std::string line;
            while (std::getline(in, line)) {
                if (line.empty() || line[0] == '#') {
                    continue;
                }
                std::istringstream ss(line);
                std::string tag;
                ss >> tag;
                if (tag == "v") {
                    float x = 0.0f, y = 0.0f, z = 0.0f;
                    if (ss >> x >> y >> z) {
                        mesh.positions.push_back(ClayVec3{x * scale, y * scale, z * scale});
                    }
                } else if (tag == "f") {
                    std::vector<uint32_t> face;
                    uint32_t idx = 0u;
                    while (ss >> idx) {
                        face.push_back(idx);
                    }
                    if (face.size() >= 3u) {
                        mesh.faceVertexCounts.push_back(static_cast<uint32_t>(face.size()));
                        mesh.faceVertexIndices.insert(
                            mesh.faceVertexIndices.end(), face.begin(), face.end());
                    }
                }
            }

            if (mesh.positions.empty()) {
                err = "No vertices found in .acme file.";
                return false;
            }
            builder.ReportProgress(1.0f, "Imported Acme mesh.");
            if (!builder.AddMesh(mesh, err)) {
                return false;
            }
            importCount_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        };

        fmt.exportScene = [this](const std::string& path,
                                 const std::string& optionsJson,
                                 const ClayIoSceneView& scene,
                                 const std::function<void(float, const char*)>& progress,
                                 std::string& err) -> bool {
            std::ofstream out(path, std::ios::trunc);
            if (!out) {
                err = "Unable to write output file: " + path;
                return false;
            }
            float scale = 1.0f;
            Json opts;
            if (!optionsJson.empty() && Json::Parse(optionsJson, opts)) {
                scale = static_cast<float>(opts.Double("scale", 1.0));
            }

            out << "# Acme Mesh Export\n";
            uint32_t vertexBase = 0u;
            for (uint64_t m = 0u; m < scene.mesh_count; ++m) {
                const ClayIoMeshView& mesh = scene.meshes[m];
                if (mesh.name) {
                    out << "# mesh " << mesh.name << "\n";
                }
                for (uint64_t v = 0u; v < mesh.vertex_count; ++v) {
                    const Vec3 p = Vec3(mesh.positions[v]) * scale;
                    out << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
                }
                uint64_t cursor = 0u;
                for (uint64_t f = 0u; f < mesh.face_count; ++f) {
                    const uint32_t cnt = mesh.face_vertex_counts[f];
                    if (cursor + cnt <= mesh.index_count && cnt >= 3u) {
                        out << 'f';
                        for (uint32_t k = 0u; k < cnt; ++k) {
                            out << ' ' << (vertexBase + mesh.face_vertex_indices[cursor + k]);
                        }
                        out << '\n';
                    }
                    cursor += cnt;
                }
                vertexBase += static_cast<uint32_t>(mesh.vertex_count);
                if (progress && scene.mesh_count > 0u) {
                    progress(static_cast<float>(m + 1u) / static_cast<float>(scene.mesh_count),
                             "Exporting Acme meshes");
                }
            }

            if (!out.good()) {
                err = "I/O error while flushing .acme file.";
                return false;
            }
            exportCount_.fetch_add(1u, std::memory_order_relaxed);
            return true;
        };

        if (!io_.RegisterFormat(std::move(fmt), error)) {
            return false;
        }

        // Register a non-blocking pre-export QC diagnostic hook.
        PipelineHookSpec hook;
        hook.hookId = kHookId;
        hook.displayName = "Acme Export QC Hook";
        hook.eventMask = PipelineEventBit(CLAY_PIPELINE_PRE_EXPORT);
        hook.priority = 100;
        hook.onEvent = [this](const ClayPipelineEventView& evt,
                              const PipelineHookReply& reply) -> bool {
            hookRuns_.fetch_add(1u, std::memory_order_relaxed);
            if (!evt.file_path_utf8 || evt.file_path_utf8[0] == '\0') {
                reply.AddDiagnostic(
                    CLAY_QC_WARNING,
                    "acme.io.empty_target",
                    "/",
                    "Export target path is empty.");
            }
            return true;
        };
        if (!io_.RegisterPipelineHook(std::move(hook), error)) {
            return false;
        }

        host.LogInfo("Acme I/O Format registered (.acme format + pre-export QC hook).");
        return true;
    }

    void Shutdown() override {
        io_.Clear();
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        HotState snapshot{};
        snapshot.importCount = importCount_.load(std::memory_order_relaxed);
        snapshot.exportCount = exportCount_.load(std::memory_order_relaxed);
        snapshot.hookRuns = hookRuns_.load(std::memory_order_relaxed);
        outBytes.resize(sizeof(HotState));
        std::memcpy(outBytes.data(), &snapshot, sizeof(HotState));
        return true;
    }

    bool DeserializeHotState(std::span<const uint8_t> bytes) override {
        if (bytes.size() != sizeof(HotState)) {
            return false;
        }
        HotState restored{};
        std::memcpy(&restored, bytes.data(), sizeof(HotState));
        if (restored.magic != 0x494F4631u || restored.version != 1u) {
            return false;
        }
        importCount_.store(restored.importCount, std::memory_order_relaxed);
        exportCount_.store(restored.exportCount, std::memory_order_relaxed);
        hookRuns_.store(restored.hookRuns, std::memory_order_relaxed);
        return true;
    }

private:
    HostContext host_;
    IoRegistry io_;
    std::atomic<uint32_t> importCount_{0u};
    std::atomic<uint32_t> exportCount_{0u};
    std::atomic<uint32_t> hookRuns_{0u};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeIoFormatExtension)
