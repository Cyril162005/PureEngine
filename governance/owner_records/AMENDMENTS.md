# owner_records/AMENDMENTS.md — recovered-decision amendments (PE-GOV-001C)

The verbatim owner block is archived at
`governance/owner_records/RECOVERED_OWNER_RECORDS.md`
(SHA-256 `EBBE9FFAE53B496DAA637FBF595A4621513D05D9CF748BF29B4F873B97E55177`,
recorded 2026-12-07). Provenance: **owner-pasted into OpenCode 2026-12-07;
advisor-channel transcription from session export** — it is NOT the original
export file, and it is never edited; amendments live only here.

## A5 — smoke-card entity-0 halfExtents.z amendment: OWNER_APPROVED

- **Status: OWNER_APPROVED (owner decision D1, 2026-12-07)** — supersedes the
  earlier EVIDENCE_RECOVERED / OWNER_CONFIRMATION_REQUIRED entry.
- Amendment: entity 0 **field 11 (halfExtents.z) `0.0000` -> `0.4000`** in BOTH
  harnesses; `parentIndex` stays `-1` on both rows.
- The exact corrected entity-0 line (the 7047 card with only that field changed):
  ```
  entity=1.0000,2.0000,3.0000,0.0000,0.1000,1.5000,2.0000,1.0000,0.4000,0.6000,0.4000,2,3,2,2.0000,0.5000,-0.3000,0.1000,0.5000,0,0.1500,8.0000,20.0000,0.8000,0.3000,0.9000,4,2,75.0000,1.5000,"hostile, fast",-1,2.0000,"walk\"left",1
  ```
- Reason (owner-cited): drawEntity3D scales Z by
  `halfExtents.z * scale.z * 2.0f` (src/renderer.h ~818-819); z=0 collapses the
  tetrahedron; rows 2/3/5 would false-FAIL.
- Consequence: the harnesses are NOT byte-identical to the P2 baseline; **P2
  stays separate** (owner-stated).
- The geometry question is NOT reopened.

## CMake +24 (GEN-362 build-system deviation): RATIFIED / CLOSED

- **Status: RATIFIED, CLOSED (owner decision D2, 2026-12-07)** — the owner
  RE-AFFIRMS the 2026-11-08 ratification (msg 6747, verbatim in the archive,
  Section 2). The later "ratify or narrow: OPEN" listings were **advisor prompt
  errors**. CMakeLists.txt is not modified.
- Supersedes the interim "option (b) CONFLICTED / OWNER DECISION REQUIRED"
  entry of 2026-12-07 (kept above in history; this entry governs).

## M1–M13 / M14 — the registered mutation list

- Source: recovered Section 3 (export msg 7454, 2026-12-03) — the
  **owner-authored replacement** for the unrecoverable original list (that fact
  is recorded). Verbatim list: archive Section 3.
- M1 drop meshfile table emission and/or trailing meshRef field → P-CHAIN bytes
  (run as M1a/M1b in TEST-362M). M2 skip post-load meshId resolution → P-CHAIN
  state. M3 remove path validation → path-safety. M4 remove OBJ rejection →
  load-rejection + consumer (run as M4a/M4b). M5 remove registerMesh guard →
  P-COLL. M6 over-broad guard → P-RELOAD. M7 skip shrink cleanup → P-SHRINK.
  M8 reserve ids before validation → P-REJECT clause b (CANNOT APPLY — no site).
  M9 partially applied transition → P-REJECT clause b. M10 remove conflict scan
  → P-CONFLICT. M11 skip reservation growth → P-ASSIGN. M12 shrink sweep erases
  non-scene → P-SHRINK survival. M13 live-registry staging write → P-CONFLICT /
  P-REJECT / P-SHRINK.
- **M14 EXCLUDED — only pin is the P-COMMIT stub. NOT PROVEN. Do not author
  P-COMMIT.**
- Execution evidence: TEST-362M/362D runs (pre-repair survivors M3/M4a/M4b/M5/
  M12 repaired and re-mutated CAUGHT; M9 CAUGHT after the staging pin; M8
  CANNOT APPLY; M13 caught by the data-identity assert).

## Smoke card + statuses (recovered Section 4; msg 7046/7191/7197)

- Acceptance rule (msg 7046): **8/8 PASS required; any FAIL or NOT TRIED
  blocks; rows 2 and 5 NOT WAIVABLE.**
- Execution status (msg 7191, 2026-11-22, authoritative): **Row 1 PARTIAL ·
  Row 7 PARTIAL · Rows 2-6 and 8 NOT TRIED. NO row has a recorded PASS.** The
  owner stopped manual testing.
- **"8/8 PASS (owner-run)" claims are WITHDRAWN**; any push justification that
  used that claim is **incorrect**. TEST-362C/D stand on ctest/mutation/hash
  only.
- The full 8-row procedures, run order (1 → 7 → 2 → 3 → 4 → 5 → 6 → 8), row
  limits (row 3 DEDUP-only), and both harnesses (WITH A5 APPLIED) are recorded
  verbatim in the archive (Section 4). The harnesses match
  `Testing/HarnessA.txt` / `Testing/HarnessB.txt` except for the A5 field
  (0.0000 → 0.4000) and Harness B's meshfile/scene-name differences as noted.

## Multi-channel lesson (finding of record)

Owner decisions live in **more than one channel** (OpenCode session export AND
advisor chats). Export-only searches misclassify decisions as MISSING. Every
recovered decision carries **channel, date, and message ref**. Recorded in
CHANGE_RECORDS/PE-GOV-001.json and CURRENT_STATE.md.


## DRAW clauses (Step 179 GL gate, SMOKE_TEST 7.1-7.8): NOT PROVEN - owner decision 2026-12-07

Source: owner message PE-GOV-001D (2026-12-07). **ALL DRAW clauses = NOT
PROVEN.** No smoke row has a recorded PASS, so **no smoke-coverage substitution
applies**. The DRAW clauses may be revisited ONLY after the owner runs the
smoke and the rows carry evidence. This closes the standing "DRAW clauses:
owner decision pending" item; the decision is NOT PROVEN (not FAILED, not
ACCEPTED).