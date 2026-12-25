# RIVERBOUND — Wild Coast architecture

## Runtime
- Android Java Activity provides the landscape HUD/menu, left analogue joystick, right-side camera swipe, sprint, jump and pause.
- C++ native runtime owns player movement, collision, chunk streaming and the OpenGL ES 3.0 renderer.
- cgltf loads embedded GLB geometry, skin weights, animation clips and textures through Android AssetManager; stb_image decodes embedded images.

## World
- The scene is a natural island with procedural rolling terrain and four mountain masses.
- Terrain height fades into a low coastal shelf; movement is bounded to the walkable island.
- A reusable animated ocean mesh follows the player and surrounds the island.
- A full-screen procedural sky shader renders a blue atmospheric gradient and drifting cloud noise.
- Grass is generated as small crossed blade triangles and sways in the vertex shader.
- Imported trees, bushes and rocks are streamed with the owning terrain chunk. Village, castle, road and river props are not loaded or rendered in this playtest.
- The 3 x 3 active chunk window and distant GPU-buffer release keep the world bounded.

## Player
- Current playtest player is `models/casual_man.glb`, a skinned humanoid with 17 joints and Idle/Walk/Run animation clips.
- The existing skinning system uses a 64-matrix palette, so this rig fits the current shader capacity.
- If the skeletal renderer or GLB fails, the playtest hides the player instead of drawing the old primitive placeholder.

## Controls and movement
- Left joystick movement is camera-relative and supports strafing.
- Right-side touch drag orbits a damped third-person camera.
- Sprint and jump remain as the only movement actions shown in the exploration HUD.
- Touch callbacks queue input; OpenGL and buffer operations stay on the render thread.

## Performance and limitations
- The active scene uses a bounded 3 x 3 chunk window, distance-culling for props, and a single reusable ocean mesh.
- Terrain, grass, cloud and water effects are procedural and intentionally bounded for mobile.
- The imported trees and human model are licensed assets, not photogrammetry scans.
- The art direction is more naturalistic than the older low-poly fantasy scene, but is not photorealistic or comparable to Red Dead Redemption.
- A successful CI build does not prove frame rate, thermal behavior, animation quality, or touch feel on a physical phone. Profile on the Condor NOVA 60i before increasing density.

## Player asset credit
- "Casual Man" by vinish.dev, CC BY 4.0. Full attribution is in `app/src/main/assets/models/ASSET_CREDITS.txt`.
