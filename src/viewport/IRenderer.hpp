#pragma once

#include "core/Mesh.hpp"
#include "viewport/Camera.hpp"

#include <cstdint>
#include <string>

namespace sculptforge {

class IRenderer {
public:
    virtual ~IRenderer() = default;

    virtual bool initialize(void* nativeWindowHandle,
                            std::uint32_t width,
                            std::uint32_t height,
                            std::string& errorOut) = 0;
    virtual void resize(std::uint32_t width, std::uint32_t height) = 0;
    virtual bool uploadMesh(const Mesh& mesh) = 0;
    virtual bool updateVertices(const Mesh& mesh) = 0;
    virtual bool render(const Camera& camera) = 0;
    virtual void shutdown() = 0;
};

}  // namespace sculptforge
