#pragma once

#include "core/Mesh.hpp"
#include "core/Vec3.hpp"

#include <cstdint>
#include <span>

namespace sculptforge {

Mesh makeBox(float width = 1.5f, float height = 1.5f, float depth = 1.5f, std::uint32_t segments = 6);
Mesh makeCylinder(float radius = 0.75f, float height = 1.8f, std::uint32_t radialSegments = 24, std::uint32_t heightSegments = 8);
Mesh makeTorus(float majorRadius = 1.0f, float minorRadius = 0.32f, std::uint32_t majorSegments = 32, std::uint32_t minorSegments = 16);
Mesh makeCone(float radius = 0.85f, float height = 1.8f, std::uint32_t radialSegments = 24, std::uint32_t heightSegments = 8);
Mesh makeCapsule(float radius = 0.55f, float cylinderHeight = 1.1f, std::uint32_t radialSegments = 24, std::uint32_t ringSegments = 8);

// Sweeps a twist-free Catmull-Rom spline tube with parallel-transport frames and end caps.
Mesh makeCurveTube(std::span<const Vec3> controlPoints,
                   float startRadius = 0.22f,
                   float endRadius = 0.08f,
                   std::uint32_t radialSegments = 16,
                   std::uint32_t stepsPerSegment = 8);

// Inserts a stamp mesh aligned to (position, normal) into target (with optional Mirror-X).
void insertMeshStamp(Mesh& target,
                     const Mesh& stamp,
                     const Vec3& position,
                     const Vec3& normal,
                     float scale = 0.25f,
                     bool mirrorX = false);

// Repeats an insert mesh along a polyline with its local up axis following the path.
Mesh makeStampPattern(std::span<const Vec3> controlPoints,
                      const Mesh& stamp,
                      std::uint32_t count,
                      float scale = 0.25f);

}  // namespace sculptforge
