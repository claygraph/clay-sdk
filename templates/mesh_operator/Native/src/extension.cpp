#include <clay_ext/extension.hpp>
#include <clay_ext/math.hpp>
#include <clay_ext/mesh_op.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace {

struct SmoothTask {
    int iterations = 1;
    float factor = 0.5f;
};

class AcmeMeshOperatorExtension final : public clay::ext::Extension {
public:
    bool Initialize(const clay::ext::HostContext& host, std::string& error) override {
        clay::ext::MeshOpSpec<SmoothTask> spec;
        spec.typeId = "acme.mesh-operator";
        spec.displayName = "Acme Laplacian Smooth";
        spec.category = "Mesh";
        spec.prepare = [](const clay::ext::MeshOpBuildView& build,
                          SmoothTask& task,
                          std::string&) {
            const auto params = build.Params();
            task.iterations = std::clamp(static_cast<int>(params.Int("iterations", 1)), 0, 32);
            task.factor = std::clamp(static_cast<float>(params.Number("factor", 0.5)), 0.0f, 1.0f);
            return true;
        };
        spec.execute = [](const SmoothTask& task,
                          const clay::ext::MeshOpTaskHandle& io,
                          std::string& err) {
            clay::ext::MeshBuffer mesh;
            if (!io.ReadInput(mesh)) {
                err = "Failed to read input mesh.";
                return false;
            }
            if (mesh.Empty() || task.iterations == 0 || task.factor <= 0.0f)
                return io.SetOutput(mesh, err);

            const size_t n = mesh.positions.size();
            std::vector<std::vector<uint32_t>> neighbors(n);
            size_t cursor = 0;
            for (uint32_t count : mesh.faceVertexCounts) {
                for (uint32_t k = 0; k < count; ++k) {
                    const uint32_t a = mesh.faceVertexIndices[cursor + k];
                    const uint32_t b = mesh.faceVertexIndices[cursor + ((k + 1u) % count)];
                    if (a < n && b < n) {
                        neighbors[a].push_back(b);
                        neighbors[b].push_back(a);
                    }
                }
                cursor += count;
            }

            std::vector<ClayVec3> next(n);
            for (int iter = 0; iter < task.iterations; ++iter) {
                for (size_t i = 0; i < n; ++i) {
                    if (neighbors[i].empty()) {
                        next[i] = mesh.positions[i];
                        continue;
                    }
                    ClayVec3 avg{0.0f, 0.0f, 0.0f};
                    for (uint32_t nb : neighbors[i])
                        avg = clay::ext::math::Add(avg, mesh.positions[nb]);
                    avg = clay::ext::math::Mul(avg, 1.0f / static_cast<float>(neighbors[i].size()));
                    next[i] = clay::ext::math::Lerp(mesh.positions[i], avg, task.factor);
                }
                mesh.positions.swap(next);
            }
            return io.SetOutput(mesh, err);
        };
        if (!meshOps_.Register(host, std::move(spec), error))
            return false;

        host.LogInfo("Acme Mesh Operator initialized.");
        return true;
    }

    void Shutdown() override { meshOps_.Clear(); }

private:
    clay::ext::MeshOpRegistryHandle meshOps_;
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeMeshOperatorExtension)
