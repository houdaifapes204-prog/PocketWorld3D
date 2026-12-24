# PocketWorld3D

A mobile-first native 3D world prototype for Android. Built in C++ with OpenGL ES 3.0 and a small Java host Activity; no Unity or heavyweight game engine.

## First milestone
- Native Android app with an OpenGL ES 3 renderer.
- Deterministic procedural terrain and generated forest chunks.
- Third-person follow camera with touch-based movement/look.
- Basic tree-trunk collision.
- Directional lighting, distance fog, and a compact render path.
- A bounded 3 x 3 chunk window; one missing chunk is generated per frame and distant chunks are released.
- GitHub Actions workflow intended to build a debug APK.

## Performance direction
The renderer currently uses generated placeholder geometry. Next milestones: a proper player model, dedicated movement/look controls, distance-based LOD, glTF/GLB asset loading, richer collision, and profiling. OpenGL ES capability is checked at runtime; applications must query the actual device GL version rather than assume ES 3.x support ([Android NDK stable APIs](https://developer.android.com/ndk/guides/stable_apis)).

## Build
Open in Android Studio. Install Android SDK 35, NDK 27.2.12479018, and CMake 3.22.1. Build the `app` configuration.

GitHub Actions builds a debug APK on pushes; download it from the workflow run's Artifacts section.

## Status
This is the first playable-rendering foundation, not a finished open-world game. Visual quality, memory use, and frame rate still require testing on the target phone before any guarantees.
