# Development log

## 2026-12-25 — World streaming and movement
- Kept a bounded 3 x 3 chunk window and release of distant GPU terrain buffers.
- Chunk creation is limited to one missing chunk per rendered frame.
- Added deterministic collision tests for trees and streamed props.
- Corrected the Android SDK workflow to install SDK packages directly instead of requesting the retired `tools` package.

## 2026-12-25 — Touch controller
- Added true multi-touch pointer tracking: the left finger can move/strafe while a second right-side finger controls camera yaw/pitch.
- Added jump input, responsive camera-relative turning, horizontal inertia, river movement drag, swept collision, sword melee clips and dodge-roll pose.
- Added a small movement bob and speed-based locomotion state selection.

## 2026-12-25 — Imported environment
- Added CC0 GLB assets for pine/broadleaf trees, rocks, bushes, grass, reeds, a farmhouse, barn, wooden bridge, waterfall and pond.
- Added cgltf and stb_image to parse GLB and load embedded base-colour images through Android AssetManager.
- Replaced the tree/prop placeholder geometry with imported meshes where the asset loads successfully.
- Added a terrain river bed, animated water ribbon, village placement and a procedural low-poly kingdom keep with towers, flags and gate.
- Reduced prop density and added distance culling for the low-end Android target.

## 2026-12-25 — Rigged player
- Added the CC0 Quaternius Casual Male GLB and its source license.
- Implemented node hierarchy, inverse-bind matrices, selected Idle/Walk/Run tracks and quaternion interpolation.
- Added GPU skinning with a 64-matrix uniform buffer and per-mesh skin palettes.
- The runtime intentionally selects only neutral locomotion clips.

## 2026-12-25 — Village expansion
- Added CC0 country cabin, general store, windmill, farm gate and stone arch bridge GLB assets.
- Expanded the starter area with additional farm and village structures; added simple collision radii to solid buildings and props.
- Completed the model-path table for the expanded asset set.

## 2026-12-25 — RIVERBOUND controls and player revision
- Renamed the in-game title to RIVERBOUND and designed a dedicated Arabic start/pause menu and HUD.
- Added a drawn on-screen analogue joystick, right-side camera swipe, sprint, jump, sword attack and roll controls.
- Changed movement to camera-relative acceleration/deceleration and smoothed actor facing; selected Idle/Walking_A/Running_A based on actual speed.
- Replaced the casual placeholder character with an optimized KayKit Knight GLB (41 joints, embedded texture, locomotion clips) and selected helmet/cape/shield/sword attachments.
- Touch input is queued from the UI thread and applied on the render thread, so quality changes and world buffer rebuilds no longer call OpenGL from the Activity thread.
- Added balanced/high world detail setting.

## 2026-12-25 — Renderer recovery and opening-area enrichment
- Added a minimal GLES 3 emergency shader path and a GLSL ES 1.00 compatibility shader path after the full and safe shaders fail, with explicit renderer-mode logging.
- The emergency renderer still draws streamed terrain, imported textured GLB environment meshes, water and a clean fallback hero instead of stopping at the sky clear.
- Kept the full skeletal renderer as the preferred path; the simplified hero is selected only when a non-skeletal compatibility renderer is required by the device driver.
- Increased deterministic forest coverage slightly and added a scenic stream corridor with a waterfall, pond, cabin, bridge, gate and distant keep using the project's existing imported assets.
- No existing world systems, controls, actions, assets or quality settings were removed.

## 2026-12-25 — Medieval village model expansion
- Added six lightweight non-combat environment models from Quaternius Medieval Village Pack: a medieval house, inn, bell tower, market stand, well and wooden cart.
- The models are fetched at build time from a pinned source revision, validated as GLB files, and loaded through the existing model loader.
- Placed the new structures in the opening forest/river settlement to make the first explorable region feel like a populated fantasy village.
- Added source and CC0 1.0 licensing notes; no existing models or gameplay systems were removed.

## 2026-12-25 — Controls, camera and character animation polish
- Added a normalized analog-stick response curve with a 10% dead zone, improved acceleration for direction reversals, and raised walk/sprint top speeds while retaining water movement drag and collision handling.
- Split camera yaw/pitch into target and damped values; changed vertical orbit to a real spherical orbit so upward and downward swipes move the view in the expected direction.
- Added a 0.20-second local-pose crossfade between idle, walk, run and action states using quaternion interpolation for rotations.
- Adjusted locomotion playback rate to better follow movement speed and only select the run clip while sprint is held.
- Increased the hero render scale modestly and added mobile-friendly hemisphere ambient, diffuse and restrained specular lighting in the main GLES shader.
- All existing world chunks, GLB assets, gameplay actions, controls, streaming and fallback rendering paths remain in place.

## 2026-12-25 — Full knight animation set and shield guard
- Inspected the existing player GLB metadata: it contains 11 named clips and a 41-joint rig.
- Expanded the native animation loader to retain all 11 clips instead of discarding ranged reload/shoot, Blocking, Cheer, Death_A and Hit_A.
- Added a held shield-guard control that uses the authored Blocking clip, blends into/out of the pose and slows player movement while held.
- Kept existing attack, jump, roll, locomotion and world systems intact; unused reaction/emote clips remain loaded for later gameplay integration.

## Verification
- GitHub Actions Android build was triggered after the renderer and asset-loader changes. The latest status must be checked before claiming a successful build.
- No target-phone FPS, memory or thermal measurements are available yet.
- The character and world source changes are committed; an APK is not yet declared ready.

## Next
1. Verify the Android/NDK build and resolve any compiler or shader errors.
2. Check imported asset orientation/scale and character pose in a real rendering run.
3. Profile draw calls, frame time and memory on the Condor NOVA 60i.
4. Add instancing/LOD and improve terrain, water and lighting after profiling.


## 2026-12-25 — Wild Coast natural-world playtest
- Created an isolated `nature-realism-playtest` branch so the existing `main` release remains untouched.
- Replaced the rendered village/keep/road/river scene with a natural island terrain slice: rolling meadow, procedural mountain masses, shoreline falloff and a bounded walkable area.
- Added an animated full-screen sky shader with drifting cloud noise, a reusable animated ocean plane and wind-swaying grass blade meshes.
- Kept imported natural tree, bush and rock assets; legacy building assets remain in the repository but are no longer loaded into the scene.
- Switched the player loader to the rigged Casual Man GLB, added aliases for its Idle/Walk/Run clip names and removed the visible fallback primitive so a broken rig cannot appear as cubes.
- Simplified the mobile HUD to a left movement stick, right-side camera swipe, sprint, jump and pause. Camera-relative movement and the 3 x 3 chunk streamer remain.
- CI downloads the CC BY 4.0 human asset and checks the GLB header before building.

## Verification for Wild Coast
- Build and APK packaging must be checked in the pull-request Actions run.
- The external GLB download still needs CI confirmation.
- No gameplay rendering, touch feel, FPS, memory, thermal or battery measurements have been performed on the target phone.
- The scene is a mobile-friendly realistic-direction prototype, not photorealistic Red Dead Redemption fidelity.
