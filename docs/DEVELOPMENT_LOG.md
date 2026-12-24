# Development log

## 2026-12-25 — World streaming and movement pass
- Confirmed the Android project structure and native C++ renderer in the repository.
- Confirmed the existing 3 x 3 chunk window and distance-based release of chunks.
- Changed chunk generation so at most one missing chunk is built/uploaded per rendered frame, reducing large single-frame allocation spikes.
- Added lightweight deterministic collision against generated tree trunks.
- Fixed the Android SDK workflow: removed the setup action path that attempted to install the retired `tools` package and switched to direct command-line SDK package installation.
- The last recorded workflow run before the workflow correction failed during Android SDK setup; the Gradle/C++ build stage was never reached.
- No successful APK artifact has been verified yet.

## Next
1. Confirm the corrected CI workflow reaches Gradle and NDK compilation.
2. Add a visible player model and separate movement/look controls.
3. Replace procedural placeholder trees with optimized, licensed glTF/GLB assets.
4. Add collision for terrain features and buildings.
5. Measure FPS, memory and thermal behavior on the target Android phone.
