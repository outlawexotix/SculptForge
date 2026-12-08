# SculptForge Phase 2 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Expand SculptForge from the Phase 1 sculpting foundation into a core digital sculpting workflow: multiple subtools with transforms, vertex masking and polypaint, expanded brush families with alpha projection, subdivision levels, non-destructive sculpt layers, PLY exchange, deterministic `.sforge` v1 → v2 migration, and crash-safe document recovery.

**Architecture:** Extend `SculptForgeCore` (pure C++20, zero Qt/D3D12 dependencies) with `SubTool`, `Transform`, per-vertex masks/colors, multi-resolution subdivision, and `SculptLayer` evaluation. Keep `IRenderer` / `D3D12Renderer` decoupled from UI, extend the anti-slop dark studio Qt 6 shell with a compact right-side Inspector dock (SubTools, Geometry, Layers), and evolve `SculptForgeIO` with PLY support and chunk-framed `.sforge` v2 while preserving lossless v1 loading.

**Tech Stack:** C++20, Qt 6 Widgets 6.12.1 LTS (`msvc2022_64`), DirectX 12 / DXGI + DXC SM 6.0 (Windows SDK 10.0.26100.0), CMake + CTest, Visual Studio 18 / MSVC `v143`.

**Spec:** [../../design.md](../../design.md), Phase 2 — core sculpt workflow.

## Global Constraints

- Preserve all Phase 1 capabilities, shortcuts, zero-warning `/W4` builds, and CTest coverage.
- Every Phase 1 `.sforge` v1 file must load deterministically into the Phase 2 multi-subtool document model without data loss.
- Keep `SculptForgeCore` and `SculptForgeIO` free of Qt GUI and D3D12 dependencies so every new core/IO subsystem is verified via CTest.
- Follow `anti-slop-design` discipline across all new docks/controls: monochrome dark studio surfaces, 1px hairline borders, restrained cobalt accent, tabular monospace readouts, zero emojis as icons, and crisp hover/active/checked/disabled states.

## Review Focus

- Masking (`mask == 1.0`) must fully protect vertices from every sculpt and paint brush, including mirrored strokes across `x = 0`.
- Subdivision must preserve watertight topology and X-axis symmetry; stepping down and back up must not introduce `NaN` or lose detail.
- Sculpt layers must evaluate deterministically regardless of toggle order, and baking must collapse visible layers into base geometry with a single undoable action.
- `.sforge` v1 files must migrate cleanly to v2; truncated, corrupted, or future-version (`> 2`) files must leave the active document untouched.
- Crash recovery snapshots must write atomically, clear on normal shutdown, and never overwrite a user's saved project file automatically.

---

### Task 1: Multi-SubTool Document Model & Transform Foundation

**Files:**
- Create: `src/core/Transform.hpp`
- Create: `src/core/SubTool.hpp`
- Create: `src/core/SubTool.cpp`
- Create: `tests/subtool_tests.cpp`
- Modify: `src/core/Document.hpp`, `src/core/Document.cpp`
- Modify: `src/core/UndoHistory.hpp`, `src/core/UndoHistory.cpp`
- Modify: `src/viewport/IRenderer.hpp`, `src/viewport/D3D12Renderer.hpp`, `src/viewport/D3D12Renderer.cpp`
- Modify: `src/viewport/ViewportWindow.hpp`, `src/viewport/ViewportWindow.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `Transform` stores `Vec3 position`, `Vec3 rotationDegrees`, `Vec3 scale{1,1,1}` and produces row-major 4×4 model and inverse-model matrices.
- `SubTool` owns `std::uint64_t id`, `std::string name`, `bool visible`, `Transform transform`, and `Mesh mesh` (plus Phase 2 fields added in Tasks 2, 4, 5).
- `Document` owns `std::vector<SubTool>`, `std::size_t activeIndex`, and subtool CRUD (`addSubTool`, `duplicateActiveSubTool`, `removeActiveSubTool`, `setActiveSubTool`, `setSubToolVisible`, `setSubToolTransform`).
- `UndoHistory` stores typed reversible operations (`VertexEdit`, `TransformEdit`, `SubToolListEdit`, etc.) with saved-revision dirty tracking.
- `IRenderer` renders a scene list of visible subtools (active subtool full contrast, inactive visible subtools subtly dimmed).

- [x] Implement `Transform`, `SubTool`, multi-subtool `Document`, and generalized `UndoHistory` in `SculptForgeCore`.
- [x] Update `IRenderer`, `D3D12Renderer`, and `ViewportWindow` to render all visible subtools with per-subtool transforms and pick/sculpt against the active subtool in its local space.
- [x] Add a right-side dockable **SubTools & Transform** panel (list with visibility toggles, Add Sphere, Duplicate, Delete, and numeric Position/Rotation/Scale spinboxes).
- [x] Add `subtool_tests` via CTest covering transform math, subtool CRUD, and undo/redo; run `ctest`.

---

### Task 2: Vertex Masking, Vertex Color (Polypaint) & Shader Upgrades

**Files:**
- Create: `tests/mask_paint_tests.cpp`
- Modify: `src/core/Mesh.hpp`, `src/core/Mesh.cpp`
- Modify: `src/core/Brush.hpp`, `src/core/Brush.cpp`
- Modify: `src/core/UndoHistory.hpp`, `src/core/UndoHistory.cpp`
- Modify: `src/viewport/shaders/mesh.hlsl`
- Modify: `src/viewport/D3D12Renderer.hpp`, `src/viewport/D3D12Renderer.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `Mesh` adds `std::vector<float> masks` (`[0, 1]`, default `0`) and `std::vector<Vec3> colors` (RGB `[0, 1]`, default warm clay `{0.72f, 0.69f, 0.65f}`), kept synchronized with `vertices.size()`.
- `BrushKind` adds `Mask` and `Paint`; `BrushSettings` adds `Vec3 paintColor` and `bool invertStroke` (for unmasking / carving).
- Mask operations on `SubTool`/`Document`: `clearMask()`, `invertMask()`, `blurMask()` (all undoable).
- `MeshVertex` uploads `POSITION`, `NORMAL`, `COLOR`, `MASK`; `mesh.hlsl` shades per-vertex color and darkens masked vertices cleanly.

- [x] Extend `Mesh`, `UndoHistory`, and `StrokeSession` with per-vertex masks, vertex color painting, and `(1 - mask)` protection on all sculpt/paint strokes.
- [x] Update `mesh.hlsl` and `D3D12Renderer` to render per-vertex color and mask overlay.
- [x] Add `Mask` and `Paint` tools, color swatch picker, and Mask actions (`Clear`, `Invert`, `Blur`) to the Brush dock and Edit menu; support `Ctrl`-drag quick masking.
- [x] Add `mask_paint_tests` via CTest verifying mask protection, mirror-X masking/polypaint, blur/invert/clear, and undo/redo; run `ctest`.

---

### Task 3: Expanded Brush Families & Alpha Behavior

**Files:**
- Create: `src/core/Alpha.hpp`, `src/core/Alpha.cpp`
- Create: `tests/brush_v2_tests.cpp`
- Modify: `src/core/Brush.hpp`, `src/core/Brush.cpp`
- Modify: `src/viewport/ViewportWindow.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `BrushKind` adds `ClayBuildup`, `Crease`, `Pinch`, `Flatten`, and `Move`.
- `AlphaKind` enumerates `SmoothRadial`, `SharpRadial`, `Square`, `Noise`, and `CustomImage`; `AlphaMap` stores normalized grayscale `[0, 1]` samples and samples via local surface-tangent UV projection.
- `StrokeSession` supports `Alt`-invert sculpting and `Move` grab-anchor deformation (captures initial falloff weights at stroke start and drags smoothly with cursor motion).

- [x] Implement `ClayBuildup`, `Crease`, `Pinch`, `Flatten`, and `Move` brush math with mask protection, finite guards, and Mirror-X seam handling.
- [x] Implement `AlphaMap` procedural presets + custom grayscale image import (`QImage` -> `AlphaMap` adapter in app layer) and tangent-plane projection in `StrokeSession`.
- [x] Update the Brush dock with a clean 2-column tool grid and Alpha selector.
- [x] Add `brush_v2_tests` via CTest covering all new brush families, invert mode, alpha modulation, Move stability, and Mirror-X symmetry; run `ctest`.

---

### Task 4: Subdivision Levels (Multi-Resolution Mesh)

**Files:**
- Create: `src/core/Subdivision.hpp`, `src/core/Subdivision.cpp`
- Create: `tests/subdivision_tests.cpp`
- Modify: `src/core/SubTool.hpp`, `src/core/SubTool.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `subdivideMesh(const Mesh&)` performs watertight Loop triangle subdivision preserving X-symmetry, masks, and vertex colors, returning parent-child mapping metadata.
- `SubTool` maintains `levels` (`0..N`) and `activeLevel`, exposing `subdivide()`, `setActiveLevel(std::size_t)` with coarse-to-fine displacement propagation when stepping up and position projection when stepping down.

- [x] Implement `subdivideMesh` and multi-resolution level stack in `SculptForgeCore`.
- [x] Add **Geometry** section in the right dock (`Subdivide`, `Lower Res`, `Higher Res`, tabular level & vertex/triangle readout).
- [x] Add `subdivision_tests` via CTest verifying watertightness, X-symmetry, mask/color interpolation, and coarse-to-fine detail propagation; run `ctest`.

---

### Task 5: Non-Destructive Sculpt Layers

**Files:**
- Create: `src/core/SculptLayer.hpp`, `src/core/SculptLayer.cpp`
- Create: `tests/layer_tests.cpp`
- Modify: `src/core/SubTool.hpp`, `src/core/SubTool.cpp`
- Modify: `src/core/Brush.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `SculptLayer` stores `std::uint64_t id`, `std::string name`, `bool visible`, `float intensity` (`[-1.0, 2.0]`), and sparse vertex position & color offsets.
- `SubTool` evaluates `baseVertices + sum(layer.visible ? layer.intensity * layer.offsets : 0)` deterministically; when a layer is active, `StrokeSession` writes deltas into that layer and re-evaluates the rendered mesh.
- Supports `addLayer`, `deleteLayer`, `setLayerVisible`, `setLayerIntensity`, and `bakeAllLayers` (undoable).

- [x] Implement `SculptLayer` storage, deterministic evaluation, and baking in `SculptForgeCore`.
- [x] Wire `StrokeSession` and `UndoHistory` to record into the active layer when one is selected.
- [x] Add **Layers** section in the right dock (list, visibility toggle, intensity slider, Add/Delete/Bake buttons).
- [x] Add `layer_tests` via CTest covering evaluation order independence, intensity scaling, visibility toggling, baking, and undo/redo; run `ctest`.

---

### Task 6: PLY Exchange, `.sforge` v2 Migration & Crash-Safe Recovery

**Files:**
- Create: `src/io/PlyIO.hpp`, `src/io/PlyIO.cpp`
- Create: `src/app/AutosaveManager.hpp`, `src/app/AutosaveManager.cpp`
- Create: `tests/io_v2_tests.cpp`
- Modify: `src/io/ObjIO.cpp`
- Modify: `src/io/SforgeProjectIO.hpp`, `src/io/SforgeProjectIO.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `readPly(std::istream&)` and `writeBinaryPly(std::ostream&, const Mesh&)` support ASCII and binary little-endian PLY with vertex positions and optional RGB vertex colors, bounded counts, and `NaN`/`Inf` rejection.
- `readObj` / `writeObj` optionally read/write `v x y z r g b` vertex colors.
- `SforgeProjectIO` writes **schema version 2** (`SUBT`, `XFRM`, `MESH`, `MASK`, `COLR`, `LAYR` chunks + CRC32) and deterministically migrates **schema version 1** files into a single-subtool v2 `Document`.
- `AutosaveManager` writes atomic recovery snapshots via `QSaveFile` under `QStandardPaths::AppLocalDataLocation/recovery/` on a timer when dirty, deletes the snapshot on clean exit, and offers recovery on next launch if a snapshot remains.

- [x] Implement `PlyIO` and OBJ vertex-color support in `SculptForgeIO`.
- [x] Upgrade `SforgeProjectIO` to v2 with deterministic v1 → v2 migration and strict bounds/CRC32/finite validation.
- [x] Implement `AutosaveManager` and wire startup recovery prompt + PLY import/export menu items in `MainWindow`.
- [x] Add `io_v2_tests` via CTest covering PLY ASCII/binary + color, OBJ color, `.sforge` v1 → v2 migration, `.sforge` v2 full round-trip, and negative/corruption cases; run `ctest`.

---

### Task 7: Portable Release & Full Phase 2 Verification

**Files:**
- Modify: `README.md`
- Modify: `docs/superpowers/plans/2026-12-08-sculptforge-phase-2.md`

- [x] Build Debug and Release with `/W4` zero warnings; run all CTest suites (`core_tests`, `brush_tests`, `io_tests`, `subtool_tests`, `mask_paint_tests`, `brush_v2_tests`, `subdivision_tests`, `layer_tests`, `io_v2_tests`).
- [x] Rebuild `package_windows` and verify clean-`PATH` launch/shutdown of `out/package/SculptForge/SculptForge.exe`.
- [x] Update `README.md` with Phase 2 workflows and shortcuts.
