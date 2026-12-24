# Development log

## 2026-12-25 — World streaming and movement pass
- Confirmed the Android project structure and native C++ renderer in the repository.
- Confirmed the existing 3 x 3 chunk window and distance-based release of chunks.
- Changed chunk generation so at most one missing chunk is built/uploaded per rendered frame, reducing large single-frame allocation spikes.
- Added lightweight deterministic collision against generated tree trunks.
- Fixed the Android SDK workflow: removed the setup action path that attempted to install the retired `tools` package and switched to direct command-line SDK package installation.
- The last recorded workflow run before the workflow correction failed during Android SDK setup; the Gradle/C++ build stage was never reached.
- No successful APK artifact has been verified yet.

## 2026-12-25 — Explorer and touch controls
- Added a separate low-poly explorer mesh (jacket, head, backpack, arms, legs and boots) uploaded once as a static GPU buffer.
- Added independent left-side movement/strafe and right-side camera-look input zones.
- Added camera pitch control while preserving tree-trunk collision.
- Updated the renderer to apply a model transform to the player mesh.

## 2026-12-25 — Player model and split controls (committed)
- Added a separate procedural explorer mesh with jacket, head, backpack, arms, legs and boots; it is uploaded once to a static GPU buffer.
- Added independent left-side movement/strafe and right-side camera yaw/pitch controls.
- Updated the vertex shader and model transform path so the player is rendered in world space with lighting and distance fog.
- Updated the Android HUD instructions for the split touch zones.
- Static source checks confirm the player mesh, model uniform, draw call and touch split are present.
- GitHub Actions has not reported a run for the newest commits, so Android/NDK compilation and APK output remain unverified.

## 2026-12-25 — True multi-touch input
- Reworked Android touch handling to track each finger by pointer ID instead of relying on a single active pointer.
- A left-side finger can now move/strafe while a second right-side finger adjusts camera yaw/pitch in the same gesture.
- Updated architecture and README notes to reflect simultaneous touch support.
- This change is source-committed; Android compilation and on-device behavior still need verification.

## 2026-12-25 — Collision sweep
- Changed player movement from a single destination check to short swept steps (up to 0.18 world units each).
- This reduces collision tunneling when a quick finger drag moves the player across a tree trunk.
- Source change committed; build and device behavior are still unverified.

## Next
1. Verify the corrected Android SDK workflow and reach Gradle/NDK compilation.
2. Replace procedural placeholder character and trees with optimized, properly licensed glTF/GLB assets.
3. Add skeletal animation and a more complete collision controller.
4. Add terrain LOD and visibility culling.
5. Measure FPS, memory and thermal behavior on the target Android phone.
