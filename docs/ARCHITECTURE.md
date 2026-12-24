# Architecture notes

## Runtime layers
- **Android host:** Java Activity and GLSurfaceView own app lifecycle and the GL thread.
- **Native core:** C++ owns player position, camera state, procedural generation, collision checks, and rendering.
- **Graphics:** OpenGL ES 3.0 shaders and static vertex buffers; no runtime dependency on a third-party engine.
- **Build:** Gradle + Android NDK + CMake.

## World representation
- The world is divided into 32 x 32 world-unit chunks.
- A 3 x 3 neighborhood is the active window around the player.
- The center chunk uses a denser terrain grid; surrounding chunks use a lower grid density.
- Only one missing chunk is generated/uploaded per rendered frame to spread startup and travel costs.
- Chunks outside the active window have their GPU buffers released.
- Terrain and tree placement are deterministic, so revisiting a location recreates the same layout.

## Player and camera
- The player is a separate static low-poly explorer mesh transformed into world space each frame.
- Simultaneous touch pointers are tracked independently by pointer ID: left-side drag moves/strafe, right-side drag controls camera yaw and pitch.
- The camera follows the player over the procedural terrain.
- Lightweight swept trunk collision checks movement in short increments, preventing fast touch drags from skipping through generated trees.
- This remains an early controller; movement acceleration, slope handling, and richer collision shapes are future work.

## Rendering
The renderer uses a compact interleaved vertex format (position, normal, RGB), a single shader program, and static mesh buffers. Directional lighting and distance fog provide basic depth cues. Tree and terrain geometry are procedural placeholders until the glTF/GLB asset pipeline is added.

## Performance principles
1. Keep per-frame CPU/GPU work bounded; current chunk creation is limited to one new chunk per frame.
2. Keep active world data bounded and release distant GPU buffers.
3. Add distance-based LOD and frustum culling before increasing world density.
4. Instance repeated meshes and use texture atlases once imported assets are available.
5. Check GLES version and texture-compression extensions at runtime.
6. Profile memory, frame time, and thermal behavior on the target device before increasing scene complexity.

## Known limitations
- The explorer is a procedural placeholder, not a final realistic character asset.
- No imported high-quality environment assets yet.
- No skeletal animation, physics engine, save system, or NPCs.
- Tree collision is a simple circular trunk test, not full physics.
- Device compatibility and performance are not yet verified on the Condor NOVA 60i.
