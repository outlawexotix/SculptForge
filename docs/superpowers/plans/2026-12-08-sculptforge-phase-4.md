# SculptForge Phase 4 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Add advanced creation systems to SculptForge: procedural primitives, curve-tube and insert-mesh (IMM) workflows, fiber/hair generation, pose/transpose deformation, keyframe timeline animation, studio render presets, and a documented extensible command/script interface.

**Architecture:** Implement primitives, Catmull-Rom curve-tube sweeping, IMM stamping, seeded fiber generation, transpose posing, keyframe timeline evaluation, render presets, and the command/script engine as pure C++20 modules inside `SculptForgeCore` (zero Qt/D3D12 dependencies). Expose them cleanly in the anti-slop Qt 6 shell via a **Create** Inspector tab, collapsible **Timeline** bar, and `Ctrl+K` **Command Console**.

**Tech Stack:** C++20, Qt 6 Widgets 6.12.1 LTS (`msvc2022_64`), DirectX 12 / DXGI + DXC SM 6.0 (Windows SDK 10.0.26100.0), CMake + CTest, Visual Studio 18 / MSVC `v143`.

**Spec:** [../../design.md](../../design.md), Phase 4 — advanced creation systems.

## Tasks

### Task 1: Procedural Primitives, Curve-Tube & Insert-Mesh (IMM)
- Create: `src/core/Primitives.hpp`, `src/core/Primitives.cpp`, `tests/primitives_curve_tests.cpp`
- [x] Implement `makeBox`, `makeCylinder`, `makeTorus`, `makeCone`, `makeCapsule`, parallel-transport `makeCurveTube`, and `insertMeshStamp` (with Mirror-X support).
- [x] Add `primitives_curve_tests` via CTest; verify green.

### Task 2: Fiber / Hair Strand Generator
- Create: `src/core/FiberGen.hpp`, `src/core/FiberGen.cpp`, `tests/fiber_tests.cpp`
- [x] Implement deterministic seeded `generateFibers(const Mesh&, const FiberSettings&)` spawning tapered strands with gravity, jitter, and mask-respecting density.
- [x] Add `fiber_tests` via CTest; verify green.

### Task 3: Pose / Transpose Deformation & Keyframe Timeline
- Create: `src/core/PoseRig.hpp`, `src/core/PoseRig.cpp`, `tests/pose_timeline_tests.cpp`
- [x] Implement mask-respecting `poseRotateUnmasked` (undoable) and `Timeline` keyframe storage + smooth interpolation.
- [x] Add `pose_timeline_tests` via CTest; verify green.

### Task 4: Render Presets & Documented Command / Script Interface
- Create: `src/core/CommandRegistry.hpp`, `src/core/CommandRegistry.cpp`, `tests/command_script_tests.cpp`
- [x] Implement `RenderPreset` studio presets and `CommandEngine` supporting documented text commands and multi-line scripts over `Document` without exposing unstable internal pointers.
- [x] Add `command_script_tests` via CTest; verify green.

### Task 5: Phase 4 Studio UI (Create Tab, Timeline Dock & Command Console)
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- [x] Add **Create** tab in the Inspector (Primitives, Curve Tube, Fiber Generator, Pose Rotate, Render Presets), collapsible **Timeline** dock (Play/Pause/Scrub/Keyframe), and `Ctrl+K` **Command Console** dialog.

### Task 6: Portable Release & Full Phase 4 Verification
- Modify: `README.md`, `docs/superpowers/plans/2026-12-08-sculptforge-phase-4.md`
- [x] Build Debug & Release with `/W4` zero warnings; run all 17 CTest suites.
- [x] Rebuild `package_windows` and verify clean-`PATH` launch/shutdown of `out/package/SculptForge/SculptForge.exe`.
