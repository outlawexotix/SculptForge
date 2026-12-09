# SculptForge

![SculptForge — Windows 3D sculpting studio](docs/assets/sculptforge-banner.png)

SculptForge is an original native Windows 3D sculpting studio built with C++20, Qt 6, and DirectX 12. It brings brush sculpting, scene organization, modeling tools, materials, lighting, and project interchange into a focused desktop workflow.

## Download and install

Download **SculptForge 0.1.0 for Windows x64** from the [latest release](https://github.com/outlawexotix/SculptForge/releases/latest). Run `SculptForge-Setup-0.1.0-x64.exe` and follow the setup prompts. The installer can add Start Menu and Desktop shortcuts and associate `.sforge` project files with SculptForge. The Visual C++ x64 runtime is included in the installer package.

Windows x64 is required. The first public release is unsigned, so Windows may show a publisher warning before installation.

### Release 0.1.0

- [Download the Windows x64 installer](https://github.com/outlawexotix/SculptForge/releases/latest/download/SculptForge-Setup-0.1.0-x64.exe)
- [Release notes and checksums](https://github.com/outlawexotix/SculptForge/releases/tag/v0.1.0)

## Features (Phase 1 – Phase 6)

- **Multi-SubTool Scene & Transforms:** Add, duplicate, delete, toggle visibility, and numerically transform multiple subtools in one scene.
- **Brush Families & Alphas:** `Draw`, `Clay`, `Inflate`, `Smooth`, `Crease`, `Pinch`, `Flatten`, `Move`, `Mask`, `Paint` (polypaint), and `Morph` (`M`) with unique procedural vector icons, a dynamic cursor-centered **Radial Brush Menu** (`Space` / `B`) with inline Size & Strength sliders, radial/square/noise/custom-image alpha projection, Mirror-X symmetry, invert stroke, live 3D surface-projected **Brush Cursor Ring** (primary + Mirror-X), and `Shift+F` **PolyFrame** wireframe overlay.
- **Stylus & Pen Tools:** Separate **Pressure → Strength** and **Pressure → Radius** mapping, **Pen Curve (Gamma)** slider, **Tilt → Alpha angle** rotation, **Eraser end** detection (`Invert Brush` or `Smooth`), stylus barrel-button navigation, **LazyMouse** stroke stabilizer (`L`), and live pen pressure/tilt telemetry in the status bar.
- **Masking & Polypaint:** Per-vertex masking (`Ctrl`-drag quick mask, `Clear`/`Invert`/`Blur`) and RGB vertex color painting rendered in DirectX 12.
- **Topology & Production:** Watertight Loop **Subdivision Levels** with coarse-to-fine detail propagation, Surface Nets **Voxel Remeshing**, curvature-weighted **Decimation**, non-destructive **Sculpt Layers**, automatic **Box-Atlas UV Unwrapping**, and **Polypaint → PNG Texture Baking** with edge dilation.
- **Topology Workbench:** Preview a voxel surface remesh followed by target-ratio decimation, compare the resulting vertex/face counts, and commit both as one undoable topology change. This is a triangle workflow; guided quad edge-flow retopology remains under development.
- **UV Studio:** Edit UV islands in a dedicated floating workspace; cut charts by surface angle, place and edit islands across UDIM tiles, rotate, scale, normalize texel density, and pack charts.
- **Materials, Lighting, Cameras & Still Rendering:** PBR-inspired material presets (`Sculptor Clay`, `Matte Wax`, `Brushed Metal`, `Ceramic Gloss`, `Chalk`) with Roughness/Metallic sliders, studio **Render Presets**, adjustable Key Light azimuth/elevation/intensity, camera snap views & bookmarks, and offscreen D3D12 still-image rendering up to 4K (`Ctrl+R`).
- **Advanced Creation Systems:** Procedural primitives, parallel-transport **Curve Tube** sweeping, repeatable **Curve Stamp Patterns**, seeded **Fiber / Hair** generation, mask-respecting pose rotation, and an animated keyframe timeline.
- **Pose and Replay Workflows:** Save named transform poses for subtools, create proportion variants from anatomy mannequins, and save or load timeline transform tracks as `.sfreplay` files.
- **ZBrush 2027 Parity & Studio Workflow (Phase 5):** **Polygroups**, full-state **Selection Sets** (masks, polypaint, UVs, groups, morph target, subdivision level), **Morph Targets**, persistent preferences, navigation presets, and command search. See [Feature Parity Matrix](docs/feature-matrix.md).
- **Workflow Innovations:** Named `.sforge` history branches with mesh-stat comparison; standalone offline review folders with model variations, camera-pinned notes, and portable OBJ assets. No review account or cloud service is required.
- **Anatomy Mannequins:** Realistic male and female starter meshes with sculptable faces, hands, feet, and continuous body topology. Find them in **Create → Anatomy Mannequins**. [Mesh sources and regeneration](resources/mannequins/README.md)
- **Interchange & Crash-Safe Persistence:** OBJ (with optional vertex colors & `vt` UVs), ASCII/binary STL, ASCII/binary PLY (with RGB vertex colors), OpenUSD ASCII (`.usda`), FBX 7.4 ASCII (`.fbx`), chunk-framed `.sforge` v2 with lossless v1 → v2 migration, atomic `QSaveFile` saves, and automatic crash recovery snapshots.

## Prerequisites (Windows x64)

- Visual Studio 18 (2026) with the MSVC `v143` toolset (`14.44.35207` or compatible)
- Windows SDK `10.0.26100.0` (includes `dxc.exe` / `fxc.exe` and DirectX 12 headers)
- CMake 3.28+
- Qt 6.12.1 LTS `msvc2022_64` installed at `D:/Qt/6.12.1/msvc2022_64`

## Building & Testing

```powershell
cmake --preset windows-msvc-v143
cmake --build --preset debug
cmake --build --preset release
ctest --preset debug
```

## Build from source

```powershell
cmake --build --preset release --target package_windows
cmake --build --preset release --target installer_windows
```

- `package_windows` stages a portable folder in `out/package/SculptForge/` with the app, Qt runtime, license notices, and Visual C++ Redistributable installer.
- `installer_windows` creates the Windows x64 installer in `out/installer/` and generates the update manifest used by **Help → Check for Updates...**.

## Sculpting workspace

The canvas fills the window. Floating controls group tools into **Sculpt**, **Scene**, **Look**, and **Create**. **Timeline** opens the animation controls from the command bar.

The strip under the canvas shows the active brush, live size and strength, and Mirror X. Click the brush name to open the radial menu. The menu uses translucent surfaces and perspective rings that follow the pointer while the brush targets stay fixed. Undo and redo are disabled when there is no matching history.

The **Tools** menu opens **UV Studio**, **Topology Workbench**, **Sculpt History Branches**, and **Offline Model Review**. Review bundles are folders intended to be copied as a whole. The topology workbench offers triangle reduction and directional quad-flow voxel sampling. Quad flow remains triangulated in the mesh representation, with curve guides still to come. Timeline replay stores transform keyframes rather than brush stroke events.

## Controls & Shortcuts

- **Left-drag on mesh:** Sculpt / Paint (supports tablet pressure & tilt)
- **`Ctrl` + Left-drag:** Quick Mask (`Ctrl + Shift` to unmask)
- **`Shift` + Left-drag:** Quick Smooth
- **Right-drag / Alt + Left-drag / Left-drag on empty canvas:** Orbit camera
- **Middle-drag / Shift + Right-drag:** Pan camera
- **Mouse wheel / Alt + Right-drag:** Zoom camera
- **Hold `Space` / `B` and flick, then release:** Select from the Dynamic Radial Brush Menu; click or use arrow keys + Enter to select without flicking.
- **`Esc`:** Close the radial brush menu
- **`1`–`0` / `M`:** Switch brush (`Draw`, `Clay`, `Inflate`, `Smooth`, `Crease`, `Pinch`, `Flatten`, `Move`, `Mask`, `Paint`, `Morph`)
- **`[` / `]`:** Decrease / increase brush radius
- **`X` / `L`:** Toggle Mirror X symmetry / LazyMouse stabilizer
- **`F` / `Shift+F`:** Frame scene / Toggle PolyFrame (wireframe overlay)
- **`Ctrl+R`:** Render still image (HD / Full HD / QHD / 4K PNG/JPG)
- **`Ctrl+K` / `Ctrl+P`:** Open Command Console / Command Search Palette
- **`Ctrl+Z` / `Ctrl+Y` (or `Ctrl+Shift+Z`):** Undo / Redo
- **`Ctrl+N` / `Ctrl+O` / `Ctrl+S`:** New Sphere / Open `.sforge` / Save `.sforge`

## Documentation

- [Design Proposal](docs/design.md)
- [Phase 1 Implementation Plan](docs/superpowers/plans/2026-12-08-sculptforge-phase-1.md)
- [Phase 2 Implementation Plan](docs/superpowers/plans/2026-12-08-sculptforge-phase-2.md)
- [Phase 3 Implementation Plan](docs/superpowers/plans/2026-12-08-sculptforge-phase-3.md)
- [Phase 4 Implementation Plan](docs/superpowers/plans/2026-12-08-sculptforge-phase-4.md)
- [Phase 5 Implementation Plan](docs/superpowers/plans/2026-12-08-sculptforge-phase-5.md)
- [ZBrush 2027 Feature Parity Matrix](docs/feature-matrix.md)
- [Reference Material](docs/reference-material.md)
