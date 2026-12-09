#pragma once

#include "core/Mesh.hpp"
#include "core/SceneSettings.hpp"
#include "core/Transform.hpp"
#include "viewport/Camera.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace sculptforge {

struct RenderSubTool {
    std::uint64_t id = 0;
    const Mesh* mesh = nullptr;
    Mat4 modelMatrix = Mat4::identity();
    std::uint64_t topologyRevision = 0;
    std::uint64_t geometryRevision = 0;
    bool active = false;
};

struct BrushCursorOverlay {
    bool visible = false;
    Vec3 position{};
    Vec3 normal{0.0f, 1.0f, 0.0f};
    float radius = 0.25f;
    bool mirrorVisible = false;
    Vec3 mirrorPosition{};
    Vec3 mirrorNormal{0.0f, 1.0f, 0.0f};
};

class IRenderer {
public:
    virtual ~IRenderer() = default;

    virtual bool initialize(void* nativeWindowHandle,
                            std::uint32_t width,
                            std::uint32_t height,
                            std::string& errorOut) = 0;
    virtual void resize(std::uint32_t width, std::uint32_t height) = 0;
    virtual void setSceneLook(const MaterialSettings& material, const LightingSettings& lighting) = 0;
    virtual void setBrushCursor(const BrushCursorOverlay& cursor) = 0;
    virtual void setWireframeOverlay(bool enabled) = 0;
    virtual bool syncScene(std::span<const RenderSubTool> subTools) = 0;
    virtual bool render(const Camera& camera) = 0;
    virtual bool renderToRgba8(const Camera& camera,
                               std::uint32_t width,
                               std::uint32_t height,
                               std::vector<std::uint8_t>& outRgba,
                               std::string& errorOut) = 0;
    virtual void shutdown() = 0;
};

}  // namespace sculptforge
