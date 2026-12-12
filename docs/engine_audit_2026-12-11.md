# Broad engineering audit — Core / Entity / Scene / Simulation / Render (2026-12-11)

Scope: a read-only source sweep of `src/` (entity, gamestate, collision, physics,
simulation, scene, lifecycle, events, components, particles, camera, input,
engine_time, ui, font, animation, prefab, tilemap, audio, lighting, shader,
resources, renderer, math) plus the `games/` consumers, at HEAD
`870785ad6685ffa6038b6558ba92b927a28bc160`.

Method: every finding below was read out of the actual source, with the
triggering scenario worked through by hand. **No finding was reproduced by
running code** unless its record says so — the audit itself is a source
review, and each item keeps its own evidence class. Every candidate that
could not be given a concrete triggering scenario was dropped.

Status legend: **VERIFIED** = reproduced/fixed and proven by a test ·
**CONFIRMED (source)** = the defect is demonstrable from the source but not
yet exercised by a test · **NOT FIXED** = still open.

---

## F-1 — the F-04 flag-vector contract was violated → out-of-bounds read in `drawWorld`

| | |
|---|---|
| Where | `src/main.cpp:1060` (spawn) / `:2017` (flag rebuild) / `:2230` (draw) · `src/renderer.h:453` (assert) / `:600` (the raw read) |
| Class | memory safety (heap over-read, undefined behaviour) |
| Reachability | **shipped**: `ESC` → `PAUSED` → open the console (`` ` ``) → `spawn_prefab` + `ENTER` |

The collision-flag buffer `colliding` is rebuilt only inside the simulating
branch (`main.cpp:2017`). The console is pumped in `PAUSED` too
(`main.cpp:1901`) and its `spawn_prefab` command appends an entity
(`main.cpp:1060`), so the buffer was left one element short of the entity
list. `pe::drawsWorld` is true for every state except `MENU`
(`gamestate.h:78`), so the same frame drew the world with N+1 entities and N
flags; `if (colliding[i])` then read one element past the vector. The F-04
assert is compiled out in Release (`NDEBUG`), so the **shipped** executable
performed the over-read; a Debug build aborted on the assert instead.

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.3`.**

---

## F-2 — `EventBus::once()` unsubscribes AFTER the handler runs → unbounded recursion

| | |
|---|---|
| Where | `src/events.h:117-120` (the wrapper) · `src/events.h:97` (the snapshot) |
| Class | stack overflow (crash) |
| Reachability | **latent**: no shipped consumer uses `once()` today, but the file's own contract claims a re-entrant emit is safe |

`bus.once(type, h)` wraps the handler so that it unsubscribes *after* the
call. If `h` emits the same event type, the nested `emit` re-snapshots the
live slot list, which still holds the wrapper → the handler runs again →
infinite recursion.

The file header states the opposite ("emit() iterates a SNAPSHOT:
subscribing/unsubscribing (or emitting again) from inside a handler is safe
… so reentrant emit works"), so the contract is currently false for
`once()`.

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.4`.**
The slot is now removed **before** the handler runs. The one-shot handler
is entered exactly once, a re-entrant emit of the same type still reaches
the other subscribers, and the new headless case pins all three facts
(the reverted order was mutation-proven to fail it: entered 3 times
instead of 1).

---

## F-3 — `resolveSandboxPairs` never resolves a Sandbox body against a non-Sandbox static

| | |
|---|---|
| Where | `src/physics.h:281-282` (the promise), `:292` and `:297` (the filters) |
| Class | silent physics hole (a body passes through a static) |
| Reachability | **latent**: every static in the shipped arcade carries `roleId 3` (Sandbox), so the hole only opens for a static with another role |

The inner loop rejects any static whose `roleId` is not `Sandbox`, so a
dynamic Sandbox body is never pushed out of, or bounced off, a static tagged
with any other role (including the `Entity` default 0).

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.5`.**
A static/kinematic partner is now resolved against the Sandbox body
regardless of its role; a **dynamic** partner must still be a Sandbox body,
so the sandbox scope (and with it the catch mechanic) is unchanged. The new
headless case pins both halves: a Sandbox body is pushed out of a role-0
static, and a dynamic non-Sandbox partner is still not resolved (the
restored role filter was mutation-proven to fail the first half).

---

## F-4 — `Renderer::drawAABBs` ignores `alive` and uses the LOCAL position for parented entities

| | |
|---|---|
| Where | `src/renderer.h:1135-1149` (contrast `:590`, which uses `worldPosition`) |
| Class | contract violation (debug overlay only) |
| Reachability | reachable: the arcade's `F1` overlay, and `tools/editor0` |

`entity.h:191-194` documents that `alive == false` means the entity is
skipped by rendering — but the debug AABB overlay still draws dead entities
(e.g. after the `nohostiles` toggle). A parented entity's box is also drawn
at its local position while the sprite is drawn at the world position, so
the overlay does not match the sprite.

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.8`.**
The per-entity decision now lives in one pure helper
(`Renderer::aabbOverlayBox`): a dead entity gets no box, and a parented
entity's box is drawn at its **world** position — exactly the rule the
sprite path uses. The helper is testable headlessly (the same pattern as
the F-04 flag lookup), and both mutations were caught: dropping the alive
check and using the local position each failed the new case.

*Deliberately not changed (recorded, not dropped):* the overlay still draws
a box for `meshId != 0` entities, which the 2D pass skips — the overlay's
purpose is to show each entity's collision box, and that needs the owner's
eye.

---

## F-5 — `commitMeshAttach` can half-commit

| | |
|---|---|
| Where | `src/scene_mesh_attach.h:175` (the registry swap), `:178` (the scene swap), `:181-185` (the late bounds check) |
| Class | atomicity violation |
| Reachability | latent: the shipped callers pre-validate the index |

The commit swaps the renderer registry and the scene's mesh file table and
only THEN rejects an out-of-range entity index and returns false — the
caller is told "nothing changed" while the live state already changed. The
file header and `FILE_MAP.json` both promise that the commit phase consists
only of noexcept moves.

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.7`.**
The entity-index validation now runs in the precondition block, *before*
the first mutation, so the commit phase below it is genuinely infallible
(moves and assignments only). A refused commit leaves the registry, the
scene-owned range, the mesh-file table and the entity references exactly
as they were. The new headless pin reproduces the old half-commit when
the check is moved back: the range, the table and the registry had all
changed although the commit returned false. The Blueprint **P-COMMIT**
pin is untouched — it stays a NOT-PROVEN, owner-held stub.

---

## F-6 — ground-friction decay is not clamped → the horizontal velocity REVERSES

| | |
|---|---|
| Where | `src/physics.h:584` |
| Class | arithmetic (sign inversion) |
| Reachability | latent: the platformer uses the fixed-step wrapper with 1/60 sub-steps, so the shipped path cannot reach the reversal |

`velocity.x -= velocity.x * wall.friction * dt * 25.0f` — with
`friction 0.8`, `dt 0.1` the decay factor is 2.0, so `velocity.x = 1`
becomes `-1` and the character slides backwards. The factor must be clamped
to `[0, 1]`.

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.5`.**
The factor is computed once and compared with `1.0`; the normal branch keeps
the original expression byte-for-byte (the shipped path, factor 0.333 at
1/60, is bit-identical) and the over-clamped branch stops the slide instead
of reversing it. The new headless case pins both directions (the removed
clamp was mutation-proven to fail it: +5 → −5 and −5 → +5).

---

## F-7 — `Renderer::destroyAll()` deletes the AABB VAO/VBO but never resets the names

| | |
|---|---|
| Where | `src/renderer.h:1260-1261` (the deletes) vs `:1269-1279` (the reset block) |
| Class | stale GL handle |
| Reachability | latent: `main.cpp:669-677` returns immediately on an init failure, so the shipped path does not reach a second teardown |

The documented contract ("destroyAll deletes every owned GL object and
resets all names to 0") is not met for `aabbVAO` / `aabbVBO`. A second
`destroyAll()` would delete stale names, and a recycled GL id would make
that delete a live, unrelated object.

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.9`.**
The reset block now covers every owned name — the two AABB names
included. A thin public accessor (`ownedGlNameCount()`) makes the
contract observable: it reports how many owned GL names are still set,
and `0` means the renderer owns no GL object any more. The new headless
check (with a real GL context, as the teardown calls `glDelete*`) proves
it: after `shutdown()` the count must be `0`. Removing the two resets
made it fail with *"after shutdown EVERY owned GL name must be reset to
0 (2 still set)"*.

---

## F-8 — `broadphaseGrid` builds its key by left-shifting a NEGATIVE signed value

| | |
|---|---|
| Where | `src/collision.h:281-283` |
| Class | undefined behaviour ([expr.shift]) |
| Reachability | latent: the helper has no shipped consumer and the existing test only uses non-negative coordinates |

`static_cast<long long>(cx) << 32` with `cx < 0` is undefined behaviour;
MSVC happens to produce the two's-complement value, other compilers need
not. The fix is to cast to `std::uint64_t` before shifting.

**Status: VERIFIED — fixed and committed under `PE-AUTO-003.6`.**
The key is built entirely in unsigned arithmetic (the map key type is
`uint64` too), producing the same bit pattern and the same injective key.
**The evidence class is stated plainly**: the defect is undefined
behaviour and is invisible in the MSVC codegen, so no runtime assertion
can fail before the fix on this toolchain. The check therefore has two
halves — a runtime contract (the key stays injective across the origin:
same negative cell pairs once, different negative cells pair zero times,
cells on opposite sides of the origin never pair) and a source pin (the
established `checkDropCamFit` pattern) that shifts no signed value. The
source pin is the half that fails on the old code: the reverted shift
failed it with *"the cell key must not shift a SIGNED value"*.

---

## Files reviewed with NO demonstrable defect

`entity.h`, `gamestate.h`, `lifecycle.h`, `components.h`, `particles.h`,
`camera.h`, `input.h`, `engine_time.h`, `ui.h`, `font.h`, `animation.h`,
`animation_data.h`, `prefab.h`, `tilemap.h`, `audio.h`, `lighting.h`,
`shader.h`, `resources.h`, `math/vec3.h`, `math/mat4.h`, `scene_persist.cpp`,
`window.cpp`, `pe_core.cpp` — plus `collision.h` (except F-8), `physics.h`
(except F-3/F-6), `simulation.h`, `scene.h`, `events.h` (except F-2),
`renderer.h` (except F-1/F-4/F-7), `scene_mesh_attach.h` (except F-5).

## Deliberately NOT reported

- `checkGrounded` / `groundFrictionAt` do not skip dead entities — latent
  only (no shipped consumer kills a static).
- `sweptMoveAndCollide` ignores a contact at exactly `t == 1.0` — a
  floating-point-exact edge case that cannot be triggered deterministically.
- The `commitMeshAttach` / `stageMeshAttach` duplication, the
  `restitution == 0.5f` sentinel and `Scene::clear()` not clearing
  `meshFiles` are documented/intentional behaviours.
