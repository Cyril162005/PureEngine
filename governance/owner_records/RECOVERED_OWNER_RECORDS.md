<!--
PROVENANCE (PE-GOV-001C, 2026-12-07): owner-pasted into OpenCode 2026-12-07;
advisor-channel transcription from session export (msgs 7385 / 6747 / 7047 /
7454 / 7191). This is NOT the original export file; it is the owner's inline
recovery block, archived verbatim below the marker line. Never edit the block;
amendments go only in AMENDMENTS.md.
-->

=== OWNER DECISIONS (Cyril, 2026-12-07) ===
D1. A5 is OWNER_APPROVED.
    halfExtents.z on entity 0 = 0.4000 in BOTH harnesses.
    parentIndex = -1 on both rows.
    Reason: drawEntity3D scales Z by halfExtents.z * scale.z * 2.0f
    (src/renderer.h ~818-819); z=0 collapses tetrahedron; rows 2/3/5 would false-FAIL.
D2. CMake +24: I RE-AFFIRM my 2026-11-08 ratification (msg 6747).
    Status RATIFIED, CLOSED.
    Later "ratify or narrow: OPEN" listings were advisor prompt errors.
    Do not modify CMakeLists.txt.

=== SECTION 1 — RULING (export msg 7385, 2026-12-02) ===
Copy byte-for-byte into PROJECT_RULING.md. All eight sections. Do not shorten.

# PureEngine Ruling Sequence — Architecture Direction (2026-12-02)

## Status
- Decision channel: owner + primary chat only until this ruling is shared.
- Other models/agents act on this document only after the owner pastes it.
- No silent scope expansion.

## 1. Architectural destination
PureEngine targets a **systems + subsystems** architecture.
It does **not** treat "raylib-style plain module" as the end state for Graphics
or any major area.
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

=== SECTION 2 — CMAKE (export msg 6747, 2026-11-08) ===
"CMake: the GEN-362 +24 lines are RATIFIED as a disclosed required amendment
(scene_persist.cpp now calls loadMeshFromObj, so mesh3d_obj.cpp must link into
every target that compiles it). Do not modify CMakeLists.txt.
Lesson to record later: build-system files must appear in future authorized
write lists."

=== SECTION 3 — M1–M13 (export msg 7454, 2026-12-03) ===
Owner-authored replacement for the unrecoverable original. Record that fact.
M1  drop meshfile table emission and/or trailing meshRef field -> P-CHAIN bytes
M2  skip post-load meshId resolution -> P-CHAIN state (meshId == kSceneMeshRefBase + r - 1)
M3  remove meshfile path validation -> path-safety pin
M4  remove missing/unloadable-OBJ rejection -> load-rejection (+ consumer adversarial)
M5  remove registerMesh scene-owned guard -> P-COLL
M6  make guard over-broad so legitimate scene attach is refused -> P-RELOAD
M7  skip shrink cleanup -> P-SHRINK (66-68 unregistered/unguarded)
M8  reserve scene mesh ids before load validation completes -> P-REJECT clause b
M9  allow partially applied transition on failed load -> P-REJECT clause b
M10 remove pre-attach conflict scan -> P-CONFLICT
M11 meshassign: skip reservation growth for a new file -> P-ASSIGN (new mesh scene-owned)
M12 shrink cleanup also erases non-scene registrations -> P-SHRINK survival (3/5/13)
M13 mutate live registry during staging instead of candidate -> P-CONFLICT / P-REJECT / P-SHRINK
M14 EXCLUDED — only pin is P-COMMIT stub. NOT PROVEN. Do not author P-COMMIT.

=== SECTION 4 — SMOKE CARD + A5 ===
Acceptance rule (msg 7046): 8/8 PASS required; any FAIL or NOT TRIED blocks;
rows 2 and 5 not waivable.
Execution status (msg 7191, 2026-11-22, authoritative):
  Row 1 PARTIAL · Row 7 PARTIAL · Rows 2–6 and 8 NOT TRIED
  NO row has a recorded PASS. Owner stopped manual testing.
"8/8 PASS (owner-run)" claims are WITHDRAWN. Annotate any push justification
that used that claim as incorrect. TEST-362C/D stand on ctest/mutation/hash only.

Harness A (row 2) — WITH A5 APPLIED:
# scene v2
scene=smoke_row2
meshfile=mesh_tetrahedron.obj
entity=1.0000,2.0000,3.0000,0.0000,0.1000,1.5000,2.0000,1.0000,0.4000,0.6000,0.4000,2,3,2,2.0000,0.5000,-0.3000,0.1000,0.5000,0,0.1500,8.0000,20.0000,0.8000,0.3000,0.9000,4,2,75.0000,1.5000,"hostile, fast",-1,2.0000,"walk\"left",1
entity=-3.0000,0.5000,2.0000,0.0000,-0.2000,0.8000,0.8000,0.8000,0.3000,0.3000,0.0000,1,1,1,1.0000,0.0000,0.0000,0.0000,1.0000,1,0.1000,12.0000,25.0000,0.2000,0.9000,0.4000,1,1,200.0000,10.0000,"scenery",-1,1.0000,""

Harness B (row 7) — same as A except:
scene=smoke_row7_missing
meshfile=no_such_mesh_zz.obj

Run order: 1 → 7 → 2 → 3 → 4 → 5 → 6 → 8.
Author each harness IMMEDIATELY before its consuming scene_reload.
Row 7 before ANY scene_dump.
Row 1: launch PureEngine.exe; backtick toggles console; no crash.
Row 7: scene_reload refuses; entities count + pick/visual identical before/after.
Row 2: scene_reload; debug3d on; debug3d cam 1.0 2.0 8.0 1.0 2.0 3.0;
       tetrahedron at (1,2,3). NOT WAIVABLE.
Row 3: meshassign 0 mesh_tetrahedron.obj; meshRef 1; mesh on entity 0.
       LIMIT: DEDUP only (growth not covered).
Row 4: scene_dump; meshfile= present; entity-0 ends ,1.
Row 5: scene_dump then scene_reload; mesh persists; no attach-failure. NOT WAIVABLE.
Row 6: copy to scene_dump_row5.txt; entity 0 = 34 commas, entity 1 = 33;
       reset; scene_dump; orphan meshfile= remains; all rows 33 commas.
Row 8: Pong.exe then Platformer.exe; each opens, renders, input, clean exit.

A5 OWNER_APPROVED 2026-12-07: field 11 halfExtents.z on entity 0 is 0.4000
in both harnesses. Not byte-identical to P2 baseline; P2 stays separate.
