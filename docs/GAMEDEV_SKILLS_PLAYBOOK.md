# RIVERBOUND — Native 3D Game Engineering Playbook

This project is a native Android game written in C++ with JNI, OpenGL ES 3.0 and a GLB/glTF asset loader. It is not a Unity or Godot project. The references below are used for transferable game-engine principles; engine-specific scripts are not copied into this codebase.

## GitHub Skills reviewed

- Android 3D Developer: https://github.com/ComeOnOliver/skillshub/tree/def8531e65114c0fca8fb8551c1871ee0eed705c/skills/tippyentertainment/skills/android-3d-developer
- 3D Games: https://github.com/sickn33/agentic-awesome-skills/blob/48e0c41310732af5a699763d7a98a7379ab304cb/skills/game-development/3d-games/SKILL.md
- Third-person movement and camera: https://github.com/SummerEngine/summer/blob/1980257964b815c852d20bcb4c90b565ec19d988/plugins/claude/skills/character-movement/references/movement-3d.md
- Character rig and animation pipeline: https://github.com/felvieira/claude-skills-fv/tree/b0cbfa3691006458ca76e324ceab8a1a0673fefa/skills/68-character-animation-3d

## Rules adapted to this project

### Player and camera
- Keep world translation and collision in the native gameplay controller; animation clips are visual poses unless root motion is deliberately implemented.
- Derive movement from the camera's flattened forward/right vectors and normalize diagonal input.
- Keep camera orbit yaw/pitch separate from the visual character heading.
- Smooth camera motion and character facing independently; avoid snapping the camera or skeleton between states.
- Use a small analog dead zone and a smooth response curve so touch jitter does not move the player.

### Character animation
- Keep the rigged GLB and its skin weights; do not replace the hero with placeholder geometry when the compatible skeletal renderer is available.
- Use in-place idle/walk/run clips and keep world displacement under controller ownership.
- Blend state transitions with quaternion interpolation; use a defined semantic clip map and validate missing clips explicitly.
- Add new jump/land/roll/action clips only when the target rig and exported GLB actually contain compatible clips; procedural poses must remain clearly separated from authored clips.

### Rendering and art direction
- Favor a coherent stylized-realistic look over photorealistic asset sizes that overwhelm the Condor NOVA 60i GPU.
- Improve visual depth through consistent material response, hemisphere ambient light, restrained specular highlights, fog and richer environment composition.
- Use simple collision proxies, distance culling, streamed chunks and LOD rather than expensive per-triangle physics or unbounded world loading.
- Reserve real-time shadows, high-resolution textures and extra dynamic lights for measured quality tiers; never assume they are free on mobile.

### Assets and licensing
- Keep imported GLB files and attribution/license notes together under `app/src/main/assets/models`.
- Prefer CC0 or another clearly compatible license; pin external source revisions used by CI downloads and validate downloaded files as GLB before packaging.
- Add new assets alongside existing ones; do not delete or silently replace existing models.

### Verification
- A successful GitHub Actions build proves compilation and packaging, not device rendering or frame rate.
- Check actual device appearance, touch feel, animation transitions, memory use and thermal behavior separately.
- Record measured results only; do not label unmeasured FPS or device compatibility as verified.

## Current engineering status
- Existing world streaming, river, village, castle, six additional medieval-village models, touch HUD, combat actions and player GLB are retained.
- Recent work adds camera damping/orbit, analog input shaping, faster responsive movement, skeletal animation crossfades and a restrained mobile lighting upgrade.
- Next quality steps should be additive: verify touch feel on the target phone, then improve character foot planting, camera obstruction handling, vegetation variation, asset LOD and texture quality one subsystem at a time.
