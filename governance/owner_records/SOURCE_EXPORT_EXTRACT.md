# PureEngine — recovered owner records (extracted verbatim from the session export pureengine_main__1_.json)

Extraction method: programmatic copy from the export. Nothing retyped. Provenance and message index given per section.
Status of this file: EVIDENCE OF WHAT THE OWNER SAID. It is not itself a ruling.

## 1. Ruling Sequence 2026-12-02 (export msg 7385, 2026-12-03 00:16 UTC; owner paste of the primary-chat block)
# PureEngine Ruling Sequence — Architecture Direction (2026-12-02)

## Status
- Decision channel: owner + primary chat only until this ruling is shared.
- Other models/agents act on this document only after the owner pastes it.
- No silent scope expansion.

## 1. Architectural destination
PureEngine targets a **systems + subsystems** architecture.

It does **not** treat “raylib-style plain module” as the end state for Graphics or any major area.

Existing foundation remains intact:
- Core, Entity/Scene, Render, Simulation, Track B (and related ACCEPTED work) stay valid.
- Growth is by systems/subsystems with stable interfaces, not by rewrite.

## 2. Compatibility law (hard)
No new subsystem may break an existing verified subsystem without:
1. Explicit owner-approved migration plan
2. Regression tests
3. Rollback plan

Rules of change:
- Audit first
- Preserve interfaces
- Add before replace
- Test independently
- Integrate one architectural change at a time
- Git checkpoint every verified change
- Benchmark on target low-end PC

## 3. Adopt vs Adapt
- **Adopt** = take the engineering concept
- **Adapt** = redesign it for PureEngine (C++17, OpenGL 3.3, GLFW, miniaudio, low-end PC)

PureEngine must not become a miniature Unreal, Godot, or O3DE.
Borrow principles; keep its own shape and weight.

## 4. Systems map (target, not current backlog)
Target systems (north star only):
- PureEngine Core
- Graphics System
- World System
- Simulation System
- Animation System
- Resource / Asset System
- Interaction / Gameplay System
- Audio System
- Networking System
- Platform System
- Development / Tooling System
- Extension / Framework / MCP System

This list is **not** permission to implement all of them now.

## 5. Current priority (first engineering target)
**Resource System boundary + verification debt**

Why first:
- Unlocks later Graphics/World/Animation/Audio/Tooling work
- Enables more autonomous agent coding
- Reduces human-only debugging loops
- Avoids perfection stalls

In scope for the first slice:
1. Honest skip ledger / real pin activation where CPU-safe
2. Clear resource load / fail / identity surface
3. Keep existing loaders working; add beside, do not replace

Out of scope for the first slice:
- Full asset pipeline / packaging product
- Networking, GAS, World Partition, Gems, MCP
- Full Graphics pipeline redesign
- Any break of ACCEPTED systems without the compatibility law

## 6. Implementation discipline
- Prefer engineering development days over endless investigation
- Bounded slices with explicit in/out
- Independent tests required
- No year-long standstill chasing perfection
- Low-end CPU/GPU remains the first hardware bar

## 7. Next actions after this ruling
1. Owner shares this ruling with other agents/chats when desired
2. First bounded step: Resource + verification debt (exact card still to be authorized)
3. Only after that: Graphics/World subsystem boundaries under the same laws

## 8. Explicit non-goals (until opened)
- Becoming a mini-Unreal/Godot
- Silent replacement of ACCEPTED interfaces
- Treating the full systems map as the immediate backlog
- Faking GL/context to force pin green

---
**End of ruling sequence.**
Owner may amend only by a later dated ruling.

NOTE: this is the full block. Earlier advisor "verbatim" copies omitted the "Why first" bullets in section 5 and were not identical.

## 2. CMake +24 owner ratification (export msg 6747, 2026-11-08 02:02 UTC, owner message)
CMake: the GEN-362 +24 lines are RATIFIED as a disclosed required amendment (scene_persist.cpp now calls
loadMeshFromObj, so mesh3d_obj.cpp must link into every target that compiles it). Do not modify CMakeLists.txt.
Lesson to record later: build-system files must appear in future authorized write lists.

NOTE: ratified 2026-11-08, wording "RATIFIED as a disclosed required amendment". Later owner prompts (msgs 7224, 7282, 7388) list "CMake +24 ratify or narrow" as OPEN: the owner's own records conflict.
NOTE: the quote "RATIFIED as a disclosed amendment. Basis: ... " dated 2026-12-03 that an advisor supplied was NOT found in this export.

## 3. Smoke acceptance rule and approved card
Owner decision (msg 7046, 2026-11-15 04:01 UTC): "8/8 PASS required; any FAIL or NOT TRIED blocks; rows 2 and 5 not waivable."
Final card produced by Main (msg 7047, 2026-11-15 04:01 UTC), approved structure, all rows NOT TRIED at issue:

# STEP 362 — OWNER SMOKE CARD (final, runnable; all rows NOT TRIED)

**Harness note (A1):** these files are **NOT byte-identical to the P2 baseline** — parentIndex is set to −1 on both rows; all other values are exactly the decoded P2 baseline values. The P2 baseline remains its own separate test (tests/hostile_data_test.cpp:4195-4250).

## Harness A — `savedata\scene_dump.txt` (for Row 2)

```
# scene v2
scene=smoke_row2
meshfile=mesh_tetrahedron.obj
entity=1.0000,2.0000,3.0000,0.0000,0.1000,1.5000,2.0000,1.0000,0.4000,0.6000,0.0000,2,3,2,2.0000,0.5000,-0.3000,0.1000,0.5000,0,0.1500,8.0000,20.0000,0.8000,0.3000,0.9000,4,2,75.0000,1.5000,"hostile, fast",-1,2.0000,"walk\"left",1
entity=-3.0000,0.5000,2.0000,0.0000,-0.2000,0.8000,0.8000,0.8000,0.3000,0.3000,0.0000,1,1,1,1.0000,0.0000,0.0000,0.0000,1.0000,1,0.1000,12.0000,25.0000,0.2000,0.9000,0.4000,1,1,200.0000,10.0000,"scenery",-1,1.0000,""
```

## Harness B — `savedata\scene_dump.txt` (for Row 7; only the meshfile line differs)

```
# scene v2
scene=smoke_row7_missing
meshfile=no_such_mesh_zz.obj
entity=1.0000,2.0000,3.0000,0.0000,0.1000,1.5000,2.0000,1.0000,0.4000,0.6000,0.0000,2,3,2,2.0000,0.5000,-0.3000,0.1000,0.5000,0,0.1500,8.0000,20.0000,0.8000,0.3000,0.9000,4,2,75.0000,1.5000,"hostile, fast",-1,2.0000,"walk\"left",1
entity=-3.0000,0.5000,2.0000,0.0000,-0.2000,0.8000,0.8000,0.8000,0.3000,0.3000,0.0000,1,1,1,1.0000,0.0000,0.0000,0.0000,1.0000,1,0.1000,12.0000,25.0000,0.2000,0.9000,0.4000,1,1,200.0000,10.0000,"scenery",-1,1.0000,""
```

## Run card (order fixed; harness authored immediately before each consuming `scene_reload`)

| # | Row | Commands | Prerequisite | Expected observable | Waivable | Result |
|---|---|---|---|---|---|---|
| 1 | 1 | Launch `build\Release\PureEngine.exe`; press backtick | none | Console toggles open/closed; no crash | Y | |
| 2 | 7 | Author Harness B to `savedata\scene_dump.txt` (before ANY `scene_dump` this session); console: `scene_reload` | Harness B on disk; nothing has run `scene_dump` yet | Refusal (`scene_reload failed: file not found or malformed`); live scene unchanged = `entities` count plus a pick/visual comparison immediately before and after the rejected reload | Y | |
| 3 | 2 | Author Harness A (overwrites B); console: `scene_reload`, then `debug3d on`, then `debug3d cam 1.0 2.0 8.0 1.0 2.0 3.0` | 3D path is opt-in; the 2D pass skips meshId ≠ 0 (renderer.h:519) | The tetrahedron renders at (1,2,3) | **N** | |
| 4 | 3 | Console: `meshassign 0 mesh_tetrahedron.obj` | Row 2 done; entity 0 exists | Echo `meshassign: entity 0 -> meshRef 1`; the mesh appears on entity 0. **Limit: DEDUP only — table GROWTH is not covered.** *(Optional owner choice, outside 8/8: `meshassign 1 mesh_wedge.obj` would cover growth.)* | Y | |
| 5 | 4 | Console: `scene_dump`; then inspect `savedata\scene_dump.txt` | Row 3 done | File contains `meshfile=mesh_tetrahedron.obj`; the entity-0 row ends `,1` | Y | |
| 6 | 5 | Console: `scene_dump`, then `scene_reload` (debug3d stays on) | Row 4 done | Mesh persists after reload; NO `scene_reload failed: mesh attachment failed` | **N** | |
| 7 | 6 | (a) Inspect the row-5 dump: entity 0 = 34 commas, entity 1 = 33 commas. (b) Shell: `copy savedata\scene_dump.txt savedata\scene_dump_row5.txt`; console: `reset`, then `scene_dump`; inspect again | Row 5 dump on disk | (a) 34/33 as stated. (b) The orphan `meshfile=mesh_tetrahedron.obj` line remains; every entity row has 33 commas | Y | |
| 8 | 8 | Launch `build\Release\Pong.exe`, then `build\Release\Platformer.exe`; play briefly | none | Per game: window opens, renders, responds to input, no crash, clean exit | Y | |

**Acceptance (owner decision, recorded):** 8/8 PASS required; any FAIL or NOT TRIED blocks; rows 2 and 5 not waivable. Fill only the Result column with PASS / FAIL / NOT TRIED.

No smoke execution, no marks made, no edits, no commits, no push, no GL pins, no M1-M14, no Step 363, no Stage 6B. **STOP.**

Owner amendments that shaped it (msg 7046):
SESSION: PureEngine_main
STEP 362 — CHECKLIST APPROVED with amendments. Read-only. No further review round.

Owner: 8/8 PASS required; any FAIL or NOT TRIED blocks; rows 2 and 5 not waivable.
Three facts accepted as returned. No parentIndex audit.

A1. In BOTH harness files set parentIndex = -1 on BOTH entity rows; all other fields exactly as returned. State in the card: the harness is NOT byte-identical to the P2 baseline; P2 remains its own separate test.
A2. Run order, harness authored IMMEDIATELY before each scene_reload that consumes it:
 1 Row 1; 2 Row 7 (before any scene_dump); 3 Row 2 (+ debug3d on, debug3d cam 1.0 2.0 8.0 1.0 2.0 3.0); 4 Row 3 (meshassign 0 mesh_tetrahedron.obj); 5 Row 4 (scene_dump, inspect meshfile= and trailing ,1 on entity 0); 6 Row 5 (scene_dump, scene_reload); 7 Row 6; 8 Row 8.
A3. Row 6 must check BOTH: (a) the row-5 dump has entity 0 at 34 commas and entity 1 at 33; (b) then copy to savedata\scene_dump_row5.txt, reset, scene_dump: orphan meshfile= line remains, every entity row 33 commas.
A4. State the limit: row 3 exercises DEDUP only; table GROWTH is not covered. Optional owner choice: mesh_wedge.obj on entity 1.

Deliver the final runnable card only: both harness files verbatim, per-row commands, prerequisite, expected observable, waivable Y/N, empty results column (PASS/FAIL/NOT TRIED). Row 7 observable: `entities` count plus pick/visual before and after the rejected reload. Row 8 per game: opens, renders, responds to input, no crash, clean exit.

No smoke execution, PASS/FAIL marks, edits, commits, push, GL pins, M1-M14, Step 363, Stage 6B. STOP.

## 4. Smoke execution record (what actually happened)
- msg 7057 (2026-11-16): smoke blocked at console, "_" not typable. FIX-362-CONSOLE added (1323823).
- msg 7175 (2026-11-20): owner test "Shift+minus then scene_dump executed ... FIX-362-CONSOLE is VERIFIED functionally".
- msg 7191 (2026-11-22): "The owner has STOPPED manual testing." Owner-supplied: Row 1 = PARTIAL, Row 7 = PARTIAL (rejection observed; scene preservation NOT VERIFIED). "Do not upgrade either to PASS."
- No message in the export records PASS for any row. The "8/8" strings are the ACCEPTANCE REQUIREMENT (msgs 7006, 7019, 7046) and a report-template field (msgs 7224, 7282), not a result.

## 5. M1–M13 list (export msg 7454, 2026-12-03 03:25 UTC; owner-authored replacement for the unrecoverable original)
THE LIST (mutation -> pin/assert that must fail):
M1  drop the meshfile table emission and/or the trailing meshRef field -> P-CHAIN bytes clause
M2  skip the post-load meshId resolution -> P-CHAIN state clause (meshId == kSceneMeshRefBase + r - 1)
M3  remove meshfile path validation -> path-safety pin
M4  remove the missing/unloadable-OBJ rejection -> load-rejection assert (+ consumer adversarial case)
M5  remove the registerMesh scene-owned guard -> P-COLL
M6  make the guard over-broad so a legitimate scene attach is refused -> P-RELOAD
M7  skip the shrink cleanup -> P-SHRINK (66-68 unregistered/unguarded)
M8  reserve scene mesh ids before load validation completes -> P-REJECT clause b
M9  allow a partially applied transition on failed load -> P-REJECT clause b
M10 remove the pre-attach conflict scan -> P-CONFLICT
M11 meshassign: skip the reservation growth for a new file -> P-ASSIGN (new mesh scene-owned)
M12 shrink cleanup also erases non-scene registrations -> P-SHRINK survival clause (3/5/13 survive)
M13 mutate the live registry during staging instead of the candidate -> P-CONFLICT / P-REJECT / P-SHRINK
M14 EXCLUDED: its only pin is the P-COMMIT stub. NOT PROVEN. Do not author P-COMMIT.
