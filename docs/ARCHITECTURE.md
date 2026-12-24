# Architecture notes

## Runtime layers
- **Android host:** Java Activity and GLSurfaceView own app lifecycle and the GL thread.
- **Native core:** C++ owns scene data, camera state, procedural generation, and rendering.
- **Graphics:** OpenGL ES 3.0 shaders and static vertex buffers; no runtime dependency on a third-party engine.
- **Build:** Gradle + Android NDK + CMake.

## Current renderer
The first scene is a bounded procedural terrain patch with generated tree geometry. It uses a compact interleaved vertex format (position, normal, RGB), one shader program, and two static mesh buffers. The camera follows a simple player-position marker; dragging moves the marker and rotates the camera.

## Performance principles
1. Keep CPU/GPU allocations out of the frame loop.
2. Use chunk ownership so distant world data can be released.
3. Select LOD by camera distance and projected size.
4. Instance repeated meshes once the asset pipeline is in place.
5. Check GLES version and texture compression extensions at runtime.
6. Profile on the target device before increasing scene complexity.

The current terrain/forest meshes are a visual prototype, not the final world streaming implementation.
