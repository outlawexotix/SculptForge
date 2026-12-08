# SculptForge — ZBrush 2027 Feature Parity Matrix

Maintained honestly against [reference-material.md](reference-material.md) and [design.md](design.md). Matching a UI label alone does not count as parity; each `Implemented` entry has working C++20 code, undo/redo, and CTest or launch verification.

| Feature | ZBrush version | Workflow source | Preconditions | Inputs | Observable result | Undo/Redo | Persistence | SculptForge phase | Parity status |
|---|---|---|---|---|---|---|---|---|---|
| 3D Viewport Navigation (Orbit/Pan/Zoom/Frame) | 2027 | 3D Navigation docs | Active viewport | Mouse / stylus barrel / `F` | Smooth camera orbit, pan, zoom, bounds framing | N/A | Camera bookmarks | Phase 1–3 | Implemented |
| Starter Brushes (Draw, Smooth, Inflate) | 2027 | Sculpting Brushes | Active unmasked mesh | Pointer + pressure | Live radial-falloff surface deformation | Single stroke entry | `.sforge` | Phase 1 | Implemented |
| Mirror-X Symmetry | 2027 | Brush Modifiers | Active mesh | `X` toggle | Paired mirrored edits without seam double-bulge | Single stroke entry | Session/Prefs | Phase 1 | Implemented |
| Stylus Pressure, Curve, Tilt, Eraser, LazyMouse | 2027 | Stroke/Alpha guidance | Tablet/stylus | `QTabletEvent` pressure/tilt/eraser | Pressure→Strength/Radius, gamma curve, tilt→alpha, LazyMouse | Single stroke entry | User Preferences | Phase 2 | Implemented |
| Multiple SubTools & Transforms | 2027 | SubTool reference | Active document | Add/Dup/Del/Vis/TRS | Multi-mesh scene with active contrast & local sculpt | Typed `UndoHistory` | `.sforge` v2 | Phase 2 | Implemented |
| Vertex Masking (Paint, Invert, Clear, Blur) | 2027 | Sculpting overview | Active subtool | `Ctrl`-drag / buttons | Masked vertices shaded & protected from edits | `MaskEditAction` | `.sforge` v2 | Phase 2 | Implemented |
| Polypaint (Vertex Color) | 2027 | Polypaint docs | Active subtool | `Paint` brush + swatch | Per-vertex RGB color independent of UVs | `ColorEditAction` | `.sforge` v2 / PLY / OBJ / USDA | Phase 2 | Implemented |
| Expanded Brushes & Alphas | 2027 | Sculpting Brushes | Active subtool | Clay/Crease/Pinch/Flatten/Move + Alpha | Tangent-projected alpha sculpting & grab-move | Single stroke entry | Session | Phase 2 | Implemented |
| Subdivision Levels | 2027 | Geometry / Subdiv | Active subtool | Subdivide / Lower / Higher | Multi-res Loop subdivision with coarse→fine propagation | `SubToolSnapshotAction` | Active level in `.sforge` | Phase 2 | Implemented |
| 3D Sculpt Layers | 2027 | 3D Layers docs | Active subtool | Add/Vis/Intensity/Bake | Non-destructive weighted offsets & undoable bake | `SubToolSnapshotAction` | `.sforge` v2 | Phase 2 | Implemented |
| Volumetric Voxel Remesh (DynaMesh-style) | 2027 | DynaMesh methods | Active subtool | Resolution `16`–`96` | Watertight isotropic Surface Nets mesh + attr transfer | `SubToolSnapshotAction` | `.sforge` v2 | Phase 3 | Implemented |
| Polygon Decimation | 2027 | Decimation plugin | Active subtool | Target `%` | Curvature-weighted edge-collapse mesh reduction | `SubToolSnapshotAction` | `.sforge` v2 | Phase 3 | Implemented |
| Automatic UV Unwrap & Polypaint Texture Bake | 2027 | UV Editor docs | Active subtool | Unwrap / Bake PNG | 6-tile box atlas UVs + 1024px dilated PNG bake | `SubToolSnapshotAction` | OBJ / USDA / FBX | Phase 3 | Implemented |
| Materials, Lighting, Cameras & Still Render | 2027 | Render / Light docs | Active scene | Presets, sliders, `Ctrl+R` | PBR-inspired shading + offscreen HD–4K PNG/JPG | N/A | Render Presets | Phase 3 | Implemented |
| OpenUSD (`.usda`) & FBX ASCII (`.fbx`) Exchange | 2027 | FBX / Interchange | Active document | Import / Export | Multi-subtool geometry, transforms, colors, UVs | Replaces doc safely | `.usda` / `.fbx` | Phase 3 | Implemented |
| Procedural Primitives, Curve Tubes & IMM | 2027 | IMM / Curves docs | Active document | Create tab / API | Box/Cyl/Torus/Cone/Capsule, Catmull-Rom tube, IMM stamp | `SubToolSnapshotAction` | `.sforge` v2 | Phase 4 | Implemented |
| FiberMesh-style Fiber/Hair Generator | 2027 | Lightbox FiberMesh | Unmasked emitter | Count/Length/Gravity | Deterministic tapered hair strands as SubTool | `SubToolSnapshotAction` | `.sforge` v2 | Phase 4 | Implemented |
| Transpose Pose & Keyframe Timeline | 2027 | Pose / Timeline | Active subtool | Angle / Keyframes | Mask-respecting pose rotation & smoothstep playback | `VertexEditAction` | Session | Phase 4 | Implemented |
| Scripting / Command Console | 2027 | Python / ZScript | Active app | `Ctrl+K` text commands | Documented command & script execution over Document | Per-command undo | Script text | Phase 4 | Implemented |
| Polygroups & Selection Sets | 2027 | Selection Sets docs | Active subtool | Group from mask / Save Set / Auto Groups | Named mask + morph snapshots & polygroup selection | `MaskEditAction` | Session | Phase 5 | Implemented |
| Morph Targets (Store / Switch / Morph Brush) | 2027 | Morph Target docs | Active subtool | Store / Switch / `Morph` (`M`) | Non-destructive restore brush & instant target swap | `VertexEditAction` | Session | Phase 5 | Implemented |
| Navigation Presets & User Preferences | 2027 | Navigation / Shortcuts | App startup | Preferences / `QSettings` | Persistent stylus/brush/nav config (`SculptForge`/`ZBrush`/`Blender`) | N/A | `QSettings` | Phase 5 | Implemented |
| Command Search Palette (`Ctrl+P`) | 2027 | Desktop shell spec | Active app | Fuzzy query | Instant keyboard execution of any app command | Per-action undo | N/A | Phase 5 | Implemented |
| Edge-Flow Quad Retopology (ZRemesher-class) | 2027 | ZRemesher docs | Active subtool | Guide curves + target | Quad-dominant edge-flow retopology | Planned | Planned | Future | Backlog |
| Cloud Review (Maxon Review equivalent) | 2027.1 | 2027.1 release notes | Network service | Out of offline scope | Separate from standalone offline core | N/A | N/A | Out of Scope | Deferred |
