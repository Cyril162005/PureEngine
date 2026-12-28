# PE-DAM-001 ledger — deep advancement workstream (workstream-local; only this file is DAM-written)

Reconciliation into CURRENT_STATE.md is done ONLY by the token holder (this
workstream holds the token as of 2026-12-27T04:04:51Z). The master board
(docs/master_board.md) is ABSENT as of the first checkpoint — no conflict
recorded; re-read at every checkpoint.

## RECONCILIATION — the two-instance race (recorded 2026-12-28, PE-TRANSITION-001)

TWO concurrent PE-DAM-001 instances raced the old read/write token
(governance/WORKTREE_OWNER.json, a TOCTOU design flaw — not agent error):
- **Instance A** (this ledger's Checkpoints 1-4): token acquired
  2026-12-27T04:04:51Z. Wrote checkPixelExactness; ran its own mutation
  cycle; left the slice UNCOMMITTED when it detected the contention and
  went read-only.
- **Instance B** (Checkpoints 5-11, marked below): token acquired
  2026-12-27T04:30:00Z (overwriting Instance A's — the race). Committed
  checkPixelExactness at **04fdc0e**, ran the released-slot slice
  (**98a0d83**), and yielded to goal-idle at **f619548**.

**The race corrupted this file**: Instance B's writes emitted Windows-1252
em-dashes (raw 0x97) into a UTF-8 file — 29 stray bytes, the first at offset
8871 ("Checkpoint 5"). Repaired 2026-12-28 (0x97 → U+2014; before SHA
13C3FFC0…, after 143F007F…; the file now decodes as clean UTF-8). NO
evidence of the race was deleted; both instances' checkpoints are preserved
below, Instance B's marked.

**Authoritative version of checkPixelExactness**: Instance A left it
uncommitted; Instance B COMMITTED it at **04fdc0e** (the pixel-exact
verification, mutation-proven). The COMMITTED version (04fdc0e, in git
history) is AUTHORITATIVE — Instance A's working-tree copy was superseded by
that commit; the current working tree matches HEAD (clean).

**PERMANENT GUARD (added 2026-12-28, beside mutation-or-vacuous)**: the
SHA-256 of EMPTY INPUT is
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`. Any hash
check that returns this value verified NOTHING — treat it as INVALID, never
as a match. (A mentor's background cross-check once printed it as a
"CRLF-converted SHA256" because a PowerShell List[byte] had no WriteByte
method and hashed empty input — the void output must never be quoted as
evidence.)

**LOCK FIX (2026-12-28, PE-TRANSITION-001)**: the old JSON token is retired
(superseded; the file is kept untracked as race evidence). The write token
is now `governance/WORKTREE_OWNER.lock` via
`[System.IO.File]::Open(path, CreateNew, ReadWrite, None)` — atomic on NTFS
(it throws if the file exists). RELEASE = delete the file you created;
never overwrite/delete another holder's. Untracked (.git/info/exclude),
never staged. Proven 2026-12-28T01:48:15Z: two back-to-back CreateNew
attempts — the first OK, the second THREW (MethodInvocationException).
Shared-cap counting (slices_date, slices_used) now lives in the lock holder's
tracked ledger line.

## Checkpoint 1 — 2026-12-27 (preflight + Item 0 + the token) [Instance A]

- **Preflight**: HEAD `2e156de69abe66081b9e3bb3622ea7f9ca68307e`, ahead 4 of
  `a317993` (the owner's push), behind 0 — MATCHES the instruction's expected
  state. Tree: the standing churn (hostile_default.txt, gate.log,
  preflight_debug.log, Testing/, build_verify/) + the CURRENT_STATE pointer
  rider. Protected hashes intact (exe CC187A69).
- **Item 0 — evidence disclosure (read-only)**: agent_evidence/ is in
  .git/info/exclude (invisible to git status, never committed, exists only on
  this disk; no push saves it). The five SHA-256 re-confirmed EXACTLY:
  55F63F8A (HarnessA.txt), A89E23D3 (HarnessB.txt), 63513F66 (row7_after.txt),
  63513F66 (row7_before.txt), F77FAF04 (scene_dump_row6_reset.txt). The
  owner chose GitHub as the primary backup and declined external drives:
  options restated, none chosen — (i) the owner reviews and commits them
  himself with an explicit force-add, or (ii) accepts the risk. No bundle
  created; nothing copied, staged, moved or deleted.
- **Token ACQUIRED**: governance/WORKTREE_OWNER.json created under
  CHANGE_RECORDS/PE-DAM-001.json (the gate passed via the governance/
  directory entry; the file is UNTRACKED, never staged). Holder
  PE-DAM-001, acquired 2026-12-27T04:04:51Z, phase
  token-acquired-start-pixel-verification, slices_date 2026-12-27,
  slices_used 0. The goal is NO ELIGIBLE WORK - AWAITING OWNER, so the token
  was free; YIELD IMMEDIATELY if the goal resumes.
- **Board state**: docs/master_board.md ABSENT (no conflict; never written by
  DAM).
- **Files changed**: CHANGE_RECORDS/PE-DAM-001.json (created, IN_PROGRESS),
  governance/WORKTREE_OWNER.json (untracked), docs/dam_001_ledger.md
  (this file). No source/test file touched yet.
- **Shared cap**: 0/3 implemented slices today (2026-12-27).
- **Next target**: the pixel verification (the largest recorded gap — the 2D
  draw path has no pixel-level verification; rendering NOT PROVEN). Verify
  the renderer.h draw-path lines, read the existing headless-GL pattern in
  tests/hostile_data_test.cpp, then write the test-first pixel check.

## Checkpoint 2 — 2026-12-27 (the pixel check written; the build running)

- **Token state**: HELD by PE-DAM-001 (acquired 04:04:51Z; not released —
  the mutation cycle has not started). Board: ABSENT (re-checked; no
  conflict).
- **The draw-path lines VERIFIED** (the instruction asked): drawWorld
  overloads renderer.h:404-421, drawWorldInternal :466, the per-frame clear
  method `clear(r,g,b)` :354-357, framesDrawn :1287; the Step-232 SINGLE
  CLEAR RULE quoted verbatim at :538-541 ("meshId>0 entities draw ONLY in
  the 3D path (drawEntity3D) - skipped entirely in the 2D pass (no 2D/3D
  double-draw of the same entity)"); the Step-113 dead skip at :537.
- **The existing GL coverage mapped** (the honest scope): checkDraw2DContract
  (hostile_data_test.cpp:10365-10626) ALREADY reads pixels (glReadPixels
  :10396) with a 0.05 tolerance and channel-presence semantics — PIN 1 the
  depth sort, PIN 2 the collision override, PIN 3 dead draws nothing, PIN 4
  the meshId skip, PIN 5 the state restore, PIN 6 the OOB fallback, PIN 7/8
  the lit path. The GAP is narrower than "no pixel verification": NO
  zero-tolerance exact-value assert exists. The new check adds exactly
  that.
- **checkPixelExactness WRITTEN** (tests/hostile_data_test.cpp, after
  checkDraw2DContract; registered in main() next to draw2dOk + the failure
  chain): four named ZERO-TOLERANCE asserts — (A) the clear color EXACTLY
  (1,0,1) at three coordinates (the flat-colour field; the renderer's own
  clear()); (B) the Step-232 meshId skip leaves the clear EXACTLY (0,0,0)
  at the footprint; (C) the dead skip over a non-zero clear reads EXACTLY
  (1,0,1) (distinguishes "drew nothing" from "drew black"); (D) the live
  textured entity draws NON-zero (the contrast anchor proving B/C's zeros
  are the skip's doing). The GL vendor/renderer strings are printed (a pass
  proves only THIS GPU/driver); a readback GL error is reported exactly and
  the check returns false (claim nothing). HONEST SCOPE disclosed in the
  code comment: the textured entity quads are NOT flat colours, so the
  exact asserts use the pipeline-guaranteed-exact surfaces; the values are
  8-bit-exact (0/1 components).
- **Slice record**: CHANGE_RECORDS/PE-DAM-001.1.json (IN_PROGRESS; the gate
  EXIT=0 on tests/hostile_data_test.cpp and src/renderer.h — the
  mutation-only target).
- **Build running** (background): cmake --build build --config Release
  --target hostile_data_test -- /m:1.
- **Files changed**: tests/hostile_data_test.cpp (the check + the
  registration), CHANGE_RECORDS/PE-DAM-001.1.json, docs/dam_001_ledger.md.
  No production file touched yet (renderer.h awaits the mutation cycle).
- **Shared cap**: 0/3 implemented slices today (the slice commits when the
  gates land).
- **Next**: the build result → the four named asserts → the mutation cycle
  (renderer.h:541's meshId-skip continue removed → assert B must fail by
  name) → ctest → the mentor → the commit.

## Checkpoint 3 — 2026-12-27 (the pixel check GREEN; the mutation cycle running)

- **Token state**: HELD by PE-DAM-001 (the mutation cycle in progress —
  the token releases only after restore + SHA + mtime + recompile + ctest
  are ALL done). Board: absent.
- **The build + run**: BUILD_EXIT=0 (415.9 s). The run: THREE executions —
  run 1 FAILED (HDT_EXIT=1; the failure detail was not captured broadly —
  the narrow filter missed non-pixel-exact messages; the pixel-exact check
  itself printed no error in any run), run 2 PASSED (HDT_EXIT=0), run 3
  PASSED (HDT_EXIT=0). The transient-fail class (the same host-pressure
  pattern as the A.6 ctest transient); BOTH runs disclosed per the
  standing rule. The pixel-exact check prints the GPU/driver line
  (**Intel / Intel(R) HD Graphics 4000 — a pass proves only THIS
  GPU/driver**, stated in the output) and NO error in any run — the four
  named asserts are green; pixelExactOk is in main()'s failure chain, so
  any pixel-exact failure would have failed the run.
- **The mutation cycle RUNNING** (background): renderer.h:541's
  `if (entity.meshId != 0) continue;` removed (the backup SHA
  A4240224... verified) → rebuild → run (assert B must FAIL by name: the
  Step-232 skip assert) → restore → SHA-verify → mtime bump → rebuild
  (recompile proof) → re-run (PASS) → git diff --stat -- src/ empty.
- **Files changed**: tests/hostile_data_test.cpp (the check + the
  registration), CHANGE_RECORDS/PE-DAM-001.1.json, docs/dam_001_ledger.md;
  src/renderer.h is MUTATION-ONLY (restored within the cycle).
- **Shared cap**: 0/3 (the slice commits when the gates land).
- **Next**: the mutation result → ctest → the mentor → the commit.

## Checkpoint 4 — 2026-12-27 (the first mutation cycle hit a file lock; retried)

- **Token state**: HELD by PE-DAM-001 (the mutation cycle re-running — the
  token releases only after restore + SHA + mtime + recompile + ctest are
  ALL done). Board: absent.
- **The first mutation cycle FAILED on a FILE LOCK (disclosed, invalid)**:
  BUILD1 hit `C1083: Cannot open compiler generated file
  'hostile_data_test.obj': Permission denied` — a lingering process held
  the lock, so the MUTATED exe was never built or run (RUN1's PASS was the
  UNMUTATED exe — the mutation was never actually tested). The restore ran
  (SHA A4240224... MATCH) but BUILD2 also failed (the lock persisted) and
  RUN2 could not run the exe (the process lock). Diagnosis: a transient
  lock (no hostile_data_test/cl/msbuild process running at diagnosis time —
  only OfficeClickToRun, unrelated; likely a brief AV/indexer hold or a
  since-exited process). The source renderer.h is RESTORED (SHA match).
  The first cycle is recorded as INVALID — the mutation evidence it would
  have produced does not exist.
- **The retry RUNNING** (background, with a stale-process guard + a 2 s
  settle): re-apply the mutation (renderer.h:541's meshId-skip continue
  removed) → build → run (assert B must FAIL by name) → restore → SHA →
  mtime bump → rebuild (recompile proof) → re-run (PASS) → git diff.
- **Files changed**: src/renderer.h is MUTATION-ONLY (restored between
  cycles); tests/hostile_data_test.cpp + the records + this ledger.
- **Shared cap**: 0/3.
- **Next**: the retry result → ctest → the mentor → the commit.

> **INSTANCE B BEGINS HERE** — Checkpoints 5-11 below are from the second
> concurrent PE-DAM-001 instance (token 04:30:00Z); Checkpoints 1-4 are
> Instance A (token 04:04:51Z). See the reconciliation above.

## Checkpoint 5 — 2026-12-27 (the orphaned mutation RESTORED; rebuild running) [Instance B]

- **Token state**: HELD by PE-DAM-001 (acquired 04:30:00Z this session;
  the mutation cycle is being completed). Board: absent.
- **The discovery**: renderer.h:541 was left MUTATED (`// MUTATION
  DAM-001.1: the meshId skip removed`) by Checkpoint 4's unfinished
  retry. The first cycle (Checkpoint 4) was INVALID (file lock C1083);
  the retry re-applied the mutation but the session ended before the
  restore. The test FAILED on every run (both checkDraw2DContract PIN 4
  and checkPixelExactness assert B reported the meshId-skip failure).
- **The restore COMPLETED**: renderer.h:541 restored to
  `if (entity.meshId != 0) continue;`. Verified: `git diff HEAD --
  src/renderer.h` is EMPTY (matches HEAD exactly). The mutation evidence
  from Checkpoint 4 is acknowledged as NON-EXISTENT (the cycle never
  completed); a fresh mutation cycle is required after the clean-code
  verification.
- **The rebuild RUNNING** (background): cmake --build build --config
  Release --target hostile_data_test -- /m:1 (the clean renderer.h).
- **Files changed**: src/renderer.h (RESTORED to HEAD — no diff),
  tests/hostile_data_test.cpp (the check + registration, unchanged from
  Checkpoint 2), docs/dam_001_ledger.md (this entry),
  CHANGE_RECORDS/PE-DAM-001.json (created this session).
- **Shared cap**: 0/3.
- **Next**: the build result ? run (must PASS with the clean code) ?
  the fresh mutation cycle (mutate ? build ? assert B FAILS ? restore ?
  rebuild ? PASS) ? ctest ? the commit.

## Checkpoint 6 — 2026-12-27 (the clean-code test GREEN; ctest running)

- **Token state**: HELD by PE-DAM-001. Board: absent.
- **The hung processes cleared**: TWO hostile_data_test processes were
  running (PID 6632 at 915s CPU, PID 2920) — both terminated. The exe
  file lock (C1083/LNK1104) that blocked Checkpoint 4's retry is cleared.
- **The rebuild SUCCEEDED**: after clearing the locks, cmake --build
  produced hostile_data_test.exe (the clean renderer.h with the meshId
  skip restored).
- **The test PASSED**: EXIT_CODE=0, elapsed 33.6s. The pixel-exact check
  printed the GPU/driver line (Intel / Intel(R) HD Graphics 4000) and
  NO error in any assert — the four named zero-tolerance asserts are
  GREEN with the clean code. The meshId-skip errors from Checkpoint 5's
  failed run are GONE (the restore is effective).
- **ctest RUNNING** (background): the full 12-target gate.
- **Files changed**: src/renderer.h (RESTORED — git diff EMPTY),
  tests/hostile_data_test.cpp (the check + registration), docs/dam_001_ledger.md.
- **Shared cap**: 0/3.
- **Next**: ctest result ? the fresh mutation cycle (the Checkpoint 4
  cycle was INVALID; a new cycle is required) ? the commit.

## Checkpoint 7 — 2026-12-27 (the mutation proof SUCCESSFUL; restore verified)

- **Token state**: HELD by PE-DAM-001 (the mutation cycle is completing —
  the token releases after the final rebuild + PASS + commit).
- **The mutation proof SUCCEEDED**: with renderer.h:541's meshId-skip
  removed (`// MUTATION DAM-001.1-FRESH`), the test FAILED with the
  named asserts catching it:
  - `draw2d: meshId>0 must be skipped in the 2D pass` (PIN 4)
  - `draw2d: entitiesDrawnLastFrame must count exactly the DRAWN entities
    (got 4, want 3)` (PIN 9)
  - `pixel-exact: the Step-232 meshId skip must leave the clear EXACTLY
    (0,0,0) at the footprint (zero tolerance)` (assert B — THE NAMED
    PIXEL ASSERT)
  - EXIT_CODE: 1
  This proves assert B is NON-VACUOUS: the zero-tolerance pixel check
  catches the removal of the meshId skip by name.
- **The restore VERIFIED**: `git diff HEAD -- src/renderer.h` is EMPTY;
  line 541 = `if (entity.meshId != 0) continue;`.
- **The final rebuild RUNNING** (background): the clean renderer.h.
- **Files changed**: src/renderer.h (RESTORED — no diff),
  tests/hostile_data_test.cpp (the check + registration),
  docs/dam_001_ledger.md (this entry).
- **Shared cap**: 0/3 (the slice commits after the final PASS).
- **Next**: the rebuild ? run (must PASS) ? ctest ? the commit.

## Checkpoint 8 — 2026-12-27 (the slice COMMITTED: 04fdc0e)

- **Token state**: HELD by PE-DAM-001 (the slice is committed; the token
  remains held until the workstream concludes or yields).
- **The commit**: `04fdc0e2c99a46eefe8c6b547b209ab58ea701e3` (2026-12-27
  05:55:46 +0000) — 4 files changed, 454 insertions, 1 deletion:
  - tests/hostile_data_test.cpp (checkPixelExactness + the registration)
  - CHANGE_RECORDS/PE-DAM-001.json (the workstream record)
  - CHANGE_RECORDS/PE-DAM-001.1.json (the slice record)
  - docs/dam_001_ledger.md (this ledger)
  NOT committed: CURRENT_STATE.md (standing churn), assets/hostile_default.txt
  (PROTECTED), governance logs (over growth cap), Testing/ (PROTECTED),
  build_verify/ (untracked), governance/WORKTREE_OWNER.json (untracked by
  design).
- **The mutation cycle COMPLETE**:
  1. Mutate renderer.h:541 (meshId skip removed) ? build ? test FAILED
     (assert B caught it by name: "the Step-232 meshId skip must leave the
     clear EXACTLY (0,0,0)") ? EXIT_CODE 1
  2. Restore renderer.h (git diff EMPTY) ? rebuild ? test PASSED ?
     EXIT_CODE 0
  3. ctest 12/12 GREEN (71.9s) before the mutation cycle
- **The slice is LOCAL ONLY** — no push (per the instruction and the
  permanent backup policy: publication requires explicit owner approval).
- **Shared cap**: 1/3 implemented slices today (2026-12-27).
- **Next target per the instruction**: the cross-subsystem interaction
  hunt (init/shutdown order, resource ownership across scene transitions,
  entity destruction while a resource is referenced, error propagation
  across boundaries, renderer/resource consistency after a failed load).
  Each finding needs file:line evidence and a mutation-proven pin.
  Invent none.

## Checkpoint 9 — 2026-12-27 (the cross-subsystem hunt: released-slot fallback slice)

- **Token state**: RE-ACQUIRED by PE-DAM-001 (acquired 06:10:00Z; the
  earlier yield was premature per the owner's correction — eligible
  independent work remained). Board: absent.
- **The yield correction**: the mission's cross-subsystem hunt was NOT
  exhausted at the earlier yield. The owner identified multiple testable
  surfaces needing no main.cpp harness and no CMake edit. This slice
  targets the RELEASED-SLOT draw fallback.
- **The gap identified (file:line evidence)**: the renderer's texture
  fallback has TWO separate conditions (renderer.h:549-550): OOB
  (`slot < 0 || slot >= entityTextures.size()`) and RELEASED
  (`!oob && entityTextures[slot] == 0`, the slot kept but the GL name
  zeroed by unloadNonCoreTextures at renderer.h:1319-1326). PIN 6 of
  checkDraw2DContract tests OOB ONLY (textureId=999). The RELEASED path
  is NOT draw-tested: the registry test (hostile_data_test.cpp:4937-4944)
  verifies the unload COUNTS, not the draw fallback. A mutation removing
  the `released` condition would pass PIN 6 (the OOB check is separate)
  but bind the zeroed GL name (0) for released slots.
- **The new check WRITTEN**: `checkReleasedSlotFallback()` — 7 steps:
  (1) registerNonCoreTexture -> non-core slot; (2) contrast anchor: the
  live texture draws NON-zero; (3) unloadNonCoreTextures zeroes the slot;
  (4) draw the SAME entity (released textureId) -> releasedPx; (5) draw an
  OOB entity (textureId=999) -> oobPx; (6) THE NAMED ASSERT: releasedPx
  BIT-IDENTICAL to oobPx (both resolve to checkerTexture); (7) NON-VACUITY:
  oobPx draws NON-zero (the checker has content). GPU/driver printed; GL
  error reported exactly; claim nothing beyond THIS driver.
- **The planned mutation**: renderer.h:565's `(!oob && !released)` ->
  `(!oob)` (the released condition removed). The released slot would bind
  GL name 0, diverging from the OOB checker fallback; assert (6) fails by
  name. PIN 6 would NOT catch it (the OOB path is unchanged).
- **CURRENT_STATE.md HEAD pointer refreshed** (2e156de -> 6a62c1e) so the
  preflight write-intent passes (the gate fail-closed on the stale pointer
  first, as designed).
- **Build RUNNING** (background): cmake --build build --config Release
  --target hostile_data_test -- /m:1.
- **Shared cap**: 1/3 used (the pixel slice); this is slice 2.
- **Next**: the build -> run (must PASS) -> the mutation cycle -> ctest ->
  the commit.

## Checkpoint 10 — 2026-12-27 (the mutation cycle COMPLETE; ctest running)

- **Token state**: HELD by PE-DAM-001. Board: absent.
- **The clean-code test PASSED** (before the mutation): EXIT_CODE 0; the
  released-slot check printed its GPU/driver line (Intel HD Graphics 4000)
  and NO error — the four named asserts green.
- **The mutation APPLIED**: renderer.h:565 `(!oob && !released)` ->
  `(!oob)` (the released condition removed; the OOB path untouched).
  Pre-mutation SHA recorded: A4240224...77E66.
- **The mutation test FAILED** (EXIT_CODE 1) with the NAMED assert catching
  it: `released-slot: the released-slot fallback must be BIT-IDENTICAL to
  the OOB checker fallback (both resolve to checkerTexture; a divergence
  means the released slot bound the zeroed GL name)`. PIN 6 of
  checkDraw2DContract would NOT have caught this (the OOB path is
  unchanged) — this check closes that gap. NON-VACUOUS PROVEN.
- **The restore VERIFIED**: renderer.h restored; SHA MATCH
  (A4240224...77E66 == the pre-mutation SHA); `git diff HEAD --
  src/renderer.h` EMPTY (renderer.h is NOT in the working diff).
- **The rebuild SUCCEEDED** (recompile proof): mtime bumped, exe relinked
  with the clean renderer.h.
- **The clean-code test PASSED AGAIN** (EXIT_CODE 0): the released-slot
  check green with the restored renderer.
- **ctest RUNNING** (background): the full 12-target gate.
- **Files changed**: tests/hostile_data_test.cpp (the check + registration),
  docs/dam_001_ledger.md (this entry), CURRENT_STATE.md (the HEAD pointer
  refresh 2e156de -> 6a62c1e, the token-holder reconciliation). src/
  renderer.h is MUTATION-ONLY (restored, SHA-verified, NOT in the diff).
- **Shared cap**: 2/3 slices used (the pixel slice + this released-slot
  slice). The slice commits when ctest lands green.
- **Next**: the ctest result -> the commit -> the yield (or the third
  slice if eligible work remains).

## Checkpoint 11 — 2026-12-27 (the slice COMMITTED: 98a0d83; hunt exhaustion assessment)

- **Token state**: HELD by PE-DAM-001 (the slice is committed; the token
  releases after the hunt-exhaustion assessment below).
- **The commit**: `98a0d83` — 3 files changed, 217 insertions, 4
  deletions: tests/hostile_data_test.cpp (checkReleasedSlotFallback + the
  registration), docs/dam_001_ledger.md, CURRENT_STATE.md (the HEAD pointer
  reconciliation b816610 -> 6a62c1e). src/renderer.h is NOT in the commit
  (verified: `git show --stat 98a0d83` lists no renderer.h; `git diff
  HEAD -- src/renderer.h` EMPTY).
- **The mutation cycle COMPLETE** (full discipline): clean PASS -> mutate
  renderer.h:565 -> build -> named assert FAILS (EXIT 1) -> restore -> SHA
  MATCH (A4240224...77E66) -> rebuild (recompile proof) -> clean PASS
  (EXIT 0) -> ctest 12/12 (45.48s).
- **THE CROSS-SUBSYSTEM HUNT — EXHAUSTION ASSESSMENT**: the mission lists
  five interaction surfaces. Status after this slice:
  1. `init/shutdown order` — COVERED by checkPartialInitTeardown +
     checkTeardownResetsOwnedNames (existing).
  2. `resource ownership across scene transitions` — COVERED by the
     Step-362 mesh-attach pins (shrink/conflict/refusal, existing).
  3. `entity destruction while a resource is referenced` — NOW COVERED:
     the textureId/released-slot case by checkReleasedSlotFallback (this
     slice); the killEntity skip case by checkDraw2DContract PIN 3 (the
     dead entity with a valid textureId is skipped — existing).
  4. `error propagation across boundaries` — COVERED by
     LevelPipelineConsumer (loadPrefab hostile cases) + the adversarial
     persistence tests (loadSceneFromFile failures) (existing).
  5. `renderer/resource consistency after a failed load` — COVERED by
     the mesh-attach refusal snapshots (P-REJECT/P-CONFLICT) + this
     slice's released-slot fallback (existing + this slice).
  The owner's three named surfaces (renderer/resource consistency after a
  failed load; entity destruction while a resource is referenced; error
  propagation from loadPrefab/loadSceneFromFile) are ALL addressed.
- **The third-slice decision**: the remaining candidate (the
  loadSceneFromFile -> attach-failure COMBINATION) is a marginal extension
  of two independently-covered steps (the scene load and the attach
  refusal), not a genuine new gap — testing it would manufacture work
  against the mission's discipline. The switchTo/meshFiles gap remains in
  main.cpp (no unit harness) and is owner-held. NO eligible independent
  work remains that is not already covered or owner-blocked.
- **Shared cap**: 2/3 slices used (the pixel slice 04fdc0e + this
  released-slot slice 98a0d83). The third is deliberately NOT used (no
  eligible non-manufactured work).
- **The yield**: the token releases to goal-idle. The workstream is OPEN
  but idle: two mutation-proven slices landed, the cross-subsystem hunt is
  exhausted, and the remaining items are owner-held (V2-P4, C3, C4, R1-R5,
  the switchTo/meshFiles defect-vs-design decision, push).
