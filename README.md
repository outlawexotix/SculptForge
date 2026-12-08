# SculptForge

SculptForge is an original, standalone Windows desktop 3D sculpting and digital modeling application built with C++20, Qt 6, and DirectX 12.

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

## Portable Windows Package

```powershell
cmake --build --preset release --target package_windows
```

This stages a standalone portable folder at `out/package/SculptForge/` containing `SculptForge.exe`, dynamically linked Qt 6 libraries/plugins, Qt LGPLv3 notices, and the official Microsoft Visual C++ Redistributable x64 installer under `prerequisites/`.

## Controls & Shortcuts

- **Left-drag on mesh:** Sculpt (supports tablet pressure)
- **Right-drag / Alt + Left-drag / Left-drag on empty canvas:** Orbit camera
- **Middle-drag / Shift + Right-drag:** Pan camera
- **Mouse wheel / Alt + Right-drag:** Zoom camera
- **`1` / `2` / `3`:** Switch brush (`Draw` / `Smooth` / `Inflate`)
- **`[` / `]`:** Decrease / increase brush radius
- **`X`:** Toggle Mirror X symmetry
- **`F`:** Frame mesh
- **`Ctrl+Z` / `Ctrl+Y` (or `Ctrl+Shift+Z`):** Undo / Redo
- **`Ctrl+N` / `Ctrl+O` / `Ctrl+S`:** New Sphere / Open `.sforge` / Save `.sforge`

## Documentation

- [Design Proposal](docs/design.md)
- [Phase 1 Implementation Plan](docs/superpowers/plans/2026-12-08-sculptforge-phase-1.md)
- [Reference Material](docs/reference-material.md)
