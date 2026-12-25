# RIVERBOUND architecture

## Runtime
- Android Java Activity: landscape screen, HUD/menu, joystick, camera swipe, sprint and jump inputs.
- C++ native engine: player controller, terrain, chunk manager, collision and GLES3 renderer.
- Asset loader: Android AssetManager, cgltf GLB parser and stb_image embedded PNG/JPEG decoder.

## World
- 32 x 32 world-unit chunks and a bounded 3 x 3 active window.
- Center terrain grid 24 x 24 in balanced mode; outer chunks 14 x 14. High mode uses denser 30/18 grids.
- One missing chunk generated per frame. Distant terrain and water GPU buffers are released.
- Imported environment props use shared model buffers and distance culling.
- River bed, animated water ribbon, starter village buildings, two bridge styles, waterfall and pond.

## Player
- Optimized KayKit Knight character with one 41-joint skin and an embedded texture atlas.
- The GLB contains Idle, Walking_A and Running_A clips; the renderer selects by horizontal movement speed.
- A small list of unskinned attachments (helmet, cape, round shield, one-handed sword) is rendered through their animated bone-parent transforms.
- GPU skinning uses a 64-matrix uniform-buffer palette.

## Controls and movement
- Left virtual joystick updates analogue movement axes continuously.
- Movement is camera-relative. Right-side swipe queues camera yaw/pitch changes.
- Actor heading follows velocity smoothly; while standing, camera orbit also turns the actor heading.
- Sprint scales the target speed. Jump applies vertical velocity and gravity.
- Horizontal acceleration/deceleration, river movement drag, tree/prop collision and camera follow.
- Touch callbacks only queue input. OpenGL buffer release/rebuild and renderer changes occur on the GL render thread.

## Visuals and limitations
- Textured low-poly environment, direction light, fog, animated water and quality toggle.
- No real-time shadow maps, instancing, full PBR pipeline, NPC AI, quest campaign, save system or rigid-body physics engine yet.
- Must profile on the target phone before raising the default detail levels.
