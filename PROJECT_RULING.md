# PROJECT_RULING.md - Owner Rulings of Record

Single source of truth for owner rulings that constrain agents working in this
repository. Amended only by a later dated ruling appended below. Agents must
read this file before any write-intent work.

## RULING 2026-12-02 - OWNER_SUPPLIED, RECOVERED (export msg 7385)

Provenance: owner-pasted into OpenCode 2026-12-07 (PE-GOV-001C); advisor-channel
transcription from the session export. The text below is byte-for-byte the
recovered Section 1 (all eight sections, unshortened), extracted mechanically
from the archived block governance/owner_records/RECOVERED_OWNER_RECORDS.md.
Earlier advisor copies were NOT verbatim and are superseded by this file.
Section 5 (Resource System boundary + verification debt) is a PRIORITY
statement, not an authorized work card - an exact card still requires owner
authorization.

```markdown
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
```

## RULING 2026-12-07 - D1/D2 (PE-GOV-001C continuation)

- **D1**: A5 is OWNER_APPROVED - halfExtents.z on entity 0 = 0.4000 in BOTH
  harnesses; parentIndex = -1 on both rows; reason: drawEntity3D scales Z by
  halfExtents.z * scale.z * 2.0f (src/renderer.h ~818-819). Full card:
  governance/owner_records/RECOVERED_OWNER_RECORDS.md (Section 4) +
  governance/owner_records/AMENDMENTS.md.
- **D2**: CMake +24 - the 2026-11-08 ratification (msg 6747) is RE-AFFIRMED;
  status RATIFIED, CLOSED. Later "ratify or narrow: OPEN" listings were advisor
  prompt errors. CMakeLists.txt is not modified.

## Amendment protocol

1. The owner supplies the ruling text in a message.
2. An agent appends it VERBATIM under a new dated ## RULING <date> heading and
   replaces any affected stub with a pointer to it.
3. No agent may reword, summarize, or infer owner text. A later dated ruling
   supersedes an earlier one; superseded text is kept, never erased.
