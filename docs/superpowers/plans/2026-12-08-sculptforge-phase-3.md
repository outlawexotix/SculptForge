# SculptForge Phase 3 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Add production topology, shading, and exchange workflows to SculptForge: volumetric voxel remeshing and decimation/retopology controls, automatic UV unwrapping and polypaint-to-texture baking, material and lighting editing, camera views and bookmarks, offscreen still-image rendering (PNG/JPG up to 4K), and dependency-free OpenUSD (`.usda`) and FBX ASCII (`.fbx`) exchange adapters.

**Architecture:** Keep remeshing, decimation, UV unwrapping, texture baking, and scene material/lighting/camera models inside pure C++20 `SculptForgeCore` (zero Qt/D3D12 dependencies), and implement `.usda` / `.fbx` adapters inside `SculptForgeIO`. Extend `IRenderer` / `D3D12Renderer` with PBR-inspired material/lighting parameters and an offscreen readback render path for still-image export.

**Tech Stack:** C++20, Qt 6 Widgets 6.12.1 LTS (`msvc2022_64`), DirectX 12 / DXGI + DXC SM 6.0 (Windows SDK 10.0.26100.0), CMake + CTest, Visual Studio 18 / MSVC `v143`.

**Spec:** [../../design.md](../../design.md), Phase 3 — topology and production.

## Global Constraints

- Maintain zero-warning `/W4` Debug and Release builds and keep all Phase 1 & Phase 2 CTest suites passing.
- Use clean, original, license-clean C++ implementations for USD (`.usda`) and FBX ASCII (`.fbx`); do not depend on proprietary closed-source SDKs.
- Keep `SculptForgeCore` and `SculptForgeIO` free of Qt GUI and D3D12 dependencies so every new algorithm and format adapter is verified via CTest.
- Follow `anti-slop-design` discipline across all new Inspector tabs, dialogs, and controls.

## Review Focus

- Voxel remeshing must produce watertight, finite-coordinate meshes and transfer vertex colors/masks without crashing on open or non-manifold input meshes.
- Decimation must never produce degenerate indices, out-of-range references, or empty meshes.
- UV unwrapping must keep all UVs finite inside `[0, 1] x [0, 1]`, and texture baking must apply edge dilation to prevent dark UV seams.
- Offscreen still-image rendering must wait cleanly on GPU readback, handle row-pitch alignment (`D3D12_TEXTURE_DATA_PITCH_ALIGNMENT`), and release temporary GPU resources without leaking.
- `.usda` and `.fbx` readers must reject malformed, truncated, or `NaN`/`Inf` inputs without replacing the active document.

---

### Task 1: Volumetric Voxel Remeshing & Decimation Controls

**Files:**
- Create: `src/core/Remesh.hpp`, `src/core/Remesh.cpp`
- Create: `tests/remesh_tests.cpp`
- Modify: `src/core/Document.hpp`, `src/core/Document.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `voxelRemesh(const Mesh& input, std::uint32_t resolution)` evaluates a signed distance field on an isotropic 3D grid, extracts a clean surface via Surface Nets, transfers vertex colors/masks from the input mesh, and rebuilds derived topology/normals.
- `decimateMesh(const Mesh& input, float targetRatio)` performs iterative shortest/lowest-error edge collapse with bounded triangle target while preserving valid topology.
- `Document::remeshActiveSubTool(std::uint32_t resolution, bool recordUndo)` and `Document::decimateActiveSubTool(float targetRatio, bool recordUndo)` (both undoable via `SubToolSnapshotAction`).

- [x] Implement `voxelRemesh` (Surface Nets over BVH-accelerated SDF) and `decimateMesh` in `SculptForgeCore`.
- [x] Wire `Remesh` (resolution selector `32`–`96`) and `Decimate` (target `%`) into the Geometry section of the right-side Inspector dock.
- [x] Add `remesh_tests` via CTest covering watertight voxel remesh, attribute transfer, decimation reduction, and undo/redo; run `ctest`.

---

### Task 2: UV Unwrapping, Texture Baking & OBJ UV Exchange

**Files:**
- Create: `src/core/UvUnwrap.hpp`, `src/core/UvUnwrap.cpp`
- Create: `tests/uv_bake_tests.cpp`
- Modify: `src/core/Mesh.hpp`, `src/core/Mesh.cpp`
- Modify: `src/io/ObjIO.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `Vec2 { float u, v; }` and `std::vector<Vec2> Mesh::uvs`.
- `unwrapMeshBoxAtlas(Mesh&)` splits seam vertices as needed and packs 6-direction triplanar UV islands into `[0, 1] x [0, 1]` with gutter margin.
- `TextureImage { uint32_t width, height; std::vector<uint8_t> rgba; }` and `bakeVertexColorToTexture(const Mesh&, uint32_t width, uint32_t height)` rasterizes UV triangles with barycentric color interpolation and pixel dilation padding.
- `ObjIO` reads and writes `vt u v` and `f v/vt` when UVs exist.

- [x] Implement `unwrapMeshBoxAtlas` and `bakeVertexColorToTexture` in `SculptForgeCore` and update `ObjIO` for `vt` round-trip.
- [x] Add `Unwrap UVs` and `Bake Polypaint to PNG...` actions in the Geometry / File menus.
- [x] Add `uv_bake_tests` via CTest verifying `[0, 1]` UV bounds, baked texture pixel coverage/colors, and OBJ `vt` round-trip; run `ctest`.

---

### Task 3: Material Editing, Lighting Controls & Camera Presets

**Files:**
- Create: `src/core/SceneSettings.hpp`
- Create: `tests/scene_settings_tests.cpp`
- Modify: `src/core/Document.hpp`, `src/core/Document.cpp`
- Modify: `src/viewport/Camera.hpp`, `src/viewport/Camera.cpp`
- Modify: `src/viewport/shaders/mesh.hlsl`
- Modify: `src/viewport/IRenderer.hpp`, `src/viewport/D3D12Renderer.hpp`, `src/viewport/D3D12Renderer.cpp`
- Modify: `src/viewport/ViewportWindow.hpp`, `src/viewport/ViewportWindow.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `MaterialPreset` (`SculptorClay`, `MatteWax`, `BrushedMetal`, `CeramicGloss`, `Chalk`) and `MaterialSettings` (`roughness`, `metallic`, `specularStrength`, `rimStrength`, `wrapDiffuse`).
- `LightingSettings` (`keyAzimuthDeg`, `keyElevationDeg`, `keyIntensity`, `fillIntensity`, `rimIntensity`, `ambientIntensity`, `clearColor`).
- `CameraBookmark` (`name`, `target`, `yaw`, `pitch`, `distance`) + standard view snaps (`Front`, `Back`, `Left`, `Right`, `Top`, `3/4`).
- `IRenderer::setSceneLook(const MaterialSettings&, const LightingSettings&)`.

- [x] Implement `SceneSettings.hpp`, camera snap views/bookmarks, and PBR-inspired shading in `mesh.hlsl` and `D3D12Renderer`.
- [x] Add a clean **Look & Light** section (tabbed inside the right Inspector dock: `Scene` | `Look`) with Material presets, Roughness/Metallic sliders, Key Light azimuth/elevation/intensity sliders, and Camera snap/bookmark controls.
- [x] Add `scene_settings_tests` via CTest; run `ctest`.

---

### Task 4: Still-Image Viewport Rendering (Offscreen PNG/JPG Export)

**Files:**
- Modify: `src/viewport/IRenderer.hpp`, `src/viewport/D3D12Renderer.hpp`, `src/viewport/D3D12Renderer.cpp`
- Modify: `src/viewport/ViewportWindow.hpp`, `src/viewport/ViewportWindow.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`

**Interfaces:**
- `IRenderer::renderToRgba8(const Camera&, std::uint32_t width, std::uint32_t height, std::vector<std::uint8_t>& outRgba, std::string& errorOut)` renders the scene offscreen at the requested resolution and copies pixels back via a `D3D12_HEAP_TYPE_READBACK` buffer respecting `D3D12_TEXTURE_DATA_PITCH_ALIGNMENT`.

- [x] Implement offscreen `renderToRgba8` in `D3D12Renderer` and expose `renderStillImage(...)` on `ViewportWindow`.
- [x] Add `Render -> Render Still Image...` (`Ctrl+R`) with resolution presets (`1280x720`, `1920x1080`, `2560x1440`, `3840x2160`) saving to PNG/JPEG via `QImage`.

---

### Task 5: OpenUSD (`.usda`) & FBX ASCII (`.fbx`) Exchange Adapters

**Files:**
- Create: `src/io/UsdIO.hpp`, `src/io/UsdIO.cpp`
- Create: `src/io/FbxAsciiIO.hpp`, `src/io/FbxAsciiIO.cpp`
- Create: `tests/exchange_v3_tests.cpp`
- Modify: `src/app/MainWindow.hpp`, `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `writeUsda(std::ostream&, const Document&)` / `readUsda(std::istream&)` export/import multi-subtool OpenUSD ASCII scenes (`Xform` + `Mesh`, transforms, `points`, `faceVertexCounts`, `faceVertexIndices`, `primvars:displayColor`, `primvars:st`).
- `writeFbxAscii(std::ostream&, const Document&)` / `readFbxAscii(std::istream&)` export/import dependency-free FBX 7.4 ASCII meshes (vertices, polygon indices, UVs).

- [x] Implement `UsdIO` and `FbxAsciiIO` in `SculptForgeIO` with strict count/finite validation.
- [x] Wire `Import/Export OpenUSD (.usda)` and `Import/Export FBX ASCII (.fbx)` into the File menu.
- [x] Add `exchange_v3_tests` via CTest covering round-trips and malformed/NaN rejection; run `ctest`.

---

### Task 6: Portable Release & Full Phase 3 Verification

**Files:**
- Modify: `README.md`
- Modify: `docs/superpowers/plans/2026-12-08-sculptforge-phase-3.md`

- [x] Build Debug and Release with `/W4` zero warnings; run all 13 CTest suites.
- [x] Rebuild `package_windows` and verify clean-`PATH` launch/shutdown of `out/package/SculptForge/SculptForge.exe`.
- [x] Update `README.md` with Phase 3 workflows and shortcuts.
