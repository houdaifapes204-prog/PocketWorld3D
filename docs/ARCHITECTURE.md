# Architecture notes

## Runtime layers
- **Android host:** Java Activity and GLSurfaceView own lifecycle, multi-touch and jump input.
- **Native core:** C++ owns player physics state, camera, chunk generation, collision and rendering.
- **Asset loader:** Android AssetManager reads GLB files; cgltf parses glTF 2.0; stb_image decodes embedded PNG/JPEG base-colour images.
- **Graphics:** OpenGL ES 3.0 shaders, static vertex buffers and a dynamic uniform buffer for the character skeleton.
- **Build:** Gradle + Android NDK + CMake.

## World representation
- The world is divided into 32 x 32 world-unit chunks.
- A 3 x 3 neighborhood is the active window around the player.
- The center chunk uses a denser terrain grid; surrounding chunks use a lower grid density.
- Only one missing chunk is generated/uploaded per rendered frame.
- Chunks outside the active window release their terrain and water GPU buffers.
- Tree positions are deterministic; imported models are shared globally and placed as per-chunk prop records.
- A river channel is carved into the terrain and receives an animated water ribbon. A starter village contains a farmhouse, barn, cabin, general store, farm windmill, farm gate, wooden bridge, stone arch bridge, waterfall and a separate pond prop are streamed in the starter area.

## Imported environment assets
The CC0 model pack supplies pine and broadleaf trees, rocks, bushes, grass, reeds, a farmhouse, barn, bridge, waterfall and pond. GLB materials load their base-colour texture where embedded; vertex colours and material base-colour factors are also retained. A small generated tiling texture is used for terrain.

## Player, animation and camera
- The character is a textured rigged GLB with four skinned mesh sections and a 62-joint skeleton.
- The loader retains base node transforms, skin inverse-bind matrices and selected movement animation tracks.
- GPU skinning uses a 64-matrix uniform-buffer palette. Runtime locomotion chooses Idle, Walk or Run based on horizontal speed.
- Left and right touch pointers are tracked independently: left-side drag moves/strafe, right-side drag controls camera yaw and pitch.
- The camera follows the player over the procedural terrain.

## Lightweight physics
- Horizontal acceleration/inertia and exponential friction; movement is slowed in the river.
- Jump velocity is integrated with gravity.
- Movement collision is swept in short increments to reduce tunneling through tree trunks and imported rocks/buildings.
- Ground height follows the procedural terrain.
- This is a compact custom controller, not a full rigid-body physics engine; no dynamic object simulation or buoyancy is implemented.

## Rendering and performance
- One compact GLES3 shader handles vertex colour, base-colour texture sampling, directional diffuse lighting, fog and animated water.
- Active world data is bounded to 3 x 3 chunks; one missing chunk is generated per frame.
- Imported props are distance-culled and density is deliberately reduced for low-memory mobile devices.
- Repeated prop models currently use separate draw calls. Hardware instancing, stronger LOD, frustum culling, texture compression and shadow maps remain planned.
- Measure frame time, memory and thermal behavior on the target device before increasing density.

## Known limitations
- Environment art is stylized low-poly, not photorealistic.
- The current player model has Idle/Walk/Run clips only in the runtime; no NPCs or advanced character state machine.
- Water is an animated visual surface with simple movement drag, not a full fluid simulation.
- No full physics engine, save system, dynamic weather or production-quality lighting/shadows.
- Android/NDK compilation and behavior on the Condor NOVA 60i must still be verified.
