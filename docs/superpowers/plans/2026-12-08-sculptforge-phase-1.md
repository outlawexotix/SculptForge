# SculptForge Phase 1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deliver the first runnable SculptForge Windows desktop build: a native shell and DirectX 12 mesh viewport with navigation, starter sculpt brushes, undo/redo, versioned save/open, OBJ/STL exchange, and a bundled portable release folder.

**Architecture:** Keep a C++ mesh/document/edit core separate from the Qt 6 shell and DirectX 12 renderer. The viewport owns camera and input conversion; the sculpt core receives world-space stroke samples and produces reversible vertex edits. Persist a small versioned native project format and implement OBJ/STL readers and writers as isolated adapters.

**Tech Stack:** C++20, Qt 6 Widgets 6.12.1 LTS (`msvc2022_64`), DirectX 12 / DXGI from Windows SDK 10.0.26100.0, CMake, Visual Studio 18 using the installed MSVC v143 toolset 14.44.35207. Use Qt's `windeployqt` for the portable runtime folder.

**Spec:** [../../design.md](../../design.md), Phase 1 and First implementation milestone.

## Global Constraints

- Build SculptForge as an original standalone Windows desktop application.
- The normal sculpting workflow must not require a browser, Python installation, a running service, or REA/Ghidra.
- Use a C++20 core, Qt 6 desktop shell, DirectX 12 viewport, and CMake build.
- Use SculptForge's own native project format and explicit import/export adapters.
- Preserve the original project format's version and use atomic replacement for saves.
- Target Windows x64 on the installed Visual Studio 18 / MSVC v143 and Windows SDK 10.0.26100 toolchain.
- Install the Qt 6.12.1 LTS `msvc2022_64` kit alongside the existing Qt 6.10.3 MinGW kit; do not mix compiler ABIs.
- Qt 6.12's documented Windows x64 compiler is MSVC 2022; use the installed v143 toolset and the matching Qt kit. See [Qt's Windows configurations](https://doc.qt.io/qt-6.12/windows.html).
- Do not add or run automated tests in this phase; use compilation and short manual application checks only.

## Review Focus

- Empty, malformed, and unsupported OBJ/STL input must produce a clear error without replacing the active document; manually check in the IO task.
- A truncated or future-version `.sforge` file must not partially replace the active document; manually check in the project-format task.
- Resizing and moving the viewport across DPI settings must keep its swap chain and camera usable; manually check in the viewport task.
- Fast pointer movement and zero or low tablet pressure must not create unbounded point densities or NaN coordinates; manually check in the sculpt task.
- Symmetry must keep mirrored edits paired at and near the mirror plane; manually check in the sculpt task.

---

### Task 1: Windows build and desktop shell

**Files:**
- Create: `CMakeLists.txt`
- Create: `CMakePresets.json`
- Create: `src/main.cpp`
- Create: `src/app/MainWindow.hpp`
- Create: `src/app/MainWindow.cpp`
- Create: `.gitignore`
- Create: `README.md`

**Interfaces:**
- Produces `int main(int argc, char** argv)` and `MainWindow : QMainWindow` for subsequent viewport and document actions.

- [ ] Install/enable the Qt 6.12.1 LTS MSVC 2022 x64 kit through the official Qt installer under `D:\Qt`; leave the existing MinGW kit intact.
- [ ] Configure a CMake Visual Studio preset using generator `Visual Studio 18 2026`, architecture `x64`, toolset `v143`, and `CMAKE_PREFIX_PATH=D:/Qt/6.12.1/msvc2022_64`.
- [ ] Create the Qt Widgets application target named `SculptForge`, with a `QMainWindow`, application name/version, and empty central viewport host.
- [ ] Build Debug and Release; launch the Debug executable and confirm the native window opens and closes cleanly.

### Task 2: Mesh and document core

**Files:**
- Create: `src/core/Vec3.hpp`
- Create: `src/core/Mesh.hpp`
- Create: `src/core/Mesh.cpp`
- Create: `src/core/MeshTopology.hpp`
- Create: `src/core/MeshTopology.cpp`
- Create: `src/core/Document.hpp`
- Create: `src/core/Document.cpp`
- Create: `src/core/UndoHistory.hpp`
- Create: `src/core/UndoHistory.cpp`

**Interfaces:**
- `Vec3` stores three `float` values and supports addition, subtraction, scalar multiply, dot, cross, and normalized-or-zero operations.
- `Mesh` stores `std::vector<Vec3> vertices`, derived vertex normals, triangle indices in `std::vector<std::uint32_t> indices`, and sorted unique vertex neighbors built by `buildVertexAdjacency(const Mesh&)` for smoothing.
- `Document` owns one mesh and a display name in Phase 1.
- `VertexDelta` stores `std::uint32_t index`, `Vec3 before`, and `Vec3 after`.
- `UndoHistory::push(std::vector<VertexDelta>)`, `undo(Document&)`, and `redo(Document&)` apply sparse edits and clear redo history on a new push.
- `Mesh makeUvSphere(float radius, std::uint32_t longitudeSegments, std::uint32_t latitudeSegments)` creates a Y-up starter mesh with validated minimum tessellation.

- [ ] Implement the core value types and sphere generator.
- [ ] Implement bounded sparse vertex-delta undo and redo; discard empty deltas and reject out-of-range indices.
- [ ] Confirm by compiling the target and using the generated sphere as the next task's renderer input.

### Task 3: DirectX 12 viewport and camera

**Files:**
- Create: `src/viewport/Camera.hpp`
- Create: `src/viewport/Camera.cpp`
- Create: `src/viewport/D3D12Viewport.hpp`
- Create: `src/viewport/D3D12Viewport.cpp`
- Create: `src/viewport/shaders/mesh.hlsl`
- Modify: `src/app/MainWindow.hpp`
- Modify: `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `Camera` stores orbit orientation, target, distance, field of view, and viewport dimensions; exposes view/projection matrices and screen-ray conversion.
- `D3D12Viewport : QWindow` owns the D3D12 device, swap chain, render targets, depth target, pipeline, mesh buffers, and frame synchronization.
- `D3D12Viewport::setDocument(const Document*)` selects the mesh to render.
- The central Qt host wraps the viewport with `QWidget::createWindowContainer`.

- [ ] Compile the simple HLSL vertex/pixel shader with the installed Windows SDK FXC, then initialize a DXGI factory, D3D12 device, command queue, swap chain, and depth-enabled triangle pipeline for the HWND created by Qt.
- [ ] Upload the starter mesh and draw a lit, shaded, rotatable object with a simple neutral material and axis/grid guide.
- [ ] Implement resize-safe swap-chain recreation, frame synchronization, and logical-to-physical pixel sizing; handle device creation failure with an actionable Qt dialog.
- [ ] Manually launch, frame the sphere, resize the window, move it between displays with different DPI, and verify it redraws without a blank surface.

### Task 4: Viewport navigation and sculpt strokes

**Files:**
- Create: `src/core/Brush.hpp`
- Create: `src/core/Brush.cpp`
- Create: `src/viewport/StrokeInput.hpp`
- Create: `src/viewport/StrokeInput.cpp`
- Modify: `src/viewport/D3D12Viewport.hpp`
- Modify: `src/viewport/D3D12Viewport.cpp`
- Modify: `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `BrushKind` enumerates `Draw`, `Smooth`, and `Inflate`.
- `BrushSettings` carries kind, world-space radius, strength in `[0,1]`, mirror-X state, and pressure sensitivity.
- `StrokeSample` carries a world-space surface point, surface normal, normalized pressure, and timestamp.
- `BrushEngine::apply(Document&, const BrushSettings&, std::span<const StrokeSample>)` returns sparse `VertexDelta` values for one undo action.
- `StrokeInput` converts Qt mouse/tablet events and camera rays to rate-limited samples; Qt tablet events use `QTabletEvent::pressure()` with mouse fallback pressure 1.

- [ ] Implement orbit, pan, zoom, and frame-mesh mouse navigation with a clear modifier convention.
- [ ] Implement Draw as center-normal displacement, Inflate as each vertex's own-normal displacement, and Smooth as bounded neighbor averaging, all with radial falloff.
- [ ] Apply optional mirror-X in each operation and push exactly one history entry per completed stroke.
- [ ] Add a dockable brush panel with brush selector, radius, strength, and mirror-X controls; connect toolbar actions to undo/redo.
- [ ] Manually sculpt with mouse and tablet (if present), check zero/low pressure, and inspect paired symmetry edits.

### Task 5: Native save/open and OBJ/STL exchange

**Files:**
- Create: `src/io/IoResult.hpp`
- Create: `src/io/SforgeProjectIO.hpp`
- Create: `src/io/SforgeProjectIO.cpp`
- Create: `src/io/ObjIO.hpp`
- Create: `src/io/ObjIO.cpp`
- Create: `src/io/StlIO.hpp`
- Create: `src/io/StlIO.cpp`
- Modify: `src/app/MainWindow.cpp`
- Modify: `src/core/MeshTopology.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `IoResult<T>` returns either a value or a user-displayable error string.
- `readObj(std::istream&)` triangulates polygon faces, supports positive and negative position indices, enforces vertex/index count limits, and rejects invalid faces.
- `readStl(std::istream&)` accepts ASCII or binary STL, enforces count limits, and welds coincident facet vertices within `1e-5` model units.
- `writeObj(std::ostream&, const Mesh&)` and `writeBinaryStl(std::ostream&, const Mesh&)` export triangle geometry.
- `saveSforgeProject(const QString&, const Document&)` writes through `QSaveFile`; `readSforgeProject(QIODevice&)` uses a little-endian versioned binary format with magic `SFGE`, schema version 1, bounded counts, and returns a temporary document only after complete validation.

- [ ] Implement OBJ and STL readers/writers in isolation from UI code; rebuild topology after import and return parse/export errors rather than throwing through the event loop.
- [ ] Implement single-document save/open dialogs and update the active document only after a complete successful parse.
- [ ] Add File menu actions and dirty-document confirmation before New/Open/Close.
- [ ] Manually open/export a sphere through OBJ, binary STL, ASCII STL, and `.sforge`; verify a truncated file and a future-version header leave the open document untouched.

### Task 6: Portable Windows release folder

**Files:**
- Create: `cmake/PackageWindows.cmake`
- Modify: `CMakeLists.txt`
- Modify: `README.md`

**Interfaces:**
- CMake target `package_windows` stages `SculptForge.exe`, required Qt libraries/plugins, notices/licenses, and README into `out/package/SculptForge/`.

- [ ] Invoke Qt 6.12.1 `windeployqt` on the Release executable and stage the output in `out/package/SculptForge/`; bundle the official Microsoft Visual C++ Redistributable installer as the compiler-runtime prerequisite.
- [ ] Include Qt license notices and an application README; do not include REA, Ghidra, development tools, or network services.
- [ ] Launch the staged executable from its package folder on the development host and confirm the shell, viewport, and document actions work without requiring a system Qt PATH entry.
