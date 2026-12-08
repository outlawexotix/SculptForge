# SculptForge design proposal

## Goal

Build SculptForge as an original, standalone Windows desktop sculpting and digital modeling application. The long-term target is broad workflow parity with the installed ZBrush 2027 feature set, implemented in SculptForge's own code and document model. Feature parity is a multi-phase product goal; the first release is a useful sculpting foundation, not a claim that every ZBrush workflow is already covered.

The application must install and launch on Windows as its own desktop program. The normal sculpting workflow must not require a browser, Python installation, a running service, or REA/Ghidra. REA and Ghidra are research tools only.

## Chosen stack

- C++20 core and Windows application.
- Qt 6 for the desktop shell, docking panels, actions, dialogs, preferences, and accessible controls.
- DirectX 12 for the 3D viewport and GPU work. Keep the renderer behind a small interface so display and compute features can evolve independently.
- CMake and vcpkg (or another pinned dependency manifest) for repeatable Windows builds.
- Own native project format, with explicit import/export adapters for common interchange formats.

## Product structure

1. **Desktop shell** — document tabs, menus, configurable panels, command search, shortcuts, brush shelf, asset browser, status and diagnostics.
2. **Document model** — scene objects and subtools, transforms, visibility, masks, subdivision levels, sculpt layers, materials, vertex color, textures, cameras, lights, and history.
3. **Sculpt engine** — mesh representations, brush definitions, stroke sampling, tablet pressure, alpha and falloff, symmetry, deformation, smoothing, and undoable operations.
4. **Viewport and interaction** — DirectX 12 rendering, orbit/pan/zoom, selection, gizmos, overlays, tablet input, and navigation presets.
5. **Interchange and assets** — independent readers/writers for common mesh and image formats, with bundled material/brush/alpha assets and clear attribution/licensing.
6. **Extension layer** — later scripting and plugin APIs over documented application commands; do not expose unstable internal pointers as the extension contract.

## Feature sequence

### Phase 1 — sculpting foundation

Create a native Windows shell and working 3D viewport; create and import a mesh; orbit, pan, zoom, and frame it; sculpt with Draw, Smooth, and Inflate; support undo/redo, save/open in the SculptForge project format, and export OBJ and STL. Include brush size/strength, basic tablet pressure, and mirror symmetry.

### Phase 2 — core sculpt workflow

Add masking and selection, transforms, multiple subtools, subdivision levels, sculpt layers, more brush families and alpha behavior, vertex color, and robust OBJ/PLY/STL import/export. Add crash-safe document recovery and deterministic project migration.

### Phase 3 — topology and production

Add remeshing and resolution controls, retopology support, UV and texture workflows, material editing, lighting, cameras, and still-image rendering. Add FBX/USD exchange through separately validated adapters where licensing permits.

### Phase 4 — advanced creation systems

Add curve and insert-mesh workflows, procedural primitives, fiber/hair tools, pose/rig-like systems, timeline/keyframes, render presets, and an extensible command/script interface. Expand assets and customization workflows.

### Phase 5 — parity expansion

Use a feature matrix based on ZBrush's installed documentation, bundled plugin manuals, and observed workflows to prioritize remaining commands, plugins, brush behavior, project exchange, and UI customization. Each item requires an explicit SculptForge implementation and acceptance criteria; matching a label alone does not count as feature parity.

## First implementation milestone

Deliver a runnable Windows desktop build with a dockable Qt shell, one interactive mesh viewport, a small editable mesh, Draw/Smooth/Inflate strokes, mirror symmetry, undo/redo, and native save/open. Keep the renderer, document operations, and UI actions separated so later features do not have to be rewritten into one monolithic window.

## Research basis and limits

See [reference-material.md](reference-material.md) for the sourced feature inventory and online Maxon documentation.

- The installed ZBrush 2027 tree includes 170 Python API HTML documents covering modeling, UI, and system commands; bundled plugin PDFs cover workflows including decimation, 3D printing, FBX, GoZ, map export, UV Master, text/vector shapes, and ZAppLink.
- Bundled Lightbox resources include brushes, alphas, array/fiber meshes, materials, noise, projects, render presets, spotlights, textures, and tools. These establish resource categories, not undocumented behavior.
- REA 6.7.0 and Ghidra 12.1.4 are installed and the REA MCP server is healthy. Ghidra accepted the FBX export/import DLL, but the initial auto-analysis did not return query results during this pass. The 265 MB main executable also did not complete full auto-analysis in earlier attempts. No binary-derived behavior is used as a confirmed requirement here.
- The native Windows window-listing provider timed out, so this draft does not claim to be based on a live inspection of ZBrush's current UI.

## Constraints and risks

- Reproducing the depth of a mature sculpting suite is a substantial, multi-release effort. The project must track coverage honestly and avoid promising complete parity in the first build.
- DirectX 12, high-density editable meshes, tablet input, stable undo, and large document saves need careful performance and recovery design.
- FBX/USD and image support must use libraries and assets with compatible licenses. ZBrush binaries, proprietary assets, and protected implementation code are research targets, not reusable SculptForge dependencies.
- The project format needs versioning and migration from its first persisted document.

## Approval checkpoint

Phase 1 is approved and broken into reviewable tasks in [Phase 1 implementation plan](superpowers/plans/2026-12-08-sculptforge-phase-1.md). (`vcpkg` is deferred until Phase 2+ introduces third-party libraries beyond Qt 6 and the Windows SDK.)
