# RIVERBOUND — Wild Coast Playtest

A mobile-first third-person natural-world exploration prototype for Android. The runtime is C++ and OpenGL ES 3.0 with a lightweight Java touch interface.

## Current playtest scene
- A streamed island landscape with rolling meadow terrain and several procedural mountain masses.
- A camera-following animated ocean surface around the island.
- A procedural sky gradient with drifting volumetric-style cloud noise.
- Lightweight instanced-style grass blade meshes that sway in the wind, plus imported tree, bush and rock GLB assets.
- No village, castle, roads, river, combat HUD or decorative buildings in this playtest; the scene is focused on nature and traversal.

## Player and controls
- Uses the rigged "Casual Man" GLB, including Idle, Walk and Run animation clips.
- Left virtual joystick provides camera-relative movement and turning.
- Right-side swipe orbits the third-person camera.
- Sprint and jump buttons remain on the right side of the HUD.
- If the rigged character cannot load or the graphics driver falls back to a non-skeletal renderer, the prototype hides the player rather than displaying cube/primitive placeholder geometry.

## Performance approach
- C++ native renderer with OpenGL ES 3.0, cgltf and stb_image.
- 3 x 3 streamed chunk window; distant chunk buffers are released.
- Terrain mesh detail is bounded by the balanced/high quality setting.
- Grass is generated as a small number of lightweight triangles per chunk and animated in the vertex shader.
- The ocean is one reusable mesh moved with the player.
- Device performance, thermals, animation appearance and touch feel still require direct testing on the Condor NOVA 60i.

## Build
Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1. GitHub Actions builds a debug APK on pushes and pull requests targeting `main`.

## Asset licences
See `app/src/main/assets/models/ASSET_CREDITS.txt`. Nature assets are retained from the existing CC0 pack. The current human player is "Casual Man" by vinish.dev under CC BY 4.0 and is downloaded by the CI workflow. Existing legacy assets remain in the repository but are not rendered in the Wild Coast scene.

## Status and visual target
This is an early playable visual slice, not a photorealistic Red Dead Redemption-level game. The mountains, ocean and cloud field are procedural; the trees and player are licensed GLB assets. The current art direction aims for a natural, grounded look while staying within mobile rendering limits. A successful CI build does not prove it runs smoothly or looks correct on the target phone.
