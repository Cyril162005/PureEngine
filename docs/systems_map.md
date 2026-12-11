# Actual-repo systems/subsystems map — PE-AUTO-002 (2026-12-11)

The ACTUAL state of the repo at HEAD `5870342` (+ uncommitted PE-AUTO-002
work). Planned work is never marked implemented. Statuses: ACCEPTED (owner),
IN PROGRESS, VERIFICATION, NOT STARTED.

## PureEngine Core
- Subsystems: engine_time.h (frame clock, scale/pause), math/ (Vec3/Mat4),
  lifecycle.h (spawn/kill), components.h, events.h, gamepad.h.
- Responsibilities: the frame loop's time and entity lifecycle primitives.
- Interfaces: free functions + small structs, header-only.
- Dependencies: none outside the std library.
- Status: **ACCEPTED** (Step 319/325). Tests: time_test, math_test,
  core_link_probe.
- Limits: none open.

## Entity / Scene / Persistence
- Subsystems: entity.h, scene.h + scene_persist.h/.cpp (v1/v2 formats),
  prefab.h + prefab_persist, components.
- Responsibilities: entity data, scene graph-lite (parentIndex), serialized
  scene/manager persistence, prefab templates.
- Interfaces: saveSceneToFile/loadSceneFromFile, manager variants; the
  optional meshRef field (35th) with the conditional writer contract
  (meshRef==0 -> 34-field row; !=0 -> 35-field).
- Dependencies: mesh3d_obj (mesh refs), tilemap (scene tilemap load).
- Status: **ACCEPTED** (Step 325, golden byte-identity). Tests:
  hostile_data_test persistence pins (P1-P4, B/B2/B3), the malformed-row pin,
  LevelPipelineConsumer.

## Render
- Subsystems: renderer.h (2D world pass, 3D debug path, mesh registry +
  scene-owned range, texture registry), shader.h, lighting.h, font.h,
  mesh3d.h.
- Responsibilities: all GPU draw; texture/mesh registries; the debug3d opt-in
  sandbox.
- Interfaces: drawWorld/drawEntity3D/drawTextString; registerMesh (refuses
  scene-owned ids); attachSceneMeshes (the only range commit); texture
  registry with core-slot guards.
- Dependencies: resources.h (texture bytes), glad, GLFW (window via
  window.h).
- Status: **ACCEPTED** (Step 341, limits L1-L8). Tests: checkDraw2DContract
  PINs 1-8, mesh registry/occlusion/depth/leak checks.

## Simulation
- Subsystems: physics.h (impulse resolve, swept/character/fixed), collision.h,
  simulation.h (chase/rotations), input.h (action map + bindings), audio.h
  (miniaudio), engine_time.
- Responsibilities: movement, collision response, input mapping, audio
  playback.
- Interfaces: applyPhysics, resolveCollision, updateCharacterController,
  keysForAction, audio volume/mute/slots.
- Dependencies: entity/components.
- Status: **ACCEPTED** (Step 348). Tests: 30+ checks; P3/P4/P5 mutation
  evidence. Limits: G1 (swept machinery zero production callers), G2 z-axis
  thin, G3/G4 device surfaces human-only.

## Track B — World/content
- Subsystems: tilemap.h (+tilemap_gen noise/fbm), scene management, prefab,
  hostile_data.h, events/console integration.
- Responsibilities: world data (tilemaps, scenes, hostiles), the console.
- Interfaces: loadTilemap/loadTilemapIntoScene, tilemap noise/fbm commands,
  scene_dump/scene_reload/meshassign.
- Dependencies: resources (not yet — see Integration notes), seed/noise.
- Status: **ACCEPTED** (Steps 359/360). Tests: tilemap pins + 8 fbm pins +
  legacy pins; the 358 smoke (map-changed/more-detail/game-runs = YES).

## Graphics assets (THIS MISSION'S AREA)
- Subsystems: resources.h (3-candidate probe, texture loaders, binary blob,
  cache, v1 pack pass-through, NEW v2 pack format), mesh3d_obj.cpp (OBJ
  loader).
- Responsibilities: acquisition of bytes/textures; the reason-code surface
  (PE-AUTO-001); the v2 pack format (PE-AUTO-002 — code complete, builds
  pending RAM).
- Interfaces: loadRgbTexture/loadRgbaTexture (GL name or 0 + reason
  overload), loadBinaryBlob(+Cached), loadPackEntry (v1), loadPackEntryV2
  (v2), buildPackV2 (writer), clearBinaryCache.
- Dependencies: stb_image (define-once in stb_impl.cpp), glad.
- Status: **IN PROGRESS** (PE-AUTO-002). Tests: resources_test (failure
  reasons, golden v1 pin, v2 battery — written, builds pending RAM). Limits:
  ReadError NOT PROVEN; GL success paths smoke-gated.

## Development / Tooling
- Subsystems: tools/editor0 (PureEditor0), the governance layer
  (governance/preflight.ps1 + .opencode/plugins/pe-governance).
- Responsibilities: editor-time scene editing; the agent enforcement gate.
- Interfaces: loadSceneForEditor, --selftest; the permission-evaluate hook
  (in-process gate).
- Dependencies: scene.h, the resource boundary (indirect).
- Status: **VERIFICATION** (PE-GOV-001/001E/002). Limits: shell writes bypass
  the gate; the pre-commit hook cannot spawn (Git lacks bash.exe); the
  empty-target deny is code-level only (no tool shape reaches it).

## Explicit non-goals still standing (2026-12-02 ruling Section 8)
Mini-Unreal/Godot drift; silent replacement of ACCEPTED interfaces; treating
the systems map as the immediate backlog; faking GL/context.

## Integration notes (PE-AUTO-002 Phase 3)
- Graphics consumes the resource boundary correctly (bytes -> GL names,
  caller-owned).
- Audio consumes PATHS via miniaudio's own 3-candidate probe (audio.h
  :143-160) — routing WAV bytes through the resource boundary would need a
  miniaudio memory-decoder refactor: an owner-decision-scale change, recorded
  and NOT done.
- World/Scene loaders (tilemap.h, scene_persist.cpp) predate the resource
  boundary and probe files independently — migration to loadBinaryBlob is a
  possible future additive task (queue candidate, not scheduled).
