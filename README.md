# RIVERBOUND

A mobile-first third-person adventure prototype for Android, built in C++ with OpenGL ES 3.0 and a lightweight Java host. The in-game title is **RIVERBOUND**; PocketWorld3D remains the repository name.

## World
- Streamed 3 x 3 chunk world with a low-poly fantasy kingdom keep, village buildings, bridges, river, waterfall and pond.
- Imported CC0 GLB environment: trees, rocks, bushes, grass, reeds, farmhouse, barn, cabin, store, windmill, farm gate and bridges.
- Embedded base-colour textures and vertex colours; bounded distance culling and chunk release.

## Player and controls
- Replaced the placeholder/casual model with a textured KayKit Knight adventurer. The model includes an animated 41-joint rig plus selected helmet, cape, round shield and sword attachments.
- Runtime locomotion uses the Idle, Walking_A and Running_A animation clips.
- Left-side virtual joystick provides continuous analogue movement and strafing.
- Swipe on the right side orbits the third-person camera; the character turns with the movement direction and follows the camera heading while standing.
- Camera-relative joystick movement with responsive character turning, sprint, jump, sword melee strikes, dodge roll, river drag and camera follow.
- Pause/start menu, help instructions and balanced/high graphics toggle.

## Performance
- C++ native renderer and Android AssetManager; cgltf parses GLB and stb_image decodes embedded base-colour images.
- GPU skinning uses a 64-matrix uniform buffer (the current player has 41 joints).
- 3 x 3 active chunk window; one missing chunk built per frame; distant buffers released.
- Balanced quality is the default. High quality raises terrain detail and prop draw distance.

## Build
Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1. GitHub Actions builds a debug APK on pushes.

## Status
RIVERBOUND is still an early playable prototype, not a completed commercial open-world game. The world is stylized low-poly rather than photorealistic. It currently has no full quest/story campaign, NPC simulation, save/load system, dynamic weather, full rigid-body physics or production-quality shadow pipeline. Build success does not replace testing on the Condor NOVA 60i; FPS, memory and thermal behavior still need device measurements.

## Asset licences
See `app/src/main/assets/models/ASSET_CREDITS.txt` and the license files beside the assets.
