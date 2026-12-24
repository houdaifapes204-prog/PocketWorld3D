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

## Next
1. Verify the corrected Android SDK workflow and reach Gradle/NDK compilation.
2. Replace procedural placeholder character and trees with optimized, properly licensed glTF/GLB assets.
3. Add skeletal animation and a more complete collision controller.
4. Add terrain LOD and visibility culling.
5. Measure FPS, memory and thermal behavior on the target Android phone.
