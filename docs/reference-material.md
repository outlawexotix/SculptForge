# ZBrush reference material for SculptForge

Researched 2026-12-08. This is an original summary and source index, not a copy of Maxon's manuals. Prefer the live official documentation for exact current behavior; release notes and guides can change between ZBrush versions.

## Official current documentation

| Source | What it documents | SculptForge use |
|---|---|---|
| [ZBrush What's New](https://help.maxon.net/zbr/en-us/Content/html/features/whats-new-in-zbrush/zbrush-whats-new.html) | Version-by-version additions. 2027 desktop adds a dedicated UV Editor and Selection Sets; 2027.1 adds Maxon Review, a cloud review workflow. | Versioned parity checklist. SculptForge uses portable offline review packages instead of a hosted service. |
| [ZBrush 2027.0/2027.0.1 release notes](https://support.maxon.net/hc/en-us/articles/31967053381916-ZBrush-2027-0-0-2027-0-1-Release-Notes-October-14-2026) | UV Editor: UDIMs, texel density, trim sheets, automatic unwrap and packing; Selection Sets for Polygroups, masks, Polypaint, UV sets and morph targets; subdivision-level support. | Acceptance cases for UV and named-state workflows. |
| [ZBrush 2027.1 release notes](https://support.maxon.net/hc/en-us/articles/15780513877788-ZBrush-2027-1-0-Release-Notes-November-23-2026) | Review comments tied to model position and camera; variation comparison; product fixes including retopology, IMM brushes, remeshing and undo. | Review workflow reference and a useful regression-area inventory. SculptForge review folders store local model variations, saved cameras, and annotations without accounts or network services. |
| [Sculpting overview](https://help.maxon.net/zbr/en-us/Content/html/features/main-features/sculpting/sculpting.html) | Brush families, SubTools, SubTool folders and 3D Layers at a high level. | Feature taxonomy for sculpting, object organization and non-destructive editing. |
| [Sculpting Brushes](https://help.maxon.net/zbr/en-us/Content/html/user-guide/3d-modeling/sculpting/sculpting-brushes/sculpting-brushes.html) | Standard, Smooth, Move, Inflate and other brushes; brush categories and control settings. | Define brush behavior separately from brush presets; establish tool-specific interaction rules. |
| [Brush Modifiers](https://help.maxon.net/zbr/en-us/Content/html/reference-guide/brush/modifiers/modifiers.html) and [Stroke/Alpha guidance](https://help.maxon.net/zbr/en-us/Content/html/user-guide/3d-modeling/painting-your-model/polypaint/using-sculpting-brushes/using-sculpting-brushes.html) | Pressure, tilt, smoothing, curve/insert behavior, trails, alphas and stroke types. | Stroke sampling, pressure response, falloff, alpha projection and reusable brush settings. |
| [SubTool reference](https://help.maxon.net/zbr/en-us/Content/html/reference-guide/tool/polymesh/subtool/subtool.html) and [SubTool Folders](https://help.maxon.net/zbr/en-us/Content/html/user-guide/3d-modeling/modeling-basics/subtools/subtool-folders/subtool-folders.html) | Multiple independent meshes, visibility/splitting and group actions. | Scene/document object model and bulk operations. |
| [3D Layers](https://help.maxon.net/zbr/en-us/Content/html/user-guide/3d-modeling/sculpting/3d-layers/3d-layers.html) | Sculpt, paint and mask changes stored non-destructively; subdivision interactions and baking. | Requirements for layer data, evaluation, opacity, undo and bake behavior. |
| [Selection Sets](https://help.maxon.net/zbr/en-us/Content/html/user-guide/selection-sets/selection-sets.html) | Stored Polygroups, masks, Polypaint, UV layouts and morph states; sets persist with tools/projects. | Named state snapshots and document-size/performance testing. |
| [DynaMesh methods](https://help.maxon.net/zbr/en-us/Content/html/user-guide/3d-modeling/modeling-basics/creating-meshes/dynamesh/methods/methods.html) and [ZRemesher](https://help.maxon.net/zbr/en-us/Content/html/reference-guide/tool/polymesh/geometry/zremesher/zremesher.html) | Volumetric remeshing constraints and quad-remeshing guide curves/settings. | Separate voxel remesh from edge-flow retopology; define expected topology and failure cases. |
| [UV Editor](https://help.maxon.net/zbr/en-us/Content/html/user-guide/uv-editor/uv-editor.html) | Dedicated UV workflow, All/Visible/Selected SubTool scopes, edit/pack/apply/cancel, keyboard bindings. | UV feature and interaction matrix; document explicit apply/cancel semantics. |
| [Polypaint](https://help.maxon.net/zbr/en-us/Content/html/user-guide/3d-modeling/painting-your-model/polypaint/polypaint.html) | Vertex color painting without preassigned texture UVs; later transfer to texture maps. | Keep vertex color as document data distinct from texture maps. |
| [2D and 3D Navigation](https://help.maxon.net/zbr/en-us/Content/html/getting-started/basic-concepts/2d-and-3d-navigation/2d-and-3d-navigation.html), [3D Navigation](https://help.maxon.net/zbr/en-us/Content/html/user-guide/3d-modeling/modeling-basics/navigation/navigation.html), [Keyboard shortcuts](https://help.maxon.net/zbr/en-us/Content/html/user-guide/keyboard-shortcuts/shortcuts-by-category/shortcuts-by-category.html) | Canvas/model navigation modes and shortcut categories. | Viewport interaction, shortcuts, and configurable navigation presets. |
| [Python scripting](https://help.maxon.net/zbr/en-us/Content/html/reference-guide/zscript/zscript-python.html) | Python currently acts as a bridge to the ZScript command set; it does not directly expose internal data. | Reference for scripting ergonomics. SculptForge should expose its own documented command/data API rather than copy this bridge's internals. |

## Training and historical quick references

- [Maxon: Character Creation](https://www.maxon.net/en/solutions/character-creation) links to a current DynaMesh character workflow and shows how sculpting, ZSpheres and remeshing fit into a larger process.
- [Maxon ZBrush: Project Setup and Sculpting Brushes, Part 1](https://www.youtube.com/watch?v=2xnVgfTybm0) is an older beginner lesson on setup, navigation and basic brush use. The concepts remain useful; its screenshots and version-specific controls are dated.
- [ZBrush 2021 cheat sheet (PDF)](https://help.maxon.net/zbr/en-us/Content/Resources/Uploads/ZBrush2021_CheatSheet.pdf) is useful for legacy shortcut and interaction patterns only; it predates several current systems.
- [ZScript Command Reference 2022 (PDF)](https://help.maxon.net/zbr/en-us/Content/Resources/Uploads/ZScript-Command-Reference-2022.pdf) is useful as a historical command reference, but SculptForge requirements should prefer current ZBrush 2027 API docs and direct workflow evidence.
- [Learning ZBrush](https://help.maxon.net/zbr/en-us/Content/html/getting-started/learning-zbrush/learning-zbrush.html) points to Maxon's learning resources and ZClassroom.

## Research cautions

1. The user has ZBrush 2027 installed, while online documentation may reflect later hotfixes. Validate version-sensitive behavior against the installed 2027 build when practical.
2. Some help search results lead to ZBrush for iPad. Use desktop documentation pages for desktop-specific behavior; shared concepts still need confirmation on Windows desktop.
3. A documented control or command name is not sufficient evidence of matching behavior. Record preconditions, effect on the mesh/document, undo behavior, and persistence for each SculptForge feature.
4. Use reference material to reconstruct workflows and behavior. Do not reuse Maxon's binaries, proprietary assets, source, or branding in SculptForge.

## Suggested feature-matrix fields

`Feature | ZBrush version | workflow source | preconditions | inputs | observable result | undo/redo | persistence | SculptForge phase | parity status`
