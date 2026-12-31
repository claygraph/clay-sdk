/**
 * @file clay_ext/gpu_compute.hpp
 * @brief Canonical C++20 RAII wrappers over clay_abi/clay_gpu_compute.h
 *        ("clay.gpu_compute", Host ABI 1.0).
 */
#pragma once

#include "clay_abi/clay_gpu_compute.h"
#include "clay_ext/extension.hpp"
#include "clay_ext/math.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace clay::ext {

class GpuBuffer {
public:
    GpuBuffer() noexcept = default;
    GpuBuffer(const ClayGpuComputeApi* api,
              ClayOwnerToken owner,
              ClayGpuBufferHandle handle) noexcept
        : api_(api), owner_(owner), handle_(handle) {}

    ~GpuBuffer() { Reset(); }

    GpuBuffer(const GpuBuffer&) = delete;
    GpuBuffer& operator=(const GpuBuffer&) = delete;

    GpuBuffer(GpuBuffer&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    GpuBuffer& operator=(GpuBuffer&& other) noexcept {
        if (this != &other) {
            Reset();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept { return handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayGpuBufferHandle Handle() const noexcept { return handle_; }

    void Reset() noexcept {
        if (api_ && owner_ && handle_ != CLAY_INVALID_HANDLE && api_->destroy_buffer) {
            (void)api_->destroy_buffer(owner_, handle_);
        }
        handle_ = CLAY_INVALID_HANDLE;
    }

    ClayGpuBufferHandle Release() noexcept {
        return std::exchange(handle_, CLAY_INVALID_HANDLE);
    }

    bool Resize(uint64_t newSizeBytes, bool preserveContents, std::string& error) {
        if (!api_ || !owner_ || handle_ == CLAY_INVALID_HANDLE || !api_->resize_buffer) {
            error = "GpuBuffer is not valid.";
            return false;
        }
        ErrorScope err;
        if (api_->resize_buffer(
                owner_, handle_, newSizeBytes,
                preserveContents ? CLAY_TRUE : CLAY_FALSE, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "resize_buffer failed.");
            return false;
        }
        return true;
    }

    bool Upload(uint64_t offsetBytes,
                const void* data,
                uint64_t sizeBytes,
                std::string& error) const {
        if (!api_ || !owner_ || handle_ == CLAY_INVALID_HANDLE || !api_->upload_buffer) {
            error = "GpuBuffer is not valid.";
            return false;
        }
        ErrorScope err;
        if (api_->upload_buffer(
                owner_, handle_, offsetBytes, data, sizeBytes, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "upload_buffer failed.");
            return false;
        }
        return true;
    }

    template <typename T>
    bool UploadSpan(uint64_t offsetBytes,
                    std::span<const T> values,
                    std::string& error) const {
        return Upload(offsetBytes, values.data(),
                      static_cast<uint64_t>(values.size_bytes()), error);
    }

    bool ReadbackSync(uint64_t offsetBytes,
                      uint64_t sizeBytes,
                      void* outData,
                      std::string& error) const {
        if (!api_ || !owner_ || handle_ == CLAY_INVALID_HANDLE || !api_->readback_buffer_sync) {
            error = "GpuBuffer is not valid.";
            return false;
        }
        ErrorScope err;
        if (api_->readback_buffer_sync(
                owner_, handle_, offsetBytes, sizeBytes, outData, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "readback_buffer_sync failed.");
            return false;
        }
        return true;
    }

    template <typename T>
    bool ReadbackSpanSync(uint64_t offsetBytes,
                          std::span<T> outValues,
                          std::string& error) const {
        return ReadbackSync(offsetBytes,
                            static_cast<uint64_t>(outValues.size_bytes()),
                            outValues.data(), error);
    }

private:
    const ClayGpuComputeApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClayGpuBufferHandle handle_ = CLAY_INVALID_HANDLE;
};

class GpuImage {
public:
    GpuImage() noexcept = default;
    GpuImage(const ClayGpuComputeApi* api,
             ClayOwnerToken owner,
             ClayGpuImageHandle handle) noexcept
        : api_(api), owner_(owner), handle_(handle) {}

    ~GpuImage() { Reset(); }

    GpuImage(const GpuImage&) = delete;
    GpuImage& operator=(const GpuImage&) = delete;

    GpuImage(GpuImage&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    GpuImage& operator=(GpuImage&& other) noexcept {
        if (this != &other) {
            Reset();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept { return handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayGpuImageHandle Handle() const noexcept { return handle_; }

    void Reset() noexcept {
        if (api_ && owner_ && handle_ != CLAY_INVALID_HANDLE && api_->destroy_image) {
            (void)api_->destroy_image(owner_, handle_);
        }
        handle_ = CLAY_INVALID_HANDLE;
    }

    ClayGpuImageHandle Release() noexcept {
        return std::exchange(handle_, CLAY_INVALID_HANDLE);
    }

    bool Upload(const void* data, uint64_t sizeBytes, std::string& error) const {
        if (!api_ || !owner_ || handle_ == CLAY_INVALID_HANDLE || !api_->upload_image) {
            error = "GpuImage is not valid.";
            return false;
        }
        ErrorScope err;
        if (api_->upload_image(owner_, handle_, data, sizeBytes, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "upload_image failed.");
            return false;
        }
        return true;
    }

    bool ReadbackSync(void* outData, uint64_t sizeBytes, std::string& error) const {
        if (!api_ || !owner_ || handle_ == CLAY_INVALID_HANDLE || !api_->readback_image_sync) {
            error = "GpuImage is not valid.";
            return false;
        }
        ErrorScope err;
        if (api_->readback_image_sync(owner_, handle_, outData, sizeBytes, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "readback_image_sync failed.");
            return false;
        }
        return true;
    }

    bool AsUiTexture(ClayUiTextureHandle& outTexture, std::string& error) const {
        outTexture = CLAY_INVALID_HANDLE;
        if (!api_ || !owner_ || handle_ == CLAY_INVALID_HANDLE || !api_->as_ui_texture) {
            error = "GpuImage is not valid.";
            return false;
        }
        ErrorScope err;
        if (api_->as_ui_texture(owner_, handle_, &outTexture, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "as_ui_texture failed.");
            return false;
        }
        return true;
    }

private:
    const ClayGpuComputeApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClayGpuImageHandle handle_ = CLAY_INVALID_HANDLE;
};

class GpuPipeline {
public:
    GpuPipeline() noexcept = default;
    GpuPipeline(const ClayGpuComputeApi* api,
                ClayOwnerToken owner,
                ClayGpuPipelineHandle handle) noexcept
        : api_(api), owner_(owner), handle_(handle) {}

    ~GpuPipeline() { Reset(); }

    GpuPipeline(const GpuPipeline&) = delete;
    GpuPipeline& operator=(const GpuPipeline&) = delete;

    GpuPipeline(GpuPipeline&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          owner_(std::exchange(other.owner_, nullptr)),
          handle_(std::exchange(other.handle_, CLAY_INVALID_HANDLE)) {}

    GpuPipeline& operator=(GpuPipeline&& other) noexcept {
        if (this != &other) {
            Reset();
            api_ = std::exchange(other.api_, nullptr);
            owner_ = std::exchange(other.owner_, nullptr);
            handle_ = std::exchange(other.handle_, CLAY_INVALID_HANDLE);
        }
        return *this;
    }

    bool Valid() const noexcept { return handle_ != CLAY_INVALID_HANDLE; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayGpuPipelineHandle Handle() const noexcept { return handle_; }

    void Reset() noexcept {
        if (api_ && owner_ && handle_ != CLAY_INVALID_HANDLE && api_->destroy_pipeline) {
            (void)api_->destroy_pipeline(owner_, handle_);
        }
        handle_ = CLAY_INVALID_HANDLE;
    }

    ClayGpuPipelineHandle Release() noexcept {
        return std::exchange(handle_, CLAY_INVALID_HANDLE);
    }

private:
    const ClayGpuComputeApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
    ClayGpuPipelineHandle handle_ = CLAY_INVALID_HANDLE;
};

struct GpuSampler {
    ClayGpuSamplerFilter filter = CLAY_GPU_FILTER_LINEAR;
    ClayGpuSamplerAddressMode addressU = CLAY_GPU_ADDRESS_CLAMP;
    ClayGpuSamplerAddressMode addressV = CLAY_GPU_ADDRESS_CLAMP;
    ClayGpuSamplerAddressMode addressW = CLAY_GPU_ADDRESS_CLAMP;

    ClayGpuSamplerDesc ToAbi() const noexcept {
        ClayGpuSamplerDesc d{};
        d.struct_size = sizeof(ClayGpuSamplerDesc);
        d.filter = static_cast<uint32_t>(filter);
        d.address_u = static_cast<uint32_t>(addressU);
        d.address_v = static_cast<uint32_t>(addressV);
        d.address_w = static_cast<uint32_t>(addressW);
        return d;
    }
};

class GpuBatch {
public:
    GpuBatch() noexcept = default;
    GpuBatch(const ClayGpuComputeApi* api, ClayGpuBatch* batch) noexcept
        : api_(api), batch_(batch) {}

    ~GpuBatch() { Discard(); }

    GpuBatch(const GpuBatch&) = delete;
    GpuBatch& operator=(const GpuBatch&) = delete;

    GpuBatch(GpuBatch&& other) noexcept
        : api_(std::exchange(other.api_, nullptr)),
          batch_(std::exchange(other.batch_, nullptr)) {}

    GpuBatch& operator=(GpuBatch&& other) noexcept {
        if (this != &other) {
            Discard();
            api_ = std::exchange(other.api_, nullptr);
            batch_ = std::exchange(other.batch_, nullptr);
        }
        return *this;
    }

    bool Valid() const noexcept { return api_ != nullptr && batch_ != nullptr; }
    explicit operator bool() const noexcept { return Valid(); }
    ClayGpuBatch* Raw() const noexcept { return batch_; }

    void Discard() noexcept {
        if (api_ && batch_ && api_->discard_batch) {
            api_->discard_batch(batch_);
        }
        batch_ = nullptr;
    }

    bool BindPipeline(const GpuPipeline& pipeline) const noexcept {
        return BindPipeline(pipeline.Handle());
    }

    bool BindPipeline(ClayGpuPipelineHandle pipeline) const noexcept {
        return Valid() && api_->cmd_bind_pipeline &&
               api_->cmd_bind_pipeline(batch_, pipeline) == CLAY_OK;
    }

    bool BindBuffer(uint32_t binding,
                    const GpuBuffer& buffer,
                    ClayGpuAccess access = CLAY_GPU_ACCESS_READ_WRITE,
                    uint64_t offsetBytes = 0u,
                    uint64_t sizeBytes = 0u) const noexcept {
        return BindBuffer(binding, buffer.Handle(), access, offsetBytes, sizeBytes);
    }

    bool BindBuffer(uint32_t binding,
                    ClayGpuBufferHandle buffer,
                    ClayGpuAccess access = CLAY_GPU_ACCESS_READ_WRITE,
                    uint64_t offsetBytes = 0u,
                    uint64_t sizeBytes = 0u) const noexcept {
        return Valid() && api_->cmd_bind_buffer &&
               api_->cmd_bind_buffer(
                   batch_, binding, buffer, offsetBytes, sizeBytes,
                   static_cast<uint32_t>(access)) == CLAY_OK;
    }

    bool BindImage(uint32_t binding,
                   const GpuImage& image,
                   ClayGpuAccess access = CLAY_GPU_ACCESS_READ_WRITE,
                   const GpuSampler* sampler = nullptr) const noexcept {
        return BindImage(binding, image.Handle(), access, sampler);
    }

    bool BindImage(uint32_t binding,
                   ClayGpuImageHandle image,
                   ClayGpuAccess access = CLAY_GPU_ACCESS_READ_WRITE,
                   const GpuSampler* sampler = nullptr) const noexcept {
        if (!Valid() || !api_->cmd_bind_image) return false;
        ClayGpuSamplerDesc rawSampler{};
        if (sampler) rawSampler = sampler->ToAbi();
        return api_->cmd_bind_image(
                   batch_, binding, image, static_cast<uint32_t>(access),
                   sampler ? &rawSampler : nullptr) == CLAY_OK;
    }

    bool PushConstants(const void* bytes, uint32_t sizeBytes) const noexcept {
        return Valid() && api_->cmd_push_constants &&
               api_->cmd_push_constants(batch_, bytes, sizeBytes) == CLAY_OK;
    }

    template <typename T>
    bool PushConstants(const T& value) const noexcept {
        static_assert(std::is_trivially_copyable_v<T>,
                      "Push constants must be trivially copyable.");
        static_assert(sizeof(T) <= CLAY_GPU_MAX_PUSH_CONSTANT_BYTES,
                      "Push constants exceed 128-byte limit.");
        return PushConstants(&value, static_cast<uint32_t>(sizeof(T)));
    }

    bool Dispatch(uint32_t gx, uint32_t gy = 1u, uint32_t gz = 1u) const noexcept {
        return Valid() && api_->cmd_dispatch &&
               api_->cmd_dispatch(batch_, gx, gy, gz) == CLAY_OK;
    }

    bool DispatchIndirect(const GpuBuffer& argsBuffer, uint64_t offsetBytes = 0u) const noexcept {
        return DispatchIndirect(argsBuffer.Handle(), offsetBytes);
    }

    bool DispatchIndirect(ClayGpuBufferHandle argsBuffer, uint64_t offsetBytes = 0u) const noexcept {
        return Valid() && api_->cmd_dispatch_indirect &&
               api_->cmd_dispatch_indirect(batch_, argsBuffer, offsetBytes) == CLAY_OK;
    }

    bool FillBuffer(const GpuBuffer& buffer,
                    uint32_t dataWord = 0u,
                    uint64_t offsetBytes = 0u,
                    uint64_t sizeBytes = 0u) const noexcept {
        return FillBuffer(buffer.Handle(), dataWord, offsetBytes, sizeBytes);
    }

    bool FillBuffer(ClayGpuBufferHandle buffer,
                    uint32_t dataWord = 0u,
                    uint64_t offsetBytes = 0u,
                    uint64_t sizeBytes = 0u) const noexcept {
        return Valid() && api_->cmd_fill_buffer &&
               api_->cmd_fill_buffer(batch_, buffer, offsetBytes, sizeBytes, dataWord) == CLAY_OK;
    }

    bool CopyBuffer(ClayGpuBufferHandle src,
                    ClayGpuBufferHandle dst,
                    uint64_t sizeBytes,
                    uint64_t srcOffsetBytes = 0u,
                    uint64_t dstOffsetBytes = 0u) const noexcept {
        return Valid() && api_->cmd_copy_buffer &&
               api_->cmd_copy_buffer(
                   batch_, src, srcOffsetBytes, dst, dstOffsetBytes, sizeBytes) == CLAY_OK;
    }

    bool CopyBuffer(const GpuBuffer& src,
                    const GpuBuffer& dst,
                    uint64_t sizeBytes,
                    uint64_t srcOffsetBytes = 0u,
                    uint64_t dstOffsetBytes = 0u) const noexcept {
        return CopyBuffer(src.Handle(), dst.Handle(), sizeBytes, srcOffsetBytes, dstOffsetBytes);
    }

    bool ClearImage(ClayGpuImageHandle image,
                    Color4 clearColor = Color4::Transparent()) const noexcept {
        return Valid() && api_->cmd_clear_image &&
               api_->cmd_clear_image(batch_, image, clearColor) == CLAY_OK;
    }

    bool ClearImage(const GpuImage& image,
                    Color4 clearColor = Color4::Transparent()) const noexcept {
        return ClearImage(image.Handle(), clearColor);
    }

    bool CopyImage(ClayGpuImageHandle src, ClayGpuImageHandle dst) const noexcept {
        return Valid() && api_->cmd_copy_image &&
               api_->cmd_copy_image(batch_, src, dst) == CLAY_OK;
    }

    bool CopyImage(const GpuImage& src, const GpuImage& dst) const noexcept {
        return CopyImage(src.Handle(), dst.Handle());
    }

    bool Barrier() const noexcept {
        return Valid() && api_->cmd_barrier && api_->cmd_barrier(batch_) == CLAY_OK;
    }

    bool ComputeToRenderBarrier(std::span<const ClayGpuBufferHandle> buffers,
                                std::span<const ClayGpuImageHandle> images = {},
                                uint32_t consumeFlags = CLAY_GPU_CONSUME_SHADER_READ |
                                                        CLAY_GPU_CONSUME_VERTEX_READ |
                                                        CLAY_GPU_CONSUME_INDIRECT_READ) const noexcept {
        return Valid() && api_->cmd_compute_to_render_barrier &&
               api_->cmd_compute_to_render_barrier(
                   batch_,
                   buffers.empty() ? nullptr : buffers.data(),
                   static_cast<uint32_t>(buffers.size()),
                   images.empty() ? nullptr : images.data(),
                   static_cast<uint32_t>(images.size()),
                   consumeFlags) == CLAY_OK;
    }

    bool Submit(bool waitForCompletion,
                uint64_t* outFenceSerial,
                std::string& error) {
        if (!Valid() || !api_->submit_batch) {
            error = "GpuBatch is empty.";
            return false;
        }
        ClayGpuBatch* pending = std::exchange(batch_, nullptr);
        ErrorScope err;
        if (api_->submit_batch(
                pending, waitForCompletion ? CLAY_TRUE : CLAY_FALSE,
                outFenceSerial, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "submit_batch failed.");
            return false;
        }
        return true;
    }

private:
    const ClayGpuComputeApi* api_ = nullptr;
    ClayGpuBatch* batch_ = nullptr;
};

struct BorrowedSceneMeshBuffers {
    ClayGpuMeshSourceMode sourceMode = CLAY_GPU_MESH_SOURCE_EVALUATED;
    GpuBuffer positions;
    GpuBuffer indices;
    GpuBuffer normals;
    GpuBuffer uvs;
    GpuBuffer tangents;
    uint32_t vertexCount = 0u;
    uint32_t indexCount = 0u;
    uint32_t uvCount = 0u;
    uint32_t tangentCount = 0u;
};

struct BorrowedScenePrimvarBuffer {
    GpuBuffer buffer;
    uint32_t elementCount = 0u;
    uint32_t elementStrideBytes = 0u;
};

/**
 * Canonical C++20 client over `ClayGpuComputeApi` ("clay.gpu_compute").
 */
class GpuCompute {
public:
    GpuCompute() noexcept = default;

    explicit GpuCompute(const HostContext& host) noexcept
        : api_(host.QueryInterface<ClayGpuComputeApi>(
              CLAY_IFACE_GPU_COMPUTE, CLAY_ABI_VERSION)),
          owner_(host.Owner()) {}

    bool Valid() const noexcept {
        return api_ != nullptr &&
               api_->struct_size >= sizeof(ClayGpuComputeApi) &&
               owner_ != nullptr;
    }
    explicit operator bool() const noexcept { return Valid(); }
    const ClayGpuComputeApi* RawApi() const noexcept { return api_; }

    bool GetDeviceInfo(ClayGpuDeviceInfo& outInfo) const noexcept {
        outInfo = {};
        outInfo.struct_size = sizeof(ClayGpuDeviceInfo);
        return Valid() && api_->get_device_info &&
               api_->get_device_info(owner_, &outInfo) == CLAY_OK;
    }

    GpuBuffer CreateBuffer(uint64_t sizeBytes,
                           uint32_t usage,
                           std::string& error) const {
        if (!Valid() || !api_->create_buffer) {
            error = "Host does not provide clay.gpu_compute.";
            return {};
        }
        ClayGpuBufferHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        if (api_->create_buffer(owner_, sizeBytes, usage, &handle, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "create_buffer failed.");
            return {};
        }
        return GpuBuffer(api_, owner_, handle);
    }

    GpuImage CreateImage2D(uint32_t width,
                           uint32_t height,
                           ClayPixelFormat format,
                           uint32_t usage,
                           std::string& error) const {
        return CreateImage(CLAY_GPU_IMAGE_DIM_2D, width, height, 1u, format, usage, error);
    }

    GpuImage CreateImage3D(uint32_t width,
                           uint32_t height,
                           uint32_t depth,
                           ClayPixelFormat format,
                           uint32_t usage,
                           std::string& error) const {
        return CreateImage(CLAY_GPU_IMAGE_DIM_3D, width, height, depth, format, usage, error);
    }

    GpuImage CreateImage(ClayGpuImageDim dim,
                         uint32_t width,
                         uint32_t height,
                         uint32_t depth,
                         ClayPixelFormat format,
                         uint32_t usage,
                         std::string& error) const {
        if (!Valid() || !api_->create_image) {
            error = "Host does not provide clay.gpu_compute.";
            return {};
        }
        ClayGpuImageHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        if (api_->create_image(
                owner_, static_cast<uint32_t>(dim), width, height, depth,
                static_cast<uint32_t>(format), usage, &handle, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "create_image failed.");
            return {};
        }
        return GpuImage(api_, owner_, handle);
    }

    GpuPipeline CompileGlslCompute(const char* glslUtf8,
                                   std::string& error,
                                   const char* entryPoint = "main",
                                   std::span<const char* const> includeDirs = {}) const {
        if (!Valid() || !api_->compile_glsl_compute) {
            error = "Host does not provide clay.gpu_compute.";
            return {};
        }
        ClayGpuPipelineHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        if (api_->compile_glsl_compute(
                owner_, glslUtf8, entryPoint,
                includeDirs.empty() ? nullptr : includeDirs.data(),
                static_cast<uint32_t>(includeDirs.size()),
                &handle, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "compile_glsl_compute failed.");
            return {};
        }
        return GpuPipeline(api_, owner_, handle);
    }

    GpuPipeline CreatePipelineFromSpv(std::span<const uint8_t> spvBytes,
                                      std::string& error,
                                      const char* entryPoint = "main") const {
        if (!Valid() || !api_->create_pipeline_from_spv) {
            error = "Host does not provide clay.gpu_compute.";
            return {};
        }
        ClayGpuPipelineHandle handle = CLAY_INVALID_HANDLE;
        ErrorScope err;
        if (api_->create_pipeline_from_spv(
                owner_, spvBytes.data(), static_cast<uint64_t>(spvBytes.size()),
                entryPoint, &handle, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "create_pipeline_from_spv failed.");
            return {};
        }
        return GpuPipeline(api_, owner_, handle);
    }

    GpuBatch BeginBatch(std::string& error) const {
        if (!Valid() || !api_->begin_compute_batch) {
            error = "Host does not provide clay.gpu_compute.";
            return {};
        }
        ClayGpuBatch* raw = nullptr;
        ErrorScope err;
        if (api_->begin_compute_batch(owner_, &raw, err.Raw()) != CLAY_OK || !raw) {
            err.AssignTo(error, "begin_compute_batch failed.");
            return {};
        }
        return GpuBatch(api_, raw);
    }

    bool WaitSerial(uint64_t serial) const noexcept {
        return Valid() && api_->wait_serial &&
               api_->wait_serial(owner_, serial) == CLAY_OK;
    }

    bool IsSerialComplete(uint64_t serial) const noexcept {
        if (!Valid() || !api_->is_serial_complete) return false;
        ClayBool complete = CLAY_FALSE;
        return api_->is_serial_complete(owner_, serial, &complete) == CLAY_OK &&
               complete != CLAY_FALSE;
    }

    bool BorrowSceneMeshBuffers(const char* primPath,
                                ClayGpuMeshSourceMode mode,
                                BorrowedSceneMeshBuffers& outBuffers,
                                std::string& error) const {
        outBuffers = {};
        if (!Valid() || !api_->borrow_scene_mesh_buffers) {
            error = "Host does not provide clay.gpu_compute.";
            return false;
        }
        ClayBorrowedMeshBuffers raw{};
        raw.struct_size = sizeof(ClayBorrowedMeshBuffers);
        ErrorScope err;
        if (api_->borrow_scene_mesh_buffers(
                owner_, primPath, static_cast<uint32_t>(mode), &raw, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "borrow_scene_mesh_buffers failed.");
            return false;
        }
        outBuffers.sourceMode = static_cast<ClayGpuMeshSourceMode>(raw.source_mode);
        outBuffers.positions = GpuBuffer(api_, owner_, raw.position_buffer);
        outBuffers.indices = GpuBuffer(api_, owner_, raw.index_buffer);
        outBuffers.normals = GpuBuffer(api_, owner_, raw.normal_buffer);
        outBuffers.uvs = GpuBuffer(api_, owner_, raw.uv_buffer);
        outBuffers.tangents = GpuBuffer(api_, owner_, raw.tangent_buffer);
        outBuffers.vertexCount = raw.vertex_count;
        outBuffers.indexCount = raw.index_count;
        outBuffers.uvCount = raw.uv_count;
        outBuffers.tangentCount = raw.tangent_count;
        return true;
    }

    bool BorrowSceneMeshPrimvarBuffer(const char* primPath,
                                      const char* primvarName,
                                      BorrowedScenePrimvarBuffer& outPrimvar,
                                      std::string& error) const {
        outPrimvar = {};
        if (!Valid() || !api_->borrow_scene_mesh_primvar_buffer) {
            error = "Host does not provide clay.gpu_compute.";
            return false;
        }
        ClayGpuBufferHandle buf = CLAY_INVALID_HANDLE;
        uint32_t count = 0u, stride = 0u;
        ErrorScope err;
        if (api_->borrow_scene_mesh_primvar_buffer(
                owner_, primPath, primvarName, &buf, &count, &stride, err.Raw()) != CLAY_OK) {
            err.AssignTo(error, "borrow_scene_mesh_primvar_buffer failed.");
            return false;
        }
        outPrimvar.buffer = GpuBuffer(api_, owner_, buf);
        outPrimvar.elementCount = count;
        outPrimvar.elementStrideBytes = stride;
        return true;
    }

private:
    const ClayGpuComputeApi* api_ = nullptr;
    ClayOwnerToken owner_ = nullptr;
};

} // namespace clay::ext
