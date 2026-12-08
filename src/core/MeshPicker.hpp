#pragma once

#include "core/Mesh.hpp"
#include "core/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace sculptforge {

struct PickHit {
    Vec3 position{};
    Vec3 normal{};
    float distance = 0.0f;
    std::uint32_t triangleIndex = 0;
};

class MeshPicker {
public:
    static constexpr std::size_t kRecommendedMaxTriangles = 250000;

    void build(const Mesh& mesh);
    void refit(const Mesh& mesh);
    void clear() noexcept;

    [[nodiscard]] bool empty() const noexcept { return m_nodes.empty(); }
    [[nodiscard]] std::optional<PickHit> pick(const Mesh& mesh,
                                              const Vec3& rayOrigin,
                                              const Vec3& rayDir) const;

private:
    struct BvhNode {
        Aabb bounds;
        std::uint32_t leftFirst = 0;
        std::uint32_t rightChild = 0;
        std::uint32_t triCount = 0;
    };

    std::uint32_t buildNode(const Mesh& mesh, std::uint32_t start, std::uint32_t count);
    void refitNode(const Mesh& mesh, std::uint32_t nodeIndex);

    std::vector<std::uint32_t> m_triOrder;
    std::vector<BvhNode> m_nodes;
};

}  // namespace sculptforge
