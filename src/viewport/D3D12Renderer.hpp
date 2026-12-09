#pragma once

#include "viewport/IRenderer.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace sculptforge {

class D3D12Renderer final : public IRenderer {
public:
    D3D12Renderer() = default;
    ~D3D12Renderer() override;

    D3D12Renderer(const D3D12Renderer&) = delete;
    D3D12Renderer& operator=(const D3D12Renderer&) = delete;

    bool initialize(void* nativeWindowHandle,
                    std::uint32_t width,
                    std::uint32_t height,
                    std::string& errorOut) override;
    void resize(std::uint32_t width, std::uint32_t height) override;
    void setSceneLook(const MaterialSettings& material, const LightingSettings& lighting) override;
    void setBrushCursor(const BrushCursorOverlay& cursor) override;
    void setWireframeOverlay(bool enabled) override;
    bool syncScene(std::span<const RenderSubTool> subTools) override;
    bool render(const Camera& camera) override;
    bool renderToRgba8(const Camera& camera,
                       std::uint32_t width,
                       std::uint32_t height,
                       std::vector<std::uint8_t>& outRgba,
                       std::string& errorOut) override;
    void shutdown() override;

private:
    static constexpr std::uint32_t kFrameCount = 2;
    static constexpr std::uint32_t kMaxDrawSlotsPerFrame = 128;

    struct MeshVertex {
        float px, py, pz;
        float nx, ny, nz;
        float cr, cg, cb;
        float mask;
    };

    struct LineVertex {
        float px, py, pz;
        float r, g, b, a;
    };

    struct FrameConstants {
        std::array<float, 16> model{};
        std::array<float, 16> viewProj{};
        std::array<float, 4> cameraPos{};
        std::array<float, 4> keyLightDir{};
        std::array<float, 4> baseColor{};
        std::array<float, 4> materialParams{};
        std::array<float, 4> lightParams{};
        std::array<float, 12> padding{};
    };
    static_assert(sizeof(FrameConstants) == 256);

    struct GpuSubTool {
        Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer;
        MeshVertex* vertexMapped = nullptr;
        std::size_t vertexCapacity = 0;
        D3D12_VERTEX_BUFFER_VIEW vbView{};

        Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer;
        D3D12_INDEX_BUFFER_VIEW ibView{};
        std::uint32_t indexCount = 0;

        std::uint64_t topologyRevision = 0;
        std::uint64_t geometryRevision = 0;
        Mat4 modelMatrix = Mat4::identity();
        bool active = false;
    };

    bool createDeviceAndQueue(std::string& errorOut);
    bool createSwapChain(HWND hwnd, std::uint32_t width, std::uint32_t height, std::string& errorOut);
    bool createRenderTargetsAndDepth(std::uint32_t width, std::uint32_t height, std::string& errorOut);
    bool createPipelines(std::string& errorOut);
    bool createConstantBuffers(std::string& errorOut);
    bool createGridBuffers(std::string& errorOut);
    bool createCursorBuffer(std::string& errorOut);
    void updateCursorGeometry();
    bool uploadGpuSubTool(GpuSubTool& dst, const Mesh& mesh);
    bool updateGpuSubToolVertices(GpuSubTool& dst, const Mesh& mesh);
    void releaseGpuSubTool(GpuSubTool& dst);
    void recordSceneDraws(const Camera& camera,
                          std::uint32_t width,
                          std::uint32_t height,
                          D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle,
                          D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle,
                          std::uint32_t frameSlotBase,
                          bool drawOverlays = true);
    void waitForGpu();
    void releaseRenderTargets();

    bool m_initialized = false;
    MaterialSettings m_material{};
    LightingSettings m_lighting{};
    BrushCursorOverlay m_cursor{};
    bool m_wireframeOverlay = false;
    std::uint32_t m_width = 1;
    std::uint32_t m_height = 1;
    std::uint32_t m_frameIndex = 0;

    Microsoft::WRL::ComPtr<IDXGIFactory6> m_factory;
    Microsoft::WRL::ComPtr<ID3D12Device> m_device;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_commandQueue;
    Microsoft::WRL::ComPtr<IDXGISwapChain3> m_swapChain;

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_rtvHeap;
    std::uint32_t m_rtvDescriptorSize = 0;
    Microsoft::WRL::ComPtr<ID3D12Resource> m_renderTargets[kFrameCount];

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_dsvHeap;
    Microsoft::WRL::ComPtr<ID3D12Resource> m_depthBuffer;

    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> m_commandAllocators[kFrameCount];
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commandList;

    Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
    std::uint64_t m_fenceValue = 0;
    HANDLE m_fenceEvent = nullptr;

    Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> m_meshPso;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> m_wireframePso;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> m_linePso;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> m_overlayLinePso;

    Microsoft::WRL::ComPtr<ID3D12Resource> m_constantBuffer;
    std::uint8_t* m_constantBufferMapped = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> m_gridVertexBuffer;
    D3D12_VERTEX_BUFFER_VIEW m_gridVbView{};
    std::uint32_t m_gridVertexCount = 0;

    Microsoft::WRL::ComPtr<ID3D12Resource> m_cursorVertexBuffer;
    LineVertex* m_cursorVertexMapped = nullptr;
    D3D12_VERTEX_BUFFER_VIEW m_cursorVbView{};
    std::uint32_t m_cursorVertexCount = 0;

    std::unordered_map<std::uint64_t, GpuSubTool> m_gpuSubTools;
    std::vector<std::uint64_t> m_drawOrder;
};

}  // namespace sculptforge
