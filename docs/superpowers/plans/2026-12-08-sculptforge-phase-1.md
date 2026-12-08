# SculptForge Phase 1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deliver the first runnable SculptForge Windows desktop build: a native shell and DirectX 12 mesh viewport with navigation, starter sculpt brushes, undo/redo, versioned save/open, OBJ/STL exchange, and a bundled portable release folder.

**Architecture:** Keep a pure C++20 mesh/document/edit core separate from the Qt 6 shell and a thin renderer interface (`IRenderer` implemented by `D3D12Renderer`). `ViewportWindow` owns camera and Qt input conversion; `StrokeSession` / `BrushEngine` receives world-space stroke samples for live deformation and commits one reversible vertex-delta entry per stroke. Persist a versioned, chunk-framed native project format and implement OBJ/STL readers and writers as isolated adapters.

**Tech Stack:** C++20, Qt 6 Widgets 6.12.1 LTS (`msvc2022_64`), DirectX 12 / DXGI from Windows SDK 10.0.26100.0, CMake + CTest (for pure C++ `core/` and `io/` unit tests), Visual Studio 18 using the installed MSVC v143 toolset 14.44.35207. Use Qt's `windeployqt` for the portable runtime folder. (`vcpkg` is deferred until Phase 2+ introduces third-party dependencies beyond Qt and the Windows SDK.)

**Spec:** [../../design.md](../../design.md), Phase 1 and First implementation milestone.

## Global Constraints

- Build SculptForge as an original standalone Windows desktop application.
- The normal sculpting workflow must not require a browser, Python installation, a running service, or REA/Ghidra.
- Use a C++20 core, Qt 6 desktop shell, DirectX 12 viewport behind a small renderer interface, and CMake build.
- Use SculptForge's own native project format and explicit import/export adapters.
- Preserve the original project format's version and use atomic replacement for saves.
- Target Windows x64 on the installed Visual Studio 18 / MSVC v143 and Windows SDK 10.0.26100 toolchain.
- Install the Qt 6.12.1 LTS `msvc2022_64` kit alongside the existing Qt 6.10.3 MinGW kit; do not mix compiler ABIs.
- Qt 6.12's documented Windows x64 compiler is MSVC 2022; use the installed v143 toolset and the matching Qt kit. See [Qt's Windows configurations](https://doc.qt.io/qt-6.12/windows.html).
- Add lightweight automated CTest unit tests for pure C++ `core/` and `io/` modules (zero Qt GUI or D3D12 dependency); keep viewport, tablet, and UI shell verification manual.

## Review Focus

- Empty, malformed, `NaN`/`Inf`, and unsupported OBJ/STL input must produce a clear error without replacing the active document; verify with CTest and manual IO checks.
- A truncated, corrupted, or future-version `.sforge` file must not partially replace the active document; verify with CTest and manual project-format checks.
- Resizing and moving the viewport across DPI settings must keep its swap chain and camera usable, and Qt menus, docks, shortcuts (`Ctrl+Z`, `F`), and tablet events must work cleanly over the embedded native `QWindow`; manually check in the viewport and sculpt tasks.
- Fast pointer movement and zero or low tablet pressure must not create unbounded point densities or `NaN` coordinates; verify with CTest and manual sculpt checks.
- Mirror-X symmetry must keep mirrored edits paired without double-bulging or tearing at the `x = 0` plane; verify with CTest and manual sculpt checks.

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

- [x] Install/enable the Qt 6.12.1 LTS MSVC 2022 x64 kit through the official Qt installer under `D:\Qt`; leave the existing MinGW kit intact.
- [x] Configure a CMake Visual Studio preset using generator `Visual Studio 18 2026`, architecture `x64`, toolset `v143`, and `CMAKE_PREFIX_PATH=D:/Qt/6.12.1/msvc2022_64`.
- [x] Create the Qt Widgets application target named `SculptForge`, with a `QMainWindow`, application name/version, and empty central viewport host.
- [x] Build Debug and Release; launch the Debug executable and confirm the native window opens and closes cleanly.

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
- Create: `tests/core_tests.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `Vec3` stores three `float` values and supports addition, subtraction, scalar multiply, dot, cross, `isFinite()`, and normalized-or-zero operations.
- `Mesh` stores `std::vector<Vec3> vertices`, derived vertex normals, triangle indices in `std::vector<std::uint32_t> indices`, axis-aligned bounds, and sorted unique vertex neighbors built by `buildVertexAdjacency(const Mesh&)` for smoothing.
- `Document` owns one mesh, a display name, and a dirty flag derived from `UndoHistory`'s saved-revision index in Phase 1.
- `VertexDelta` stores `std::uint32_t index`, `Vec3 before`, and `Vec3 after`.
- `UndoHistory::push(std::vector<VertexDelta>)`, `undo(Document&)`, `redo(Document&)`, `markSaved()`, and `isDirty()` apply sparse edits, clear redo history on a new push, and clear the dirty state when undoing/redoing back to the saved revision.
- `Mesh makeSubdividedSphere(float radius, std::uint32_t subdivisionsPerFace)` creates a Y-up, X-symmetric spherified subdivided cube (quad-sphere triangulated consistently) with uniform vertex density and no polar pinching.

- [x] Implement the core value types and spherified-cube generator as a pure C++ static library (`SculptForgeCore`) with no Qt or D3D12 dependency.
- [x] Implement bounded sparse vertex-delta undo/redo with saved-revision dirty tracking; discard empty deltas and reject out-of-range or non-finite indices/coordinates.
- [x] Add `core_tests` via CTest covering `Vec3`, `makeSubdividedSphere` X-symmetry/bounds/normals, adjacency invariants, and `UndoHistory` undo/redo/dirty-state transitions; run `ctest` and confirm green.

### Task 3: DirectX 12 renderer and viewport

**Files:**
- Create: `src/viewport/Camera.hpp`
- Create: `src/viewport/Camera.cpp`
- Create: `src/viewport/IRenderer.hpp`
- Create: `src/viewport/D3D12Renderer.hpp`
- Create: `src/viewport/D3D12Renderer.cpp`
- Create: `src/viewport/ViewportWindow.hpp`
- Create: `src/viewport/ViewportWindow.cpp`
- Create: `src/viewport/shaders/mesh.hlsl`
- Modify: `src/app/MainWindow.hpp`
- Modify: `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `Camera` stores orbit orientation, target, distance, field of view, and viewport dimensions; exposes view/projection matrices and screen-ray conversion.
- `IRenderer` defines a minimal backend boundary (`initialize(void* nativeHandle, uint32_t w, uint32_t h)`, `resize(uint32_t w, uint32_t h)`, `uploadMesh(const Mesh&)`, `updateVertices(const Mesh&)`, `render(const Camera&)`).
- `D3D12Renderer : IRenderer` owns the D3D12 device, swap chain, render targets, depth target, pipeline, mesh buffers, and frame synchronization.
- `ViewportWindow : QWindow` owns `Camera`, holds `std::unique_ptr<IRenderer>`, converts Qt resize/DPI/expose/input events, and exposes `setDocument(const Document*)`.
- The central Qt host wraps `ViewportWindow` with `QWidget::createWindowContainer`.

- [x] Compile `mesh.hlsl` at build time into `.cso` bytecode (preferring Windows SDK `DXC` with SM 6.0, falling back to `FXC` SM 5.1 if unavailable) and embed or stage the bytecode alongside the executable so no runtime shader compiler is required.
- [x] Implement `D3D12Renderer` (DXGI factory, D3D12 device, command queue, swap chain, depth-enabled triangle pipeline) and upload the starter mesh to draw a lit, shaded, rotatable object with a simple neutral material and axis/grid guide.
- [x] Implement resize-safe swap-chain recreation, frame synchronization, and logical-to-physical pixel sizing in `ViewportWindow` / `D3D12Renderer`; handle device creation failure with an actionable Qt dialog.
- [x] Manually launch, frame the sphere, resize the window, move it between displays with different DPI, and verify menus, docks, and keyboard shortcuts (`Ctrl+Z`, `F`) work cleanly over the embedded native `QWindow`.

### Task 4: Viewport navigation and sculpt strokes

**Files:**
- Create: `src/core/MeshPicker.hpp`
- Create: `src/core/MeshPicker.cpp`
- Create: `src/core/Brush.hpp`
- Create: `src/core/Brush.cpp`
- Create: `src/viewport/StrokeInput.hpp`
- Create: `src/viewport/StrokeInput.cpp`
- Create: `tests/brush_tests.cpp`
- Modify: `src/viewport/ViewportWindow.hpp`
- Modify: `src/viewport/ViewportWindow.cpp`
- Modify: `src/app/MainWindow.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `BrushKind` enumerates `Draw`, `Smooth`, and `Inflate`.
- `BrushSettings` carries kind, world-space radius, strength in `[0,1]`, mirror-X state, and pressure sensitivity.
- `StrokeSample` carries a world-space surface point, surface normal, normalized pressure, and timestamp.
- `MeshPicker` accelerates ray-triangle picking (bounding-box / lightweight BVH or uniform grid) and enforces a documented Phase 1 soft warning/budget for very dense imported meshes.
- `StrokeSession` exposes `begin(Document&, const BrushSettings&)`, `step(const StrokeSample&)` (applies live deformation, records each touched vertex's original `before` position once, and recomputes affected normals), and `end()` (returns one consolidated sparse `std::vector<VertexDelta>` for a single undo entry).
- `StrokeInput` converts Qt mouse/tablet events and camera rays to spacing/rate-limited samples; Qt tablet events use `QTabletEvent::pressure()` with mouse fallback pressure `1.0f`.

- [x] Implement orbit, pan, zoom, and frame-mesh mouse navigation with a clear modifier convention.
- [x] Implement `MeshPicker` ray-mesh intersection and `StrokeSession` live sculpting: `Draw` (center-normal displacement), `Inflate` (own-normal displacement), and `Smooth` (bounded neighbor averaging), all with radial falloff and finite-value guards.
- [x] Implement mirror-X symmetry without center-plane double-bulging (combine primary and mirrored brush weights via `max` falloff and keep `x = 0` seam vertices constrained to the mirror plane); commit one consolidated undo entry per completed stroke.
- [x] Add a dockable brush panel with brush selector, radius, strength, and mirror-X controls; connect toolbar actions and shortcuts to undo/redo.
- [x] Add `brush_tests` via CTest covering live multi-step stroke consolidation into one undo entry, zero/low pressure and NaN guards, and mirror-X symmetry pairing across and at `x = 0`; run `ctest`.
- [x] Manually sculpt with mouse and tablet (if present), verify `QTabletEvent` delivery to `ViewportWindow`, check zero/low pressure, and inspect paired symmetry edits.

### Task 5: Native save/open and OBJ/STL exchange

**Files:**
- Create: `src/io/IoResult.hpp`
- Create: `src/io/SforgeProjectIO.hpp`
- Create: `src/io/SforgeProjectIO.cpp`
- Create: `src/io/ObjIO.hpp`
- Create: `src/io/ObjIO.cpp`
- Create: `src/io/StlIO.hpp`
- Create: `src/io/StlIO.cpp`
- Create: `tests/io_tests.cpp`
- Modify: `src/app/MainWindow.cpp`
- Modify: `src/core/MeshTopology.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- `IoResult<T>` returns either a value or a user-displayable error string.
- `readObj(std::istream&)` triangulates polygon faces, supports positive and negative position indices, enforces vertex/index count limits, rejects `NaN`/`Inf` coordinates and invalid/degenerate faces.
- `readStl(std::istream&)` accepts ASCII or binary STL, enforces count limits, rejects `NaN`/`Inf` coordinates, and welds coincident facet vertices in `O(N)` using quantized spatial hashing (with a documented weld tolerance).
- `writeObj(std::ostream&, const Mesh&)` and `writeBinaryStl(std::ostream&, const Mesh&)` export triangle geometry.
- `saveSforgeProject(const QString&, const Document&)` writes through `QSaveFile`; `readSforgeProject(QIODevice&)` reads a little-endian, chunk-framed binary format (magic `SFGE`, schema version 1, length-prefixed chunks starting with `MESH`, CRC32 or exact-byte integrity validation, bounded counts, and finite-float checks) and returns a temporary document only after complete validation.

- [x] Implement OBJ and STL readers/writers in a pure C++ library (`SculptForgeIO`) isolated from UI code; rebuild topology and picker acceleration after import and return parse/export errors rather than throwing through the event loop.
- [x] Implement `.sforge` chunk-framed v1 save/open with `QSaveFile` and update the active document only after a complete successful parse; call `UndoHistory::markSaved()` on save/open.
- [x] Add File menu actions and dirty-document confirmation before New/Open/Close.
- [x] Add `io_tests` via CTest covering round-trips (OBJ, ASCII STL, binary STL, `.sforge`) plus negative cases: empty files, malformed syntax, `NaN`/`Inf` vertices, out-of-range indices, truncated `.sforge`, corrupted chunk length/checksum, and future-version header; run `ctest`.
- [x] Manually open/export a sphere through OBJ, binary STL, ASCII STL, and `.sforge`; verify a truncated file and a future-version header leave the open document untouched.

### Task 6: Portable Windows release folder

**Files:**
- Create: `cmake/PackageWindows.cmake`
- Modify: `CMakeLists.txt`
- Modify: `README.md`

**Interfaces:**
- CMake target `package_windows` stages `SculptForge.exe`, compiled `.cso` shaders (if not embedded), required dynamically linked Qt libraries/plugins, LGPLv3/Qt license notices, and README into `out/package/SculptForge/`.

- [x] Invoke Qt 6.12.1 `windeployqt` on the Release executable and stage the output in `out/package/SculptForge/`; keep Qt dynamically linked for LGPLv3 compliance and bundle the official Microsoft Visual C++ Redistributable installer as the compiler-runtime prerequisite.
- [x] Include the LGPLv3 license text, Qt third-party notices, and an application README; do not include REA, Ghidra, development tools, or network services.
- [x] Launch the staged executable from its package folder on the development host and confirm the shell, viewport, shaders, and document actions work without requiring a system Qt PATH entry.
