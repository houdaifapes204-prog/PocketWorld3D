# PocketWorld3D

A mobile-first native 3D world prototype for Android. Built in C++ with OpenGL ES 3.0, Android AssetManager and a small Java host Activity; no Unity or heavyweight game engine.

## Current world
- Streamed 3 x 3 chunks with terrain, a carved river, animated water surface and a small starter village.
- Imported CC0 GLB environment models: three tree types, rocks, bushes, grass, reeds, farmhouse, barn, country cabin, general store, windmill, farm gate, wooden bridge, stone arch bridge, waterfall and pond.
- Embedded base-colour textures and vertex colours are loaded from GLB assets. Terrain also uses a small generated tiling texture.
- Distance culling and reduced prop density keep the scene bounded for mobile hardware.

## Player and controls
- Textured rigged male character loaded from a compact GLB.
- GPU skinning with a 64-matrix uniform-buffer palette; the runtime selects only Idle, Walk and Run locomotion clips.
- Third-person follow camera and simultaneous multi-touch: left drag moves/strafe, right drag looks around.
- Movement inertia, ground friction, slower movement in the river, swept tree/prop collision, and a jump button.

## Performance direction
The code keeps a bounded 3 x 3 chunk window, builds at most one missing chunk per frame, and releases distant terrain buffers. Repeated assets are still separate draw calls; instancing, richer LOD, shadows and full physically based lighting remain future work.

## Build
Open in Android Studio. Install Android SDK 35, NDK 27.2.12479018, and CMake 3.22.1. GitHub Actions is configured to build a debug APK on pushes.

## Status and limitations
This is a playable-rendering prototype, not a finished realistic open-world game. The imported environment is stylized low-poly art rather than photorealistic scenery. The player has skeletal locomotion, but this is not a complete animation/state system. There is no full physics engine, NPC system, save system, dynamic weather or production-quality shadow pipeline. Android compilation and performance on the Condor NOVA 60i still need confirmed testing; no FPS, memory or thermal guarantees are claimed.

## Asset licences
See `app/src/main/assets/models/ASSET_CREDITS.txt` and the accompanying license files for model sources and licence terms.
