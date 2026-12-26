# PE-CONT-001 / PE-SAG-001 — OWNER DECISIONS IN DECIDABLE FORM (2026-12-26)

Each decision below quotes the ACTUAL proposed text from
`CHANGE_RECORDS/PE-SAG-001-A.json` (the versioned contract record, v1),
then gives the fields a label cannot carry. Silence is neither approval
nor rejection. Nothing here is adopted until you rule.

---

## DECISION 1 — C3: the consumer-integration contract (the representative double)

**Proposed text (verbatim from the record):**
> "C3, name: the consumer-integration contract (representative double).
> Provider: the System A test harness (tests/seed_test.cpp). Consumers: the
> owner review (the Part A package). Responsibility: prove the A1+A2
> integration reproduces a real game emitter's behavior deterministically:
> the arcade's EXACT dust config as the documented double. Data ownership:
> test-local. Lifecycle: per-test. Failure behaviour: asserts name the
> failing contract (determinism / cap / guard). Dependencies: C1, C2.
> Required tests: cross-run identity (two same-seeded runs bit-exact), the
> cap under a burst, the dt<=0/spawnRate<=0 guards, the emit-vs-emitSeeded
> cost datum."

**Fields:** provider = the seed_test Pin 7 block (tests/seed_test.cpp:213-321);
consumer = any future code that needs proof the emission contract holds for
the real game config. Data + ownership: test-local (the double constructs its
own Emitter/Rng/pool). Lifecycle: per-test, no retained state. Failure
behaviour: seven named asserts + the A.4 count pin + the A.5 resolution
statement; each mutation-caught. Verifying tests: Pin 7's seven asserts +
the count pin (all in the suite, mutation-proven). Evidence class:
**EXPERIMENTALLY-VALIDATED** (the tests exist, run green, and are
mutation-proven; the contract ADOPTION is what you are deciding).
**Unlocks:** a stable, citable name for the exact verification surface —
future emission changes re-run THIS contract instead of ad-hoc checks.
**Breaks if adopted:** nothing (it documents existing tests).
**Recommendation: ADOPT** — the surface is already built, green, and
mutation-proven; adoption costs one record edit and buys a named regression
contract.

---

## DECISION 2 — C4: the real-consumer opt-in (upgrade to OWNER-APPROVED)

**Proposed text (verbatim):**
> "C4, name: the real-consumer opt-in (arcade dust seed). Provider:
> src/main.cpp (the arcade loop). Consumers: the arcade's dust emitter
> path. Responsibility: an opt-in seed: unset -> the std::rand emit() path
> byte-identical (the Step-110 behavior unchanged, proven by the 003.18
> capture-protocol class); set -> emitSeeded with an arcade-owned Rng from
> deriveSeed(seed, 'arcade-dust'). Data ownership: the seed variable and
> the Rng are arcade-TU statics; the game owns them. Lifecycle: the Rng is
> (re)constructed when the seed is set. Failure behaviour: an unset/zero
> seed means the default path (no failure mode). Required tests: the
> default-path equivalence + the seeded determinism through the real
> config."

**Fields:** provider = main.cpp:1045-1075 (the statics + the `dustseed`
command) and :1933-1941 (the emit-site branch); consumer = the dust emitter
(Step 110). Data + ownership: `dustSeed`/`dustRng` are game-owned statics
(persist across resetGame — documented). Lifecycle: set-once-by-command;
the stream advances per frame. Failure behaviour: 0 = off (the byte-identical
default); the command's parse rejects junk/overflow with an echo (no
exceptions). Verifying tests: Pin 7 (the same id/config, 5/5 mutations) +
the structural else-branch equivalence (the A.2 mentor's git-show
cross-check) + boot-alive. Evidence class: **EXPERIMENTALLY-VALIDATED**;
**runtime NOT PROVEN** (your ruling: the harness is not funded).
**Unlocks:** OWNER-APPROVED status for the only production seeded path.
**Breaks if adopted:** nothing — the wiring is committed and the default
path is byte-identical.
**Your manual check (the exact steps):** run
`build\Release\PureEngine_a4check.exe` (built from the A.2+ source; the
shipped CC187A69 exe predates the command) → in the PLAYING state press
**GRAVE_ACCENT** (the backquote `~` key) to open the console → type
**`dustseed 12345`** and Enter → the expected console line is
*"dust master seed set: 12345 (stream derives from arcade-dust)"* → hold a
movement key (dust spawns). The ack line proves the command EXECUTED and
the seed was stored; the seed's effect on the emitter is NOT visually
distinguishable — the emitter's use of the seed is proven by the Pin 7
test, not by eye.
**Recommendation: ADOPT (upgrade to OWNER-APPROVED)** — the wiring is
verified within the disclosed class; adoption records that you accept the
runtime limit.

---

## DECISION 3 — R1–R5: the unified stream-ownership rules

**Proposed text (the rules, condensed verbatim from C6):**
> "R1: two legal stream patterns only — (a) a consumer-owned stream: a
> callee may take `Rng&` for one call and must never store, copy or retain
> it past the call frame, and never constructs an Rng from a hardcoded
> seed; (b) a derived-seed pure function: the callee takes
> `std::uint64_t seed` by value, keeps no state, and derives sub-streams
> inside the call via deriveSeed. NO type may hold an `Rng` member.
> R2: every top-level stableId literal is registered in the contract
> record (current: 'tilemap', 'tilemap-fbm' production; 'fbm-octave-1..7'
> private second-level; 'terrain', 'noise' tests-only; 'arcade-dust'
> production-claimed); ids are lowercase-hyphen feature names; '' is never
> registered and nullptr never passed. R3: second-level derivations use
> private literal tables and document their level. R4: the float mapping
> is single-owner (seed.cpp:55-60) — any duplication carries the contract
> comment and changes are mirrored in the same step. R5: every new seed.h
> consumer lands the three determinism pins (same-input bit-identity incl.
> interleaving; id-distinctness vs the nearest registered neighbor;
> same-seed/same-config pool identity)."

**Fields:** provider = the contract record (documentation, no code);
consumers = every current and future seed.h user (particles.h, noise.h,
tilemap_gen.h — all already comply, verified by Specialist C). Data +
ownership: codifies what exists (the caller owns streams; generators hold
data, never streams). Lifecycle/failure: documentation only.
Verifying tests: R5's three pins — already the house pattern (Step 350's
pins, Pin 6/7). Evidence class: the rules describe **EXISTING** verified
behavior; the RULES themselves are PROPOSED. **Unlocks:** a checkable
checklist for every future RNG consumer (the registry prevents silent id
collisions). **Breaks if adopted:** nothing today; future consumers gain
the registry check (a one-line lookup before landing).
**Recommendation: ADOPT** — zero code change, zero behavior change; it
converts verified convention into a named, enforceable record.

---

## DECISION 4 — the seed_test home re-scope (veto window)

**The fact to veto or accept:** the emission cost datum lives in
`tests/seed_test.cpp`, whose header line historically said "no timing" —
amended by the mentor-directed SCOPE FOOTNOTE (one printed datum, ZERO
timing asserts; the 250 ms guard is a ceiling, not a timing pin). The
reason: seed_test is the only test target that both links seed.cpp AND
includes particles.h (noise_test/tilemap_gen_test/fbm_test link seed.cpp
but not particles.h), and the CMake NEVER-list forbids extending
hostile_data_test.
**Unlocks:** the cost datum's home (A.3/A.5 would otherwise be homeless).
**Breaks if vetoed:** the datum would need a new home — i.e., either a CMake
change (forbidden without your explicit authorization) or deletion of the
datum.
**Recommendation: ACCEPT the re-scope** — the discipline that matters
(no timing asserts; deterministic value pins) is preserved; the footnote is
grep-visible; the mentor judged it "honest, proportionate, correctly
disclosed".

---

## ITEM 3 — the games/ FILE_MAP mapping (PROPOSAL ONLY — nothing edited)

FILE_MAP.json has 72 entries and no games/ paths, so the gate denies writes
there. DRAFT directory-level entries (from source inspection, no writes):

```json
{
  "path": "games/",
  "purpose": "The standalone second/third games proving engine systems work together (pong, platformer); consumers of the engine headers, never engine sources",
  "governing_documents": ["AGENTS.md:41-71 (the expected code structure)", "Blueprint/PURE_ENGINE_V3.md"],
  "architectural_area": "game",
  "dependencies": ["glfw", "miniaudio", "stb (via the engine headers)"],
  "tests": "none automated (run-from-repo-root manual proof per CMakeLists.txt:511)",
  "change_risk": "high",
  "knowledge_status": "PARTIAL (source-inspected 2026-12-22 by Specialist B: pong.cpp, platformer.cpp; not full-file audited)"
}
```

**What mapping would PERMIT:** agent writes under games/ (e.g., a seeded
platformer burst if ever revived) — after a change record authorizes them.
**What it does NOT permit:** CMakeLists.txt edits (the Platformer seed.cpp
blocker stays **OWNER-HELD** — that target does not compile seed.cpp,
CMakeLists.txt:497-502, and the NEVER-list still applies to you through
me). **C5 stays CLOSED** (the burst is already deterministic,
platformer.cpp:108-109). **This is an owner decision only** — Engine-First
freezes game work while an engine version is open, so I have not edited
FILE_MAP.json.

---

## THE A4 MANUAL CHECK (repeated from Decision 2 for convenience)

1. Run `build\Release\PureEngine_a4check.exe`.
2. In the PLAYING state, press the **`~` key** (GRAVE_ACCENT) — the console opens.
3. Type `dustseed 12345` and press Enter — expect:
   *"dust master seed set: 12345 (stream derives from arcade-dust)"*.
4. Hold a movement key — dust spawns behind the player.
5. The ack line is the observable that the command executed and the seed
   was stored. The seed's effect on the emitter is not visually
   distinguishable; the emitter's use of the seed is proven by the Pin 7
   test (5/5 mutations). Type `dustseed 0` to return to the std::rand
   default.
