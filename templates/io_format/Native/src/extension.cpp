#include <clay_ext/extension.hpp>
#include <clay_ext/io.hpp>

#include <fstream>
#include <sstream>
#include <string>

namespace {

class AcmeIoFormatExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::IoFormatSpec fmt;
        fmt.formatId = "acme.io-format";
        fmt.displayName = "Acme Point Mesh (.acmemesh)";
        fmt.importExtensions = {"acmemesh"};
        fmt.exportExtensions = {"acmemesh"};
        fmt.exportMeshes = [](const std::string& path,
                              std::span<const ClayIoMeshView> meshes,
                              std::string& err) {
            std::ofstream out(path, std::ios::trunc);
            if (!out) {
                err = "Could not open output file.";
                return false;
            }
            for (const auto& m : meshes) {
                out << "M " << (m.name && *m.name ? m.name : "Mesh") << "\n";
                for (uint64_t i = 0; i < m.vertex_count; ++i)
                    out << "V " << m.positions[i].x << " " << m.positions[i].y << " " << m.positions[i].z << "\n";
                uint64_t cursor = 0;
                for (uint64_t f = 0; f < m.face_count; ++f) {
                    const uint32_t cnt = m.face_vertex_counts[f];
                    out << "F";
                    for (uint32_t k = 0; k < cnt && cursor + k < m.index_count; ++k)
                        out << " " << m.face_vertex_indices[cursor + k];
                    out << "\n";
                    cursor += cnt;
                }
            }
            return out.good();
        };
        fmt.importFile = [](const std::string& path,
                            const clay::ext::IoImportBuilder& builder,
                            std::string& err) {
            std::ifstream in(path);
            if (!in) {
                err = "Could not open input file.";
                return false;
            }
            clay::ext::IoMeshData cur;
            cur.name = "AcmeMesh";
            std::string line;
            while (std::getline(in, line)) {
                std::istringstream iss(line);
                std::string tag;
                if (!(iss >> tag)) continue;
                if (tag == "M") {
                    if (!cur.positions.empty()) {
                        if (!builder.AddMesh(cur, err)) return false;
                        cur = {};
                    }
                    iss >> cur.name;
                } else if (tag == "V") {
                    ClayVec3 p{};
                    if (iss >> p.x >> p.y >> p.z) cur.positions.push_back(p);
                } else if (tag == "F") {
                    uint32_t idx = 0;
                    uint32_t cnt = 0;
                    while (iss >> idx) {
                        cur.faceVertexIndices.push_back(idx);
                        ++cnt;
                    }
                    if (cnt >= 3) cur.faceVertexCounts.push_back(cnt);
                }
            }
            if (!cur.positions.empty())
                return builder.AddMesh(cur, err);
            return true;
        };
        if (!io_.RegisterFormat(host, std::move(fmt), error))
            return false;

        host.LogInfo("Loaded acme.io-format.");
        return true;
    }

    void Shutdown() override { io_.Clear(); }

private:
    clay::ext::IoRegistryHandle io_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeIoFormatExtension)
