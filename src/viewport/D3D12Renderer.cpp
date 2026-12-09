#include "viewport/D3D12Renderer.hpp"

#include "line_ps.h"
#include "line_vs.h"
#include "mesh_ps.h"
#include "mesh_vs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_set>
#include <vector>

namespace sculptforge {

namespace {

std::string formatHr(const char* context, HRESULT hr) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%s (HRESULT 0x%08lX)", context, static_cast<unsigned long>(hr));
    return std::string(buf);
}

D3D12_HEAP_PROPERTIES uploadHeapProps() noexcept {
    D3D12_HEAP_PROPERTIES props{};
    props.Type = D3D12_HEAP_TYPE_UPLOAD;
    props.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    props.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    return props;
}

D3D12_HEAP_PROPERTIES defaultHeapProps() noexcept {
    D3D12_HEAP_PROPERTIES props{};
    props.Type = D3D12_HEAP_TYPE_DEFAULT;
    props.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    props.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    return props;
}

D3D12_RESOURCE_DESC bufferDesc(std::uint64_t byteSize) noexcept {
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = std::max<std::uint64_t>(1, byteSize);
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return desc;
}

}  // namespace

D3D12Renderer::~D3D12Renderer() {
    shutdown();
}

bool D3D12Renderer::initialize(void* nativeWindowHandle,
                               std::uint32_t width,
                               std::uint32_t height,
                               std::string& errorOut) {
    shutdown();

    auto* hwnd = static_cast<HWND>(nativeWindowHandle);
    if (!hwnd) {
        errorOut = "Invalid native window handle for DirectX 12 viewport.";
        return false;
    }

    m_width = std::max(1u, width);
    m_height = std::max(1u, height);

    if (!createDeviceAndQueue(errorOut) ||
        !createSwapChain(hwnd, m_width, m_height, errorOut) ||
        !createRenderTargetsAndDepth(m_width, m_height, errorOut) ||
        !createPipelines(errorOut) ||
        !createConstantBuffers(errorOut) ||
        !createGridBuffers(errorOut) ||
        !createCursorBuffer(errorOut)) {
        shutdown();
        return false;
    }

    m_initialized = true;
    return true;
}

bool D3D12Renderer::createDeviceAndQueue(std::string& errorOut) {
    UINT dxgiFlags = 0;
#if defined(_DEBUG)
    Microsoft::WRL::ComPtr<ID3D12Debug> debugController;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))) {
        debugController->EnableDebugLayer();
        dxgiFlags |= DXGI_CREATE_FACTORY_DEBUG;
    }
#endif

    HRESULT hr = CreateDXGIFactory2(dxgiFlags, IID_PPV_ARGS(&m_factory));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create DXGI factory", hr);
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0; m_factory->EnumAdapterByGpuPreference(
                         i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)) !=
                     DXGI_ERROR_NOT_FOUND;
         ++i) {
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
            adapter.Reset();
            continue;
        }
        if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)))) {
            break;
        }
        adapter.Reset();
    }

    if (!m_device) {
        Microsoft::WRL::ComPtr<IDXGIAdapter> warpAdapter;
        hr = m_factory->EnumWarpAdapter(IID_PPV_ARGS(&warpAdapter));
        if (SUCCEEDED(hr)) {
            hr = D3D12CreateDevice(warpAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device));
        }
        if (FAILED(hr) || !m_device) {
            errorOut = formatHr("Failed to create DirectX 12 device (hardware and WARP unavailable)", hr);
            return false;
        }
    }

    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    hr = m_device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_commandQueue));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create D3D12 command queue", hr);
        return false;
    }

    for (std::uint32_t i = 0; i < kFrameCount; ++i) {
        hr = m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                              IID_PPV_ARGS(&m_commandAllocators[i]));
        if (FAILED(hr)) {
            errorOut = formatHr("Failed to create D3D12 command allocator", hr);
            return false;
        }
    }

    hr = m_device->CreateCommandList(0,
                                     D3D12_COMMAND_LIST_TYPE_DIRECT,
                                     m_commandAllocators[0].Get(),
                                     nullptr,
                                     IID_PPV_ARGS(&m_commandList));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create D3D12 command list", hr);
        return false;
    }
    m_commandList->Close();

    hr = m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create D3D12 fence", hr);
        return false;
    }
    m_fenceValue = 1;
    m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!m_fenceEvent) {
        errorOut = "Failed to create Win32 fence event for D3D12 synchronization.";
        return false;
    }
    return true;
}

bool D3D12Renderer::createSwapChain(HWND hwnd,
                                    std::uint32_t width,
                                    std::uint32_t height,
                                    std::string& errorOut) {
    DXGI_SWAP_CHAIN_DESC1 scDesc{};
    scDesc.BufferCount = kFrameCount;
    scDesc.Width = width;
    scDesc.Height = height;
    scDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scDesc.SampleDesc.Count = 1;

    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain1;
    HRESULT hr = m_factory->CreateSwapChainForHwnd(
        m_commandQueue.Get(), hwnd, &scDesc, nullptr, nullptr, &swapChain1);
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create DXGI swap chain for viewport", hr);
        return false;
    }

    m_factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);

    hr = swapChain1.As(&m_swapChain);
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to query IDXGISwapChain3", hr);
        return false;
    }
    m_frameIndex = m_swapChain->GetCurrentBackBufferIndex();

    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc{};
    rtvHeapDesc.NumDescriptors = kFrameCount;
    rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    hr = m_device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&m_rtvHeap));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create RTV descriptor heap", hr);
        return false;
    }
    m_rtvDescriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc{};
    dsvHeapDesc.NumDescriptors = 1;
    dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    hr = m_device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&m_dsvHeap));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create DSV descriptor heap", hr);
        return false;
    }
    return true;
}

bool D3D12Renderer::createRenderTargetsAndDepth(std::uint32_t width,
                                                std::uint32_t height,
                                                std::string& errorOut) {
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    for (std::uint32_t i = 0; i < kFrameCount; ++i) {
        HRESULT hr = m_swapChain->GetBuffer(i, IID_PPV_ARGS(&m_renderTargets[i]));
        if (FAILED(hr)) {
            errorOut = formatHr("Failed to acquire swap-chain back buffer", hr);
            return false;
        }
        m_device->CreateRenderTargetView(m_renderTargets[i].Get(), nullptr, rtvHandle);
        rtvHandle.ptr += m_rtvDescriptorSize;
    }

    D3D12_RESOURCE_DESC depthDesc{};
    depthDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depthDesc.Width = width;
    depthDesc.Height = height;
    depthDesc.DepthOrArraySize = 1;
    depthDesc.MipLevels = 1;
    depthDesc.Format = DXGI_FORMAT_D32_FLOAT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_CLEAR_VALUE depthClear{};
    depthClear.Format = DXGI_FORMAT_D32_FLOAT;
    depthClear.DepthStencil.Depth = 1.0f;

    const auto heapProps = defaultHeapProps();
    HRESULT hr = m_device->CreateCommittedResource(&heapProps,
                                                   D3D12_HEAP_FLAG_NONE,
                                                   &depthDesc,
                                                   D3D12_RESOURCE_STATE_DEPTH_WRITE,
                                                   &depthClear,
                                                   IID_PPV_ARGS(&m_depthBuffer));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create depth buffer", hr);
        return false;
    }

    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    m_device->CreateDepthStencilView(
        m_depthBuffer.Get(), &dsvDesc, m_dsvHeap->GetCPUDescriptorHandleForHeapStart());
    return true;
}

bool D3D12Renderer::createPipelines(std::string& errorOut) {
    D3D12_ROOT_PARAMETER rootParam{};
    rootParam.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParam.Descriptor.ShaderRegister = 0;
    rootParam.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC rsDesc{};
    rsDesc.NumParameters = 1;
    rsDesc.pParameters = &rootParam;
    rsDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    Microsoft::WRL::ComPtr<ID3DBlob> sigBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errBlob;
    HRESULT hr = D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, &sigBlob, &errBlob);
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to serialize D3D12 root signature", hr);
        return false;
    }

    hr = m_device->CreateRootSignature(
        0, sigBlob->GetBufferPointer(), sigBlob->GetBufferSize(), IID_PPV_ARGS(&m_rootSignature));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create D3D12 root signature", hr);
        return false;
    }

    const D3D12_INPUT_ELEMENT_DESC meshLayout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };

    D3D12_GRAPHICS_PIPELINE_STATE_DESC meshPsoDesc{};
    meshPsoDesc.InputLayout = {meshLayout, _countof(meshLayout)};
    meshPsoDesc.pRootSignature = m_rootSignature.Get();
    meshPsoDesc.VS = {g_meshVs, sizeof(g_meshVs)};
    meshPsoDesc.PS = {g_meshPs, sizeof(g_meshPs)};
    meshPsoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    meshPsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    meshPsoDesc.RasterizerState.FrontCounterClockwise = TRUE;
    meshPsoDesc.RasterizerState.DepthClipEnable = TRUE;
    meshPsoDesc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    meshPsoDesc.DepthStencilState.DepthEnable = TRUE;
    meshPsoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    meshPsoDesc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    meshPsoDesc.SampleMask = UINT_MAX;
    meshPsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    meshPsoDesc.NumRenderTargets = 1;
    meshPsoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    meshPsoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    meshPsoDesc.SampleDesc.Count = 1;

    hr = m_device->CreateGraphicsPipelineState(&meshPsoDesc, IID_PPV_ARGS(&m_meshPso));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create mesh pipeline state", hr);
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC wirePsoDesc = meshPsoDesc;
    wirePsoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_WIREFRAME;
    wirePsoDesc.RasterizerState.DepthBias = -60;
    wirePsoDesc.RasterizerState.SlopeScaledDepthBias = -1.0f;
    wirePsoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    hr = m_device->CreateGraphicsPipelineState(&wirePsoDesc, IID_PPV_ARGS(&m_wireframePso));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create wireframe pipeline state", hr);
        return false;
    }

    const D3D12_INPUT_ELEMENT_DESC lineLayout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };

    D3D12_GRAPHICS_PIPELINE_STATE_DESC linePsoDesc = meshPsoDesc;
    linePsoDesc.InputLayout = {lineLayout, _countof(lineLayout)};
    linePsoDesc.VS = {g_lineVs, sizeof(g_lineVs)};
    linePsoDesc.PS = {g_linePs, sizeof(g_linePs)};
    linePsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
    linePsoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;

    hr = m_device->CreateGraphicsPipelineState(&linePsoDesc, IID_PPV_ARGS(&m_linePso));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create line pipeline state", hr);
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC overlayLineDesc = linePsoDesc;
    overlayLineDesc.DepthStencilState.DepthEnable = FALSE;
    hr = m_device->CreateGraphicsPipelineState(&overlayLineDesc, IID_PPV_ARGS(&m_overlayLinePso));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create overlay line pipeline state", hr);
        return false;
    }
    return true;
}

bool D3D12Renderer::createConstantBuffers(std::string& errorOut) {
    const auto heapProps = uploadHeapProps();
    const auto desc = bufferDesc(sizeof(FrameConstants) * kFrameCount * kMaxDrawSlotsPerFrame);
    HRESULT hr = m_device->CreateCommittedResource(&heapProps,
                                                   D3D12_HEAP_FLAG_NONE,
                                                   &desc,
                                                   D3D12_RESOURCE_STATE_GENERIC_READ,
                                                   nullptr,
                                                   IID_PPV_ARGS(&m_constantBuffer));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create frame constant buffer", hr);
        return false;
    }

    D3D12_RANGE readRange{0, 0};
    hr = m_constantBuffer->Map(0, &readRange, reinterpret_cast<void**>(&m_constantBufferMapped));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to map frame constant buffer", hr);
        return false;
    }
    return true;
}

bool D3D12Renderer::createGridBuffers(std::string& errorOut) {
    std::vector<LineVertex> verts;
    constexpr int kHalfExtent = 6;
    constexpr float kStep = 0.5f;

    auto pushLine = [&](float x0, float y0, float z0, float x1, float y1, float z1,
                        float r, float g, float b) {
        verts.push_back(LineVertex{x0, y0, z0, r, g, b, 1.0f});
        verts.push_back(LineVertex{x1, y1, z1, r, g, b, 1.0f});
    };

    const float extent = static_cast<float>(kHalfExtent) * kStep;
    for (int i = -kHalfExtent; i <= kHalfExtent; ++i) {
        const float coord = static_cast<float>(i) * kStep;
        const bool major = (i % 2 == 0);
        const float c = major ? 0.21f : 0.145f;
        if (i == 0) {
            pushLine(-extent, 0.0f, 0.0f, extent, 0.0f, 0.0f, 0.52f, 0.22f, 0.24f);
            pushLine(0.0f, 0.0f, -extent, 0.0f, 0.0f, extent, 0.22f, 0.36f, 0.56f);
        } else {
            pushLine(-extent, 0.0f, coord, extent, 0.0f, coord, c, c, c + 0.015f);
            pushLine(coord, 0.0f, -extent, coord, 0.0f, extent, c, c, c + 0.015f);
        }
    }

    m_gridVertexCount = static_cast<std::uint32_t>(verts.size());
    const std::uint64_t byteSize = verts.size() * sizeof(LineVertex);

    const auto heapProps = uploadHeapProps();
    const auto desc = bufferDesc(byteSize);
    HRESULT hr = m_device->CreateCommittedResource(&heapProps,
                                                   D3D12_HEAP_FLAG_NONE,
                                                   &desc,
                                                   D3D12_RESOURCE_STATE_GENERIC_READ,
                                                   nullptr,
                                                   IID_PPV_ARGS(&m_gridVertexBuffer));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create grid vertex buffer", hr);
        return false;
    }

    void* mapped = nullptr;
    D3D12_RANGE readRange{0, 0};
    hr = m_gridVertexBuffer->Map(0, &readRange, &mapped);
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to map grid vertex buffer", hr);
        return false;
    }
    std::memcpy(mapped, verts.data(), static_cast<std::size_t>(byteSize));
    m_gridVertexBuffer->Unmap(0, nullptr);

    m_gridVbView.BufferLocation = m_gridVertexBuffer->GetGPUVirtualAddress();
    m_gridVbView.SizeInBytes = static_cast<UINT>(byteSize);
    m_gridVbView.StrideInBytes = sizeof(LineVertex);
    return true;
}

bool D3D12Renderer::createCursorBuffer(std::string& errorOut) {
    // Enough for primary ring (48 segs) + mirror ring (48 segs) + center crosshairs.
    constexpr std::uint32_t kMaxCursorVertices = 512;
    const std::uint64_t byteSize = static_cast<std::uint64_t>(kMaxCursorVertices) * sizeof(LineVertex);

    const auto heapProps = uploadHeapProps();
    const auto desc = bufferDesc(byteSize);
    HRESULT hr = m_device->CreateCommittedResource(&heapProps,
                                                   D3D12_HEAP_FLAG_NONE,
                                                   &desc,
                                                   D3D12_RESOURCE_STATE_GENERIC_READ,
                                                   nullptr,
                                                   IID_PPV_ARGS(&m_cursorVertexBuffer));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create brush cursor vertex buffer", hr);
        return false;
    }

    D3D12_RANGE readRange{0, 0};
    hr = m_cursorVertexBuffer->Map(0, &readRange, reinterpret_cast<void**>(&m_cursorVertexMapped));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to map brush cursor vertex buffer", hr);
        return false;
    }

    m_cursorVbView.BufferLocation = m_cursorVertexBuffer->GetGPUVirtualAddress();
    m_cursorVbView.SizeInBytes = static_cast<UINT>(byteSize);
    m_cursorVbView.StrideInBytes = sizeof(LineVertex);
    m_cursorVertexCount = 0;
    return true;
}

void D3D12Renderer::updateCursorGeometry() {
    m_cursorVertexCount = 0;
    if (!m_cursorVertexMapped || !m_cursor.visible || m_cursor.radius <= 1e-4f) {
        return;
    }

    constexpr int kSegments = 48;
    constexpr float kTwoPi = 6.28318530718f;
    std::uint32_t count = 0;

    auto appendRing = [&](const Vec3& center, const Vec3& normal, float radius,
                          float r, float g, float b, float a) {
        Vec3 n = normalizedOrZero(normal);
        if (length(n) < 1e-4f) {
            n = Vec3{0.0f, 1.0f, 0.0f};
        }
        const Vec3 ref = (std::abs(n.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 t = normalizedOrZero(cross(ref, n));
        const Vec3 bVec = normalizedOrZero(cross(n, t));
        const Vec3 lifted = center + n * std::max(0.002f, radius * 0.015f);

        for (int i = 0; i < kSegments; ++i) {
            const float a0 = kTwoPi * static_cast<float>(i) / static_cast<float>(kSegments);
            const float a1 = kTwoPi * static_cast<float>(i + 1) / static_cast<float>(kSegments);
            const Vec3 p0 = lifted + (t * std::cos(a0) + bVec * std::sin(a0)) * radius;
            const Vec3 p1 = lifted + (t * std::cos(a1) + bVec * std::sin(a1)) * radius;
            m_cursorVertexMapped[count++] = LineVertex{p0.x, p0.y, p0.z, r, g, b, a};
            m_cursorVertexMapped[count++] = LineVertex{p1.x, p1.y, p1.z, r, g, b, a};
        }

        // Small center tick along surface normal for clear orientation feedback.
        const Vec3 tip = lifted + n * std::max(0.01f, radius * 0.18f);
        m_cursorVertexMapped[count++] = LineVertex{lifted.x, lifted.y, lifted.z, r, g, b, a};
        m_cursorVertexMapped[count++] = LineVertex{tip.x, tip.y, tip.z, r, g, b, a};
    };

    // Primary brush ring (crisp cobalt-cyan studio accent).
    appendRing(m_cursor.position, m_cursor.normal, m_cursor.radius, 0.34f, 0.68f, 1.0f, 1.0f);

    // Mirror-X symmetry ring (subtle warm amber).
    if (m_cursor.mirrorVisible) {
        appendRing(m_cursor.mirrorPosition, m_cursor.mirrorNormal, m_cursor.radius, 0.96f, 0.64f, 0.28f, 0.9f);
    }

    m_cursorVertexCount = count;
}

void D3D12Renderer::resize(std::uint32_t width, std::uint32_t height) {
    if (!m_initialized || !m_swapChain) {
        return;
    }
    width = std::max(1u, width);
    height = std::max(1u, height);
    if (width == m_width && height == m_height) {
        return;
    }

    waitForGpu();
    releaseRenderTargets();

    if (FAILED(m_swapChain->ResizeBuffers(kFrameCount, width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 0))) {
        return;
    }

    m_width = width;
    m_height = height;
    m_frameIndex = m_swapChain->GetCurrentBackBufferIndex();
    std::string ignoredError;
    createRenderTargetsAndDepth(m_width, m_height, ignoredError);
}

void D3D12Renderer::releaseGpuSubTool(GpuSubTool& dst) {
    if (dst.vertexBuffer && dst.vertexMapped) {
        dst.vertexBuffer->Unmap(0, nullptr);
        dst.vertexMapped = nullptr;
    }
    dst.vertexBuffer.Reset();
    dst.vertexCapacity = 0;
    dst.indexBuffer.Reset();
    dst.indexCount = 0;
}

bool D3D12Renderer::uploadGpuSubTool(GpuSubTool& dst, const Mesh& mesh) {
    if (mesh.empty()) {
        dst.indexCount = 0;
        return true;
    }

    const std::size_t vCount = mesh.vertices.size();
    if (vCount > dst.vertexCapacity || !dst.vertexBuffer) {
        if (dst.vertexBuffer && dst.vertexMapped) {
            dst.vertexBuffer->Unmap(0, nullptr);
            dst.vertexMapped = nullptr;
        }
        dst.vertexBuffer.Reset();

        const std::size_t newCap = std::max(vCount, dst.vertexCapacity + dst.vertexCapacity / 4);
        const auto heapProps = uploadHeapProps();
        const auto vbDesc = bufferDesc(newCap * sizeof(MeshVertex));
        HRESULT hr = m_device->CreateCommittedResource(&heapProps,
                                                       D3D12_HEAP_FLAG_NONE,
                                                       &vbDesc,
                                                       D3D12_RESOURCE_STATE_GENERIC_READ,
                                                       nullptr,
                                                       IID_PPV_ARGS(&dst.vertexBuffer));
        if (FAILED(hr)) {
            dst.vertexCapacity = 0;
            return false;
        }
        D3D12_RANGE readRange{0, 0};
        hr = dst.vertexBuffer->Map(0, &readRange, reinterpret_cast<void**>(&dst.vertexMapped));
        if (FAILED(hr)) {
            dst.vertexBuffer.Reset();
            dst.vertexCapacity = 0;
            return false;
        }
        dst.vertexCapacity = newCap;
    }

    for (std::size_t i = 0; i < vCount; ++i) {
        const Vec3& p = mesh.vertices[i];
        const Vec3 n = (i < mesh.normals.size()) ? mesh.normals[i] : Vec3{0.0f, 1.0f, 0.0f};
        const Vec3 c = (i < mesh.colors.size()) ? mesh.colors[i] : Mesh::kDefaultClayColor;
        const float m = (i < mesh.masks.size()) ? mesh.masks[i] : 0.0f;
        dst.vertexMapped[i] = MeshVertex{p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z, m};
    }
    dst.vbView.BufferLocation = dst.vertexBuffer->GetGPUVirtualAddress();
    dst.vbView.SizeInBytes = static_cast<UINT>(vCount * sizeof(MeshVertex));
    dst.vbView.StrideInBytes = sizeof(MeshVertex);

    dst.indexBuffer.Reset();
    const std::uint64_t ibByteSize = mesh.indices.size() * sizeof(std::uint32_t);
    const auto heapProps = uploadHeapProps();
    const auto ibDesc = bufferDesc(ibByteSize);
    HRESULT hr = m_device->CreateCommittedResource(&heapProps,
                                                   D3D12_HEAP_FLAG_NONE,
                                                   &ibDesc,
                                                   D3D12_RESOURCE_STATE_GENERIC_READ,
                                                   nullptr,
                                                   IID_PPV_ARGS(&dst.indexBuffer));
    if (FAILED(hr)) {
        dst.indexCount = 0;
        return false;
    }

    void* ibMapped = nullptr;
    D3D12_RANGE readRange{0, 0};
    hr = dst.indexBuffer->Map(0, &readRange, &ibMapped);
    if (FAILED(hr)) {
        dst.indexBuffer.Reset();
        dst.indexCount = 0;
        return false;
    }
    std::memcpy(ibMapped, mesh.indices.data(), static_cast<std::size_t>(ibByteSize));
    dst.indexBuffer->Unmap(0, nullptr);

    dst.ibView.BufferLocation = dst.indexBuffer->GetGPUVirtualAddress();
    dst.ibView.SizeInBytes = static_cast<UINT>(ibByteSize);
    dst.ibView.Format = DXGI_FORMAT_R32_UINT;
    dst.indexCount = static_cast<std::uint32_t>(mesh.indices.size());
    return true;
}

bool D3D12Renderer::updateGpuSubToolVertices(GpuSubTool& dst, const Mesh& mesh) {
    if (mesh.vertices.size() > dst.vertexCapacity || !dst.vertexMapped) {
        return uploadGpuSubTool(dst, mesh);
    }
    const std::size_t vCount = mesh.vertices.size();
    for (std::size_t i = 0; i < vCount; ++i) {
        const Vec3& p = mesh.vertices[i];
        const Vec3 n = (i < mesh.normals.size()) ? mesh.normals[i] : Vec3{0.0f, 1.0f, 0.0f};
        const Vec3 c = (i < mesh.colors.size()) ? mesh.colors[i] : Mesh::kDefaultClayColor;
        const float m = (i < mesh.masks.size()) ? mesh.masks[i] : 0.0f;
        dst.vertexMapped[i] = MeshVertex{p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z, m};
    }
    dst.vbView.SizeInBytes = static_cast<UINT>(vCount * sizeof(MeshVertex));
    return true;
}

bool D3D12Renderer::syncScene(std::span<const RenderSubTool> subTools) {
    if (!m_initialized || !m_device) {
        return false;
    }

    waitForGpu();

    std::unordered_set<std::uint64_t> liveIds;
    liveIds.reserve(subTools.size());
    m_drawOrder.clear();
    m_drawOrder.reserve(subTools.size());

    for (const RenderSubTool& st : subTools) {
        if (!st.mesh || st.mesh->empty()) {
            continue;
        }
        liveIds.insert(st.id);
        m_drawOrder.push_back(st.id);

        GpuSubTool& gpu = m_gpuSubTools[st.id];
        gpu.modelMatrix = st.modelMatrix;
        gpu.active = st.active;

        if (gpu.topologyRevision != st.topologyRevision || gpu.indexCount == 0) {
            if (uploadGpuSubTool(gpu, *st.mesh)) {
                gpu.topologyRevision = st.topologyRevision;
                gpu.geometryRevision = st.geometryRevision;
            }
        } else if (gpu.geometryRevision != st.geometryRevision) {
            if (updateGpuSubToolVertices(gpu, *st.mesh)) {
                gpu.geometryRevision = st.geometryRevision;
            }
        }
    }

    for (auto it = m_gpuSubTools.begin(); it != m_gpuSubTools.end();) {
        if (liveIds.find(it->first) == liveIds.end()) {
            releaseGpuSubTool(it->second);
            it = m_gpuSubTools.erase(it);
        } else {
            ++it;
        }
    }

    return true;
}

void D3D12Renderer::setSceneLook(const MaterialSettings& material, const LightingSettings& lighting) {
    m_material = material;
    m_lighting = lighting;
}

void D3D12Renderer::setBrushCursor(const BrushCursorOverlay& cursor) {
    m_cursor = cursor;
}

void D3D12Renderer::setWireframeOverlay(bool enabled) {
    m_wireframeOverlay = enabled;
}

void D3D12Renderer::recordSceneDraws(const Camera& camera,
                                     std::uint32_t width,
                                     std::uint32_t height,
                                     D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle,
                                     D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle,
                                     std::uint32_t frameSlotBase,
                                     bool drawOverlays) {
    const Mat4 viewProj = camera.viewProjectionMatrix();
    const Vec3 eye = camera.position();
    const Vec3 keyDir = m_lighting.keyLightDirection();

    auto writeSlot = [&](std::uint32_t slot, const Mat4& model, const std::array<float, 4>& color)
        -> D3D12_GPU_VIRTUAL_ADDRESS {
        const std::size_t globalSlot =
            static_cast<std::size_t>(frameSlotBase) * kMaxDrawSlotsPerFrame + slot;
        FrameConstants constants{};
        constants.model = model.m;
        constants.viewProj = viewProj.m;
        constants.cameraPos = {eye.x, eye.y, eye.z, 1.0f};
        constants.keyLightDir = {keyDir.x, keyDir.y, keyDir.z, 0.0f};
        constants.baseColor = color;
        constants.materialParams = {
            m_material.roughness,
            m_material.metallic,
            m_material.specularStrength,
            m_material.wrapDiffuse,
        };
        constants.lightParams = {
            m_lighting.keyIntensity,
            m_lighting.fillIntensity,
            m_lighting.rimIntensity,
            m_lighting.ambientIntensity,
        };
        std::memcpy(m_constantBufferMapped + globalSlot * sizeof(FrameConstants),
                    &constants,
                    sizeof(FrameConstants));
        return m_constantBuffer->GetGPUVirtualAddress() + globalSlot * sizeof(FrameConstants);
    };

    const float clearColor[4] = {
        m_lighting.clearColor.x, m_lighting.clearColor.y, m_lighting.clearColor.z, 1.0f};
    m_commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
    m_commandList->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
    m_commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, &dsvHandle);

    D3D12_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
    D3D12_RECT scissor{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    m_commandList->RSSetViewports(1, &viewport);
    m_commandList->RSSetScissorRects(1, &scissor);

    m_commandList->SetGraphicsRootSignature(m_rootSignature.Get());

    if (m_gridVertexCount > 0) {
        const auto cbAddr = writeSlot(0, Mat4::identity(), {1.0f, 1.0f, 1.0f, 1.0f});
        m_commandList->SetGraphicsRootConstantBufferView(0, cbAddr);
        m_commandList->SetPipelineState(m_linePso.Get());
        m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
        m_commandList->IASetVertexBuffers(0, 1, &m_gridVbView);
        m_commandList->DrawInstanced(m_gridVertexCount, 1, 0, 0);
    }

    m_commandList->SetPipelineState(m_meshPso.Get());
    m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    std::uint32_t slot = 1;
    for (const std::uint64_t id : m_drawOrder) {
        if (slot >= kMaxDrawSlotsPerFrame) {
            break;
        }
        const auto it = m_gpuSubTools.find(id);
        if (it == m_gpuSubTools.end() || it->second.indexCount == 0 || !it->second.vertexBuffer) {
            continue;
        }
        const GpuSubTool& gpu = it->second;
        const std::array<float, 4> tint = gpu.active
            ? std::array<float, 4>{1.0f, 1.0f, 1.0f, 1.0f}
            : std::array<float, 4>{0.62f, 0.62f, 0.62f, 1.0f};
        const auto cbAddr = writeSlot(slot++, gpu.modelMatrix, tint);
        m_commandList->SetGraphicsRootConstantBufferView(0, cbAddr);
        m_commandList->IASetVertexBuffers(0, 1, &gpu.vbView);
        m_commandList->IASetIndexBuffer(&gpu.ibView);
        m_commandList->DrawIndexedInstanced(gpu.indexCount, 1, 0, 0, 0);

        if (m_wireframeOverlay && m_wireframePso && slot < kMaxDrawSlotsPerFrame) {
            const auto wireCb = writeSlot(slot++, gpu.modelMatrix, {0.06f, 0.08f, 0.11f, 1.0f});
            m_commandList->SetPipelineState(m_wireframePso.Get());
            m_commandList->SetGraphicsRootConstantBufferView(0, wireCb);
            m_commandList->DrawIndexedInstanced(gpu.indexCount, 1, 0, 0, 0);
            m_commandList->SetPipelineState(m_meshPso.Get());
        }
    }

    if (drawOverlays && m_cursor.visible && m_overlayLinePso && m_cursorVertexBuffer &&
        slot < kMaxDrawSlotsPerFrame) {
        updateCursorGeometry();
        if (m_cursorVertexCount > 0) {
            const auto cbAddr = writeSlot(slot++, Mat4::identity(), {1.0f, 1.0f, 1.0f, 1.0f});
            m_commandList->SetGraphicsRootConstantBufferView(0, cbAddr);
            m_commandList->SetPipelineState(m_overlayLinePso.Get());
            m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
            m_commandList->IASetVertexBuffers(0, 1, &m_cursorVbView);
            m_commandList->DrawInstanced(m_cursorVertexCount, 1, 0, 0);
        }
    }
}

bool D3D12Renderer::render(const Camera& camera) {
    if (!m_initialized || !m_swapChain || !m_renderTargets[m_frameIndex]) {
        return false;
    }

    auto& allocator = m_commandAllocators[m_frameIndex];
    if (FAILED(allocator->Reset()) || FAILED(m_commandList->Reset(allocator.Get(), m_meshPso.Get()))) {
        return false;
    }

    D3D12_RESOURCE_BARRIER toRt{};
    toRt.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    toRt.Transition.pResource = m_renderTargets[m_frameIndex].Get();
    toRt.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    toRt.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    toRt.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    m_commandList->ResourceBarrier(1, &toRt);

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtvHandle.ptr += static_cast<SIZE_T>(m_frameIndex) * m_rtvDescriptorSize;
    D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = m_dsvHeap->GetCPUDescriptorHandleForHeapStart();

    recordSceneDraws(camera, m_width, m_height, rtvHandle, dsvHandle, m_frameIndex);

    D3D12_RESOURCE_BARRIER toPresent{};
    toPresent.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    toPresent.Transition.pResource = m_renderTargets[m_frameIndex].Get();
    toPresent.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    toPresent.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    toPresent.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    m_commandList->ResourceBarrier(1, &toPresent);

    if (FAILED(m_commandList->Close())) {
        return false;
    }

    ID3D12CommandList* lists[] = {m_commandList.Get()};
    m_commandQueue->ExecuteCommandLists(1, lists);

    if (FAILED(m_swapChain->Present(1, 0))) {
        return false;
    }

    waitForGpu();
    m_frameIndex = m_swapChain->GetCurrentBackBufferIndex();
    return true;
}

bool D3D12Renderer::renderToRgba8(const Camera& camera,
                                  std::uint32_t width,
                                  std::uint32_t height,
                                  std::vector<std::uint8_t>& outRgba,
                                  std::string& errorOut) {
    if (!m_initialized || !m_device) {
        errorOut = "DirectX 12 renderer is not initialized.";
        return false;
    }
    width = std::clamp(width, 64u, 4096u);
    height = std::clamp(height, 64u, 4096u);

    waitForGpu();

    const auto defHeap = defaultHeapProps();

    // Offscreen color target
    D3D12_RESOURCE_DESC rtDesc{};
    rtDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rtDesc.Width = width;
    rtDesc.Height = height;
    rtDesc.DepthOrArraySize = 1;
    rtDesc.MipLevels = 1;
    rtDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rtDesc.SampleDesc.Count = 1;
    rtDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    D3D12_CLEAR_VALUE rtClear{};
    rtClear.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rtClear.Color[0] = m_lighting.clearColor.x;
    rtClear.Color[1] = m_lighting.clearColor.y;
    rtClear.Color[2] = m_lighting.clearColor.z;
    rtClear.Color[3] = 1.0f;

    Microsoft::WRL::ComPtr<ID3D12Resource> offscreenRt;
    HRESULT hr = m_device->CreateCommittedResource(&defHeap,
                                                   D3D12_HEAP_FLAG_NONE,
                                                   &rtDesc,
                                                   D3D12_RESOURCE_STATE_RENDER_TARGET,
                                                   &rtClear,
                                                   IID_PPV_ARGS(&offscreenRt));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create offscreen render target", hr);
        return false;
    }

    // Offscreen depth target
    D3D12_RESOURCE_DESC dsDesc = rtDesc;
    dsDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE dsClear{};
    dsClear.Format = DXGI_FORMAT_D32_FLOAT;
    dsClear.DepthStencil.Depth = 1.0f;

    Microsoft::WRL::ComPtr<ID3D12Resource> offscreenDs;
    hr = m_device->CreateCommittedResource(&defHeap,
                                           D3D12_HEAP_FLAG_NONE,
                                           &dsDesc,
                                           D3D12_RESOURCE_STATE_DEPTH_WRITE,
                                           &dsClear,
                                           IID_PPV_ARGS(&offscreenDs));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create offscreen depth buffer", hr);
        return false;
    }

    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc{};
    rtvHeapDesc.NumDescriptors = 1;
    rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> tmpRtvHeap;
    hr = m_device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&tmpRtvHeap));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create offscreen RTV heap", hr);
        return false;
    }
    m_device->CreateRenderTargetView(offscreenRt.Get(), nullptr, tmpRtvHeap->GetCPUDescriptorHandleForHeapStart());

    D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc{};
    dsvHeapDesc.NumDescriptors = 1;
    dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> tmpDsvHeap;
    hr = m_device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&tmpDsvHeap));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create offscreen DSV heap", hr);
        return false;
    }
    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    m_device->CreateDepthStencilView(offscreenDs.Get(), &dsvDesc, tmpDsvHeap->GetCPUDescriptorHandleForHeapStart());

    // Readback buffer with 256-byte row-pitch alignment.
    const std::uint32_t rowBytes = width * 4u;
    const std::uint32_t alignedRowPitch =
        (rowBytes + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
    const std::uint64_t readbackSize = static_cast<std::uint64_t>(alignedRowPitch) * height;

    D3D12_HEAP_PROPERTIES readbackHeap{};
    readbackHeap.Type = D3D12_HEAP_TYPE_READBACK;
    const auto rbDesc = bufferDesc(readbackSize);
    Microsoft::WRL::ComPtr<ID3D12Resource> readbackBuf;
    hr = m_device->CreateCommittedResource(&readbackHeap,
                                           D3D12_HEAP_FLAG_NONE,
                                           &rbDesc,
                                           D3D12_RESOURCE_STATE_COPY_DEST,
                                           nullptr,
                                           IID_PPV_ARGS(&readbackBuf));
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to create readback buffer for still render", hr);
        return false;
    }

    Camera renderCam = camera;
    renderCam.setViewportSize(width, height);

    auto& allocator = m_commandAllocators[m_frameIndex];
    if (FAILED(allocator->Reset()) || FAILED(m_commandList->Reset(allocator.Get(), m_meshPso.Get()))) {
        errorOut = "Failed to reset D3D12 command list for still render.";
        return false;
    }

    recordSceneDraws(renderCam,
                     width,
                     height,
                     tmpRtvHeap->GetCPUDescriptorHandleForHeapStart(),
                     tmpDsvHeap->GetCPUDescriptorHandleForHeapStart(),
                     m_frameIndex,
                     false);

    D3D12_RESOURCE_BARRIER toCopy{};
    toCopy.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    toCopy.Transition.pResource = offscreenRt.Get();
    toCopy.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    toCopy.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
    toCopy.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    m_commandList->ResourceBarrier(1, &toCopy);

    D3D12_TEXTURE_COPY_LOCATION srcLoc{};
    srcLoc.pResource = offscreenRt.Get();
    srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    srcLoc.SubresourceIndex = 0;

    D3D12_TEXTURE_COPY_LOCATION dstLoc{};
    dstLoc.pResource = readbackBuf.Get();
    dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dstLoc.PlacedFootprint.Offset = 0;
    dstLoc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    dstLoc.PlacedFootprint.Footprint.Width = width;
    dstLoc.PlacedFootprint.Footprint.Height = height;
    dstLoc.PlacedFootprint.Footprint.Depth = 1;
    dstLoc.PlacedFootprint.Footprint.RowPitch = alignedRowPitch;

    m_commandList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

    if (FAILED(m_commandList->Close())) {
        errorOut = "Failed to close D3D12 command list for still render.";
        return false;
    }

    ID3D12CommandList* lists[] = {m_commandList.Get()};
    m_commandQueue->ExecuteCommandLists(1, lists);
    waitForGpu();

    void* mapped = nullptr;
    D3D12_RANGE readRange{0, static_cast<SIZE_T>(readbackSize)};
    hr = readbackBuf->Map(0, &readRange, &mapped);
    if (FAILED(hr)) {
        errorOut = formatHr("Failed to map readback buffer", hr);
        return false;
    }

    outRgba.resize(static_cast<std::size_t>(rowBytes) * height);
    const auto* srcBytes = static_cast<const std::uint8_t*>(mapped);
    for (std::uint32_t y = 0; y < height; ++y) {
        std::memcpy(outRgba.data() + static_cast<std::size_t>(y) * rowBytes,
                    srcBytes + static_cast<std::size_t>(y) * alignedRowPitch,
                    rowBytes);
    }

    D3D12_RANGE writeRange{0, 0};
    readbackBuf->Unmap(0, &writeRange);
    return true;
}

void D3D12Renderer::waitForGpu() {
    if (!m_commandQueue || !m_fence || !m_fenceEvent) {
        return;
    }
    const std::uint64_t signalValue = m_fenceValue++;
    if (SUCCEEDED(m_commandQueue->Signal(m_fence.Get(), signalValue))) {
        if (m_fence->GetCompletedValue() < signalValue) {
            m_fence->SetEventOnCompletion(signalValue, m_fenceEvent);
            WaitForSingleObject(m_fenceEvent, INFINITE);
        }
    }
}

void D3D12Renderer::releaseRenderTargets() {
    for (auto& rt : m_renderTargets) {
        rt.Reset();
    }
    m_depthBuffer.Reset();
}

void D3D12Renderer::shutdown() {
    if (m_initialized) {
        waitForGpu();
    }

    for (auto& [id, gpu] : m_gpuSubTools) {
        releaseGpuSubTool(gpu);
    }
    m_gpuSubTools.clear();
    m_drawOrder.clear();

    if (m_cursorVertexBuffer && m_cursorVertexMapped) {
        m_cursorVertexBuffer->Unmap(0, nullptr);
        m_cursorVertexMapped = nullptr;
    }
    m_cursorVertexBuffer.Reset();
    m_cursorVertexCount = 0;

    m_gridVertexBuffer.Reset();
    m_gridVertexCount = 0;

    if (m_constantBuffer && m_constantBufferMapped) {
        m_constantBuffer->Unmap(0, nullptr);
        m_constantBufferMapped = nullptr;
    }
    m_constantBuffer.Reset();

    m_overlayLinePso.Reset();
    m_linePso.Reset();
    m_wireframePso.Reset();
    m_meshPso.Reset();
    m_rootSignature.Reset();

    releaseRenderTargets();
    m_dsvHeap.Reset();
    m_rtvHeap.Reset();
    m_swapChain.Reset();

    m_commandList.Reset();
    for (auto& alloc : m_commandAllocators) {
        alloc.Reset();
    }
    m_fence.Reset();
    if (m_fenceEvent) {
        CloseHandle(m_fenceEvent);
        m_fenceEvent = nullptr;
    }
    m_commandQueue.Reset();
    m_device.Reset();
    m_factory.Reset();
    m_initialized = false;
}

}  // namespace sculptforge
