/**
 * @file clay_ext/shader.hpp
 * @brief Header-only C++20 RAII wrapper for "clay.shader" (Host ABI 1.0).
 *
 * Pure C++20 over clay_abi/clay_shader.h with zero OpenUSD or Vulkan headers.
 * Tracks registered shaders, material bindings, and bindless shader textures,
 * releasing all owned resources automatically on destruction or Clear().
 */
#pragma once

#include "clay_abi/clay_shader.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace clay::ext {

/** Precision-friendly 3-component float value accepting Vec3, Color4, or braced literals. */
struct ShaderFloat3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr ShaderFloat3() noexcept = default;
    constexpr ShaderFloat3(double x_, double y_, double z_) noexcept
        : x(static_cast<float>(x_)),
          y(static_cast<float>(y_)),
          z(static_cast<float>(z_)) {}
    constexpr ShaderFloat3(clay::ext::Vec3 v) noexcept
        : x(v.x), y(v.y), z(v.z) {}
    constexpr ShaderFloat3(clay::ext::Color4 c) noexcept
        : x(c.r), y(c.g), z(c.b) {}
};

struct ShaderParamSpec {
    std::string name;
    std::string displayName;
    std::string group;
    std::string tooltip;
    ClayShaderParamType type = CLAY_SHADER_PARAM_FLOAT;
    float defaultFloats[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    int32_t defaultInt = 0;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float stepSize = 0.0f;
    bool hasRange = false;
    std::string defaultAssetPath;

    ShaderParamSpec& WithGroup(std::string groupName) {
        group = std::move(groupName);
        return *this;
    }

    ShaderParamSpec& WithTooltip(std::string tip) {
        tooltip = std::move(tip);
        return *this;
    }

    ShaderParamSpec& WithStep(float step) noexcept {
        stepSize = step;
        return *this;
    }

    ShaderParamSpec& WithRange(float minVal, float maxVal) noexcept {
        minValue = minVal;
        maxValue = maxVal;
        hasRange = true;
        return *this;
    }
};

/** Fluent factory namespace/struct for declarative Material Inspector shader parameters. */
struct ShaderParam {
    static ShaderParamSpec Float(std::string name,
                                 std::string label,
                                 float defaultVal,
                                 float minVal,
                                 float maxVal,
                                 std::string group = {},
                                 float stepSize = 0.0f,
                                 std::string tooltip = {}) {
        ShaderParamSpec p;
        p.name = std::move(name);
        p.displayName = std::move(label);
        p.group = std::move(group);
        p.tooltip = std::move(tooltip);
        p.type = CLAY_SHADER_PARAM_FLOAT;
        p.defaultFloats[0] = defaultVal;
        p.minValue = minVal;
        p.maxValue = maxVal;
        p.stepSize = stepSize;
        p.hasRange = true;
        return p;
    }

    static ShaderParamSpec Int(std::string name,
                               std::string label,
                               int32_t defaultVal,
                               int32_t minVal,
                               int32_t maxVal,
                               std::string group = {},
                               std::string tooltip = {}) {
        ShaderParamSpec p;
        p.name = std::move(name);
        p.displayName = std::move(label);
        p.group = std::move(group);
        p.tooltip = std::move(tooltip);
        p.type = CLAY_SHADER_PARAM_INT;
        p.defaultInt = defaultVal;
        p.minValue = static_cast<float>(minVal);
        p.maxValue = static_cast<float>(maxVal);
        p.stepSize = 1.0f;
        p.hasRange = true;
        return p;
    }

    static ShaderParamSpec Bool(std::string name,
                                std::string label,
                                bool defaultVal,
                                std::string group = {},
                                std::string tooltip = {}) {
        ShaderParamSpec p;
        p.name = std::move(name);
        p.displayName = std::move(label);
        p.group = std::move(group);
        p.tooltip = std::move(tooltip);
        p.type = CLAY_SHADER_PARAM_BOOL;
        p.defaultInt = defaultVal ? 1 : 0;
        return p;
    }

    static ShaderParamSpec Vec3(std::string name,
                                std::string label,
                                ShaderFloat3 defaultVal,
                                std::string group = {},
                                std::string tooltip = {}) {
        ShaderParamSpec p;
        p.name = std::move(name);
        p.displayName = std::move(label);
        p.group = std::move(group);
        p.tooltip = std::move(tooltip);
        p.type = CLAY_SHADER_PARAM_VEC3;
        p.defaultFloats[0] = defaultVal.x;
        p.defaultFloats[1] = defaultVal.y;
        p.defaultFloats[2] = defaultVal.z;
        p.defaultFloats[3] = 0.0f;
        return p;
    }

    static ShaderParamSpec Color3(std::string name,
                                  std::string label,
                                  ShaderFloat3 defaultVal,
                                  std::string group = {},
                                  std::string tooltip = {}) {
        ShaderParamSpec p;
        p.name = std::move(name);
        p.displayName = std::move(label);
        p.group = std::move(group);
        p.tooltip = std::move(tooltip);
        p.type = CLAY_SHADER_PARAM_COLOR3;
        p.defaultFloats[0] = defaultVal.x;
        p.defaultFloats[1] = defaultVal.y;
        p.defaultFloats[2] = defaultVal.z;
        p.defaultFloats[3] = 1.0f;
        p.minValue = 0.0f;
        p.maxValue = 1.0f;
        p.hasRange = true;
        return p;
    }

    static ShaderParamSpec Texture2D(std::string name,
                                     std::string label,
                                     std::string defaultPath = {},
                                     std::string group = {},
                                     std::string tooltip = {}) {
        ShaderParamSpec p;
        p.name = std::move(name);
        p.displayName = std::move(label);
        p.group = std::move(group);
        p.tooltip = std::move(tooltip);
        p.type = CLAY_SHADER_PARAM_TEXTURE2D;
        p.defaultInt = static_cast<int32_t>(CLAY_INVALID_INDEX);
        p.defaultAssetPath = std::move(defaultPath);
        return p;
    }

    static ShaderParamSpec Texture2D(std::string name,
                                     std::string label,
                                     uint32_t defaultTexId,
                                     std::string group = {},
                                     std::string tooltip = {}) {
        ShaderParamSpec p;
        p.name = std::move(name);
        p.displayName = std::move(label);
        p.group = std::move(group);
        p.tooltip = std::move(tooltip);
        p.type = CLAY_SHADER_PARAM_TEXTURE2D;
        p.defaultInt = static_cast<int32_t>(defaultTexId);
        return p;
    }
};

struct ShaderSpec {
    std::string shaderId;
    std::string displayName;
    ClayShaderTier tier = CLAY_SHADER_TIER_SURFACE_OPENPBR;
    ClayShaderBlendPreset blendPreset = CLAY_SHADER_BLEND_OPAQUE;
    std::string glslSource;
    std::string fallbackSurfaceGlsl;
    std::vector<ShaderParamSpec> params;
    bool doubleSided = false;
    bool writesDepth = true;
};

struct ShaderTextureSpec {
    ClayGpuImageHandle gpuImage = CLAY_INVALID_HANDLE;
    std::string assetPath;
    bool isSrgb = false;
    bool generateMips = true;
};

/** Movable RAII client/registry for custom shaders, material bindings, and bindless textures. */
class Shader {
public:
    Shader() = default;

    Shader(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        Bind(host, owner);
    }

    explicit Shader(const HostContext& host) noexcept {
        Bind(host.RawHost(), host.Owner());
    }

    ~Shader() { Clear(); }

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    Shader(Shader&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          shaders_(std::move(other.shaders_)),
          boundMaterials_(std::move(other.boundMaterials_)),
          textures_(std::move(other.textures_)) {}

    Shader& operator=(Shader&& other) noexcept {
        if (this != &other) {
            Clear();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            shaders_ = std::move(other.shaders_);
            boundMaterials_ = std::move(other.boundMaterials_);
            textures_ = std::move(other.textures_);
        }
        return *this;
    }

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayShaderApi) &&
               owner_ != nullptr;
    }

    explicit operator bool() const noexcept { return Valid(); }
    const ClayShaderApi* RawApi() const noexcept { return api_; }

    bool RegisterShader(const ShaderSpec& spec, std::string& error) {
        if (!Valid() || !api_->register_shader) {
            error = "Host does not provide clay.shader.";
            return false;
        }
        if (spec.shaderId.empty() || spec.glslSource.empty()) {
            error = "ShaderSpec requires non-empty shaderId and glslSource.";
            return false;
        }

        std::vector<ClayShaderParamDesc> cParams;
        cParams.reserve(spec.params.size());
        for (const ShaderParamSpec& p : spec.params) {
            ClayShaderParamDesc cp{};
            cp.struct_size = sizeof(ClayShaderParamDesc);
            cp.name = p.name.c_str();
            cp.display_name = p.displayName.empty() ? p.name.c_str() : p.displayName.c_str();
            cp.group = p.group.empty() ? nullptr : p.group.c_str();
            cp.tooltip = p.tooltip.empty() ? nullptr : p.tooltip.c_str();
            cp.type = static_cast<uint32_t>(p.type);
            for (int i = 0; i < 4; ++i) {
                cp.default_floats[i] = p.defaultFloats[i];
            }
            cp.default_int = p.defaultInt;
            cp.min_value = p.minValue;
            cp.max_value = p.maxValue;
            cp.step_size = p.stepSize;
            cp.has_range = p.hasRange ? CLAY_TRUE : CLAY_FALSE;
            cParams.push_back(cp);
        }

        ClayShaderDesc desc{};
        desc.struct_size = sizeof(ClayShaderDesc);
        desc.shader_id = spec.shaderId.c_str();
        desc.display_name = spec.displayName.empty()
                                ? spec.shaderId.c_str()
                                : spec.displayName.c_str();
        desc.tier = static_cast<uint32_t>(spec.tier);
        desc.blend_preset = static_cast<uint32_t>(spec.blendPreset);
        desc.glsl_source = spec.glslSource.c_str();
        desc.fallback_surface_glsl = spec.fallbackSurfaceGlsl.empty()
                                         ? nullptr
                                         : spec.fallbackSurfaceGlsl.c_str();
        desc.params = cParams.empty() ? nullptr : cParams.data();
        desc.param_count = static_cast<uint32_t>(cParams.size());
        desc.double_sided = spec.doubleSided ? CLAY_TRUE : CLAY_FALSE;
        desc.writes_depth = spec.writesDepth ? CLAY_TRUE : CLAY_FALSE;

        ErrorScope err;
        if (api_->register_shader(owner_, &desc, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "register_shader failed.");
            return false;
        }
        TrackString(shaders_, spec.shaderId);
        return true;
    }

    bool RegisterShader(const HostContext& host,
                        const ShaderSpec& spec,
                        std::string& error) {
        if (!Valid()) {
            Bind(host.RawHost(), host.Owner());
        }
        return RegisterShader(spec, error);
    }

    bool UnregisterShader(std::string_view shaderId) {
        if (!Valid() || !api_->unregister_shader || shaderId.empty()) {
            return false;
        }
        const std::string idStr(shaderId);
        UntrackString(shaders_, idStr);
        return api_->unregister_shader(owner_, idStr.c_str()) == CLAY_OK;
    }

    bool UpdateShaderSource(std::string_view shaderId,
                            std::string_view glslSource,
                            std::string_view fallbackSurfaceGlsl,
                            std::string& error) const {
        if (!Valid() || !api_->update_shader_source) {
            error = "Host does not provide clay.shader.";
            return false;
        }
        const std::string idStr(shaderId);
        const std::string srcStr(glslSource);
        const std::string fallbackStr(fallbackSurfaceGlsl);
        ErrorScope err;
        const ClayStatus status = api_->update_shader_source(
            owner_,
            idStr.c_str(),
            srcStr.c_str(),
            fallbackStr.empty() ? nullptr : fallbackStr.c_str(),
            err.Raw());
        if (status != CLAY_OK) {
            err.AssignTo(error, "update_shader_source failed.");
            return false;
        }
        return true;
    }

    bool BindMaterialShader(std::string_view materialPrimPath,
                            std::string_view shaderId,
                            std::string& error) {
        if (!Valid() || !api_->bind_material_shader) {
            error = "Host does not provide clay.shader.";
            return false;
        }
        const std::string matStr(materialPrimPath);
        const std::string idStr(shaderId);
        ErrorScope err;
        if (api_->bind_material_shader(owner_, matStr.c_str(), idStr.c_str(), err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "bind_material_shader failed.");
            return false;
        }
        TrackString(boundMaterials_, matStr);
        return true;
    }

    bool UnbindMaterialShader(std::string_view materialPrimPath) {
        if (!Valid() || !api_->unbind_material_shader || materialPrimPath.empty()) {
            return false;
        }
        const std::string matStr(materialPrimPath);
        UntrackString(boundMaterials_, matStr);
        return api_->unbind_material_shader(owner_, matStr.c_str()) == CLAY_OK;
    }

    bool SetMaterialShaderParams(std::string_view materialPrimPath,
                                 std::span<const uint8_t> paramBytes,
                                 std::string& error) const {
        if (!Valid() || !api_->set_material_shader_params) {
            error = "Host does not provide clay.shader.";
            return false;
        }
        const std::string matStr(materialPrimPath);
        ErrorScope err;
        const ClayStatus status = api_->set_material_shader_params(
            owner_,
            matStr.c_str(),
            paramBytes.empty() ? nullptr : paramBytes.data(),
            static_cast<uint64_t>(paramBytes.size()),
            err.Raw());
        if (status != CLAY_OK) {
            err.AssignTo(error, "set_material_shader_params failed.");
            return false;
        }
        return true;
    }

    template <typename T>
    bool SetMaterialShaderParamsStruct(std::string_view materialPrimPath,
                                       const T& value,
                                       std::string& error) const {
        static_assert(std::is_trivially_copyable_v<T>,
                      "Shader parameter struct must be trivially copyable.");
        const auto* bytes = reinterpret_cast<const uint8_t*>(&value);
        return SetMaterialShaderParams(
            materialPrimPath,
            std::span<const uint8_t>(bytes, sizeof(T)),
            error);
    }

    bool GetMaterialShaderParams(std::string_view materialPrimPath,
                                 std::vector<uint8_t>& outParamBytes,
                                 std::string& error) const {
        outParamBytes.clear();
        if (!Valid() || !api_->get_material_shader_params) {
            error = "Host does not provide clay.shader.";
            return false;
        }
        const std::string matStr(materialPrimPath);
        BytesByteWriter writer(outParamBytes);
        ErrorScope err;
        const ClayStatus status = api_->get_material_shader_params(
            owner_,
            matStr.c_str(),
            writer.Raw(),
            err.Raw());
        if (status != CLAY_OK) {
            err.AssignTo(error, "get_material_shader_params failed.");
            return false;
        }
        return true;
    }

    template <typename T>
    bool GetMaterialShaderParamsStruct(std::string_view materialPrimPath,
                                       T& outValue,
                                       std::string& error) const {
        static_assert(std::is_trivially_copyable_v<T>,
                      "Shader parameter struct must be trivially copyable.");
        std::vector<uint8_t> bytes;
        if (!GetMaterialShaderParams(materialPrimPath, bytes, error)) {
            return false;
        }
        if (bytes.size() < sizeof(T)) {
            error = "Returned shader parameter payload is smaller than target struct.";
            return false;
        }
        std::memcpy(&outValue, bytes.data(), sizeof(T));
        return true;
    }

    bool RegisterShaderTexture(const ShaderTextureSpec& spec,
                               uint32_t& outTexId,
                               std::string& error) {
        outTexId = CLAY_INVALID_INDEX;
        if (!Valid() || !api_->register_shader_texture) {
            error = "Host does not provide clay.shader.";
            return false;
        }
        ClayShaderTextureDesc desc{};
        desc.struct_size = sizeof(ClayShaderTextureDesc);
        desc.gpu_image = spec.gpuImage;
        desc.asset_path = spec.assetPath.empty() ? nullptr : spec.assetPath.c_str();
        desc.is_srgb = spec.isSrgb ? CLAY_TRUE : CLAY_FALSE;
        desc.generate_mips = spec.generateMips ? CLAY_TRUE : CLAY_FALSE;

        ErrorScope err;
        if (api_->register_shader_texture(owner_, &desc, &outTexId, err.Raw()) != CLAY_OK) {
            outTexId = CLAY_INVALID_INDEX;
            err.AssignTo(error, "register_shader_texture failed.");
            return false;
        }
        if (outTexId != CLAY_INVALID_INDEX &&
            std::find(textures_.begin(), textures_.end(), outTexId) == textures_.end()) {
            textures_.push_back(outTexId);
        }
        return true;
    }

    bool RegisterShaderTexture(ClayGpuImageHandle gpuImage,
                               uint32_t& outTexId,
                               std::string& error,
                               bool isSrgb = false,
                               bool generateMips = false) {
        ShaderTextureSpec spec;
        spec.gpuImage = gpuImage;
        spec.isSrgb = isSrgb;
        spec.generateMips = generateMips;
        return RegisterShaderTexture(spec, outTexId, error);
    }

    bool RegisterShaderTexture(std::string_view assetPath,
                               uint32_t& outTexId,
                               std::string& error,
                               bool isSrgb = true,
                               bool generateMips = true) {
        ShaderTextureSpec spec;
        spec.assetPath = std::string(assetPath);
        spec.isSrgb = isSrgb;
        spec.generateMips = generateMips;
        return RegisterShaderTexture(spec, outTexId, error);
    }

    bool UnregisterShaderTexture(uint32_t texId) noexcept {
        if (!Valid() || !api_->unregister_shader_texture || texId == CLAY_INVALID_INDEX) {
            return false;
        }
        textures_.erase(std::remove(textures_.begin(), textures_.end(), texId), textures_.end());
        return api_->unregister_shader_texture(owner_, texId) == CLAY_OK;
    }

    bool QueryShaderStatus(std::string_view shaderId,
                           ClayShaderCompileStatus& outStatus,
                           std::string* outLog = nullptr) const {
        outStatus = CLAY_SHADER_COMPILE_FAILED;
        if (outLog) {
            outLog->clear();
        }
        if (!Valid() || !api_->query_shader_status || shaderId.empty()) {
            return false;
        }
        const std::string idStr(shaderId);
        uint32_t rawStatus = static_cast<uint32_t>(CLAY_SHADER_COMPILE_PENDING);
        ClayByteWriter writer{};
        ClayByteWriter* writerPtr = nullptr;
        if (outLog) {
            writer = detail::StringWriter(*outLog);
            writerPtr = &writer;
        }
        if (api_->query_shader_status(owner_, idStr.c_str(), &rawStatus, writerPtr) != CLAY_OK) {
            return false;
        }
        outStatus = static_cast<ClayShaderCompileStatus>(rawStatus);
        return true;
    }

    void Clear() noexcept {
        if (api_ && owner_) {
            if (api_->unbind_material_shader) {
                for (auto it = boundMaterials_.rbegin(); it != boundMaterials_.rend(); ++it) {
                    (void)api_->unbind_material_shader(owner_, it->c_str());
                }
            }
            if (api_->unregister_shader_texture) {
                for (auto it = textures_.rbegin(); it != textures_.rend(); ++it) {
                    (void)api_->unregister_shader_texture(owner_, *it);
                }
            }
            if (api_->unregister_shader) {
                for (auto it = shaders_.rbegin(); it != shaders_.rend(); ++it) {
                    (void)api_->unregister_shader(owner_, it->c_str());
                }
            }
        }
        boundMaterials_.clear();
        textures_.clear();
        shaders_.clear();
    }

private:
    friend class ShaderBuilder;

    void Bind(const ClayHostApi* host, ClayOwnerToken owner) noexcept {
        owner_ = owner;
        if (host && host->query_interface) {
            api_ = static_cast<const ClayShaderApi*>(
                host->query_interface(
                    host,
                    CLAY_IFACE_SHADER,
                    CLAY_ABI_VERSION));
        }
    }

    static void TrackString(std::vector<std::string>& list, const std::string& value) {
        if (value.empty()) {
            return;
        }
        if (std::find(list.begin(), list.end(), value) == list.end()) {
            list.push_back(value);
        }
    }

    static void UntrackString(std::vector<std::string>& list, const std::string& value) noexcept {
        list.erase(std::remove(list.begin(), list.end(), value), list.end());
    }

    const ClayShaderApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    std::vector<std::string> shaders_;
    std::vector<std::string> boundMaterials_;
    std::vector<uint32_t> textures_;
};

using ShaderRegistry = Shader;

/**
 * Fluent builder for registering unified OpenPBR surface, forward VFX/NPR, or
 * volumetric GLSL shaders with grouped Material Inspector parameter metadata.
 */
class ShaderBuilder {
public:
    explicit ShaderBuilder(std::string shaderId, std::string displayName = {})
        : shaderId_(std::move(shaderId)),
          displayName_(std::move(displayName)) {}

    ShaderBuilder& Domain(ClayShaderTier tier) noexcept {
        tier_ = tier;
        return *this;
    }

    ShaderBuilder& Domain(std::string_view domainName) noexcept {
        if (domainName == "vfx" || domainName == "raster_vfx" || domainName == "VFX") {
            tier_ = CLAY_SHADER_TIER_RASTER_VFX;
        } else if (domainName == "volume" || domainName == "Volume") {
            tier_ = CLAY_SHADER_TIER_VOLUME;
        } else {
            tier_ = CLAY_SHADER_TIER_SURFACE_OPENPBR;
        }
        return *this;
    }

    ShaderBuilder& Tier(ClayShaderTier tier) noexcept {
        return Domain(tier);
    }

    ShaderBuilder& Category(std::string category) {
        category_ = std::move(category);
        return *this;
    }

    ShaderBuilder& BlendPreset(ClayShaderBlendPreset preset) noexcept {
        blendPreset_ = preset;
        return *this;
    }

    ShaderBuilder& DoubleSided(bool doubleSided = true) noexcept {
        doubleSided_ = doubleSided;
        return *this;
    }

    ShaderBuilder& WritesDepth(bool writesDepth = true) noexcept {
        writesDepth_ = writesDepth;
        return *this;
    }

    ShaderBuilder& GlslSource(std::string fullGlsl) {
        glslSource_ = std::move(fullGlsl);
        return *this;
    }

    /** Loads a GLSL source file packaged inside the extension (e.g. "Shaders/surface.glsl"). */
    ShaderBuilder& GlslPackageFile(const HostContext& host,
                                   std::string_view packageRelativePath) {
        std::string resolved;
        if (!host.ResolvePackagePath(packageRelativePath, resolved)) {
            loadError_ = "Failed to resolve " + std::string(packageRelativePath) +
                         " from extension package.";
            return *this;
        }
        const std::filesystem::path filePath(resolved);
        std::ifstream in(filePath, std::ios::binary);
        if (!in) {
            loadError_ = "Missing shader source file: " + filePath.string();
            return *this;
        }
        std::string text((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
        if (text.empty()) {
            loadError_ = "Shader source file is empty: " + filePath.string();
            return *this;
        }
        glslSource_ = std::move(text);
        loadError_.clear();
        return *this;
    }

    /** Optional GLSL helper declarations or parameter-unpacking macros prepended to the shader. */
    ShaderBuilder& GlslUniforms(std::string uniformsGlsl) {
        glslUniforms_ = std::move(uniformsGlsl);
        return *this;
    }

    /**
     * Sets the GLSL evaluation function or inline body.
     * If the snippet does not already declare `clayEvaluateSurface`,
     * `clayEvaluateVfx`, or `clayEvaluateVolume`, it is wrapped automatically
     * in the matching tier entrypoint with `#include "clay_surface_api.glsl"`.
     */
    ShaderBuilder& GlslEval(std::string evalGlsl) {
        glslEval_ = std::move(evalGlsl);
        return *this;
    }

    ShaderBuilder& FallbackSurfaceGlsl(std::string fallbackGlsl) {
        fallbackSurfaceGlsl_ = std::move(fallbackGlsl);
        return *this;
    }

    ShaderBuilder& Param(ShaderParamSpec param) {
        params_.push_back(std::move(param));
        return *this;
    }

    const std::string& Category() const noexcept { return category_; }

    ShaderSpec Build() const {
        ShaderSpec spec;
        spec.shaderId = shaderId_;
        spec.displayName = displayName_.empty() ? shaderId_ : displayName_;
        spec.tier = tier_;
        spec.blendPreset = blendPreset_;
        spec.doubleSided = doubleSided_;
        spec.writesDepth = writesDepth_;
        spec.fallbackSurfaceGlsl = fallbackSurfaceGlsl_;
        spec.params = params_;

        if (!glslSource_.empty()) {
            if (!glslUniforms_.empty()) {
                spec.glslSource = glslUniforms_ + "\n" + glslSource_;
            } else {
                spec.glslSource = glslSource_;
            }
        } else if (!glslEval_.empty()) {
            std::string assembled;
            const bool hasInclude =
                glslUniforms_.find("clay_surface_api.glsl") != std::string::npos ||
                glslEval_.find("clay_surface_api.glsl") != std::string::npos;
            if (!hasInclude) {
                assembled += "#include \"clay_surface_api.glsl\"\n";
            }
            if (!glslUniforms_.empty()) {
                assembled += glslUniforms_;
                assembled += "\n";
            }
            const bool hasEntrypoint =
                glslEval_.find("clayEvaluateSurface") != std::string::npos ||
                glslEval_.find("clayEvaluateVfx") != std::string::npos ||
                glslEval_.find("clayEvaluateVolume") != std::string::npos;
            if (hasEntrypoint) {
                assembled += glslEval_;
            } else if (tier_ == CLAY_SHADER_TIER_RASTER_VFX) {
                assembled += "vec4 clayEvaluateVfx(in ClaySurfaceContext ctx,\n"
                             "                     in ClayShaderParams params) {\n";
                assembled += glslEval_;
                assembled += "\n}\n";
            } else if (tier_ == CLAY_SHADER_TIER_VOLUME) {
                assembled += "ClayVolumeSample clayEvaluateVolume(in ClayVolumeContext ctx,\n"
                             "                                    in ClayShaderParams params) {\n";
                assembled += glslEval_;
                assembled += "\n}\n";
            } else {
                assembled += "void clayEvaluateSurface(in ClaySurfaceContext ctx,\n"
                             "                         in ClayShaderParams params,\n"
                             "                         inout ClayOpenPbrSurface surf) {\n";
                assembled += glslEval_;
                assembled += "\n}\n";
            }
            spec.glslSource = std::move(assembled);
        }
        return spec;
    }

    bool Register(Shader& registry, std::string& outError) const {
        if (!loadError_.empty()) {
            outError = loadError_;
            return false;
        }
        ShaderSpec spec = Build();
        ResolveDefaultTextureAssets(registry, spec);
        return registry.RegisterShader(spec, outError);
    }

    bool Register(const HostContext& host,
                  Shader& registry,
                  std::string& outError) const {
        if (!loadError_.empty()) {
            outError = loadError_;
            return false;
        }
        if (!registry.Valid()) {
            registry.Bind(host.RawHost(), host.Owner());
        }
        ShaderSpec spec = Build();
        ResolveDefaultTextureAssets(registry, spec);
        return registry.RegisterShader(host, spec, outError);
    }

private:
    static void ResolveDefaultTextureAssets(Shader& registry, ShaderSpec& spec) {
        if (!registry.Valid()) {
            return;
        }
        for (ShaderParamSpec& p : spec.params) {
            if (p.type == CLAY_SHADER_PARAM_TEXTURE2D &&
                !p.defaultAssetPath.empty() &&
                p.defaultInt == static_cast<int32_t>(CLAY_INVALID_INDEX)) {
                uint32_t texId = CLAY_INVALID_INDEX;
                std::string texErr;
                if (registry.RegisterShaderTexture(p.defaultAssetPath, texId, texErr)) {
                    p.defaultInt = static_cast<int32_t>(texId);
                }
            }
        }
    }

    std::string shaderId_;
    std::string displayName_;
    std::string category_;
    ClayShaderTier tier_ = CLAY_SHADER_TIER_SURFACE_OPENPBR;
    ClayShaderBlendPreset blendPreset_ = CLAY_SHADER_BLEND_OPAQUE;
    bool doubleSided_ = false;
    bool writesDepth_ = true;
    std::string glslSource_;
    std::string glslUniforms_;
    std::string glslEval_;
    std::string fallbackSurfaceGlsl_;
    std::vector<ShaderParamSpec> params_;
    std::string loadError_;
};

} // namespace clay::ext
