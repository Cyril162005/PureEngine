#include <glad/gl.h>
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <iostream>
#include <vector>   // Step 7: entities live in a std::vector
#include <algorithm> // Phase 2: std::min clamps the difficulty scale
#include <iomanip>   // Phase 3: fixed one-decimal-place formatting
#include <sstream>   // Step 75: ostringstream for the volume command echo
#include <fstream>   // Phase 4: high-score save file — the engine's FIRST disk write
#include <filesystem> // Phase 4: create savedata/ before saving, without ever throwing
#include <map>        // Step 58: animation clip library (name -> Animation)

// --- Step 5: The Math Layer ---
// Our OWN math code (src/math/), not an external library. Header-only:
// all logic lives in these two files, so the CMake build is unchanged.
#include "math/vec3.h"
#include "math/mat4.h"

// --- Step 7: The Object System ---
// Entities as data: one struct per game object, stored in a vector.
// Header-only like the math layer, so the CMake build stays unchanged.
#include "entity.h"

// --- Step 8: Collision Detection (AABB) ---
// The overlap ALGORITHM lives apart from the entity DATA (same
// data/system split as Step 7, at file level). Header-only: no
// CMakeLists.txt change.
#include "collision.h"

// --- Step 11 / Step 19: Scene/Level Structure ---
// The game-state enum: pure logic, header-only like entity.h and
// collision.h — no CMakeLists.txt change. Step 19 grew the same
// header into the game-state BOUNDARY: pure constexpr predicates and
// lookups (simulates, drawsWorld, clearColorFor) join the enum.
// The DISPATCH that uses them still lives in main.cpp, because it
// needs every piece of per-frame state (input flags, entities,
// camera, audio) in one place — and every transition carries side
// effects (resetGame, window close, clear-color toggle) that belong
// here. The boundary answers QUESTIONS about a state; main.cpp keeps
// the CONSEQUENCES.
#include "gamestate.h"

// --- Step 13: Renderer Module Boundary ---
// The engine's first SYSTEM boundary. Everything GPU-side that Steps
// 4-10 and Phases 3/5 grew directly inside this file — shader compile
// and link, uniform lookups, the triangle and text VAO/VBO pairs, all
// five textures, the entity draw loop, and the digit UI path — now
// lives in pe::Renderer (src/renderer.h). main.cpp OWNS the window,
// audio, entities, game state, camera position, projection, and the
// high score — frame timing moved to pe::FrameTime (src/engine_time.h) in
// Step 17; it asks the renderer to initialize once and to
// submit frames. Header-only like the math layer and entity.h — no
// CMakeLists.txt change. Every seam the continuation steps split
// out of it is now its own boundary: texture loading by Step 14
// (src/resources.h), camera state/math by Step 15 (src/camera.h),
// keyboard polling/edge detection by Step 16 (src/input.h),
// frame-time acquisition by Step 17 (src/engine_time.h), entity lifecycle
// operations by Step 18 (src/lifecycle.h), and the UI digit path by
// Step 21 (src/ui.h — glyph GL stays here, the numbers are formatted
// there).
#include "renderer.h"

// --- Step 15: Camera Module Boundary ---
// Camera STATE (position), the movement SPEED, the reset-to-origin,
// the movement application, and BOTH matrices (the lookAt view and
// the balance-tuned orthographic projection) moved out of this file
// and out of the renderer into pe::Camera (src/camera.h). main.cpp
// still OWNS the PLAYING-only movement gate and hands the camera
// plain direction data — the KEY POLLING itself moved to the input
// boundary in Step 16 (src/input.h). Header-only like every project
// module: no CMakeLists.txt change, and camera.h never touches GLFW.
#include "camera.h"

// --- Step 16: Input Module Boundary ---
// Every glfwGetKey LEVEL read (ESC, SPACE, WASD, arrows) and the
// ESC/SPACE EDGE detection — including the previous-frame snapshot
// that edges require — moved out of this file into pe::Input
// (src/input.h). What STAYS here: glfwPollEvents() and the window
// lifecycle (shouldClose/setWindowShouldClose), and the ENTIRE state
// switch — the meaning of each key in each state. The boundary hands
// booleans in; main.cpp decides. Header-only: no CMakeLists.txt
// change. Raw GLFW key codes cross the boundary — no enum, no
// action mapping.
#include "input.h"

// --- Step 17: Time/Timestep Boundary ---
// Frame-time ACQUISITION moved out of this file into pe::FrameTime
// (src/engine_time.h): the previous-timestamp state, the pre-loop seed, the
// once-per-frame glfwGetTime() read, current-minus-previous, the
// timestamp advance, and the float conversion. What STAYS here: what
// the seconds MEAN — survivalTime, the difficulty scale, the timer
// display, the high score, and the PLAYING-only simulation gate.
// The boundary is ticked at the SAME position the old code sampled
// (top of the loop body, before glfwPollEvents), so every delta
// still spans the entire previous frame. Header-only: no
// CMakeLists.txt change. glfwGetTime() is now exclusive to time.h.
#include "engine_time.h"

// --- Step 319: the shared window/GL bootstrap (pe::bootWindow owns the
// Step 171 sequence; the failure cleanup is inside the helper). ---
#include "window.h"

// --- Step 18: Entity Lifecycle Boundary ---
// Entity CREATION and RESET-RESTORATION moved out of this file into
// free functions in pe (src/lifecycle.h): buildInitialEntities()
// carries the six constructions in their exact order and values,
// resetEntities() carries the snapshot assignment, and
// flagsForCount() carries the collision-flag sizing expression.
// What STAYS here: the collections themselves (entities,
// initialEntities, colliding), resetGame()'s one-block atomicity and
// its call policy, and everything entities MEAN — player/scenery/
// hostile roles, the chase, the catch test, texture assignment. No
// manager, no container ownership, no spawning or destruction
// machinery: the engine has never added or removed an entity at
// runtime, and restoration IS its removal semantics. Header-only:
// no CMakeLists.txt change.
#include "lifecycle.h"
#include "animation_data.h"  // Step 58: clip library load (game-owned map)

// --- Step 20: Audio Boundary ---
// Every miniaudio MECHANISM moved out of this file into pe::Audio
// (src/audio.h): the engine init, the 3-candidate beep.wav probe,
// the four-slot pool clone, the ONE shared round-robin cursor, the
// rewind-if-busy playback, and the slots-then-engine teardown.
// What STAYS here: the DECISIONS — when a beep happens (the
// collision-edge test, the catch), that a failed init is fatal (same
// policy as renderer.init()), and the teardown ordering relative to
// window/GLFW. Same asset, same trigger semantics: the collision
// beep and the GAME_OVER beep still rotate through the same four
// slots via one cursor. Header-only: no CMakeLists.txt change.
#include "audio.h"

// --- Step 21: UI Rendering Boundary ---
// The thinnest boundary in the engine (B5-A ruling). What moved
// here: the one-decimal number formatting shared by both HUD rows,
// the two layout constants (timer row -5.75, 4.05; record row
// -5.75, 3.2), and the two-call draw sequence in its established
// order — current run first, all-time record second. What STAYS
// here: ALL glyph GL (text VAO/VBO, font atlas, shader program,
// blending) stays in pe::Renderer; the DISPLAY GATE (the HUD shows
// in every non-menu state) stays in this file; and the numbers
// themselves (survivalTime, highScore) plus the high-score SAVE
// FILE's own formatting stay here too — persistence is not UI.
// No letters, no menus, no widgets, no layout system.
// Header-only: no CMakeLists.txt change.
#include "ui.h"

// --- Step 120: Prefab/Template System ---
// Entity configuration templates: Prefab struct, loadPrefab(),
// instantiatePrefab(). Header-only.
#include "prefab.h"

// --- Step 131: explicit resources include for the blob console command ---
// resources.h was already transitive here (via renderer.h:64); the blob
// command names the boundary directly, matching the include-block style.
#include "resources.h"

// --- Step 132: component helpers for the health console commands ---
// components.h was not previously included here (test-only until now);
// the health/damage/heal commands name the boundary directly.
#include "components.h"

// --- Step 22: World/Game Separation (simulation mechanics) ---
// Three pure MECHANICS moved out of this file into free functions in
// src/simulation.h: the rotation update (advanceRotations), the
// hostile chase (chasePlayer), and the scenery collision scan
// (scanSceneryCollisions). What STAYS here: the complete frame-order
// chain — timer -> rotation -> difficulty -> chase -> collision
// rebuild -> collision scan -> edge detection -> catch — and every
// gameplay side effect on it: the timer accumulation, the difficulty
// calculation, the colliding-vector rebuild from zero, the edge
// detection, the audio trigger, the catch decision, the state flip,
// the high-score write. The helpers take data, move it, return
// nothing — no scheduler, no pipeline, no run() wearing an
// architectural hat. Header-only: no CMakeLists.txt change.
#include "simulation.h"
#include "tilemap.h"    // Integration sprint: arena collision geometry + tile entities
#include "tilemap_gen.h"  // Step 352: the noise->tilemap generator (the one console consumer)
#include "scene.h"      // Integration sprint: SceneManager owns the arena entity lists
#include "scene_mesh_attach.h"  // Step 362: shared mesh attachment helper
#include "events.h"     // Integration sprint: collision/scene-change bus
#include "console.h"    // Integration sprint: runtime debug console (typed, drawn)
#include "gamepad.h"    // Integration sprint: stick movement + button edges
#include "particles.h"  // Integration sprint: catch-burst particles
#include "lighting.h"   // Step 79: point light state
#include "mesh3d.h"     // Step 202: unit cube for the opt-in debug3d trigger

// --- Step 9: Audio Playback ---
// miniaudio — a single-file audio library fetched by CMake via
// FetchContent (same pattern as GLFW). Unlike our math/entity/
// collision code, audio touches OS audio devices and hardware
// buffers; that is the one layer we deliberately do NOT write
// ourselves. The CMake target 'miniaudio' compiles the library as
// a static lib and exports its include path. Step 20: main.cpp no
// longer includes it directly — only src/audio.h does now.

// Step 13 moved every stb_image call into src/renderer.h, and Step 14
// moved them ONCE MORE into src/resources.h (the resource-loading
// boundary — the one place that still decodes images); the
// implementation translation unit remains src/stb_impl.cpp, exactly
// as Step 10 established.

/**
 * Step 1: Window + Context Creation
 * Goal: Open a window and create a valid OpenGL context.
 *
 * Step 2: Render Loop — Delta Time Tracking
 * Goal: Measure how long each frame takes (delta time), so future
 *       movement and physics systems can run at a consistent speed
 *       regardless of the frame rate.
 *
 * Step 3: Input Handling
 * Goal: Poll the keyboard inside the loop. ESC closes the window;
 *       SPACE toggles the clear color between black and dark blue
 *       (one toggle per press, not per held frame).
 *
 * Step 4: Draw One Shape
 * Goal: Render a triangle through a basic shader program, proving
 *       the full GPU pipeline works: vertex data -> vertex shader ->
 *       rasterization -> fragment shader -> framebuffer.
 *
 * Step 5: Math Layer
 * Goal: Transform geometry with our own math code. A Mat4 built on the
 *       CPU (rotation driven by deltaTime) is uploaded to the vertex
 *       shader as a uniform every frame, and the triangle visibly rotates.
 *
 * Step 6: Sprite/Mesh Rendering + Camera
 * Goal: Objects live in WORLD space and a camera decides what is visible.
 *       Each instance gets its own model matrix; a view matrix (camera
 *       position, moved with WASD) and an orthographic projection matrix
 *       are combined as projection * view * model and uploaded per draw.
 *
 * Step 7: Basic Object/ECS System
 * Goal: Entities are DATA, not hardcoded per-object blocks. Each triangle
 *       instance is a pe::Entity struct (position, rotation, scale) in a
 *       std::vector; ONE update loop and ONE draw loop process all of
 *       them — adding an entity is a push_back, never new code.
 *
 * Step 8: Collision Detection (AABB)
 * Goal: Detect when two entities overlap using axis-aligned bounding
 *       boxes. The player drives entities[0] with the ARROW keys into
 *       the others; overlapping entities turn red via a per-draw color
 *       uniform. The overlap test is constexpr and static_assert-proven.
 *
 * Step 9: Audio Playback
 * Goal: A sound FILE loads and plays on trigger — audible proof. One
 *       short WAV (assets/beep.wav) is loaded at startup through
 *       miniaudio; it plays exactly on the EDGE where collision starts
 *       (not-colliding -> colliding), never every frame while overlap
 *       continues — the same edge-detection principle as Step 3's SPACE.
 *
 * Step 10: Asset Loading
 * Goal: Textures load from FILES instead of hardcoded data. A PNG
 *       (assets/checker.png) is decoded by stb_image, uploaded to a GL
 *       texture object, and sampled in the fragment shader through UV
 *       coordinates added to the vertex data. Two Step 9 seams are
 *       refactored first: collision-edge detection becomes per-entity
 *       (previous colliding VECTOR, not a scalar), and playback uses a
 *       round-robin POOL of ma_sound instances instead of one.
 *
 * Step 11: Scene/Level Structure
 * Goal: The engine can LOAD, HOLD, and SWITCH between distinct game
 *       states. A pe::GameState enum (MENU / PLAYING / PAUSED) and ONE
 *       current-state variable drive a single dispatch point: what a
 *       key MEANS, whether the world SIMULATES, and what gets DRAWN
 *       all branch on the state. MENU is a plain dark-purple screen
 *       (no text system exists yet) — SPACE starts, ESC quits.
 *       PLAYING is Steps 1-10 untouched; ESC pauses. PAUSED freezes
 *       the scene (drawn every frame, simulated on none); ESC resumes,
 *       SPACE returns to the menu. Starting from the menu RESETS the
 *       world to its initial data snapshot.
 *
 * Step 12: Game Logic Layer
 * Goal: Franchise gameplay on top of everything — the v1 game loop.
 *       A fifth entity, the HOSTILE, chases the player every PLAYING
 *       frame (normalize(player - hostile) * speed * dt, reusing only
 *       Step 5 math). Touching it ends the run: a new GameState
 *       GAME_OVER freezes the scene on a dark-red screen and prints
 *       the survival time (deltaTime accumulation, Step 2's pattern)
 *       to the console. SPACE returns to the menu; the next SPACE
 *       resets everything via Step 11's resetGame(). All Steps 1-11
 *       behavior — spinning triangles, camera, tint, beep, pause — is
 *       additive-adjacent and untouched.
 *
 * Game Build Phase 1: Multiple Hostiles
 * Goal: Three hostiles instead of one — added purely as DATA (two more
 *       push_backs before the initial snapshot), each with its own
 *       chase speed and spin as per-entity data (Step 7's pattern).
 *       The chase becomes a loop over the hostile range; the catch
 *       test becomes a loop where ANY overlap ends the run identically
 *       to v1. The 3-entity scenery loop and resetGame() are untouched
 *       — the snapshot/restore pattern absorbs the new entities for
 *       free. Reuse before you build new.
 *
 * Balance tuning (post-Phase 1, not a phase): feel fixes.
 * Goal: (1) WIDER ARENA — the ortho box widens from (-4..4, -3..3) to
 *       (-6..6, -4.5..4.5). Still 4:3 (12:9 = 800:600), so nothing
 *       stretches; a world unit simply covers fewer pixels. (2)
 *       TIGHTER HOSTILE HITBOXES — the three hostiles pass explicit
 *       halfExtents (0.5, 0.5) instead of the default 0.7071
 *       rotation-safe bound: Step 8's bound exists so spinning SCENERY
 *       has no blind spot at any angle, a guarantee a chasing hostile
 *       does not need; a kill box matched to the triangle's base
 *       half-width makes visible contact and actual death agree.
 *       Player and scenery hitboxes stay untouched at 0.7071.
 *
 * Game Build Phase 2: Difficulty Scaling
 * Goal: Existing hostiles get FASTER the longer you survive — no new
 *       entities, no vector growth. The chase loop multiplies each
 *       hostile's base speed by a difficulty scale derived from Step
 *       12's survivalTime (1 + t*0.01, capped at 1.33, so the fastest
 *       hostile tops out at 2.394 < the player's 2.5 — 'avoidable by
 *       construction' holds at any run length). Each hostile carries
 *       its own base speed in Entity::moveSpeed; the scale is recomputed
 *       every frame and
 *       resetGame() needs zero changes.
 *
 * Game Build Phase 3: On-Screen Text (Score/Timer Display)
 * Goal: The engine's FIRST new capability since Step 12 — digit-only
 *       bitmap text, the smallest real slice of text rendering. An
 *       in-tree script (make_font.ps1, same discipline as the checker
 *       and beep generators) rasters 5x7 dot-matrix patterns for
 *       0-9 and '.' into a transparent 176x16 RGBA atlas (eleven
 *       16x16 cells). Every frame the survival timer formats to one
 *       decimal place; each character draws as a textured QUAD whose
 *       UVs select its atlas cell — SAME shader program, SAME vertex
 *       layout, SAME texture-sampling path as the world (Step 4's
 *       pipeline, Step 10's sampling), no second render system. The
 *       one architectural first: UI quads skip the CAMERA matrix —
 *       projection * model with no view — so the number stays fixed
 *       to the window while the world pans. Blending turns ON for
 *       text only; every world pixel renders exactly as before.
 *
 * Game Build Phase 4: Scoring Beyond Survival Time
 * Goal: Survival time REMAINS the score metric — the phase's ruling.
 *       What changes is PERSISTENCE: the best survival time must
 *       outlive the process. The engine's first disk-WRITE capability
 *       (Steps 9/10 only READ pre-made assets): a plain-text file,
 *       savedata/highscore.txt, holding one decimal number. At startup
 *       it is probed through the SAME 3-candidate CWD pattern as the
 *       assets — but a missing save is the normal first-run case
 *       (default 0.0), never a hard failure like a missing asset. On
 *       GAME_OVER a strict new record updates the in-memory high score
 *       FIRST (the display is always right even if disk I/O fails) and
 *       then writes the file — checked open AND checked output; a
 *       failed save logs a warning and never crashes. The record
 *       displays as a second number one row below the live timer,
 *       through Phase 3's exact font/quad pipeline — zero new
 *       rendering mechanics.
 *
 * Game Build Phase 5: Content Pass
 * Goal: The Step 4-10 placeholder checkerboard gives way to a
 *       PER-ENTITY-TYPE look — the seam Step 12's comment deliberately
 *       deferred. Three 16x16 RGB textures generated IN-TREE by
 *       make_textures.ps1 (same hand-written PNG machinery as the
 *       checker): warm green for the PLAYER, steel blue for SCENERY,
 *       crimson for HOSTILES — threat readable from decoration at a
 *       glance. The draw loop selects one of them per entity index;
 *       no shader, sampler, or pipeline change. One palette rule:
 *       every color keeps red-channel content, because the Step 8
 *       collision tint MULTIPLIES the texel by (1,0,0) — a texture
 *       with zero red would render black on collision. The checker
 *       stays loaded (legacy asset, sampled by no entity anymore).
 *
 * Step 13: Renderer Module Boundary
 * Goal: The engine's first SYSTEM boundary. Everything GPU-side —
 *       the Step 4 shader, the Step 5/8 uniform locations, the two
 *       VAO/VBO pairs, all five textures (checker legacy, the three
 *       Phase 5 entity textures, the Phase 3 font atlas), the Step 7
 *       entity draw loop with its Phase 5 per-entity texture select
 *       and Step 8 collision tint, and the Phase 3/4 screen-space
 *       digit path — moves OUT of this file into pe::Renderer
 *       (src/renderer.h, header-only like entity.h: no CMake change).
 *       main.cpp now initializes the renderer once, selects the
 *       state-dependent clear color, and submits frames through
 *       three calls (clear / drawWorld / drawDigitString). What
 *       stays: the window, audio, entities, state machine, input,
 *       simulation, camera position, projection, timer, high score.
 *       The relocation is byte-compatible — same shader sources,
 *       same vertex layout, same sampling parameters, same tint
 *       values, same digit layout constants — so every visual
 *       result of Steps 1-12 and Phases 1-5 is preserved. One
 *       incidental fix on a fatal error path: renderer-init failure
 *       now uninitializes audio before window teardown, matching the
 *       discipline the texture-load failure paths always had.
 *
 * Step 14: Resource Loading Boundary
 * Goal: Separate asset loading from the renderer. The load/upload
 *       patterns the renderer inherited (the RGB pattern extracted
 *       in Phase 5, and the RGBA font-atlas block from Phase 3) move
 *       into src/resources.h as two free functions — pe::loadRgbTexture
 *       and pe::loadRgbaTexture — same 3-candidate CWD path probe,
 *       same forced-channel stbi_load, same CLAMP_TO_EDGE + LINEAR
 *       sampling, same RGB/RGBA upload, same 0-on-failure contract.
 *       Ownership is unchanged: the renderer keeps all five texture
 *       names and deletes them in destroyAll(). Header-only, zero
 *       CMake change, zero asset change, zero visual change expected.
 *       No cache or asset database — the blueprint rules them out
 *       until the project gains more assets. No gameplay or
 *       rendering behavior is touched at all: main.cpp sees none of
 *       this directly.
 *
 * Step 15: Camera Module Boundary
 * Goal: Separate camera state and camera math from game logic and
 *       render submission. src/camera.h gains pe::Camera owning the
 *       position (starts at the origin), the 3.0 units/second speed,
 *       reset(), move(direction, dt), the lookAt view (target =
 *       position + (0,0,-1), up (0,1,0)), and the once-built
 *       orthographic(-6, 6, -4.5, 4.5, -1, 1) projection. main.cpp
 *       replaces the cameraPos/cameraSpeed/projection locals, routes
 *       WASD through camera.move (KEY POLLING stays here), resets
 *       through camera.reset(), and feeds camera.projection()/view()
 *       to the renderer. renderer.h's drawWorld now RECEIVES the view
 *       matrix and constructs nothing camera-related. Zero behavior
 *       change: same values, same arithmetic order, same per-frame
 *       view rebuild cadence. No GLFW in camera.h.
 *
 * Step 16: Input Module Boundary
 * Goal: Separate keyboard polling and edge detection from
 *       state-specific game meaning. src/input.h gains pe::Input
 *       owning every glfwGetKey level read, the ESC/SPACE edge
 *       detection, and the previous-frame snapshot that edges need
 *       (single owner). main.cpp keeps glfwPollEvents() and the
 *       window lifecycle, reads booleans through the boundary, and
 *       keeps the ENTIRE state switch — what each key means in each
 *       state. Temporal order preserved exactly: poll events, read
 *       level + edges, switch consumes them, then input.update()
 *       stores the new previous-frame snapshot. One edge per physical
 *       press, even while held. No action mapping, no callbacks.
 *
 * Step 17: Time/Timestep Boundary
 * Goal: Separate frame-time acquisition from systems that consume
 *       delta time. src/engine_time.h gains pe::FrameTime owning the
 *       previous-timestamp state: start() seeds it pre-loop (the old
 *       lastFrameTime init), tick() reads glfwGetTime() once, computes
 *       current-minus-previous, advances the stored timestamp, and
 *       returns the float delta (Step 11's shared conversion,
 *       relocated). main.cpp calls tick() at the SAME top-of-loop
 *       position the old code sampled — before glfwPollEvents — so
 *       each delta still spans the entire previous frame. GAMEPLAY
 *       TIME MEANING stays here: survivalTime, difficulty scaling,
 *       timer display, high score, the PLAYING gate. No fixed
 *       timestep, no clamping, no accumulator, no frame limiter.
 *
 * Step 18: Entity Lifecycle Boundary
 * Goal: Make entity creation/reset/removal responsibility explicit
 *       without replacing the vector-based entity design. The six
 *       push_back constructions (exact order, exact values — the
 *       index conventions 0 = player, 1-2 = scenery, 3+ = hostiles
 *       are load-bearing) move into pe::buildInitialEntities(); the
 *       snapshot-restoration assignment moves into pe::resetEntities
 *       (the engine's only "removal" — it never erases or spawns at
 *       runtime); the collision-flag sizing becomes pe::flagsForCount.
 *       main.cpp keeps the collections, keeps resetGame() as ONE
 *       atomic block (now delegating only the entity restore), and
 *       keeps every game meaning: chase, catch, textures, states.
 *       No ECS, no registry, no container ownership, no invented
 *       lifecycle machinery. Free functions in src/lifecycle.h,
 *       header-only — no CMake change.
 *
 * Step 19: Game State Boundary
 * Goal: Separate state transitions and state-specific rules from
 *       unrelated engine systems without changing behavior. The
 *       existing gamestate.h gains pure constexpr helpers alongside
 *       the enum: simulates(state), drawsWorld(state), and
 *       clearColorFor(state, blueToggled) — the rules about a state,
 *       relocated whole (same values, same priority order). What
 *       STAYS here: the dispatch switch and every transition (they
 *       carry side effects — resetGame before the MENU->PLAYING flip,
 *       the window close flag, the clear-color toggle), the toggle
 *       flag itself, and all state meaning. The simple enum + one
 *       currentState variable model is preserved — no state stack, no
 *       scene graph, no transition tables, no callbacks.
 *
 * Step 20: Audio Boundary
 * Goal: Separate game events from direct miniaudio calls. src/audio.h
 *       gains pe::Audio owning the mechanism: ma_engine init, the
 *       3-candidate beep.wav probe, the four-slot pool clone, the ONE
 *       shared round-robin cursor, rewind-if-busy playback via
 *       playNext(), and the slots-then-engine shutdown(). main.cpp
 *       keeps the decisions: the collision-edge test and the catch
 *       decide WHEN a beep happens, a failed init stays fatal (same
 *       policy as renderer.init()), and window/GLFW teardown order
 *       stays here. Trigger semantics preserved exactly — the
 *       collision beep and the GAME_OVER beep advance the SAME
 *       cursor, so they keep rotating through the same four slots.
 *       No volume controls, no streaming, no second asset, no sound
 *       naming system. Header-only — no CMake change.
 *
 * Step 21: UI Rendering Boundary
 * Goal: Give the HUD's number formatting and layout one named home.
 *       src/ui.h gains formatDecimal1() (the shared fixed-one-decimal
 *       rule), the layout constants (timer row at (-5.75, 4.05),
 *       record row at (-5.75, 3.2)), and drawHud() — the two-call
 *       sequence, current run first, record second. ALL glyph GL
 *       stays in pe::Renderer (B5-A): ui.h owns no GL objects at
 *       all, it formats DATA and hands it to the renderer's glyph
 *       path. The display gate (HUD in every non-menu state) and the
 *       high-score save file's formatting stay in main.cpp. No
 *       letters, no menus, no widgets, no layout system.
 *       Header-only — no CMake change.
 *
 * Step 22: World/Game Separation (simulation mechanics)
 * Goal: Extract the pure mechanics out of the PLAYING branch without
 *       touching the frame order. src/simulation.h gains three free
 *       functions: advanceRotations() (the per-entity rotation loop),
 *       chasePlayer() (the hostile pursuit loop, zero-length guard
 *       included, speeds handed in as the raw const float[3]), and
 *       scanSceneryCollisions() (the unique-pair scan over the
 *       original three, both flags set on overlap). main.cpp keeps
 *       the complete chain — timer -> rotation -> difficulty ->
 *       chase -> collision rebuild -> collision scan -> edge
 *       detection -> catch — plus every side effect: timer, difficulty,
 *       flag rebuild, edge detection, audio trigger, catch decision,
 *       state flip, high-score write. No scheduler, no pipeline,
 *       no execution order inside the boundary — the order is the
 *       game's meaning and stays here.
 *       Header-only — no CMake change.
 */

// --- Step 5: Compile-time sanity tests for the math layer ---
// static_assert conditions are evaluated BY THE COMPILER. If any line of
// our math were wrong in a way visible at compile time, the build would
// fail with a clear message — math errors caught before the program even
// runs. These are tests that cost nothing at runtime.
static_assert(pe::Vec3(1.0f, 2.0f, 3.0f) + pe::Vec3(4.0f, 5.0f, 6.0f) == pe::Vec3(5.0f, 7.0f, 9.0f),
              "Vec3 addition is broken");
static_assert(pe::Vec3(1.0f, 0.0f, 0.0f).dot(pe::Vec3(0.0f, 1.0f, 0.0f)) == 0.0f,
              "Vec3 dot product is broken");
// The 4th column of a translation matrix must hold the offset itself.
static_assert(pe::Mat4::translation(pe::Vec3(3.0f, 4.0f, 5.0f)).m[3][1] == 4.0f,
              "Mat4 translation builder is broken");
// Identity must transform a point into exactly itself.
static_assert(pe::Mat4().transformPoint(pe::Vec3(2.0f, 3.0f, 4.0f)) == pe::Vec3(2.0f, 3.0f, 4.0f),
              "Mat4 identity/transformPoint is broken");
// A translation applied through transformPoint must shift the point.
static_assert(pe::Mat4::translation(pe::Vec3(1.0f, 1.0f, 1.0f)).transformPoint(pe::Vec3(1.0f, 2.0f, 3.0f)) == pe::Vec3(2.0f, 3.0f, 4.0f),
              "Mat4 translation transform is broken");
// --- Step 6 additions: prove the orthographic projection at compile time ---
// The corners of the ortho box must land EXACTLY on the clip-cube corners.
// The box below was chosen so every intermediate value is exactly
// representable in float (scales 0.5 and 1.0) — static_assert compares
// floats with ==, so the test values must be exact, no rounding luck.
// transformPoint is safe to use here: orthographic preserves w = 1, so the
// skipped perspective divide is a genuine no-op for this matrix.
static_assert(pe::Mat4::orthographic(-2.0f, 2.0f, -1.0f, 1.0f, -1.0f, 1.0f).transformPoint(pe::Vec3(2.0f, 1.0f, 0.0f)) == pe::Vec3(1.0f, 1.0f, 0.0f),
              "Mat4 orthographic projection is broken");
static_assert(pe::Mat4::orthographic(-2.0f, 2.0f, -1.0f, 1.0f, -1.0f, 1.0f).transformPoint(pe::Vec3(-2.0f, -1.0f, 0.0f)) == pe::Vec3(-1.0f, -1.0f, 0.0f),
              "Mat4 orthographic projection is broken");
// --- Step 8 additions: prove the AABB overlap test at compile time ---
// Two identical unit boxes at the same center: maximally overlapping.
static_assert(pe::aabbOverlap(pe::Vec3(0.0f, 0.0f, 0.0f), pe::Vec3(1.0f, 1.0f, 0.0f),
                              pe::Vec3(0.0f, 0.0f, 0.0f), pe::Vec3(1.0f, 1.0f, 0.0f)),
              "AABB overlap: concentric boxes must collide");
// Gap on the X axis alone kills the collision — even with Y ranges
// fully shared. This is the test that catches the classic AND->OR bug.
static_assert(!pe::aabbOverlap(pe::Vec3(3.0f, 0.0f, 0.0f), pe::Vec3(1.0f, 1.0f, 0.0f),
                               pe::Vec3(0.0f, 0.0f, 0.0f), pe::Vec3(1.0f, 1.0f, 0.0f)),
              "AABB overlap: X gap must prevent collision");
// Mirror image: gap on the Y axis alone must also prevent it.
static_assert(!pe::aabbOverlap(pe::Vec3(0.0f, 3.0f, 0.0f), pe::Vec3(1.0f, 1.0f, 0.0f),
                               pe::Vec3(0.0f, 0.0f, 0.0f), pe::Vec3(1.0f, 1.0f, 0.0f)),
              "AABB overlap: Y gap must prevent collision");
int main() {
    // 1-5. The shared window/GL bootstrap (Step 319: pe::bootWindow owns the
    // Step 171 sequence - init, the 3.3 Core hints, create, context, glad
    // load - with the failure cleanup inside; the caller keeps the return
    // code and owns the window + the GLFW session on success).
    const pe::WindowBoot boot = pe::bootWindow(800, 600, "PureEngine - Step 1", "PureEngine");
    if (!boot.ok) {
        return -1;
    }
    GLFWwindow* window = boot.window;

    // --- Step 9 / Step 20: Audio engine + sound loading (one-time setup) ---
    // The MECHANISM — ma_engine_init, the 3-candidate CWD probe for
    // assets/beep.wav, decoding into slot 0, cloning the known-good
    // path into slots 1-3 — moved whole into pe::Audio::init()
    // (src/audio.h). The DECISIONS stay here: a failed init is FATAL
    // (same policy as renderer.init() below), and only the window/GLFW
    // teardown belongs to main.cpp — audio.init() has already cleaned
    // up any partial allocation before returning false.
    pe::Audio audio;
    if (!audio.init()) {
        std::cerr << "Failed to initialize audio (miniaudio engine or assets/beep.wav)" << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    // Step 119: music loop — attempt to start on MENU entry. Graceful
    // path: a missing file or dead engine returns false and the game
    // continues silently; the state is queryable via audio.isMusicLoaded().
    const bool musicStarted = audio.playMusicLoop("music_loop.wav", true);
    (void)musicStarted;
    // Step 80 proof: beep quieter (0.5), events remain full — master*sfx*perSound
    audio.setVolume(pe::Sound::Beep, 0.5f);

    // --- Step 10 REFACTOR (Step 9 seam #1): per-entity edge state ---
    // Step 9 collapsed every collision into ONE scalar flag, so a NEW
    // overlap starting while another was already active fired no sound
    // (the global level never dropped to false). The fix tracks the
    // previous frame's full collision VECTOR — one entry per entity —
    // so each entity's 0->1 transition is its own edge. Declared empty
    // here (entities don't exist yet); sized on first use in the loop.
    std::vector<char> wasColliding;

    // --- Step 11: Game state (before the loop) ---
    // ONE variable holds which state the engine is in. Every per-frame
    // decision — what input means, whether the world updates, what gets
    // drawn — dispatches on it from a single point below. The engine
    // boots to the MENU, not straight into gameplay.
    pe::GameState currentState = pe::GameState::MENU;
    // --- Step 16: ESC/SPACE edge state moved to the input boundary ---
    // The old escWasPressedLastFrame bool lived here; the previous-frame
    // snapshot each edge needs now lives inside pe::Input (declared
    // below, before the loop), with a single owner.

    // --- Step 2 / Step 17: Frame-time seed (before the loop) ---
    // glfwGetTime() returns the number of seconds (as a high-resolution double)
    // that have elapsed since glfwInit() was called. It is a monotonic clock,
    // perfect for measuring intervals between frames. Step 17 moved the
    // previous-timestamp STATE and its seeding into pe::FrameTime: start()
    // runs ONCE, before the loop, so the very first frame has a valid
    // reference point to subtract from. Without this initialization, the
    // first frame's delta would be garbage (uninitialized memory),
    // potentially producing a huge or negative value.
    pe::FrameTime frameTime;
    frameTime.start();

    // --- Step 3: Input State Setup (before the loop) ---
    // Tracks which clear color is currently active. false = black (the
    // Step 1/2 default), true = dark blue. SPACE toggles this flag.
    bool clearColorIsBlue = false;
    // Step 37: transient catch flash — same edge event that triggers
    // the collision beep. A very short 1-2 frame pulse keeps the visual
    // hit feedback synced with the audio cue without introducing a new
    // rendering abstraction or shader work.
    int collisionFlashFrames = 0;
    // Step 42: TEMPORARY debug overlay — F1 toggles AABB wireframes on
    // top of sprites to visually confirm whether the Step-37 collision
    // perception is a real bug or just the sprite-vs-hitbox mismatch.
    bool debugHitboxes = false;
    // Step 16: the spaceWasPressedLastFrame bool that used to live here
    // moved into pe::Input. Why edges need memory is unchanged:
    // glfwGetKey() only reports RIGHT NOW, so a held key would otherwise
    // look "pressed" every frame and fire hundreds of toggles per
    // second; comparing against the previous frame detects the exact
    // instant the key goes DOWN — one edge per physical press. That
    // comparison and its snapshot are now the boundary's job.

    // --- Step 13: Renderer initialization ---
    // Everything GPU-side that Steps 4-10 and Phases 3/5 used to create
    // directly in this file — shader compile and link, the 'transform'
    // and 'color' uniform lookups, the triangle VAO/VBO, the checker
    // texture, the three Phase 5 entity textures, the Phase 3 font
    // atlas plus text VAO/VBO, and the sampler-to-unit-0 bind — moved
    // into pe::Renderer::init() (src/renderer.h). The GL work is
    // byte-for-byte the same; what changed is OWNERSHIP. main.cpp
    // keeps the fatal-error DECISION and the non-rendering teardown
    // that follows it: the renderer already deleted every GL object it
    // had created before returning false, so here only audio, window,
    // and GLFW remain to clean up. (Honest note recorded in the
    // tracker: the OLD shader failure paths predated the audio-cleanup
    // discipline the texture paths established and leaked the audio
    // engine on a fatal exit; this path closes that.)
    pe::Renderer renderer;
    if (!renderer.init()) {
        // Step 20: audio teardown through the boundary — the renderer
        // already deleted its GL objects before returning false, so
        // here only audio, window, and GLFW remain to clean up.
        audio.shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    // --- Step 237: the first real 3D mesh load (opt-in debug slot) ---
    // OBJ triangle soup from assets/ (the sample tetrahedron), loaded
    // ONCE at startup through the same 3-candidate probe every asset
    // uses. meshId 3 references it (meshid <index> 3 binds a live
    // entity); the debug3d drop KEEPS the cube (meshId 1) - the loaded
    // mesh is reachable opt-in via meshid, the sandbox look unchanged.
    // Missing file: a console note, the slot stays unset (meshId 3
    // falls back to the cube - never fatal).
    {
        std::vector<float> loadedMesh;
        const std::size_t meshFloats =
            pe::loadMeshFromObj("mesh_tetrahedron.obj", loadedMesh)
                ? loadedMesh.size() : 0;
        if (meshFloats > 0) {
            renderer.registerMesh(3, std::move(loadedMesh));   // Step 244: the registry
            std::cout << "[MESH] mesh_tetrahedron.obj loaded ("
                      << (meshFloats / 15) << " triangles) - meshid 3 draws it" << std::endl;
        } else {
            std::cout << "[MESH] mesh_tetrahedron.obj not found - meshid 3 falls back to the cube" << std::endl;
        }
    }
    // --- Step 251: the second loaded mesh (a distinct real OBJ, id >= 5) ---
    // A triangular prism from assets/ (the 3-candidate probe), loaded
    // ONCE at init into the registry at meshId 5 (the non-core zone,
    // the texture-slot convention; meshId 4 stays the tests' second
    // tetra id). Missing file: a console note, the slot stays unset
    // (meshid 5 falls back to the cube - never fatal). The per-face
    // planar UVs (245) and the textureId sampling (246) apply on this
    // path by construction (the registered path).
    {
        std::vector<float> wedgeMesh;
        if (pe::loadMeshFromObj("mesh_wedge.obj", wedgeMesh)) {
            renderer.registerMesh(5, std::move(wedgeMesh));
            std::cout << "[MESH] mesh_wedge.obj loaded - meshid 5 draws it" << std::endl;
        } else {
            std::cout << "[MESH] mesh_wedge.obj not found - meshid 5 falls back to the cube" << std::endl;
        }
    }

    // --- Step 58: animation clip library (game-owned, outlives entities) ---
    // Bare filename: loadAnimations() probes assets/ itself (hostile_data
    // pattern). The map lives in main scope so clip pointers stay valid
    // for the whole run; entities only borrow them (see animation.h).
    const std::map<std::string, pe::Animation> animations =
        pe::loadAnimations("animation_default.txt");

    // --- Step 7 / Step 18: Entities as DATA (before the loop) ---
    // Every triangle instance is one entry in this vector. The Step 5/6
    // globals rotationAngle/rotationSpeed no longer exist — that state
    // now lives INSIDE each entity, per instance. The current hostile
    // archetype starts as a tiny file-backed profile (hostile_data.h),
    // but the build order still belongs to pe::buildInitialEntities
    // (src/lifecycle.h) so the initial world remains a single named
    // responsibility. Roles (not vector positions) carry meaning:
    // systems find Player/Scenery/Hostile via roleId (ArcadeRole
    // values, game-defined) wherever each entity sits.
    const pe::HostileDefaults defaultHostileDefaults = pe::loadHostileDefaults("hostile_default.txt");
    const pe::HostileDefaults alternateHostileDefaults = pe::loadHostileDefaults("hostile_alt.txt");
    const pe::HostileDefaults* activeHostileDefaults = &defaultHostileDefaults;
    // --- Integration sprint: the SceneManager OWNS the arena entity lists ---
    // Step 64 adoption — the first real caller. Two scenes mirror the two
    // playable variants; ONLY scene storage is used below (no parallel
    // vector survives). These two loadScenes are the only structural
    // changes ever made, so scene addresses stay stable and a raw
    // active-scene pointer is safe (re-taken from currentScene() on every
    // switch regardless — belt and braces, never trust a pointer).
    pe::SceneManager sceneManager;
    sceneManager.scenes.reserve(8); // Step 107: prevent vector reallocation, keeps activeScene* valid
    sceneManager.scenes.reserve(8); // Step 107: prevent realloc for up to 8 scenes; re-take pointer after any structural change
    pe::loadScene(sceneManager, "arena");
    pe::loadScene(sceneManager, "arena_alt");
    // Initial placement, NOT a transition: take the arena address directly
    // (no switchTo, no SceneChanged event). The first real MENU->PLAYING
    // transition then correctly reports previous=-1. Both scenes exist, so
    // index 0 is the arena by construction order; re-taken on every switch.
    pe::Scene* activeScene = &sceneManager.scenes[0];
    activeScene->entities = pe::buildInitialEntities(*activeHostileDefaults);
    // --- Integration sprint: the arena tilemap (Step 63 adoption) ---
    // Real geometry, loaded once into the arena scene: rendered through a
    // second drawWorld below and used as STATIC player collision in
    // PLAYING (tiles never move — full correction lands on the player).
    // The alt scene keeps width == 0 (no tilemap): the optionality is
    // real, not asserted. An unreadable file degrades to "no tiles" via
    // loadTilemap's own fallback and the game stays fully playable.
    pe::loadTilemapIntoScene(*activeScene, "arcade_arena.txt");
    // F-04: tile cache — rebuild only on switch, not per-frame (Step 63 ruling stands)
    std::vector<pe::Entity> cachedTileEntities = pe::tilemapToEntities(activeScene->tilemap, 0, 3);
    std::vector<char> cachedTileClear(cachedTileEntities.size(), 0);
    // --- Step 58: assign clips BEFORE the snapshot (else resets wipe them) ---
    // First hostile dances: role lookup, never entities[0] (that's the
    // player). Step 106: also store clip name for rebuild keep.
    for (pe::Entity& entity : activeScene->entities) {
        if (entity.roleId == static_cast<int>(pe::ArcadeRole::Hostile)) {
            const auto clip = animations.find("walk_left");
if (clip != animations.end()) {
                entity.animationState.currentAnimation = &clip->second;
                entity.animationState.isPlaying = true;
                entity.currentClipName = "walk_left";
            }
            break;  // first hostile only (Step 58 scope)
        }
    }
    // --- Step 11: the INITIAL world, kept as DATA ---
    // A snapshot of the active scene's fresh entity list. Starting a game
    // from the menu restores it — reset is an ASSIGNMENT, not new code,
    // which is exactly what 'entities as data' (Step 7) was buying.
    // Refreshed on every scene switch (see activateScene), so it always
    // matches the active scene.
    std::vector<pe::Entity> initialEntities = activeScene->entities;
    // Collision flags hoisted OUT of the loop body (they lived inside
    // it in Steps 8-10). The PAUSED state still DRAWS the scene but
    // stops SIMULATING, so the last PLAYING frame's flags must survive
    // the pause (frozen tint). Rebuilt from zero every PLAYING frame.
    // Step 18: the sizing expression lives with creation in the
    // lifecycle boundary (pe::flagsForCount); main.cpp owns the buffer.
    std::vector<char> colliding = pe::flagsForCount(activeScene->entities.size());
    // --- Integration sprint: the event bus (Step 67 adoption) ---
    // Collision edges and scene switches publish here; the collision
    // audiovisual and the scene-change notice subscribe below. First real
    // emitter AND first real subscribers — the bus stops being inventory.
    pe::EventBus eventBus;
    eventBus.subscribe(pe::EventType::Collision, [&](const pe::GameEvent&) {
        audio.playNext();
        collisionFlashFrames = 6;
    });
    eventBus.subscribe(pe::EventType::SceneChanged, [](const pe::GameEvent& e) {
        std::cout << "scene changed: " << e.a << " -> " << e.b << std::endl;
    });
    // --- Integration sprint: gamepad edge memory + particle pool ---
    // Step 69 is snapshot-style: the GAME holds prev, compares per frame
    // (see the loop). Step 70's burst pool lives for the whole session:
    // spawned on catch, updated while the world is drawn-but-frozen too.
    pe::GamepadState prevPad;
    std::vector<pe::Particle> burst;

    // --- Step 6 / Step 15: Camera + Projection State (before the loop) ---
    // The camera's position IN WORLD SPACE, its movement speed, and
    // the once-built orthographic PROJECTION matrix. Step 15 moved all
    // three into pe::Camera: WASD shifts the position every frame via
    // camera.move(), the view matrix is rebuilt from it there, so the
    // whole scene appears to slide the opposite way — that IS camera
    // movement. The projection is the BALANCE-TUNED 12 x 9 box (4:3,
    // 66.7 px per world unit at 800x600 — see camera.h for the full
    // tuning note), built once; nothing about it changes per frame.
    pe::Camera camera;

    // --- Step 116: viewport / projection follows window size ---
    // Framebuffer resize keeps world proportions (vertical ±4.5 locked,
    // horizontal scales with aspect). 800×600 default is identical.
    glfwSetWindowUserPointer(window, &camera);
    glfwSetFramebufferSizeCallback(window, [](GLFWwindow* win, int w, int h) {
        glViewport(0, 0, w, h);
        auto* cam = static_cast<pe::Camera*>(glfwGetWindowUserPointer(win));
        if (cam) cam->onResize(w, h);
    });
    {
        int fw, fh;
        glfwGetFramebufferSize(window, &fw, &fh);
        camera.onResize(fw, fh);
        glViewport(0, 0, fw, fh);
    }

    // --- Step 16: the input boundary (before the loop) ---
    // ESC and SPACE are the only GAME keys with EDGE semantics, so they are
    // the only keys registered for previous-frame tracking (snapshot
    // starts all-false: before the program starts, nothing is pressed).
    // WASD and the arrows stay level-only reads — no tracking needed.
    // Integration sprint: the debug console needs edges for its whole
    // typeable set (GRAVE toggle, ENTER submit, BACKSPACE, A-Z, 0-9,
    // SPACE, PERIOD, MINUS), so those join the tracked list. Registration
    // is behavior-free — untracked keys simply report no edge — so the
    // pre-existing game edges are unaffected.
    pe::Input input{GLFW_KEY_ESCAPE, GLFW_KEY_SPACE, GLFW_KEY_2, GLFW_KEY_F1,
                     GLFW_KEY_GRAVE_ACCENT, GLFW_KEY_ENTER, GLFW_KEY_BACKSPACE,
                     GLFW_KEY_UP, GLFW_KEY_DOWN,
                     GLFW_KEY_A, GLFW_KEY_B, GLFW_KEY_C, GLFW_KEY_D, GLFW_KEY_E,
                     GLFW_KEY_F, GLFW_KEY_G, GLFW_KEY_H, GLFW_KEY_I, GLFW_KEY_J,
                     GLFW_KEY_K, GLFW_KEY_L, GLFW_KEY_M, GLFW_KEY_N, GLFW_KEY_O,
                     GLFW_KEY_P, GLFW_KEY_Q, GLFW_KEY_R, GLFW_KEY_S, GLFW_KEY_T,
                     GLFW_KEY_U, GLFW_KEY_V, GLFW_KEY_W, GLFW_KEY_X, GLFW_KEY_Y,
                     GLFW_KEY_Z,
                     GLFW_KEY_0, GLFW_KEY_1, GLFW_KEY_2, GLFW_KEY_3, GLFW_KEY_4,
                     GLFW_KEY_5, GLFW_KEY_6, GLFW_KEY_7, GLFW_KEY_8, GLFW_KEY_9,
                     GLFW_KEY_PERIOD, GLFW_KEY_MINUS};
    pe::loadInputBindings("input_bindings.txt");

    // --- Step 8: Player movement speed (before the loop) ---
    // World units per second for the ARROW-key-driven entity
    // (player entity). Deliberately a bit slower than the camera's 3.0
    // so driving into another triangle feels controlled, not twitchy.
    const float entityMoveSpeed = 2.5f;

    // --- Game Build Phase 2: difficulty scaling knobs ---
    // The scale formula stays identical to the current gameplay:
    //     scale = min(1 + survivalTime * difficultyRate, maxDifficultyScale)
    // The file loader falls back to the current built-in values if it is
    // missing or malformed, which keeps the game playable and avoids
    // crashing. The actual runtime expression is unchanged.
    float difficultyRate = activeHostileDefaults->difficultyRate;
    float maxDifficultyScale = activeHostileDefaults->maxDifficultyScale;
    float winTime = activeHostileDefaults->winTime;

    // --- Step 234: the nohostiles debug toggle (default OFF) ---
    // Session-persistent debug state, declared BEFORE activateScene so
    // the activation lambda can consult it (the pause gate). OFF until
    // the command is typed — normal Arcade play is byte-identical.
    bool noHostiles = false;

    // Integration sprint: scene switching goes through the SceneManager.
    // Rebuilds the named scene's entity list from its profile, refreshes
    // the snapshot (so it always matches the active scene), resizes the
    // flag buffer, retunes difficulty, switches current, re-points the
    // active pointer, and publishes SceneChanged (previous -> new manager
    // index). The scene's tilemap (arena) survives — only .entities is
    // rewritten.
    auto activateScene = [&](const std::string& sceneName, const pe::HostileDefaults& scene) {
        const int previousIndex = sceneManager.current;
        activeHostileDefaults = &scene;
        pe::Scene& target = pe::loadScene(sceneManager, sceneName);  // find-or-create (both exist since setup)
        target.entities = pe::buildInitialEntities(*activeHostileDefaults);
        // Step 234: nohostiles pause — while the debug flag is ON, scene
        // activation builds NO hostiles (killRole, alive=false): the
        // filtered snapshot below is what every resetGame restores, so
        // the pause covers future spawning for the whole session. OFF:
        // the build is byte-identical to pre-step behavior.
        if (noHostiles) {
            pe::killRole(target, static_cast<int>(pe::ArcadeRole::Hostile));
        }
        // Step 106: keep anim clips via stored name — generic, not hard-coded walk_left
        for (pe::Entity& e : target.entities) {
            if (!e.currentClipName.empty()) {
                auto it = animations.find(e.currentClipName);
                if (it != animations.end()) {
                    e.animationState.currentAnimation = &it->second;
                    e.animationState.isPlaying = true;
                }
            }
        }
        initialEntities = target.entities;
        colliding = pe::flagsForCount(target.entities.size());
        // Step 47: hostile speeds now live on each Entity (moveSpeed),
        // set by buildInitialEntities — no separate hostileSpeeds vector
        // to rebuild here anymore.
        difficultyRate = activeHostileDefaults->difficultyRate;
        maxDifficultyScale = activeHostileDefaults->maxDifficultyScale;
        winTime = activeHostileDefaults->winTime;
        pe::switchTo(sceneManager, sceneName);
        activeScene = pe::currentScene(sceneManager); // re-take after structural change (F-01)
        cachedTileEntities = pe::tilemapToEntities(activeScene->tilemap, 0, 3);
        cachedTileClear.assign(cachedTileEntities.size(), 0);
        eventBus.emit(pe::GameEvent{pe::EventType::SceneChanged, previousIndex, sceneManager.current});
    };

    // --- Step 13: GPU geometry, textures, and sampler setup moved out ---
    // Everything that used to follow here — Step 4's triangle vertex
    // data + VAO/VBO, Step 10's checker load and upload, Phase 5's
    // three per-type entity textures, Phase 3's font atlas plus text
    // quad VAO/VBO, and the sampler-to-unit-0 bind — now lives in
    // pe::Renderer::init() (src/renderer.h), byte-compatible. The
    // educational comments that explained each GL call moved with the
    // code they describe.

    // --- Game Build Phase 4: high score — loaded ONCE at startup ---
    // The engine's FIRST persistent state: everything since Step 1
    // exists only as long as the process does. The record lives in a
    // PLAIN-TEXT file — one decimal number, nothing else. Plain text is
    // sufficient because the payload is a single float: there is no
    // STRUCTURE for JSON to describe, no size or speed problem for a
    // binary format to solve, and a file you can open in Notepad and
    // verify by eye beats any opaque encoding in a learning engine.
    // Same 3-candidate CWD probe as Steps 9/10 (the pattern exists for
    // exactly this: relative paths resolve against wherever the exe was
    // launched from) — but with a crucially different FAILURE MODE: a
    // missing ASSET aborts startup (the game cannot run without it),
    // while a missing SAVE is the normal state of a first run. It
    // defaults to 0.0 and is created by the first record. Garbage
    // content is handled the same way: the stream parse fails, the
    // default stands, nothing crashes.
    const char* highScorePathCandidates[] = {
        "savedata/highscore.txt",       // run from the repo root
        "../savedata/highscore.txt",    // run from build/
        "../../savedata/highscore.txt"  // run from build/Release/
    };
    // The in-memory record: the SINGLE source of truth while the game
    // runs. The file is only the place it survives the process in.
    float highScore = 0.0f;
    // Where the file was FOUND (if it was): the save writes back to the
    // SAME path the load read from, so the record can never fork into
    // two files. A first run (nothing found) falls back to candidate 0.
    std::string highScorePath = highScorePathCandidates[0];
    {
        bool highScoreFound = false;
        for (const char* candidate : highScorePathCandidates) {
            std::ifstream in(candidate);   // opening a missing file just
            if (!in) {                     // leaves the stream in a fail
                continue;                  // state — NO exception, no crash
            }
            highScoreFound = true;
            highScorePath = candidate;     // remember for the save below
            float stored = 0.0f;
            // '>>' parses one float and sets the stream's fail state on
            // garbage; the >= 0 guard also rejects NaN, because every
            // comparison with NaN is false. Either failure keeps 0.0.
            if (in >> stored && stored >= 0.0f) {
                highScore = stored;
            }
            break;
        }
        if (!highScoreFound) {
            std::cout << "No high score saved yet - starting at 0.0 (first record creates the file)" << std::endl;
        } else {
            std::cout << "Loaded high score: " << highScore << " s (from " << highScorePath << ")" << std::endl;
        }
    }

    // --- Step 12: survival timer ---
    // Seconds survived in the current run. Accumulated INSIDE the
    // PLAYING gate only — pausing stops the clock, which is correct:
    // the timer measures played time, not wall time. Same pattern as
    // every other deltaTime consumer since Step 2: state += rate * dt,
    // here with a rate of 1 second per second.
    float survivalTime = 0.0f;

    // --- Step 33: minimal periodic frame-time visibility ---
    // Report the average frame time while the game is actively
    // simulating, so menu idle time does not skew the result. This is
    // intentionally tiny: one rolling accumulator, one report window,
    // and no profiler, no new files, no extra dependencies.
    float simFrameAccumulator = 0.0f;
    int simFrameCount = 0;
    float simFrameReportWindow = 5.0f;
    float simFrameReportElapsed = 0.0f;

    // --- Step 11: reset the world to its initial data ---
    // Called when a game STARTS from the menu. Every piece of play
    // state returns to its pre-game value: the entity snapshot (which
    // INCLUDES the hostile at its start position — the snapshot was
    // taken AFTER its push_back), the camera home, the clear-color
    // toggle off, BOTH collision histories empty (nothing was colliding
    // before the game began), and the survival timer back to zero.
    // Phase 4: the high score is DELIBERATELY NOT reset here — it is
    // meta-game state that outlives every individual run, exactly the
    // distinction the snapshot pattern makes explicit by omission.
    auto resetGame = [&]() {
        pe::resetEntities(activeScene->entities, initialEntities);   // Step 18: the snapshot restore, via the lifecycle boundary
        camera.reset();   // Step 15: back to the world origin, via the boundary
        clearColorIsBlue = false;
        wasColliding.clear();
        colliding = pe::flagsForCount(activeScene->entities.size());
        survivalTime = 0.0f;
    };

    // --- Integration sprint: the debug console, registered (Step 68) ---
    // Game-side commands: entities (live count) and reset (full restore).
    // Captures stay valid for the session — activeScene is re-pointed, not
    // rebound, and resetGame outlives the loop. Toggle/type/submit/draw
    // happen in the PLAYING branch and the draw block below.
    pe::Console console;
    // --- PE-SAG-001-A.2 (System A4): the OPT-IN dust seed --- //
    // 0 = off (the std::rand emit() default, byte-identical); nonzero = the
    // dust emitter routes through emitSeeded with a stream derived from the
    // master via the registered id "arcade-dust" (the C6 registry in
    // CHANGE_RECORDS/PE-SAG-001-A.json; the same id Pin 7's representative
    // double uses in tests/seed_test.cpp - the test IS the production
    // contract). Set via the "dustseed" command below. The seed persists
    // across resetGame (reset restores the world, not the console state).
    static unsigned long long dustSeed = 0;
    static pe::Rng dustRng(0);
    pe::registerCommand(console, "dustseed", [](const std::vector<std::string>& args) {
        if (args.empty()) {
            return std::string("dustseed <n> - dust master seed (0 = off, std::rand default); current: ")
                 + std::to_string(dustSeed);
        }
        // Manual strict parse (the volume-command convention: no exceptions,
        // no errno, no extra includes; rejects signs/junk and u64 overflow).
        const std::string& text = args[0];
        unsigned long long v = 0;
        bool ok = !text.empty();
        for (std::size_t i = 0; ok && i < text.size(); ++i) {
            const char ch = text[i];
            if (ch < '0' || ch > '9') { ok = false; break; }
            const unsigned long long d = static_cast<unsigned long long>(ch - '0');
            if (v > (0xFFFFFFFFFFFFFFFFull - d) / 10ull) { ok = false; break; }
            v = v * 10ull + d;
        }
        if (!ok) {
            return std::string("dustseed: not an unsigned 64-bit integer: ") + text;
        }
        dustSeed = v;
        if (v == 0) {
            return std::string("dust seeding off (std::rand default)");
        }
        dustRng = pe::Rng(pe::deriveSeed(v, "arcade-dust"));
        return std::string("dust master seed set: ") + std::to_string(v)
             + " (stream derives from arcade-dust)";
    });
    pe::registerCommand(console, "entities", [&](const std::vector<std::string>&) {
        return std::to_string(activeScene->entities.size()) + " entities";
    });
    pe::registerCommand(console, "reset", [&](const std::vector<std::string>&) {
        resetGame();
        return std::string("world reset");
    });
    // --- Step 120/122: prefab system console command ---
    // spawn_prefab [filename] — load a prefab from assets/prefabs/,
    // instantiate at (0,0,0), and spawn into the active scene.
    // Step 122: resolve the prefab's clip name to the animation map RIGHT
    // HERE. instantiatePrefab carries only the NAME (documented NOT-set:
    // animationState), and activateScene's rebuild wipes console spawns —
    // without this, a spawned entity carries currentClipName but never plays.
    pe::registerCommand(console, "spawn_prefab",
        [&](const std::vector<std::string>& args) {
            pe::Prefab p;
            std::string file = args.empty() ? "enemy.txt" : args[0];
            if (!pe::loadPrefab(file, p)) {
                return std::string("spawn_prefab: file not found: ") + file;
            }
            pe::Vec3 pos(0.0f, 0.0f, 0.0f);
            pe::Entity e = pe::instantiatePrefab(p, pos);
            pe::spawnEntity(*activeScene, e);
            // F-04: the collision-flag buffer is 1:1 with the entity list.
            // The spawn grew the list, so the flags must grow with it -
            // resizeFlagsToCount keeps the flags that are already there
            // (PAUSED holds the last PLAYING frame's frozen tint) and
            // starts the new slot at zero. Without this, a spawn while
            // PAUSED (the console pumps there too) left the buffer one
            // element short and the draw read past its end.
            pe::resizeFlagsToCount(colliding, activeScene->entities.size());
            // Step 122: same resolution loop body as activateScene's Step 106 keep.
            pe::Entity& spawned = activeScene->entities.back();
            if (!spawned.currentClipName.empty()) {
                const auto clip = animations.find(spawned.currentClipName);
                if (clip != animations.end()) {
                    spawned.animationState.currentAnimation = &clip->second;
                    spawned.animationState.isPlaying = true;
                }
            }
            return std::string("Spawned '") + p.name + "' at (0,0,0)";
        });
    // --- Step 75: runtime volume tuning (no recompile) ---
    // "volume" reports both gains; "volume <number>" sets master (clamped
    // [0,1] by the setter). Strict no-throw parse: empty, non-numeric, or
    // trailing-garbage input answers with usage instead of guessing.
    // Captures audio by ref (declared earlier, outlives the loop).
    pe::registerCommand(console, "volume", [&](const std::vector<std::string>& args) {
        std::ostringstream echo;
        echo << std::fixed << std::setprecision(2);
        if (args.empty()) {
            echo << "master " << audio.getMasterVolume()
                 << " sfx " << audio.getSfxVolume();
            return echo.str();
        }
        const std::string& text = args[0];
        std::size_t i = 0;
        bool negative = false;
        if (i < text.size() && (text[i] == '+' || text[i] == '-')) {
            negative = (text[i] == '-');
            ++i;
        }
        // Manual strict parse (no atof/strtof: no exceptions, no errno,
        // no extra includes; rejects empty, lone dots/signs, junk).
        float whole = 0.0f;
        float frac = 0.0f;
        float div = 1.0f;
        bool seenDigit = false;
        bool seenDot = false;
        for (; i < text.size(); ++i) {
            const char c = text[i];
            if (c >= '0' && c <= '9') {
                seenDigit = true;
                if (!seenDot) {
                    whole = whole * 10.0f + static_cast<float>(c - '0');
                } else {
                    div *= 10.0f;
                    frac += static_cast<float>(c - '0') / div;
                }
            } else if (c == '.' && !seenDot) {
                seenDot = true;
            } else {
                break;
            }
        }
        if (!seenDigit || i != text.size()) {
            return std::string("usage: volume [0.0-1.0]");
        }
        float value = whole + frac;
        audio.setMasterVolume(negative ? -value : value);
        echo << "master " << audio.getMasterVolume()
             << " sfx " << audio.getSfxVolume();
        return echo.str();
    });
    // --- Step 124: mute console toggle (reports state + volume) ---
    pe::registerCommand(console, "mute", [&](const std::vector<std::string>&) {
        audio.toggleMute();
        std::ostringstream echo;
        echo << std::fixed << std::setprecision(2);
        echo << (audio.isMuted() ? "muted" : "unmuted")
             << " master " << audio.getMasterVolume();
        return echo.str();
    });
        // --- Step 228: debug3d drop — the sandbox spawner (built on 227) ---
    // Spawns a STATIC ground plane + a DYNAMIC bouncy box via the
    // DEFERRED SPAWN QUEUE (queueSpawn; flushed at end-of-frame - safe
    // anywhere). EXPLICIT DECISION: these entities are SESSION-TRANSIENT
    // and EXCLUDED from any persisted/saved scene path - saveSceneToFile
    // snapshots activeScene->entities which includes them ONLY while the
    // session lives; a fresh session starts clean. This resolves the
    // scene-persistence question open since the 214-218 fork: sandbox
    // entities never pollute a saved file because they are bound to the
    // live session's queue/lifecycle, not the scene's serialized state.
    // Step 231: the drop logic as a SHARED lambda - both the standalone
    // "drop" command AND the debug3d "drop" subcommand route here (one
    // implementation, no duplication).
    // Step 340: the drop camera - the ONE source for the reply tip (the
    // eye xyz + the target xyz, exactly the 6 floats the cam command
    // consumes; the FOV stays the Step-215 default and is not part of the
    // tip). The FIT pin (checkDropCamFit) reads THESE definitions from
    // this file and asserts the sandbox geometry fits the frustum they
    // define - a constant drift fails the build gate, not only the smoke.
    const float dropCam[6] = { 0.0f, 8.0f, 18.0f, 0.0f, 0.0f, 0.0f };
    auto dropSandbox = [&]() -> std::string {
        // Step 232 (DECISION, stated): drop is PLAYING-ONLY - the
        // physics (applyPhysics) ticks only in PLAYING, so a drop in
        // MENU/PAUSED would silently do nothing; the command SAYS so.
        if (currentState != pe::GameState::PLAYING) {
            return std::string("drop: physics only runs in PLAYING");
        }
        if (!activeScene) {
            return std::string("drop: no active scene");
        }
        pe::Entity ground;
        ground.position = pe::Vec3(0.0f, -3.0f, 0.0f);
        ground.scale = pe::Vec3(1.0f, 1.0f, 1.0f);
        ground.halfExtents = pe::Vec3(4.0f, 0.5f, 4.0f);
        ground.isStatic = true;
        ground.meshId = 1;
        // Step 232: the DISTINCT role - the default roleId 0 IS
        // ArcadeRole::Player, so the drop entities were being caught by
        // the Player/Scenery catch detector (GAME_OVER wiped them - ONE
        // root cause behind both the early disappearance and the
        // phantom-player behavior).
        ground.roleId = static_cast<int>(pe::ArcadeRole::Sandbox);
        ground.restitution = 0.0f;
        const std::size_t gIdx = activeScene->queueSpawn(ground);
        pe::Entity box;
        box.position = pe::Vec3(0.0f, 6.0f, 0.0f);
        box.scale = pe::Vec3(1.0f, 1.0f, 1.0f);
        box.halfExtents = pe::Vec3(0.5f, 0.5f, 0.5f);
        box.meshId = 1;
        box.roleId = static_cast<int>(pe::ArcadeRole::Sandbox);  // Step 232
        // Step 235 display tuning: restitution 0.85 (was 1.0 — perfectly
        // elastic bounced forever) + spawn Y 6 so 2-3 clear bounces are
        // visible before the box settles dead-still on the ground plane.
        box.restitution = 0.85f;  // 2-3 clear bounces, then settles
        box.gravityScale = 1.0f;  // the box actually falls
        const std::size_t bIdx = activeScene->queueSpawn(box);
        return std::string("drop: ground@" + std::to_string(gIdx) + " box@" +
                           std::to_string(bIdx) + " (session-transient, never saved)");
        std::ostringstream tip;
        tip << "(tip: debug3d cam " << dropCam[0] << " " << dropCam[1] << " "
            << dropCam[2] << " " << dropCam[3] << " " << dropCam[4] << " "
            << dropCam[5] << ")";
        return std::string("drop: ground@" + std::to_string(gIdx) + " box@" +
                           std::to_string(bIdx) + " (session-transient, never saved)") +
               " " + tip.str();
    };
    // --- Step 202: debug3d console trigger (diagnostic hook, default OFF) ---
    // The pure parse lives in console.h (parseOnOff, CI-tested); this
    // handler carries the game-side state. Games boot exactly as
    // before — nothing changes unless this command is typed.
    bool debug3d = false;
    // Step 204: the debug cube's spin clock — REAL UNSCALED time (dt as
    // the loop delivers it via tick(); ignores pause — a render-path
    // diagnostic must keep rotating while the world is frozen). The
    // angle is computed STATELESSLY each frame as speed * elapsed (no
    // matrix accumulation — that drifts and is untestable).
    float debug3dElapsed = 0.0f;
    pe::registerCommand(console, "debug3d", [&debug3d, &camera, &dropSandbox](const std::vector<std::string>& args) {
    // --- Step 213: debug3d cam — the eye/target console command ---
        // debug3d cam <ex> <ey> <ez> <tx> <ty> <tz> -> setEyeTargetUp
        // with a fixed up vector (pitch/yaw/free-fly out of scope). The
        // parse is engine-pure (parseFloat6, CI-tested); garbage fails
        // WITHOUT mutating the camera (the Step 196 isolation: the 3D
        // view fields never alias the 2D follow/position path).
        // --- Step 216: debug3d cam reset - restore the documented
        // defaults (eye (0,0,5), target origin, up (0,1,0)) + the
        // default FOV (60 degrees, 215 landed).
        if (args.size() == 2 && args[0] == "cam" && args[1] == "reset") {
            camera.setEyeTargetUp(pe::Vec3(0.0f, 0.0f, 5.0f),
                                  pe::Vec3(0.0f, 0.0f, 0.0f),
                                  pe::Vec3(0.0f, 1.0f, 0.0f));
            camera.setFov(1.0472f);
            return std::string("debug3d cam reset");
        }
        // --- Step 231: the debug3d drop SUBCOMMAND - the documented
        // syntax (the standalone "drop" command was the only route
        // before; Cyril's playtest showed "debug3d drop" hit the usage
        // line). Both routes share the one dropSandbox lambda.
        if (args.size() == 1 && args[0] == "drop") {
            return dropSandbox();
        }
        if (args.size() == 7 && args[0] == "cam") {
            float ex, ey, ez, tx, ty, tz;
            if (pe::parseFloat6({args[1], args[2], args[3], args[4], args[5], args[6]},
                                ex, ey, ez, tx, ty, tz)) {
                camera.setEyeTargetUp(pe::Vec3(ex, ey, ez),
                                      pe::Vec3(tx, ty, tz),
                                      pe::Vec3(0.0f, 1.0f, 0.0f));
                return std::string("debug3d cam set");
            }
            return std::string("usage: debug3d cam <ex> <ey> <ez> <tx> <ty> <tz>");
        }
        // --- Step 229: debug3d orbit <degrees> - the eye orbits the
        // target on the XZ plane (pure orbitEye; the ONLY orbit is this
        // console command - no Q/E key wiring exists; the 229-era
        // comment claimed Q/E keys orbit "in the debug3d block below",
        // a false claim corrected in Step 271 - the wiring never
        // existed). Garbage does not mutate the camera.
        if (args.size() == 2 && args[0] == "orbit") {
            float deg = 0.0f;
            if (pe::parseFloat1({args[1]}, deg)) {
                camera.orbitEye(deg * 3.14159265358979f / 180.0f);
                return std::string("debug3d orbit");
            }
            return std::string("usage: debug3d orbit <degrees>");
        }
        // --- Step 215: debug3d fov <degrees> ---
        // FOV in DEGREES (the command's edge; the camera speaks radians
        // - converted here). Garbage does not mutate the camera.
        if (args.size() == 2 && args[0] == "fov") {
            float deg = 0.0f;
            if (pe::parseFloat1({args[1]}, deg) && deg > 0.0f && deg < 180.0f) {
                camera.setFov(deg * 3.14159265358979f / 180.0f);
                return std::string("debug3d fov set");
            }
            return std::string("usage: debug3d fov <degrees 0-180>");
        }
        if (pe::parseOnOff(args, debug3d)) {
            // Step 202 amendment: runtime log — the command's state is
            // visible in the launching terminal (SMOKE-only evidence).
            std::cout << "[CONSOLE] debug3d state: " << (debug3d ? "ON" : "OFF") << std::endl;
            return std::string(debug3d ? "debug3d on" : "debug3d off");
        }
        return std::string("usage: debug3d on|off|cam <6 floats>|fov <degrees>|drop");
    });
    // --- Step 234: nohostiles — the debug hostile toggle (default OFF) ---
    // on: clears every ACTIVE Hostile-role entity (killRole, alive=false,
    // logically removed) AND pauses future spawning (activateScene builds
    // no hostiles while the flag is on). off: resumes normal spawning —
    // already-cleared hostiles are NOT retroactively respawned. The parse
    // is engine-pure (parseOnOff, CI-tested); the clear is role-scoped
    // (killRole, CI-tested: Player/Scenery/Sandbox untouched). Normal
    // Arcade play never types this — default OFF is byte-identical.
    pe::registerCommand(console, "nohostiles", [&noHostiles, &activeScene](const std::vector<std::string>& args) {
        bool newState = noHostiles;
        if (!pe::parseOnOff(args, newState)) {
            return std::string("usage: nohostiles on|off");
        }
        noHostiles = newState;
        std::size_t killed = 0;
        if (noHostiles && activeScene) {
            killed = pe::killRole(*activeScene, static_cast<int>(pe::ArcadeRole::Hostile));
        }
        std::ostringstream echo;
        echo << "nohostiles " << (noHostiles ? "on" : "off");
        if (noHostiles) {
            echo << " - cleared " << killed << " hostile(s), spawning paused";
        }
        return echo.str();
    });
    // --- Step 212: meshid console command (the live meshId consumer) ---
    // Sets meshId on an existing scene entity; with debug3d on, a cube
    // renders at its position (drawEntity3D). The parse is engine-pure
    // (parseIndexId, CI-tested incl. the OOB index).
    pe::registerCommand(console, "meshid", [&](const std::vector<std::string>& args) {
        int idx = -1, id = 0;
        const std::size_t count = activeScene ? activeScene->entities.size() : 0;
        if (!pe::parseIndexId(args, count, idx, id)) {
            return std::string("usage: meshid <index> <id> (entity count "
                               + std::to_string(count) + ")");
        }
        activeScene->entities[idx].meshId = id;
        return std::string("meshid: entity " + std::to_string(idx) +
                           " -> mesh " + std::to_string(id));
    });
    // --- Step 252: texid <index> <n> — the meshid command's twin for
    // the TEXTURE slot ---
    // The SAME parseIndexId parse (the CI-tested index+id parse:
    // missing arg, non-integer, trailing garbage, OOB index -> clean
    // reject, the state untouched). The textureId is set AS-IS: the
    // DRAW path validates per the 2D rule (an OOB/released slot safely
    // falls back to the checker - the behavior the 2D path always
    // had), so the fallback path stays reachable for testing. meshId
    // 1/2 and the 2D path unchanged; no globals, no new registry.
    pe::registerCommand(console, "texid", [&](const std::vector<std::string>& args) {
        int idx = -1, id = 0;
        const std::size_t count = activeScene ? activeScene->entities.size() : 0;
        if (!pe::parseIndexId(args, count, idx, id)) {
            return std::string("usage: texid <index> <id> (entity count "
                               + std::to_string(count) + ")");
        }
        activeScene->entities[idx].textureId = id;
        return std::string("texid: entity " + std::to_string(idx) +
                           " -> texture " + std::to_string(id));
    });
    // --- Step 362: meshassign <index> <filename> — assign an imported mesh to an entity ---
    // Loads the OBJ from assets/, registers it at the next scene-owned id (64+),
    // sets the entity's meshRef/meshId, and stages the meshFiles table.
    // The attach is atomic: staging (file I/O + validation) happens first,
    // then the renderer and scene state are committed via noexcept moves.
    // If the file is missing/invalid or index is OOB, nothing changes.
    pe::registerCommand(console, "meshassign", [&](const std::vector<std::string>& args) {
        if (!activeScene) return std::string("meshassign: no active scene");
        if (args.size() != 2) return std::string("usage: meshassign <index> <filename>");
        int idx = 0;
        try { idx = std::stoi(args[0]); } catch (...) {
            return std::string("meshassign: invalid index");
        }
        if (idx < 0 || idx >= static_cast<int>(activeScene->entities.size())) {
            return std::string("meshassign: index out of range (0.."
                               + std::to_string(activeScene->entities.size() - 1) + ")");
        }
        const std::string& filename = args[1];
        if (!pe::attachSceneMeshesForMeshAssign(renderer, *activeScene, idx, filename)) {
            return std::string("meshassign: failed to assign '" + filename + "'");
        }
        return std::string("meshassign: entity " + std::to_string(idx)
                           + " -> meshRef " + std::to_string(activeScene->entities[idx].meshRef));
    });
    // --- Step 130: pick console command (live consumer for Steps 127-129) ---
    // Reads the current mouse snapshot, converts pixels -> world via the
    // Step 128 wrapper (pickEntityAtScreen composes screenToWorld +
    // pickEntity), and reports the picked entity's index/role/tag plus
    // its world AABB half-extents (Step 129). No selection system, no UI.
    pe::registerCommand(console, "pick", [&](const std::vector<std::string>&) {
        int fw, fh;
        glfwGetFramebufferSize(window, &fw, &fh);
        const pe::Vec3 world = camera.screenToWorld(
            input.mouseX(), input.mouseY(),
            static_cast<float>(fw), static_cast<float>(fh));
        const int index = pe::pickEntityAtScreen(
            activeScene->entities, camera,
            input.mouseX(), input.mouseY(),
            static_cast<float>(fw), static_cast<float>(fh));
        std::ostringstream echo;
        echo << std::fixed << std::setprecision(2);
        echo << "mouse (" << input.mouseX() << ", " << input.mouseY()
             << ") world (" << world.x << ", " << world.y << ") -> ";
        if (index < 0) {
            echo << "none";
            return echo.str();
        }
        const pe::Entity& picked = activeScene->entities[index];
        const pe::WorldAABB box = pe::entityWorldAABB(picked);
        echo << "index " << index << " role " << picked.roleId
             << " tag '" << picked.tag << "'"
             << " aabb half (" << box.halfExtents.x << ", " << box.halfExtents.y << ")";
        return echo.str();
    });
    // --- Step 131: blob console command (live consumer for Step 101) ---
    // Loads a shipped file through loadBinaryBlobCached and reports the
    // byte count plus a cache-hit note (hit detection via the public
    // binaryCache() before the load). Defaults to beep.wav (shipped
    // everywhere, small). blobclear proves the one-call cache reset.
    pe::registerCommand(console, "blob", [&](const std::vector<std::string>& args) {
        const std::string file = args.empty() ? "beep.wav" : args[0];
        const bool wasCached = pe::binaryCache().count(file) > 0;
        std::vector<uint8_t> bytes;
        if (!pe::loadBinaryBlobCached(file, bytes)) {
            return std::string("blob: file not found: ") + file;
        }
        std::ostringstream echo;
        echo << "blob '" << file << "': " << bytes.size() << " bytes"
             << (wasCached ? " (cache hit)" : " (loaded)");
        return echo.str();
    });
    pe::registerCommand(console, "blobclear", [&](const std::vector<std::string>&) {
        pe::clearBinaryCache();
        return std::string("binary cache cleared");
    });
    // --- Step 132: health/damage/heal console proof (Step 103 consumer) ---
    // Target rule (documented): entity INDEX argument, default 0 = the
    // player. Operates on existing entities only; no arcade logic reads
    // health yet, so these are pure data changes (undoable via reset).
    // Strict no-throw parsing: amounts must be >= 0 (a negative damage
    // would heal). Before/after values make the helper path obvious.
    auto parseEntityIndex = [&](const std::string& text, std::size_t& idx) -> bool {
        std::stringstream ss(text);
        long long v = -1;
        ss >> v;
        if (ss.fail() || !ss.eof() || v < 0 ||
            v >= static_cast<long long>(activeScene->entities.size())) {
            return false;
        }
        idx = static_cast<std::size_t>(v);
        return true;
    };
    auto parseAmount = [](const std::string& text, float& amt) -> bool {
        std::stringstream ss(text);
        ss >> amt;
        return !ss.fail() && ss.eof() && amt >= 0.0f;
    };
    pe::registerCommand(console, "health", [&](const std::vector<std::string>& args) {
        std::size_t idx = 0;
        if (!args.empty() && !parseEntityIndex(args[0], idx)) {
            return std::string("usage: health [entity index]");
        }
        const pe::Entity& e = activeScene->entities[idx];
        std::ostringstream echo;
        echo << "entity " << idx << ": health " << pe::getHealth(e)
             << ", tag '" << pe::getTag(e) << "', alive "
             << (pe::isAlive(e) ? "true" : "false");
        return echo.str();
    });
    pe::registerCommand(console, "damage", [&](const std::vector<std::string>& args) {
        float amt = 0.0f;
        if (args.empty() || !parseAmount(args[0], amt)) {
            return std::string("usage: damage <amount> [entity index]");
        }
        std::size_t idx = 0;
        if (args.size() > 1 && !parseEntityIndex(args[1], idx)) {
            return std::string("usage: damage <amount> [entity index]");
        }
        pe::Entity& e = activeScene->entities[idx];
        const float before = pe::getHealth(e);
        pe::damage(e, amt);
        std::ostringstream echo;
        echo << "entity " << idx << ": health " << before
             << " -> " << pe::getHealth(e);
        return echo.str();
    });
    pe::registerCommand(console, "heal", [&](const std::vector<std::string>& args) {
        float amt = 0.0f;
        if (args.empty() || !parseAmount(args[0], amt)) {
            return std::string("usage: heal <amount> [entity index]");
        }
        std::size_t idx = 0;
        if (args.size() > 1 && !parseEntityIndex(args[1], idx)) {
            return std::string("usage: heal <amount> [entity index]");
        }
        pe::Entity& e = activeScene->entities[idx];
        const float before = pe::getHealth(e);
        pe::heal(e, amt);
        std::ostringstream echo;
        echo << "entity " << idx << ": health " << before
             << " -> " << pe::getHealth(e);
        return echo.str();
    });
    pe::registerCommand(console, "scene_dump", [&](const std::vector<std::string>&) {
        std::filesystem::create_directories("savedata");
        bool ok = pe::saveSceneToFile(*activeScene, "savedata/scene_dump.txt");
        if (ok) return std::string("Scene dumped to savedata/scene_dump.txt: " + std::to_string(activeScene->entities.size()) + " entities, tilemap " + std::to_string(activeScene->tilemap.tiles.size()) + " tiles");
        return std::string("scene_dump failed");
    });
    pe::registerCommand(console, "scene_reload", [&](const std::vector<std::string>&) {
        pe::Scene loaded;
        if (!pe::loadSceneFromFile("savedata/scene_dump.txt", loaded)) return std::string("scene_reload failed: file not found or malformed");
        // Step 362: atomic attach of mesh references via staged commit
        if (!pe::attachSceneMeshesForReload(renderer, loaded)) {
            return std::string("scene_reload failed: mesh attachment failed");
        }
        activeScene->entities = std::move(loaded.entities);
        activeScene->tilemap = std::move(loaded.tilemap);
        activeScene->tilemapFile = std::move(loaded.tilemapFile);
        activeScene->meshFiles = std::move(loaded.meshFiles);
        activeScene->name = std::move(loaded.name);
        colliding = pe::flagsForCount(activeScene->entities.size());
        cachedTileEntities = pe::tilemapToEntities(activeScene->tilemap, 0, 3);
        cachedTileClear.assign(cachedTileEntities.size(), 0);
        return std::string("Scene reloaded: " + std::to_string(activeScene->entities.size()) + " entities");
    });
    // --- Step 133: textures console proof (Step 94 unload consumer) ---
    // One round-trip: report count -> register a NON-CORE texture
    // (Step 89, checker.png lands at slot >= 5) -> report -> unload all
    // non-core (Step 94, core 0..4 guarded) -> report. Ends back at the
    // original count: the renderer is never left broken, and normal
    // drawing is untouched after the command.
    // --- Step 352: tilemap noise <seed> - the ONE production caller of the
    // noise->tilemap generator (tilemap_gen.h). Session-transient: the
    // generated tilemap has NO file name, so saves omit the tilemap
    // reference (scene_persist only writes tilemap=<basename> when
    // tilemapFile is non-empty) - the map is NOT saved, and the reply says
    // so. Modeled on dropSandbox (the session-transient reply pattern).
    pe::registerCommand(console, "tilemap", [&](const std::vector<std::string>& args) {
        if (args.size() < 2) {
            return std::string("usage: tilemap noise <seed> | tilemap fbm <seed>");
        }
        if (args[0] == "fbm") {
            // Step 357: the fbm generator branch (the SECOND production
            // caller of the noise path; session-transient, never saved).
            if (!activeScene) {
                return std::string("tilemap fbm: no active scene");
            }
            std::uint64_t fbmMaster = 0;
            try {
                fbmMaster = std::stoull(args[1]);
            } catch (...) {
                return std::string("usage: tilemap fbm <seed> (the seed must be a non-negative integer)");
            }
            constexpr int kFbmGenCommandDim = 64;   // the command's fixed region (under the 256 cap; the same as the noise branch)
            pe::Tilemap fgen = pe::generateTilemapFromFbm(fbmMaster, 0.0f, 0.0f,
                                                          kFbmGenCommandDim, kFbmGenCommandDim,
                                                          pe::kFbmGenScale);
            activeScene->tilemap = fgen;
            activeScene->tilemapFile.clear();  // session-transient: no file reference
            cachedTileEntities = pe::tilemapToEntities(activeScene->tilemap, 0, 3);
            cachedTileClear.assign(cachedTileEntities.size(), 0);
            std::size_t fsolid = 0;
            for (const pe::Tile& t : fgen.tiles) { if (t.tileId != 0) ++fsolid; }
            std::ostringstream freply;
            freply << "tilemap fbm: seed " << fbmMaster << " -> " << fgen.width << "x" << fgen.height
                   << " (" << fsolid << " solid / " << fgen.tiles.size() << " tiles, " << pe::kFbmGenOctaves
                   << " octaves); session-transient, never saved"
                   << " (a save omits the tilemap reference - no tilemap file name)";
            return freply.str();
        }
        if (args[0] != "noise") {
            return std::string("usage: tilemap noise <seed>");
        }
        if (!activeScene) {
            return std::string("tilemap noise: no active scene");
        }
        std::uint64_t master = 0;
        try {
            master = std::stoull(args[1]);
        } catch (...) {
            return std::string("usage: tilemap noise <seed> (the seed must be a non-negative integer)");
        }
        constexpr int kNoiseGenCommandDim = 64;        // the command's fixed region (under the 256 cap)
        constexpr float kNoiseGenCommandScale = 16.0f; // ~1 noise feature per 16 tiles
        pe::Tilemap gen = pe::generateTilemapFromNoise(master, 0.0f, 0.0f,
                                                       kNoiseGenCommandDim, kNoiseGenCommandDim,
                                                       kNoiseGenCommandScale);
        activeScene->tilemap = gen;
        activeScene->tilemapFile.clear();  // session-transient: no file reference
        cachedTileEntities = pe::tilemapToEntities(activeScene->tilemap, 0, 3);
        cachedTileClear.assign(cachedTileEntities.size(), 0);
        std::size_t solidCount = 0;
        for (const pe::Tile& t : gen.tiles) { if (t.tileId != 0) ++solidCount; }
        std::ostringstream reply;
        reply << "tilemap noise: seed " << master << " -> " << gen.width << "x" << gen.height
              << " (" << solidCount << " solid / " << gen.tiles.size() << " tiles); session-transient, never saved"
              << " (a save omits the tilemap reference - no tilemap file name)";
        return reply.str();
    });
    pe::registerCommand(console, "textures", [&](const std::vector<std::string>&) {
        const int before = renderer.textureCount();
        const int newId = renderer.registerNonCoreTexture("checker.png");
        std::ostringstream echo;
        echo << "textures: " << before;
        if (newId < 0) {
            echo << " (register failed - nothing to unload)";
            return echo.str();
        }
        echo << " -> registered id " << newId
             << " -> " << renderer.textureCount();
        const int released = renderer.unloadNonCoreTextures();
        echo << " -> unloaded " << released << " non-core -> "
             << renderer.textureCount();
        return echo.str();
    });

    // --- Step 13: the digit-string glyph path moved to the renderer ---
    // The lambda that used to live here — per-glyph atlas UVs, quad
    // re-upload, projection * model with NO VIEW — is now
    // pe::Renderer::drawDigitString (src/renderer.h), same mechanics,
    // same layout constants. main.cpp formats the NUMBERS (game data)
    // and the renderer draws the GLYPHS (rendering).

    // --- Step 121: MENU buttons (end-to-end UI proof) ---
    // Two screen-space buttons below the Step 82 instructions: START
    // mirrors the SPACE keyboard path, ALT mirrors the key-2 path.
    // Pure data — clicking runs the SAME activateScene/resetGame
    // sequence the keyboard branch runs; keyboard keeps precedence.
    static const pe::Button menuStartButton{ 0.0f, -1.7f, 3.0f, 0.8f, "START" };
    static const pe::Button menuAltButton  { 0.0f, -2.7f, 3.0f, 0.8f, "ALT"   };

    // 6. The Main Loop
    while (!glfwWindowShouldClose(window)) {
        // --- Step 2 / Step 17: Delta Time Calculation (top of the frame) ---
        // Placed at the very top of the loop body so the timing covers the
        // entire frame: events, rendering, and buffer swap. Step 17 moved
        // the ACQUISITION into pe::FrameTime::tick() — read the clock,
        // subtract the previous frame's timestamp, advance the stored
        // timestamp so the NEXT frame measures against THIS one, narrow
        // to float (Step 11's shared conversion). The RESULT, dt, is the
        // duration of the last frame in SECONDS; movement/physics systems
        // multiply velocities by this value so objects move the same
        // distance per second whether the game runs at 30 FPS or 300 FPS.
        // The SAMPLING POSITION is unchanged — before glfwPollEvents,
        // before everything — because what a delta measures depends on
        // exactly where it is taken.
        const float dt = frameTime.tick();

        if (pe::simulates(currentState)) {
            simFrameAccumulator += dt;
            simFrameCount += 1;
            simFrameReportElapsed += dt;
            if (simFrameReportElapsed >= simFrameReportWindow) {
                const float averageSeconds = simFrameAccumulator / static_cast<float>(simFrameCount);
                const float averageMilliseconds = averageSeconds * 1000.0f;
                std::cout << "avg frame: " << averageMilliseconds << " ms over "
                          << simFrameReportWindow << " s" << std::endl;
                simFrameAccumulator = 0.0f;
                simFrameCount = 0;
                simFrameReportElapsed = 0.0f;
            }
        } else {
            simFrameAccumulator = 0.0f;
            simFrameCount = 0;
            simFrameReportElapsed = 0.0f;
        }

        // A. Poll for events (input, window resize, etc.)
        glfwPollEvents();

        // --- Step 11 / Step 16: Input dispatch — what a KEY MEANS
        // depends on the STATE ---
        // The engine's first real input FORK: the same physical key has
        // different semantics per state. ESC quits from MENU, PAUSES in
        // PLAYING, resumes from PAUSED. SPACE starts from MENU, toggles
        // the clear color in PLAYING, returns to MENU from PAUSED.
        // Step 16: the raw key READS (level + edge, Step 3's pattern)
        // now come through pe::Input; the state switch below still
        // owns the MEANING and consumes the results. Every transition
        // is a one-line assignment: states are values, and switching
        // is nothing more dramatic than storing a new one.
        bool escIsPressedNow = pe::Input::isDown(window, GLFW_KEY_ESCAPE);
        // Integration sprint: gamepad snapshot (Step 69). prevPad rotates at
        // frame end beside input.update(). Stick axes arrive deadzoned from
        // pollGamepad.
        const pe::GamepadState curPad = pe::pollGamepad();
        // Step 160: Pause rides the Step 158 gamepad-action bridge — ESC
        // edge + START pad edge, identical to the hand OR-ing it replaces.
        // spaceEdge stays raw (SPACE + pad A): the Jump action mapping
        // would widen it to W/UP edges, a feel change the game owns.
        const bool padActionEdge =
            pe::gamepadButtonEdge(prevPad, curPad, GLFW_GAMEPAD_BUTTON_A);
        bool escEdge = input.isActionEdge(window, pe::Action::Pause, &prevPad, &curPad);
        bool spaceEdge = input.isEdge(window, GLFW_KEY_SPACE) || padActionEdge;
        // Integration sprint: console frame gate, computed BEFORE the switch.
        // A case-level declaration would trip C2360 (later case labels jump
        // past the initialization), so the flag lives here with the edges.
        // PAUSED counts as console territory too (frozen-world debugging).
        const bool consoleWasOpen =
            (currentState == pe::GameState::PLAYING ||
             currentState == pe::GameState::PLAYING_ALT ||
             currentState == pe::GameState::PAUSED ||
             currentState == pe::GameState::MENU) &&
            console.open;
        // Integration sprint: shared console pump for PLAYING + PAUSED.
        // GRAVE toggles; an open console owns ESC (close) and the typing
        // keys (swallowed from the game via consoleAteFrame). ENTER submits
        // with terminal echo (headless-verifiable command path). Defined
        // once, called per state — no duplicated 40-line block. `auto`
        // closure, captures by ref, zero allocation.
        bool consoleAteFrame = false;
        auto pumpConsole = [&]() {
            if (input.isActionEdge(window, pe::Action::Console)) {
                pe::toggle(console);
            }
            if (!consoleWasOpen) {
                return;
            }
            consoleAteFrame = true;
            if (console.open && escEdge) {
                pe::toggle(console);  // close, do NOT pause/resume
            } else if (console.open) {
                const bool shift = pe::Input::isDown(window, GLFW_KEY_LEFT_SHIFT) ||
                                   pe::Input::isDown(window, GLFW_KEY_RIGHT_SHIFT);
                if (spaceEdge) {
                    pe::feedKey(console, GLFW_KEY_SPACE, false);
                }
                if (input.isEdge(window, GLFW_KEY_ENTER)) {
                    const std::string consoleOut = pe::submit(console);
                    if (!consoleOut.empty()) {
                        std::cout << consoleOut << std::endl;
                    }
                }
                if (input.isEdge(window, GLFW_KEY_BACKSPACE)) {
                    pe::feedKey(console, GLFW_KEY_BACKSPACE, false);
                }
                for (int key = GLFW_KEY_A; key <= GLFW_KEY_Z; ++key) {
                    if (input.isEdge(window, key)) {
                        pe::feedKey(console, key, shift);
                    }
                }
                for (int key = GLFW_KEY_0; key <= GLFW_KEY_9; ++key) {
                    if (input.isEdge(window, key)) {
                        pe::feedKey(console, key, shift);
                    }
                }
                if (input.isEdge(window, GLFW_KEY_PERIOD)) {
                    pe::feedKey(console, GLFW_KEY_PERIOD, false);
                }
                if (input.isEdge(window, GLFW_KEY_MINUS)) {
                    pe::feedKey(console, GLFW_KEY_MINUS, shift);
                }
                if (input.isEdge(window, GLFW_KEY_UP)) {
                    pe::feedKey(console, GLFW_KEY_UP, false);
                }
                if (input.isEdge(window, GLFW_KEY_DOWN)) {
                    pe::feedKey(console, GLFW_KEY_DOWN, false);
                }
            }
        };

        switch (currentState) {
        case pe::GameState::MENU:
            // --- Step 202 amendment: the console is a GAME-LOOP system —
            // the MENU gets the same pump (backtick toggles; an open
            // console swallows the game-start keys). Before this, GRAVE
            // in the MENU did nothing visible — the console never opened
            // and never drew, so typed keys appeared to leak to the
            // terminal.
            pumpConsole();
            // ESC quits — but an open console owns ESC (close), the
            // same ownership rule PLAYING/PAUSED follow.
            if (escIsPressedNow && !consoleAteFrame) {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            // SPACE starts a game: reset the world to its initial data,
            // then enter PLAYING. EDGE — one start per press. Swallowed
            // while the console owns the frame.
            } else if (spaceEdge && !consoleAteFrame) {
                activateScene("arena", defaultHostileDefaults);
                resetGame();
                currentState = pe::GameState::PLAYING;
            } else if (input.isEdge(window, GLFW_KEY_2) && !consoleAteFrame) {
                activateScene("arena_alt", alternateHostileDefaults);
                resetGame();
                currentState = pe::GameState::PLAYING_ALT;
            // --- Step 121: MENU button clicks, ADDITIVE after keyboard ---
            // Left-click edge over a button performs the SAME action the
            // keyboard branch above performs. The ladder order keeps
            // keyboard precedence; a held/missed click cannot double-fire
            // because the chain consumes at most one action per frame.
            // --- Step 125: convert mouse PIXELS -> UI WORLD UNITS first ---
            // Raw mouseX/mouseY are framebuffer pixels (top-left, y-down)
            // while the button rects are world units (origin center, y-up);
            // comparing them directly could never hit (dead code by
            // construction). screenToWorldUi uses the live projection's
            // stored half-extents, so conversion matches Step 116 resize.
            } else if (input.mouseEdge(GLFW_MOUSE_BUTTON_LEFT)) {
                int fbw, fh;
                glfwGetFramebufferSize(window, &fbw, &fh);
                const pe::Vec3 mouseUi = camera.screenToWorldUi(
                    input.mouseX(), input.mouseY(),
                    static_cast<float>(fbw), static_cast<float>(fh));
                if (pe::hitTest(menuStartButton, mouseUi.x, mouseUi.y)) {
                    activateScene("arena", defaultHostileDefaults);
                    resetGame();
                    currentState = pe::GameState::PLAYING;
                } else if (pe::hitTest(menuAltButton, mouseUi.x, mouseUi.y)) {
                    activateScene("arena_alt", alternateHostileDefaults);
                    resetGame();
                    currentState = pe::GameState::PLAYING_ALT;
                }
            }
            break;
        case pe::GameState::PLAYING:
        case pe::GameState::PLAYING_ALT:
            // Integration sprint: console first via the shared pump above.
            // Arrows keep driving the player while open — the world stays
            // live behind the overlay, by decision, not accident. Pad
            // START/A ride inside escEdge/spaceEdge and are swallowed too.
            pumpConsole();
            // ESC pauses. EDGE — a held key must not flip pause on and
            // off 60 times a second. Swallowed while the console owned
            // the frame (gate), same for SPACE below.
            if (escEdge && !consoleAteFrame) {
                currentState = pe::GameState::PAUSED;
            } else if (!consoleAteFrame) {
                // --- Step 3: SPACE clear-color toggle (EDGE, exactly one
                // toggle per physical press; held key stays false after
                // the first frame). Scope of PLAYING only now.
                if (spaceEdge) {
                    // Flip the flag: black becomes blue, blue becomes black.
                    clearColorIsBlue = !clearColorIsBlue;
                }
                // --- Step 42: F1 = AABB debug overlay toggle (edge) ---
                if (input.isEdge(window, GLFW_KEY_F1)) {
                    debugHitboxes = !debugHitboxes;
                }
                // --- Step 124: M = mute toggle (edge) ---
                // Silences/restores ALL output (SFX + music) through the
                // Audio boundary; the remembered volume survives the
                // cycle. Keyboard-only: Platformer/Pong unchanged.
                if (input.isEdge(window, GLFW_KEY_M)) {
                    audio.toggleMute();
                }
                // --- Step 6 / Steps 15-16: Camera Movement (WASD,
                // polled every frame) ---
                // Movement is a RATE, not a toggle: while a key is held it
                // must act on EVERY frame. No previous-frame comparison —
                // speed * deltaTime turns a per-frame key state into
                // frame-rate-independent units per second. Step 15 moved
                // the ARITHMETIC into camera.move(); Step 16 moved the
                // KEY READ into pe::Input::isDown. The direction choice
                // and the PLAYING-only gate stay here.
                // WASD free-pan removed: camera.follow(player->position)
                // below is now the sole per-frame camera writer.
                // --- Step 8 / Step 47: Player entity movement (ARROW keys) ---
                // WASD belongs to the CAMERA (established Step 6 behavior,
                // kept untouched). The ARROW keys move the Player entity
                // through the world, identified via ArcadeRole::Player
                // roleId. Same RATE pattern as camera panning.
                pe::Entity* player = nullptr;
                for (pe::Entity& entity : activeScene->entities) {
                    if (entity.roleId == static_cast<int>(pe::ArcadeRole::Player)) {
                        player = &entity;
                        break;
                    }
                }
                if (player) {
                    if (pe::Input::isDown(window, GLFW_KEY_UP)) {
                        player->position.y += entityMoveSpeed * dt;
                    }
                    if (pe::Input::isDown(window, GLFW_KEY_DOWN)) {
                        player->position.y -= entityMoveSpeed * dt;
                    }
                    if (pe::Input::isDown(window, GLFW_KEY_LEFT)) {
                        player->position.x -= entityMoveSpeed * dt;
                    }
                    if (pe::Input::isDown(window, GLFW_KEY_RIGHT)) {
                        player->position.x += entityMoveSpeed * dt;
                    }
                    // Integration sprint: gamepad left stick (Step 69), same
                    // rate as arrows — Y negated (GLFW up reads negative).
                    // Keyboard preserved: both add. Disconnected pad reads
                    // zero, so this is a silent no-op without hardware.
                    if (curPad.connected) {
                        player->position.x += curPad.leftX * entityMoveSpeed * dt;
                        player->position.y -= curPad.leftY * entityMoveSpeed * dt;
                    }
                    // Integration sprint: static tile collision (Step 63).
                    // Tiles never move — the full correction lands on the
                    // player, who slides/stops on walls and floor. Empty map
                    // (alt scene) early-outs to zero: free, no branch here.
                    pe::collideEntityWithTilemap(*player, activeScene->tilemap);
                }
                if (player) {
// Step 110: dust emitter for player movement (was orphan Emitter::emit)
                static pe::Emitter dustEmitter;
                dustEmitter.position = player->position;
                dustEmitter.spawnRate = 3.0f;
                dustEmitter.speedMin = 0.5f;
                dustEmitter.speedMax = 1.0f;
                dustEmitter.lifeMin = 0.3f;
                dustEmitter.lifeMax = 0.6f;
                dustEmitter.size = 0.1f;
                dustEmitter.maxParticles = 10;
                bool playerMoving = input.isActionDown(window, pe::Action::MoveLeft)
                                 || input.isActionDown(window, pe::Action::MoveRight);
                if (playerMoving) {
                    if (dustSeed != 0) {
                        // PE-SAG-001-A.2: the OPT-IN seeded path - the same
                        // accumulator/skip/cap logic with the unit drawn
                        // from the derived stream (Pin 7's representative
                        // double pins this exact contract). The default
                        // path below is the ORIGINAL call, unchanged.
                        pe::emitSeeded(dustEmitter, burst, dt, dustRng);
                    } else {
                        pe::emit(dustEmitter, burst, dt);
                    }
                }
                    // Smooth follow: the camera trails the player so motion
                    // reads against the world (snap follow kept one call
                    // away in camera.h). Simulation is untouched — only the
                    // view changes.
                    camera.followLerp(player->position, dt, 5.0f);
                }
            }
            break;
        case pe::GameState::PAUSED:
            // Integration sprint: the console pumps here too (frozen-world
            // debugging — type while paused, the world holds still). An
            // owning frame swallows ESC/SPACE exactly like PLAYING.
            pumpConsole();
            // ESC resumes; SPACE gives up the run and returns to the
            // menu. The abandoned world stays in memory as-is; the NEXT
            // start resets it via resetGame().
            if (escEdge && !consoleAteFrame) {
                currentState = activeHostileDefaults == &alternateHostileDefaults
                    ? pe::GameState::PLAYING_ALT
                    : pe::GameState::PLAYING;
            } else if (spaceEdge && !consoleAteFrame) {
                currentState = pe::GameState::MENU;
            }
            break;
        case pe::GameState::GAME_OVER:
            // --- Step 12: the run is over ---
            // SPACE returns to the menu — Step 11's navigation pattern
            // verbatim, one-line assignment. ESC is deliberately DEAD
            // here: ESC means pause/resume, and there is nothing to
            // resume from a finished run. The frozen scene stays on
            // screen (drawn below, never simulated) until SPACE moves
            // us back to the purple menu.
            if (spaceEdge) {
                audio.stopEventSounds();   // Step 48: stop GAMEOVER.wav if still playing
                audio.stopMusic();         // Step 119: stop music loop if playing
                currentState = pe::GameState::MENU;
            }
            break;
        case pe::GameState::WIN:
            // The run reached its configured target. Like GAME_OVER, the
            // world stays frozen until SPACE returns to the menu.
            if (spaceEdge) {
                audio.stopEventSounds();   // Step 48: stop win_sound.wav if still playing
                audio.stopMusic();         // Step 119: stop music loop if playing
                currentState = pe::GameState::MENU;
            }
            break;
        }
        // --- Step 16: frame-end snapshot update, through the boundary ---
        // Same POSITION as the old escWasPressedLastFrame /
        // spaceWasPressedLastFrame stores: AFTER the switch consumed the
        // edges, the tracked keys' current levels become next frame's
        // "previous" state. Order is load-bearing — updating earlier
        // would kill every edge this frame.
        input.update(window);
        prevPad = curPad;  // Integration sprint: gamepad edge memory rotates here, same contract.

        // --- Step 11 / Step 19: Simulation runs ONLY in PLAYING ---
        // PAUSED holds the world still — drawn every frame (below),
        // simulated on none of them. MENU has no world to simulate.
        // Everything Steps 7-10 do per frame is unchanged INSIDE this
        // branch: the state machine WRAPS the simulation, it never
        // touches it. That is why all Step 1-10 behavior survives.
        // Step 19: the question is asked through the game-state
        // boundary (pe::simulates); the answer is identical.
        if (pe::simulates(currentState)) {
            // --- Step 22: THE FRAME-ORDER CHAIN (this file owns it) ---
            // timer -> rotation -> difficulty -> chase -> collision
            // rebuild -> collision scan -> edge detection -> catch.
            // The three pure MECHANICS live in src/simulation.h; the
            // ORDER and every gameplay side effect live below, in this
            // order, every PLAYING frame. Read this block top to
            // bottom and you are reading the contract.

            // --- Step 12: survival timer accumulates ---
            // deltaTime integration, Step 2's pattern: count up at a
            // constant rate of 1 second per second of PLAYING time.
            survivalTime += dt;

            // --- Step 7 / Step 22: rotation update ---
            // The per-entity loop (each entity advancing at its own
            // rate via the state += rate * deltaTime pattern) moved
            // into pe::advanceRotations (src/simulation.h); the
            // per-frame semantics are byte-identical.
            pe::advanceRotations(activeScene->entities, dt);

            // --- Step 108: physics integration (was orphan) ---
            // gravityScale=0 default preserves pre-Step-108 behavior;
            // call is opt-in for entities with gravityScale > 0.
            pe::applyPhysics(activeScene->entities, dt);
            // Step 235: resolve BEFORE draw — the rendered pose is the
            // post-resolve one (the end-of-frame placement below the
            // draw block rendered the pre-resolve pose: a one-frame
            // visual lag).
            pe::resolveSandboxPairs(activeScene->entities);

            // --- Phase 2: this frame's difficulty scale ---
            // Computed ONCE per frame (all hostiles share the same clock):
            // linear ramp from 1.0 at t = 0, clamped by std::min at the cap
            // so long runs hold a constant ceiling instead of diverging.
            // Pure function of survivalTime — no stored state, nothing to
            // reset.
            const float difficultyScale =
                std::min(1.0f + survivalTime * difficultyRate, maxDifficultyScale);

            // --- Step 12 / Phase 1 / Step 22: hostile chase ---
            // The mechanics moved into pe::chasePlayer (src/
            // simulation.h): the v1 chase unchanged per hostile,
            // looped over entities where role == Hostile,
            // direction = player - hostile normalized, scaled by the
            // hostile's base speed TIMES this frame's difficultyScale
            // TIMES deltaTime, zero-length guard included. Pure
            // pursuers — no prediction, no flanking; the difficulty
            // comes from NUMBERS. The decision of WHEN this runs
            // (this frame, in this order, only in PLAYING) stays
            // here.
            pe::chasePlayer(activeScene->entities, difficultyScale, dt,
                              static_cast<int>(pe::ArcadeRole::Player),
                              static_cast<int>(pe::ArcadeRole::Hostile));

            // --- Step 8: Collision pass (after movement, before drawing) ---
            // One flag per entity, rebuilt from ZERO every frame: collision
            // state is derived fresh from positions, never remembered. A
            // 'sticky' flag would need explicit reset logic and drift out of
            // sync; deriving it needs nothing. char over bool: zero-init is
            // unambiguous and it reads fine as a flag. (Step 11: the
            // vector itself is hoisted to loop scope so PAUSED can keep
            // drawing the last frame's tint; contents rebuilt here.)
            colliding.assign(activeScene->entities.size(), 0);
            // The scan itself moved into pe::scanSceneryCollisions
            // (src/simulation.h): every unique pair among the
            // Player/Scenery-role entities tested once, BOTH flags set
            // on overlap — wherever they sit in the vector.
            // The rebuild line ABOVE stays here,
            // because the rebuild is the collision-state POLICY
            // (derived fresh, never remembered).
            pe::scanSceneryCollisions(activeScene->entities, colliding,
                                          static_cast<int>(pe::ArcadeRole::Player),
                                          static_cast<int>(pe::ArcadeRole::Scenery));
            // --- Step 58: advance playing clips (caller applies speed) ---
            for (pe::Entity& entity : activeScene->entities) {
                if (!entity.alive) continue;  // Step 113: dead entities freeze
                if (entity.animationState.isPlaying) {
                    entity.animationState.update(dt * entity.animationSpeed);
                }
            }

            // --- Step 10: per-entity collision EDGE detection + sound pool ---
            // Step 9's scalar OR-flag is gone. Now the previous frame's full
            // collision VECTOR is compared entry by entry: an entity whose
            // flag goes 0 -> 1 is a fresh edge EVEN IF other entities were
            // already colliding. (First frame: the vector is sized here with
            // all-zero entries — before the program starts, nothing collides.)
            if (wasColliding.size() != colliding.size()) {
                wasColliding.assign(colliding.size(), 0);
            }
            bool anyNewCollision = false;
            int freshIndex = -1;
            for (size_t i = 0; i < colliding.size(); ++i) {
                if (colliding[i] && !wasColliding[i]) {
                    anyNewCollision = true;
                    freshIndex = static_cast<int>(i);
                    break;
                }
            }
            if (anyNewCollision) {
                // Integration sprint: the edge PUBLISHES instead of acting.
                // Collision{a = fresh entity index, b = -1} goes on the
                // Step-67 bus; the subscriber (setup above) performs the
                // Step-20 beep + Step-37 flash. Detection -> bus ->
                // response: the first genuine event path. Pair identity
                // beyond the fresh index lives in the flag vector, not the
                // event — the bus carries opaque ints by design.
                eventBus.emit(pe::GameEvent{pe::EventType::Collision, freshIndex, -1});
            }
            // Store THIS frame's vector for the next frame's edge test.
            wasColliding = colliding;

            // --- Step 12 / Phase 1: the catch test — player vs ANY hostile ---
            // v1 tested ONE pair; Phase 1 generalizes it the minimal
            // way: a loop over entities where role == Hostile
            // OR-ing Step 8's exact AABB test into a single bool.
            // Touching ANY hostile ends the run — the lose condition
            // does not care which one caught you. Everything ELSE is
            // the identical Step 12 block: reuse Step 8's aabbOverlap
            // machinery, print the survival time (console is the only
            // output channel — no font system exists), reuse the sound
            // POOL for the audible end-of-run signal (round-robin,
            // rewind-if-busy, Steps 9/10 pattern), and flip the state
            // LAST so every per-frame system above ran exactly once on
            // the final frame. Same frame, same death, three threats.
            // Step 47/54: identify player and hostiles via ArcadeRole roleIds
            const pe::Entity* player = nullptr;
            for (const pe::Entity& entity : activeScene->entities) {
                if (!entity.alive) continue;  // Step 113: a dead player can't be caught
                if (entity.roleId == static_cast<int>(pe::ArcadeRole::Player)) {
                    player = &entity;
                    break;
                }
            }
            bool caught = false;
            if (player) {
                for (const pe::Entity& entity : activeScene->entities) {
                    if (!entity.alive) continue;  // Step 113: dead hostiles can't catch
                    if (entity.roleId == static_cast<int>(pe::ArcadeRole::Hostile)) {
                        if (pe::aabbOverlap(*player, entity)) {
                            caught = true;
                            break;   // one catcher is enough — stop testing
                        }
                    }
                }
            }
            if (caught) {
                std::cout << "GAME OVER — survived "
                          << survivalTime << " seconds" << std::endl;
                // Integration sprint: death burst (Step 70). 24 sparks on a
                // deterministic ring (no rng in game code) from the player's
                // final position, updated + drawn below even while frozen.
                if (player) {
                    for (int s = 0; s < 24; ++s) {
                        const float ang = static_cast<float>(s) * 2.0f * 3.14159265f / 24.0f;
                        pe::spawnParticle(burst, player->position,
                                          pe::Vec3(std::cos(ang) * 3.0f, std::sin(ang) * 3.0f, 0.0f),
                                          0.8f, 0.35f, pe::Vec3(1.0f, 1.0f, 1.0f));
                    }
                }
                // --- Game Build Phase 4: record check + save ---
                // The run's final time is complete RIGHT NOW (the timer
                // stops with the state flip below), so this is the exact
                // moment to compare. STRICT greater-than: an equal time
                // is not a new record and rewrites nothing. The
                // in-memory record updates FIRST — even if the disk
                // write fails below, the on-screen number stays correct
                // for the rest of this session.
                if (survivalTime > highScore) {
                    // Step 36: separate high-score cue — this event uses its
                    // dedicated asset instead of the shared collision beep.
                    audio.playNewHighScore();
                    highScore = survivalTime;
                    // create_directories makes savedata/ if it does not
                    // exist yet (a first run never has it); the
                    // error_code overload can NEVER throw — a save must
                    // not crash the game — and the call is a silent
                    // no-op when the directory already exists.
                    const std::filesystem::path savePath(highScorePath);
                    std::error_code fsError;
                    std::filesystem::create_directories(savePath.parent_path(), fsError);
                    // CHECKED write, both halves: the OPEN (ofstream's
                    // conversion to bool fails on permissions or a
                    // bad path) and the OUTPUT state after flush (a
                    // full disk or read-only folder surfaces here).
                    // Failure is a console warning, never fatal — a
                    // lost save costs one record, not the game. The
                    // death flow below proceeds either way.
                    std::ofstream out(savePath);
                    bool saved = false;
                    if (out) {
                        out << std::fixed << std::setprecision(1) << highScore << '\n';
                        out.flush();
                        saved = static_cast<bool>(out);
                    }
                    if (saved) {
                        std::cout << "NEW HIGH SCORE: " << highScore
                                  << " s (saved to " << highScorePath << ")" << std::endl;
                    } else {
                        std::cerr << "Warning: could not save the high score to "
                                  << highScorePath
                                  << " - it stays in memory for this session only" << std::endl;
                    }
                } else {
                    // Step 36: normal death uses only the dedicated
                    // game-over cue, never both sounds at once.
                    audio.playGameOver();
                }
                currentState = pe::GameState::GAME_OVER;
            }
            if (!caught && survivalTime >= winTime) {
                if (survivalTime > highScore) {
                    audio.playNewHighScore();
                }
                std::cout << "YOU WIN — survived "
                          << survivalTime << " seconds" << std::endl;
                currentState = pe::GameState::WIN;
            }
        }

        // Integration sprint: particle pool (Step 70). Updated while the
        // world is drawn AND alive-or-finished (PLAYING + GAME_OVER/WIN) —
        // frozen in PAUSED/MENU like everything else. The death burst above
        // therefore animates over the frozen final frame.
        if (pe::drawsWorld(currentState) && currentState != pe::GameState::PAUSED) {
            pe::updateParticles(burst, dt);
        }

        // B. Clear the screen
        // --- Step 11 / Step 19: clear color is per-state ---
        // The palette RULES moved to the game-state boundary in Step 19
        // (pe::clearColorFor in src/gamestate.h): MENU dark purple,
        // GAME_OVER dark red, gameplay black — or dark blue when Step
        // 3's toggle flag (still owned HERE) is set. Same values, same
        // priority order; main.cpp asks and the renderer clears.
        pe::ClearColor frameClear = pe::clearColorFor(currentState, clearColorIsBlue);
        if (collisionFlashFrames > 0) {
            frameClear = pe::ClearColor{1.0f, 0.2f, 0.2f};
            --collisionFlashFrames;
        }
        renderer.clear(frameClear.r, frameClear.g, frameClear.b);

        // --- Step 11 / Step 19: gameplay rendering happens OUTSIDE the MENU ---
        // MENU draws nothing but the clear color. PLAYING, PAUSED, and
        // (Step 12) GAME_OVER share this EXACT draw path — the only
        // difference between them is whether the simulation branch
        // above advanced the data being drawn here (frozen spin, frozen
        // camera, frozen tint, frozen hostile). Step 13 changed HOW the
        // path is spelled, not WHAT it draws: the same view matrix,
        // per-entity texture select, collision tint, and screen-space
        // digits now submit through pe::Renderer. Step 19 asks the
        // question through the boundary (pe::drawsWorld).
        if (pe::drawsWorld(currentState)) {
            // --- Steps 4-10 + Phase 5: the world pass, through the
            // renderer boundary ---
            // Inside drawWorld, unchanged: glUseProgram, the shared
            // triangle VAO, texture unit 0, per-entity texture by index
            // convention (0 = player, 1..2 = scenery, 3+ = hostiles),
            // the projection * view * model upload, the white/red tint
            // from the colliding flags, and one draw call per entity.
            // Step 15: the VIEW matrix now comes prebuilt from the
            // camera boundary; the renderer performs no camera math.
            // Step 79: PLAYING uses point lighting (player emits warm light),
            // other states keep flat rendering (non-breaking).
            if (currentState == pe::GameState::PLAYING) {
                pe::LightingState lights;
                lights.ambient = {pe::Vec3(0.03f, 0.03f, 0.06f), 1.0f};
                for (const auto& e : activeScene->entities) {
                    if (e.roleId == static_cast<int>(pe::ArcadeRole::Player)) {
                        lights.addLight({e.position, pe::Vec3(1.0f, 0.85f, 0.6f), 5.0f, 1.8f});
                        break;
                    }
                }
                renderer.drawWorld(camera.projection(), camera.view(), activeScene->entities, colliding, lights);
            } else {
                renderer.drawWorld(camera.projection(), camera.view(), activeScene->entities, colliding);
            }

            // Integration sprint: tile pass (Step 63 rendering). Cached per scene
            // (F-04) — rebuild only on switch, not per-frame (Step 63 ruling stands).
            // Depth 0 draws first; roleId 3 opaque to scans. Alt scene empty: no-op.
            if (!cachedTileEntities.empty()) {
                renderer.drawWorld(camera.projection(), camera.view(), cachedTileEntities, cachedTileClear);
            }

            // Integration sprint: particle pass (Step 70 rendering). Same
            // converter pattern — crimson slot, top depth, zeroed flags —
            // so sparks draw over the frozen scene. Empty pool: skipped.
            if (!burst.empty()) {
                const std::vector<pe::Entity> sparkEntities =
                    pe::particlesToEntities(burst, 2, 4, 99);
                const std::vector<char> sparkClear(sparkEntities.size(), 0);
                renderer.drawWorld(camera.projection(), camera.view(), sparkEntities, sparkClear);
            }

            // --- Step 42: debug AABB wireframes (F1 toggle) — Step 96: + stats ---
            if (debugHitboxes) {
                renderer.drawAABBs(camera.projection(), camera.view(), activeScene->entities,
                                    static_cast<int>(pe::ArcadeRole::Player));
                // Cheap stats: entity count, tile count, dt ms
                std::string stats = "ENTS " + std::to_string(activeScene->entities.size()) +
                                    " TILES " + std::to_string(cachedTileEntities.size()) +
                                    " DT " + std::to_string(static_cast<int>(dt*1000)) + "ms";
                renderer.drawTextString(stats, -5.75f, 2.4f, camera.projection(), pe::TextAlign::Left);
            }

            // --- Game Build Phase 3/4: UI layer — survival timer + high score ---
            // Step 21: the number formatting and the two layout
            // constants moved into the UI boundary (src/ui.h);
            // drawHud() runs the same two-call sequence in the same
            // order. The GLYPHS are still drawn by the renderer —
            // screen-space (projection * model, NO VIEW, so they stay
            // fixed to the window while WASD pans the world),
            // blending ON for text only, white tint, same atlas.
            // The DISPLAY GATE stays here: shown in every non-menu
            // state — live during PLAYING, frozen during PAUSED (the
            // simulation gate stopped the clock, so the number stops
            // with it), and the FINAL time on GAME_OVER.
            pe::drawHud(renderer, camera.projection(), survivalTime, highScore);
            // Integration sprint: extended-text state labels (Step 66 — first
            // in-game execution of drawTextString beyond digits) and the
            // console overlay (Step 68 — no-op unless open). Centered on the
            // origin; the HUD rows above are untouched.
            if (currentState == pe::GameState::PAUSED) {
                renderer.drawTextString("PAUSED", 0.0f, 0.5f, camera.projection(), pe::TextAlign::Center);
            } else if (currentState == pe::GameState::GAME_OVER) {
                renderer.drawTextString("GAME OVER", 0.0f, 0.5f, camera.projection(), pe::TextAlign::Center);
            } else if (currentState == pe::GameState::WIN) {
                renderer.drawTextString("YOU WIN", 0.0f, 0.5f, camera.projection(), pe::TextAlign::Center);
            }
            pe::drawConsole(renderer, camera.projection(), console);
        } else if (currentState == pe::GameState::MENU) {
            // Step 82: menu instructions — additive, centered, no new fonts
            renderer.drawTextString("SPACE START  2 ALT", 0.0f, 0.6f, camera.projection(), pe::TextAlign::Center);
            renderer.drawTextString("ARROWS/WASD MOVE  ESC PAUSE", 0.0f, -0.1f, camera.projection(), pe::TextAlign::Center);
            renderer.drawTextString("AVOID RED  SURVIVE", 0.0f, -0.8f, camera.projection(), pe::TextAlign::Center);
            // --- Step 121: MENU buttons, additive below the instructions ---
            // Labels only (no backdrop, no styling): drawButton draws the
            // centered label; the hit rects above are invisible but live.
            pe::drawButton(renderer, camera.projection(), menuStartButton);
            pe::drawButton(renderer, camera.projection(), menuAltButton);
            // Step 202 amendment: the console overlay draws in the MENU
            // too (an open console must be VISIBLE — before this, the
            // MENU branch never drew it even when open).
            pe::drawConsole(renderer, camera.projection(), console);
        }

        // --- Step 202: opt-in 3D debug-frame trigger (diagnostic hook) ---
        // "debug3d on" at the console flips the toggle; this runs ONLY
        // when on. Per frame: enable the 3D view (perspective + a fixed
        // eye that sees the cube), draw the unit cube with a depth-only
        // clear, then RESTORE the ortho mode — the camera's persistent
        // state never stays 3D (the Step 193/196 round-trip restores
        // the exact live ortho box), so the 2D path of every later
        // frame is unaffected.
        if (debug3d) {
            // Step 204: stateless spin — angle = speed * total elapsed
            // (real unscaled dt; accumulates only while debug3d is on).
            // Model = translation * rotation: the rotation applies FIRST
            // to the local vertices (spin in place around the cube's own
            // center), then the translation places it — the reverse order
            // would orbit the cube around the world origin.
            debug3dElapsed += dt;
            camera.setPerspective(1.0472f, 0.1f, 100.0f);
            // Step 216: the per-frame setEyeTargetUp REMOVED - it
            // clobbered the debug3d cam command's values every frame
            // (the cam set lasted one frame at most). The eye/target
            // now come from the Camera's defaults (0,0,5) or the cam
            // command, and stick until changed.
            const pe::Mat4 spinModel = pe::Mat4::translation(0.0f, 0.0f, -2.0f) *
                                       pe::Mat4::rotationY(1.0f * debug3dElapsed);
            renderer.drawDebugMesh3D(pe::unitCubeVertices(), spinModel,
                                     camera.view(), camera.projection(), true);
            // Step 211: the meshId consumer — any Arcade entity with
            // meshId > 0 renders as a 3D cube under the same debug
            // camera. No Arcade entity sets meshId today, so this draws
            // nothing extra until one is bound (the path is live and
            // dischargeable). Pong/Platformer render passes never call
            // drawEntity3D.
            for (pe::Entity& e : activeScene->entities) {
                renderer.drawEntity3D(e, camera.view(), camera.projection());
            }
            camera.setOrthographicMode();
        }

        // Step 227/228: the deferred spawn queue flushes at
        // end-of-frame, OUTSIDE any entity iteration.
        activeScene->flushSpawns();

        // C. Swap buffers
        // GLFW uses double buffering. This swaps the front buffer (what we see)
        // with the back buffer (what we just drew to).
        glfwSwapBuffers(window);
    }

    // 7. Cleanup
    // --- Step 13: GPU resources belong to the renderer now ---
    // One call replaces the ten hand-written delete calls that used to
    // live here; the reverse-creation order is preserved inside
    // pe::Renderer::shutdown(). Audio was never rendering, so its
    // teardown stays in main.cpp below.
    renderer.shutdown();
    // --- Step 9/10 / Step 20: audio cleanup, through the boundary ---
    // pe::Audio::shutdown() keeps the reverse creation order — every
    // pool slot first (each registered WITH the engine), then the
    // engine itself, which stops the mixing thread and closes the OS
    // audio device. Audio is independent of OpenGL, so its teardown
    // order relative to the GL calls does not matter.
    audio.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
