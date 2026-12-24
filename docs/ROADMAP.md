# PocketWorld3D roadmap

## Milestone 0 — renderer foundation
- [x] Android app shell and native C++ library
- [x] OpenGL ES 3 shader pipeline
- [x] Procedural terrain mesh and generated forest
- [x] Third-person follow camera and basic drag movement
- [x] CI workflow for debug APK

## Milestone 1 — playable world slice
- [ ] Replace placeholder geometry with original/licensed environment assets
- [ ] Add a visible third-person character and animation
- [ ] Add proper collision and grounded movement
- [ ] Add a touch joystick and camera region
- [ ] Add on-screen quality/performance settings

## Milestone 2 — streamed world
- [x] Split the terrain into independently owned chunks
- [x] Load nearby chunks and release distant chunks
- [x] Add basic near/far terrain mesh detail selection
- [x] Keep a fixed 3×3 chunk window with load/release log messages
- [ ] Add deterministic world seeds and save data

## Milestone 3 — content pipeline
- [ ] glTF 2.0 / GLB model import
- [ ] Material and texture pipeline with runtime format checks
- [ ] Skeletal animation and animation state machine
- [ ] Audio and interaction systems

## Device validation
Target device: Condor NOVA 60i, Android 13. The exact GPU capabilities and performance must be measured on-device. No FPS, temperature, or RAM guarantees are made until those measurements exist.
