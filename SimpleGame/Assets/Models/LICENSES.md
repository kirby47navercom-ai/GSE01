# Character reference assets

## VRoid HairSample_Female / HairSample_Male

Creator/source: pixiv / VRoid Studio. License: CC0 1.0.

Official conditions (checked 2026-10-13):
https://vroid.pixiv.help/hc/en-us/articles/4402614652569-Do-VRoid-Studio-s-sample-models-come-with-conditions-of-use

The official article specifically lists HairSample_Female and HairSample_Male as CC0 models. Each downloaded VRM also declares `licenseName=CC0`, `violentUssageName=Allow`, `commercialUssageName=Allow`.

CC0 text: https://creativecommons.org/publicdomain/zero/1.0/

Download mirror:
https://github.com/madjin/vrm-samples/tree/master/vroid/beta

Files: Source/hair-sample-female.vrm, Source/hair-sample-male.vrm. Blender sources female.blend / male.blend and runtime female.model / male.model / associated PNG textures are converted from those reference models. Changes: relaxed arm pose, unit-height normalization, coordinate conversion, triangulation, texture extraction. Runtime role tint is applied in shaders. These are third-party reference-derived characters, NOT original custom protagonist art or HoYoverse assets.

No Alicia Solid assets are included: its embedded violent-use restriction made it unsuitable for this combat game. No paid marketplace models, protected Star Rail meshes or ripped textures are included.

Runtime skin weights and skeleton topology in female/male.skin and female/male.anim are derived from these CC0 reference assets. Idle/walk/attack motion rotations are authored by this project's Blender script, not copied from a third-party motion pack. Runtime meshes now use the bind pose and require their matching skin/animation files.

## Original art-deco hotel

hotel.blend / hotel.model / hotel-*.png: original mesh authored for this project by scripts/Build-CharacterModels.py. Architectural reference: Rockefeller Center / Radio City art-deco massing, vertical pilasters, stepped cornices, recessed crown and restrained stone/brass materials. No external building mesh or photograph was copied into the game.

Reference: https://www.rockefellercenter.com/art-and-history/
