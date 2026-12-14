# PE-AUTO-003 — final handoff (2026-12-13)

Mission: seven-day autonomous PureEngine engineering mission (owner message
PE-AUTO-003, 2026-12-11). Mission start 2026-12-11T12:27:11Z; deadline
2026-12-18T12:27Z. This handoff closes the authorized queue: Phase 0
preflight, Phase 1 (resume the inherited PE-AUTO-002 pack-v2 slice), and the
Phase 2 broad engineering loop (the C1 audit with all eight findings fixed,
plus queue item B1). Every claim below is backed by a command output recorded
in `CHANGE_RECORDS/PE-AUTO-003.json` and `CHANGE_RECORDS/PE-AUTO-003.1..10.json`.

## 1. Commit trail (local only — push remains owner-held)

HEAD at handoff: `450eadb925fd5e8c72e2170bf7b4fe6476c77930`, ahead 15 of
origin/main (`13238239b9855f8f2d78b44dda302d0fc349ce25`), 0 behind. No push,
no force, no history rewrite, no `--no-verify` was used anywhere in the
mission.

| Record | Commit | What |
|---|---|---|
| PE-AUTO-003.1 | `2e480ef` | The inherited pack-format v2 slice repaired and verified: 5 test-harness defects + 1 library fix (`loadPackEntryV2` clears `out`), battery 10 → 17 cases, 9 mutations each caught and restored by SHA-256 |
| PE-AUTO-003.2 | `870785a` | The ctest gate was not reproducible from a clean build dir (the `build/assets` fixture-directory accident); one line per target; 12/12 with build/assets absent AND present |
| PE-AUTO-003.3 | `d367984` | F-1 flag-vector contract fixed at both ends (`pe::resizeFlagsToCount` + `Renderer::collisionFlagAt`); 3 mutations, one reproduced an ACCESS VIOLATION (0xC0000005) |
| PE-AUTO-003.4 | `cc0a697` | F-2 `EventBus::once()` now unsubscribes BEFORE the handler; mutation caught (entered 3x instead of 1) |
| PE-AUTO-003.5 | `53dc7cb` | F-6 ground-friction decay clamped to [0,1] (was reversing velocity) + F-3 sandbox-vs-static hole closed; 2 mutations caught |
| PE-AUTO-003.6 | `90d110f` | F-8 `broadphaseGrid` UB shift removed (unsigned key); source pin + runtime contract, evidence class stated plainly (UB is invisible in MSVC codegen) |
| PE-AUTO-003.7 | `4eeb809` | F-5 `commitMeshAttach` half-commit fixed (entity-index validation is a precondition); mutation reproduced the half-commit (range/table/registry changed although the commit returned false) |
| PE-AUTO-003.8 | `4410049` | F-4 debug AABB overlay now agrees with the 2D pass (`Renderer::aabbOverlayBox`); 2 mutations caught |
| PE-AUTO-003.9 | `deb5ae6` | F-7 `destroyAll()` resets every owned GL name (the AABB pair included); `ownedGlNameCount()` makes the contract observable; real-GL-context test; mutation caught (2 still set) |
| PE-AUTO-003.10 | `450eadb` | B1: the resource audit's F1 — `loadBinaryBlobCached` reason overload beside the original signature; failing-before proof is a compile error (C2660), runtime mutation caught |

## 2. Standing gate at handoff

- `ctest --test-dir build -C Release --output-on-failure` → **12/12 passed,
  CTEST_EXIT=0** (last full run after the PE-AUTO-003.10 rebuilds).
- `build/Release/PureEngine.exe` SHA-256
  `CC187A695FDB24C1721622A7D99FF521236109E6B382B41529B90E324AEA303D` —
  **byte-identical, never relinked**. The shipped executable still contains
  the PRE-FIX code of all ten fixes; the source fixes land at the owner's
  next link. Every engine change was verified by an OBJECT-ONLY compile of
  the affected consumers (`MSBuild /t:ClCompile`, no link) and by rebuilding
  the affected test targets, so the gate ran against the NEW headers.
- Governance gate CONTROL at handoff: write to the unmapped path
  `scratch/control_handoff.txt` → **DENY** ("NO FILE_MAP mapping",
  gate.log 2026-12-13T01:47:09.484Z), **no residue** (the file does not
  exist).
- Protected baselines at handoff (SHA-256 prefixes, computed fresh):
  `Testing/HarnessA.txt` 55F63F8A…, `Testing/HarnessB.txt` A89E23D3…,
  `agent_evidence/row7_before.txt` + `row7_after.txt` 63513F66… (x2),
  `agent_evidence/scene_dump_row6_reset.txt` F77FAF04…,
  `assets/hostile_default.txt` A5D67F58… (the standing protected
  modification), PureEngine.exe CC187A69… — **all match**.

## 3. Audit ledgers left behind

- `docs/engine_audit_2026-12-11.md` — **F-1…F-8 all closed (VERIFIED)**, each
  with file:line, the triggering scenario, the fix and the mutation evidence.
- `docs/resource_audit.md` — F1 (cached-path reason) **closed** under
  PE-AUTO-003.10; every loader in the boundary now has a reason overload.
  F2 (the cache key is the raw name, not the resolved file) stays an open
  **NOTE by design** — it needs a v2 pack/cache key-normalization decision,
  which is a design input, not a defect. F3 was fixed historically
  (PE-AUTO-001); F4 (v1 pass-through) was Phase 2 STEP A/B's target and is
  superseded by the v2 loader; F5 needed no change.
- C3 (owner item, not agent-owned): `governance/logs/gate.log` roughly
  doubles per mission and `preflight_debug.log` tripled; both stayed over the
  Step-287 2x-per-step growth cap and were therefore **not committed** (they
  remain in the working tree as evidence). An archive/rotation rule for
  `governance/logs/` is the clean fix.

## 4. What is NOT proven / NOT verified (unchanged, stated plainly)

- `ResourceFail::ReadError` — **NOT PROVEN**: no portable trigger exists for
  a real read failure on this host (the branch is code-read and the enum
  value is stable, but no test can fire it).
- The empty-target deny — **DOCUMENTED DEFENSIVE LIMIT** (re-classified from
  "verification gap" under Q4, PE-AUTO-003.14): the deny is
  **unreachable by construction** — only edit/write-family actions reach
  the check (`index.ts:144-146` early-returns everything else), and those
  tool schemas make the target path a required non-empty string, so
  `targets.length === 0` cannot be produced by any tool-argument shape an
  agent has. The deny stays in the code (defense in depth, fail-closed)
  guarding against harness-level malformation. Corroborated: zero actual
  `DENY (empty/unparseable targets)` decisions in 5019 gate.log lines
  across the whole mission (the only text matches are the log's own
  echoes of a search command).
- The pre-commit hook — **NOT TESTED**: the installed Git
  (2.55.0.windows.5) lacks `usr/bin/bash.exe`, so hooks cannot spawn; do not
  reinstall Git. The script stays in-repo with installation instructions.
- The gate covers the OpenCode edit/write tools only; **shell writes bypass
  it**. Two shell-write exceptions are disclosed on the record (creation of
  `CHANGE_RECORDS/PE-AUTO-003.json`; the repair of the self-locked
  `CHANGE_RECORDS/PE-AUTO-002.json`).
- Blueprint **P-COMMIT** pin — NOT PROVEN stub, untouched, owner-held (the
  new `checkMeshCommitNoHalfCommit` is an additional, separately named pin
  and makes no claim about P-COMMIT).
- **TEST-362 smoke — NOT ACCEPTED**: the 8 smoke rows were never run, no row
  is marked PASS, rows 2/5 NOT WAIVABLE, push HOLD. M1–M13 recorded; M14
  EXCLUDED/NOT PROVEN.
- The mission never relinked `PureEngine.exe` — the shipped binary still
  carries the pre-fix code (see §2).

## 5. Owner-reserved decisions (recorded, not taken)

TEST-362 smoke execution; Audio byte-routing; CMake/deps/toolchain changes;
protected-file edits; remote/push operations; irreversible architecture
replacement; reopening closed rulings; the C3 governance-log rotation rule.

## 6. Suggested future work (NOT authorized — recorded only)

- Migrate a consumer to the new cached-path reason overload (the console
  `blob` command at `src/main.cpp:1409` still prints a bare failure).
- The F2 cache-key normalization for a future v2 pack/cache design.
- An owner decision on C3 (governance-log rotation).

## 7. Handoff verification (this session, 2026-12-13)

- Protected baselines + PureEngine.exe: all match (§2).
- Gate CONTROL: DENY + log + no residue (§2).
- `git status`: clean except ` M assets/hostile_default.txt` (protected,
  standing), the two over-cap governance logs (uncommitted by design), the
  protected `Testing/` tree, and this handoff's bookkeeping.
- The full ctest gate: 12/12 (§2).

## 8. Continuation log (owner queue extension, 2026-12-13)

The owner authorized Q1-Q5 on 2026-12-13; the mission record stays
IN_PROGRESS to the 2026-12-18T12:27Z deadline. Entries are appended as they
land; this section never duplicates §1-§7.

- **Q2 (ReadError pin) — DONE, PROVEN REACHABLE** (PE-AUTO-003.11): a
  Windows byte-range lock (`LockFile` held by a second handle on a
  disposable fixture) makes the loader's read fail while the open and the
  size query still succeed → `ResourceFail::ReadError` asserted **by
  name**. The check **exposed a second defect**: the failed-read exit
  returned `out` resized instead of empty, violating the header's FAILURE
  contract (:47-48) — fixed with one line in the same slice. Two mutations
  (reason flip; `out.clear()` removal) were each caught and each restore
  verified by SHA-256. The `git-submodule` failure found during Q1's
  configure also explains WHY the hook could never run: this partial Git
  install has **no `usr\bin` at all** (no `usr\bin\sh.exe`), so git cannot
  spawn ANY shell-script command — Q3 evidence.
- **New protocol lesson**: restoring a mutated file from a backup copy with
  `Copy-Item` preserves the backup's older timestamp, so the incremental
  build silently skips recompiling and a stale binary keeps the mutated
  behaviour (the first post-M-2 run failed with the M-2 message despite a
  matching SHA). Restores must bump the timestamp before rebuilding.
- **Q1 environment finding (blocks the clean configure)**: this host's Git
  cannot execute shell-script git commands — `git submodule status` fails
  with exit 128 ("'submodule' appears to be a git command, but we were not
  able to execute it") even from a user shell; `C:\Program Files\Git\usr\bin`
  is missing entirely while `bin\sh.exe` exists. FetchContent's clone step
  (which runs `git submodule update`) therefore cannot complete, and a clean
  download for `build_verify/` is impossible on this host. Q1 proceeds with
  the byte-identical dependency sources reused from `build/_deps` and
  `FETCHCONTENT_FULLY_DISCONNECTED=ON` (a cache variable; no CMakeLists.txt
  change) — disclosed here and in the Q1 record.
- **Q1 — DONE, PARITY HELD** (PE-AUTO-003.12): `build_verify/` configured
  with the same generator/platform/toolset and identical Release flag
  strings; the four instructed properties (RuntimeLibrary, Optimization,
  InlineFunctionExpansion, GenerateDebugInformation) are byte-identical per
  configuration across five compared project files — the only normalized
  differences are per-directory ProjectGuids and ZERO_CHECK input
  bookkeeping. Full build exit 0 (/m:1, three pre-existing warnings, zero
  errors); **ctest 12/12 in build_verify**; **3/3 launches: started, stayed
  alive ≥6 s, exited cleanly with code 0** when WM_CLOSE hit the game
  window. **Candidate baseline:
  `F64887A88554AFBA2CFD36B625DCC1FC109D9CBB23C1E64614661E3BCBA3CB18`** —
  distinct from CC187A69 for two expected reasons (the shipped binary is
  externally UPX-packed; build-dir paths differ). Format pins P1 (4dp),
  P2 (byte-identity), B2, B3 all green in the candidate's 12/12 →
  serialization unchanged, the preserved smoke evidence stays
  format-compatible. `build/Release/PureEngine.exe` re-hashed CC187A69
  after the build. Rendering: NOT PROVEN by this check (start/alive/clean
  exit only). build_verify/ untracked, never staged.
- **Q3 — DONE, the hook now RUNS on this host** (PE-AUTO-003.13): measured,
  not assumed — shell-script hooks cannot spawn (T1: `cannot spawn`,
  blocked; T2: an absolute shebang to the existing `bin\sh.exe` fails
  identically), but Git for Windows executes `pre-commit.exe` (T3). The
  gate now ships as `governance/hooks/pre-commit.ps1` (a 1:1 port of the
  bash checks) + `pre-commit_launcher.c` (compiled at install time to
  `.git/hooks/pre-commit.exe`; spawns the absolute System32 PowerShell;
  fails CLOSED). **Both directions proven in the main repo on a temporary
  branch**: a covered file committed through the gate (exit 0, commit
  `08713c2` on the branch, then the branch deleted) and an unmapped file
  BLOCKED (exit 1). The launcher's fail-closed path was observed live
  (bare `powershell.exe` failed to resolve → the commit was blocked —
  fixed with the absolute path; the failed attempt kept). No bash
  installed, no global config changed, no `--no-verify`; install stays
  manual (the compiled exe was removed after the test). Gate CONTROL
  re-run after the governance/ edits: DENY + gate.log 2026-12-14T03:42:59Z
  + no residue. The standing 'pre-commit hook NOT TESTED' status is
  upgraded to **implemented + both-direction tested on this host**.
- **Q4 — CLOSED as a documented defensive limit** (PE-AUTO-003.14): the
  empty-target deny is unreachable by construction — only edit/write-family
  actions reach the check and their schemas make the path a required
  non-empty string. Zero actual empty-target DENY decisions in 5019
  gate.log lines. The deny code stays (defense in depth); the "verification
  gap" framing is retired.
- **Q5 audit — `src/tilemap.h` reviewed CLEAN (2026-12-14, read-only)**: the
  whole 358-line boundary was read line by line (loader discipline, strict
  parses, the row/dimension validation, `tilemapToEntities`, the
  push-out). No defect meets the implementation bar. One micro-inefficiency
  RECORDED as a note, deliberately not implemented: in
  `collideEntityWithTilemap` the `c1`/`r1` clamps widen the scan to a full
  row/column when the entity lies entirely outside the grid (e.g. an
  entity left of the map gets `c1 = width-1`); correctness holds — every
  scanned cell is rejected by `aabbOverlap` — so this is a perf shape with
  no failing test, and per the Step-52/150 precedent it reopens only on a
  measured breach. Remaining unaudited boundaries (queued as available
  evidence work for a future session): audio.h (byte-routing is
  owner-reserved), camera.h, font.h, particles.h, components.h, scene.h,
  input.h, engine_time.h.
