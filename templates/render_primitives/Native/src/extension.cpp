/**
 * @file extension.cpp
 * @brief Acme Render Primitives — canonical Host ABI 1.0 template exercising:
 *   - `clay.render_primitives`: `UpsertStrands`, `UpsertParticles`,
 *     `UpsertInstanceBatch`, and `'VOL8'` sparse 8^3 brick volume publication
 *     via `clay::ext::SparseVolumeBuilder`.
 *   - `clay.gpu_compute`: zero-copy `ClayGpuBufferHandle` upload when Vulkan
 *     compute is available, with automatic deterministic CPU host fallback
 *     in headless environments.
 *   - `clay.prim`: typed scene domain evaluator keeping procedural streams
 *     synchronized with stage time and topology.
 *   - `clay.commands`: status query command declared with `clay::ext::CmdParams`,
 *     plus live hot-reload state preservation.
 */
#include <clay_ext/clay_ext.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace clay::ext;

constexpr const char* kEvaluatorId = "acme.render-primitives.evaluator";
constexpr const char* kStatusCmdId = "acme.render-primitives.status";

constexpr uint32_t kStrandCurves   = 36u;
constexpr uint32_t kVertsPerCurve  = 6u;
constexpr uint32_t kParticleCount  = 128u;
constexpr uint32_t kInstanceCount  = 16u;
constexpr uint32_t kVolumeVoxelDim = 16u; // 2x2x2 bricks of 8^3 = 8 active bricks

struct HotState {
    uint32_t magic = 0x52505231u; // 'RPR1'
    uint32_t version = 1u;
    float phase = 0.0f;
    float densityScale = 1.6f;
    uint32_t syncCount = 0u;
    uint32_t gpuZeroCopyActive = 0u;
};

struct ProceduralStreams {
    std::vector<float> strandPointsRadius;
    std::vector<uint32_t> strandOffsets;
    std::vector<float> strandUvs;
    BBox3 strandBounds;

    std::vector<float> particlePosRadius;
    std::vector<uint32_t> particleColors;
    BBox3 particleBounds;

    std::vector<float> instanceTransforms3x4;
    std::vector<float> instanceCustomVec4;
    BBox3 instanceBounds;
};

uint32_t PackRgba8(float r, float g, float b, float a) noexcept {
    const auto toU8 = [](float v) -> uint32_t {
        return static_cast<uint32_t>(std::lround(Clamp(v, 0.0f, 1.0f) * 255.0f));
    };
    return toU8(r) | (toU8(g) << 8u) | (toU8(b) << 16u) | (toU8(a) << 24u);
}

void BuildProceduralStreams(float phase, ProceduralStreams& out) {
    // 1. Hair / grass strands (6x6 grid of curved tapered strands)
    const uint32_t totalStrandVerts = kStrandCurves * kVertsPerCurve;
    out.strandPointsRadius.resize(static_cast<size_t>(totalStrandVerts) * 4u);
    out.strandOffsets.resize(static_cast<size_t>(kStrandCurves) + 1u);
    out.strandUvs.resize(static_cast<size_t>(totalStrandVerts) * 2u);
    out.strandBounds = BBox3::Empty();

    for (uint32_t c = 0u; c < kStrandCurves; ++c) {
        const uint32_t base = c * kVertsPerCurve;
        out.strandOffsets[c] = base;
        const float gx = static_cast<float>(c % 6u) - 2.5f;
        const float gz = static_cast<float>(c / 6u) - 2.5f;
        const float hash = static_cast<float>(c) / static_cast<float>(kStrandCurves);
        const float sway = std::sin(phase * 1.5f + hash * kTwoPi) * 0.14f;

        for (uint32_t v = 0u; v < kVertsPerCurve; ++v) {
            const float t = static_cast<float>(v) / static_cast<float>(kVertsPerCurve - 1u);
            const Vec3 p{
                gx * 0.25f + sway * t * t,
                t * 1.15f,
                gz * 0.25f + std::cos(phase + hash * kTwoPi) * 0.08f * t * t
            };
            const size_t idx = static_cast<size_t>(base + v);
            out.strandPointsRadius[idx * 4u + 0u] = p.x;
            out.strandPointsRadius[idx * 4u + 1u] = p.y;
            out.strandPointsRadius[idx * 4u + 2u] = p.z;
            out.strandPointsRadius[idx * 4u + 3u] = Lerp(0.025f, 0.004f, t);
            out.strandUvs[idx * 2u + 0u] = t;
            out.strandUvs[idx * 2u + 1u] = hash;
            out.strandBounds.Expand(p);
        }
    }
    out.strandOffsets[kStrandCurves] = totalStrandVerts;

    // 2. Spiral sphere-impostor particle cloud
    out.particlePosRadius.resize(static_cast<size_t>(kParticleCount) * 4u);
    out.particleColors.resize(kParticleCount);
    out.particleBounds = BBox3::Empty();

    for (uint32_t i = 0u; i < kParticleCount; ++i) {
        const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(kParticleCount);
        const float angle = u * 8.0f * kTwoPi + phase;
        const float radius = 0.4f + 1.6f * std::sqrt(u);
        const Vec3 p{
            std::cos(angle) * radius,
            0.35f + u * 1.8f + 0.12f * std::sin(angle * 2.0f),
            std::sin(angle) * radius
        };
        out.particlePosRadius[i * 4u + 0u] = p.x;
        out.particlePosRadius[i * 4u + 1u] = p.y;
        out.particlePosRadius[i * 4u + 2u] = p.z;
        out.particlePosRadius[i * 4u + 3u] = 0.045f + 0.025f * (1.0f - u);
        out.particleColors[i] = PackRgba8(0.25f + 0.7f * u, 0.65f, 1.0f - 0.55f * u, 1.0f);
        out.particleBounds.Expand(p);
    }

    // 3. Procedural GPU mesh instance ring (row-major mat3x4 per instance)
    out.instanceTransforms3x4.resize(static_cast<size_t>(kInstanceCount) * 12u, 0.0f);
    out.instanceCustomVec4.resize(static_cast<size_t>(kInstanceCount) * 4u, 0.0f);
    out.instanceBounds = BBox3::Empty();

    for (uint32_t i = 0u; i < kInstanceCount; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(kInstanceCount);
        const float a = u * kTwoPi + phase * 0.5f;
        const float c = std::cos(a);
        const float s = std::sin(a);
        const float sc = 0.35f;
        const Vec3 pos{c * 2.6f, 0.25f + 0.15f * std::sin(a * 3.0f), s * 2.6f};

        float* m = out.instanceTransforms3x4.data() + static_cast<size_t>(i) * 12u;
        m[0] =  c * sc; m[2]  = s * sc; m[3]  = pos.x;
        m[5] =  sc;                     m[7]  = pos.y;
        m[8] = -s * sc; m[10] = c * sc; m[11] = pos.z;

        out.instanceCustomVec4[i * 4u + 0u] = u;
        out.instanceCustomVec4[i * 4u + 1u] = 1.0f - u;
        out.instanceCustomVec4[i * 4u + 2u] = 0.5f + 0.5f * std::sin(a);
        out.instanceCustomVec4[i * 4u + 3u] = 1.0f;
        out.instanceBounds.Expand(pos - Vec3(sc)).Expand(pos + Vec3(sc));
    }
}

class AcmeRenderPrimitivesExtension final : public Extension {
public:
    bool Initialize(const HostContext& host, std::string& error) override {
        host_ = host;
        primitives_ = RenderPrimitives(host);
        if (!primitives_) {
            error = "Host does not provide clay.render_primitives.";
            return false;
        }
        gpu_ = GpuCompute(host);

        (void)PublishStreams(state_.phase, error);

        struct SyncState {
            float lastTime = 0.0f;
            bool dirty = false;
        };
        auto evalRes = prims_.RegisterTypedDomainEvaluator<SyncState>(
            host, kEvaluatorId, CLAY_EVAL_PHASE_SIMULATION, 100u,
            [](SyncState& s) { s.lastTime = 0.0f; s.dirty = true; },
            [](SyncState& s, std::string_view) { s.dirty = true; },
            [](SyncState& s, const std::vector<std::string_view>&) { s.dirty = true; },
            [this](SyncState& s, double timeSeconds, double, bool) {
                const float t = static_cast<float>(timeSeconds);
                if (s.dirty || std::fabs(t - s.lastTime) > 1e-4f) {
                    s.lastTime = t;
                    s.dirty = false;
                    std::string syncErr;
                    (void)PublishStreams(t * 0.75f + state_.phase, syncErr);
                }
            });
        if (!evalRes) {
            error = evalRes.Message();
            return false;
        }

        if (!RegisterStatusCommand(host, error)) {
            return false;
        }

        host.LogInfo(
            "Acme Render Primitives ready (strands, particles, instances, 'VOL8' sparse volume).");
        return true;
    }

    void Shutdown() override {
        commands_.Clear();
        prims_.Clear();
        primitives_.Clear();
        ResetGpuBuffers();
        volumeGpuCache_.Reset();
        strandHandle_ = CLAY_INVALID_HANDLE;
        particleHandle_ = CLAY_INVALID_HANDLE;
        instanceHandle_ = CLAY_INVALID_HANDLE;
        volumeHandle_ = CLAY_INVALID_HANDLE;
    }

    bool SerializeHotState(std::vector<uint8_t>& outBytes) override {
        outBytes.resize(sizeof(HotState));
        std::memcpy(outBytes.data(), &state_, sizeof(HotState));
        return true;
    }

    bool DeserializeHotState(std::span<const uint8_t> bytes) override {
        if (bytes.size() != sizeof(HotState)) {
            return false;
        }
        HotState restored{};
        std::memcpy(&restored, bytes.data(), sizeof(HotState));
        if (restored.magic != state_.magic || restored.version != state_.version) {
            return false;
        }
        state_ = restored;
        return true;
    }

private:
    void ResetGpuBuffers() noexcept {
        gpuStrandPoints_.Reset();
        gpuStrandOffsets_.Reset();
        gpuStrandUvs_.Reset();
        gpuParticlePos_.Reset();
        gpuParticleColors_.Reset();
        gpuInstanceXforms_.Reset();
        gpuInstanceCustom_.Reset();
    }

    bool TryUploadStreamBuffers(const ProceduralStreams& p) {
        ClayGpuDeviceInfo info{};
        if (!gpu_ || !gpu_.GetDeviceInfo(info)) {
            return false;
        }
        constexpr uint32_t kUsage =
            CLAY_GPU_BUFFER_USAGE_STORAGE | CLAY_GPU_BUFFER_USAGE_TRANSFER_DST;
        auto upload = [&](GpuBuffer& buf, const void* data, uint64_t bytes) -> bool {
            std::string err;
            if (!buf) {
                buf = gpu_.CreateBuffer(bytes, kUsage, err);
                if (!buf) {
                    return false;
                }
            }
            return buf.Upload(0u, data, bytes, err);
        };
        const bool ok =
            upload(gpuStrandPoints_, p.strandPointsRadius.data(), p.strandPointsRadius.size() * sizeof(float)) &&
            upload(gpuStrandOffsets_, p.strandOffsets.data(), p.strandOffsets.size() * sizeof(uint32_t)) &&
            upload(gpuStrandUvs_, p.strandUvs.data(), p.strandUvs.size() * sizeof(float)) &&
            upload(gpuParticlePos_, p.particlePosRadius.data(), p.particlePosRadius.size() * sizeof(float)) &&
            upload(gpuParticleColors_, p.particleColors.data(), p.particleColors.size() * sizeof(uint32_t)) &&
            upload(gpuInstanceXforms_, p.instanceTransforms3x4.data(), p.instanceTransforms3x4.size() * sizeof(float)) &&
            upload(gpuInstanceCustom_, p.instanceCustomVec4.data(), p.instanceCustomVec4.size() * sizeof(float));
        if (!ok) {
            ResetGpuBuffers();
        }
        return ok;
    }

    bool PublishStreams(float phase, std::string& error) {
        BuildProceduralStreams(phase, streams_);
        const bool useGpu = TryUploadStreamBuffers(streams_);

        // 1. Strands
        ClayRenderStrandDesc strandDesc{};
        strandDesc.struct_size = sizeof(ClayRenderStrandDesc);
        strandDesc.owner_prim_path = "/World/AcmeStrands";
        strandDesc.object_to_world = Mat4::Identity();
        strandDesc.curve_count = kStrandCurves;
        strandDesc.vertex_count = kStrandCurves * kVertsPerCurve;
        strandDesc.basis = CLAY_RENDER_STRAND_BASIS_CATMULL_ROM;
        strandDesc.cast_shadows = CLAY_TRUE;
        strandDesc.local_bounds = streams_.strandBounds;
        if (useGpu) {
            strandDesc.points_xyz_radius = gpuStrandPoints_.Handle();
            strandDesc.curve_offsets = gpuStrandOffsets_.Handle();
            strandDesc.uvs_or_zero = gpuStrandUvs_.Handle();
        } else {
            strandDesc.host_points_xyz_radius = streams_.strandPointsRadius.data();
            strandDesc.host_curve_offsets = streams_.strandOffsets.data();
            strandDesc.host_uvs = streams_.strandUvs.data();
        }
        if (!primitives_.UpsertStrands(strandHandle_, strandDesc, error)) {
            return false;
        }

        // 2. Particles
        ClayRenderParticleDesc particleDesc{};
        particleDesc.struct_size = sizeof(ClayRenderParticleDesc);
        particleDesc.owner_prim_path = "/World/AcmeParticles";
        particleDesc.object_to_world = Mat4::Identity();
        particleDesc.mode = CLAY_RENDER_PARTICLE_SPHERE_IMPOSTOR;
        particleDesc.max_count = kParticleCount;
        particleDesc.cast_shadows = CLAY_TRUE;
        particleDesc.local_bounds = streams_.particleBounds;
        if (useGpu) {
            particleDesc.pos_radius = gpuParticlePos_.Handle();
            particleDesc.color_rgba8_or_zero = gpuParticleColors_.Handle();
        } else {
            particleDesc.host_pos_radius = streams_.particlePosRadius.data();
            particleDesc.host_color_rgba8 = streams_.particleColors.data();
        }
        if (!primitives_.UpsertParticles(particleHandle_, particleDesc, error)) {
            return false;
        }

        // 3. Instance batch
        ClayRenderInstanceBatchDesc instanceDesc{};
        instanceDesc.struct_size = sizeof(ClayRenderInstanceBatchDesc);
        instanceDesc.owner_prim_path = "/World/AcmeInstances";
        instanceDesc.prototype_mesh_prim_path = "/World/Cube";
        instanceDesc.max_count = kInstanceCount;
        instanceDesc.cast_shadows = CLAY_TRUE;
        instanceDesc.world_bounds = streams_.instanceBounds;
        if (useGpu) {
            instanceDesc.transforms_3x4 = gpuInstanceXforms_.Handle();
            instanceDesc.custom_vec4_or_zero = gpuInstanceCustom_.Handle();
        } else {
            instanceDesc.host_transforms_3x4 = streams_.instanceTransforms3x4.data();
            instanceDesc.host_custom_vec4 = streams_.instanceCustomVec4.data();
        }
        if (!primitives_.UpsertInstanceBatch(instanceHandle_, instanceDesc, error)) {
            return false;
        }

        // 4. Published 2-level 'VOL8' sparse 8^3 brick volume via SparseVolumeBuilder
        SparseVolumeBuilder volume;
        volume.Init(kVolumeVoxelDim, kVolumeVoxelDim, kVolumeVoxelDim,
                    2.0f / static_cast<float>(kVolumeVoxelDim),
                    Vec3(-1.0f, 0.25f, -1.0f))
            .SetOwnerPrimPath("/World/AcmeSparseVolume")
            .SetScatterAlbedo(Vec3(0.88f, 0.90f, 0.95f))
            .SetDensityScale(state_.densityScale)
            .SetAnisotropy(0.25f)
            .SetCastShadows(true);

        const float pulse = 0.85f + 0.15f * std::sin(phase);
        const float invDim = 1.0f / static_cast<float>(kVolumeVoxelDim);
        for (uint32_t z = 0u; z < kVolumeVoxelDim; ++z) {
            for (uint32_t y = 0u; y < kVolumeVoxelDim; ++y) {
                for (uint32_t x = 0u; x < kVolumeVoxelDim; ++x) {
                    const Vec3 n{
                        ((static_cast<float>(x) + 0.5f) * invDim - 0.5f) * 2.0f,
                        ((static_cast<float>(y) + 0.5f) * invDim - 0.5f) * 2.0f,
                        ((static_cast<float>(z) + 0.5f) * invDim - 0.5f) * 2.0f
                    };
                    volume.SetVoxel(x, y, z, (std::max)(0.0f, 1.0f - n.LengthSq()) * pulse);
                }
            }
        }

        bool volumeUsedGpu = false;
        if (!volume.UploadToScene(host_, primitives_, volumeHandle_, "density",
                                  &error, &volumeGpuCache_, &volumeUsedGpu,
                                  &sparseActiveBricks_)) {
            return false;
        }

        state_.gpuZeroCopyActive = (useGpu && volumeUsedGpu) ? 1u : 0u;
        ++state_.syncCount;
        return true;
    }

    bool RegisterStatusCommand(const HostContext& host, std::string& error) {
        const CmdParams statusParams;
        CommandSpec spec;
        spec.id = kStatusCmdId;
        spec.displayName = "Render Primitives Status";
        spec.description =
            "Reports active strand, particle, instance, and 'VOL8' sparse brick volume streams.";
        spec.category = "Render";
        spec.mutationKind = CLAY_COMMAND_QUERY;
        spec.isQuery = true;
        statusParams.ApplyTo(spec);
        spec.resultSchemaJson = schema::Object({
            {"gpuZeroCopy", schema::Bool("True when zero-copy GPU buffer handles are bound.")},
            {"strandCurves", schema::Int(0)},
            {"particleCount", schema::Int(0)},
            {"instanceCount", schema::Int(0)},
            {"sparseActiveBricks", schema::Int(0)},
            {"syncCount", schema::Int(0)}
        }, {"gpuZeroCopy", "strandCurves", "particleCount", "instanceCount",
            "sparseActiveBricks", "syncCount"}).Dump();
        spec.sampleResultJson = Json::Object({
            {"gpuZeroCopy", true},
            {"strandCurves", static_cast<int64_t>(kStrandCurves)},
            {"particleCount", static_cast<int64_t>(kParticleCount)},
            {"instanceCount", static_cast<int64_t>(kInstanceCount)},
            {"sparseActiveBricks", static_cast<int64_t>(8)},
            {"syncCount", 1}
        }).Dump();

        spec.execute = [this, statusParams](ClayCommandContext*, std::string_view argsJson) -> CommandOutcome {
            ParsedCmdArgs parsed;
            std::string parseErr;
            std::string errPath;
            if (!statusParams.Parse(argsJson, parsed, &parseErr, &errPath)) {
                return CommandOutcome::Fail(parseErr, "invalid_argument", errPath);
            }
            return CommandOutcome::OkJson(Json::Object({
                {"gpuZeroCopy", state_.gpuZeroCopyActive != 0u},
                {"strandCurves", static_cast<int64_t>(kStrandCurves)},
                {"particleCount", static_cast<int64_t>(kParticleCount)},
                {"instanceCount", static_cast<int64_t>(kInstanceCount)},
                {"sparseActiveBricks", static_cast<int64_t>(sparseActiveBricks_)},
                {"syncCount", static_cast<int64_t>(state_.syncCount)}
            }));
        };

        auto res = commands_.Register(host, std::move(spec));
        if (!res) {
            error = res.Message();
            return false;
        }
        return true;
    }

    HostContext host_;
    RenderPrimitives primitives_;
    GpuCompute gpu_;
    PrimRegistry prims_;
    CommandRegistry commands_;

    ProceduralStreams streams_;
    GpuBuffer gpuStrandPoints_;
    GpuBuffer gpuStrandOffsets_;
    GpuBuffer gpuStrandUvs_;
    GpuBuffer gpuParticlePos_;
    GpuBuffer gpuParticleColors_;
    GpuBuffer gpuInstanceXforms_;
    GpuBuffer gpuInstanceCustom_;
    SparseVolumeGpuCache volumeGpuCache_;
    uint32_t sparseActiveBricks_ = 0u;

    ClayRenderPrimitiveHandle strandHandle_ = CLAY_INVALID_HANDLE;
    ClayRenderPrimitiveHandle particleHandle_ = CLAY_INVALID_HANDLE;
    ClayRenderPrimitiveHandle instanceHandle_ = CLAY_INVALID_HANDLE;
    ClayRenderPrimitiveHandle volumeHandle_ = CLAY_INVALID_HANDLE;
    HotState state_{};
};

} // namespace

CLAY_REGISTER_EXTENSION(AcmeRenderPrimitivesExtension)
