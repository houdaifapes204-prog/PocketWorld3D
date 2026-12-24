# PocketWorld3D

A mobile-first native 3D world prototype for Android. Built in C++ with OpenGL ES 3.0 and a small Java host Activity; no Unity or heavyweight game engine.

## First milestone
- Native Android app with an OpenGL ES 3 renderer.
- Procedural terrain patch and generated vegetation.
- Third-person camera with touch movement/look input.
- Directional lighting, fog, and a compact render path.
- GitHub Actions workflow that builds a debug APK.

## Performance direction
The renderer starts with generated geometry and a deliberately small scene. Next milestones: streamed world chunks, distance-based LOD, glTF/GLB asset loading, collision, and profiling. OpenGL ES capability is checked at runtime; applications must query the actual device GL version rather than assume ES 3.x support ([Android NDK stable APIs](https://developer.android.com/ndk/guides/stable_apis)).

## Build
Open in Android Studio. Install Android SDK 35, NDK 27.2.12479018, and CMake 3.22.1. Build the `app` configuration.

GitHub Actions builds a debug APK on pushes; download it from the workflow run's Artifacts section.

## Status
This is the first playable-rendering foundation, not a finished open-world game. Visual quality, memory use, and frame rate still require testing on the target phone before any guarantees.
