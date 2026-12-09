# SculptForge mannequin meshes

The two starter meshes use the CC0 body mesh and body morph targets from [MakeHuman](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/LICENSE.md). SculptForge adjusts the pose and proportions using the supplied anatomy views as visual references. The bundled assets contain the body surface only.

Run `python resources/mannequins/generate.py` from the checkout to regenerate both OBJ files from the pinned MakeHuman revision. This step needs network access. SculptForge bundles the resulting meshes in the Windows executable for offline use.
