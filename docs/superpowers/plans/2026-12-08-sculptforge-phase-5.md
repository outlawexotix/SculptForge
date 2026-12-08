# SculptForge Phase 5 Implementation Plan (Parity Expansion)

**Goal:** Close high-impact ZBrush 2027 workflow gaps tracked in [../../feature-matrix.md](../../feature-matrix.md): Polygroups & Selection Sets, Morph Targets (`Store`, `Switch`, and `Morph` brush), persistent User Preferences & Navigation Presets (`SculptForge` / `ZBrush` / `Blender`), and a keyboard-driven Command Search Palette (`Ctrl+P`).

## Tasks

- [x] **Task 1: Polygroups, Selection Sets & Morph Targets (`SculptForgeCore`)**
  - Add per-triangle `polygroups`, `assignPolygroupFromMask`, `maskByPolygroup`, named `SelectionSet` snapshots (mask + morph state), and `MorphTarget` (`storeMorphTarget`, `switchMorphTarget`, `BrushKind::Morph`).
  - Add `parity_v5_tests` via CTest.
- [x] **Task 2: Persistent User Preferences, Navigation Presets & Command Search (`Ctrl+P`)**
  - Add `UserPreferences` (`QSettings` persistence for brush/stylus settings & navigation presets: `SculptForge`, `ZBrush`, `Blender`) and a fuzzy-filtered Command Search Palette (`Ctrl+P`).
  - Wire Polygroups, Selection Sets, Morph Target controls, and Navigation Presets into `MainWindow` and `ViewportWindow`.
- [x] **Task 3: Full Phase 5 Verification, Feature Matrix Sync & Portable Release**
  - Build Debug & Release with `/W4` zero warnings, run all 18 CTest suites, rebuild `package_windows`, update `feature-matrix.md` and `README.md`, and verify clean-`PATH` launch/shutdown of `out/package/SculptForge/SculptForge.exe`.
