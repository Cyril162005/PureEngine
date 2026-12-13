# Resource System audit — PE-AUTO-002 Phase 1 (2026-12-11)

Scope: `src/resources.h` (the whole file), its consumers, and its tests, at
HEAD `5870342409c174aa8a0d23098f0dfad40911c92f`. Every claim below was read
from source; line numbers are from this revision.

## 1. Interfaces and consumers (evidence)

| Surface | Definition | Consumers |
|---|---|---|
| `loadRgbTexture(const char* candidates[3])` (+ reason overload :111) | resources.h :93-148 | renderer.h :202 (checker), :1229 (texture-by-index); tests |
| `loadRgbaTexture(const char* candidates[3])` (+ reason overload :155) | resources.h :123-193 | renderer.h :248 (font atlas); tests |
| `loadBinaryBlob(fileName, out)` (+ reason overload :197) | resources.h :197-235 | main.cpp :1401 (blob command via the CACHED variant); hostile_data_test :4909-4977; resources_test |
| `loadBinaryBlobCached(fileName, out)` (+ reason overload, PE-AUTO-003.10) | resources.h :260-266 (pre-fix) | main.cpp :1401; hostile_data_test :4912-4961; resources_test :317-368 |
| `loadPackEntry(packFile, entryName, out)` (+ reason overload :239) | resources.h :239-253 | hostile_data_test :4916/:4967/:4972/:4977; resources_test :377/:407/:412/:417 |
| `clearBinaryCache()` / `binaryCache()` | resources.h :268/:255 | main.cpp :1410 (blobclear); tests |
| games/ (pong, platformer) | — | **ZERO consumers of this boundary** (grep: no matches) — they read their own data through tilemap/prefab paths |

## 2. Ownership and lifetime (verified, by design)

- GPU: the texture loaders hand back a GL name and forget it; the caller owns
  and deletes (renderer `destroyAll`); deleting GL name 0 is a safe no-op
  (resources.h :29-33).
- CPU: blob/pack fill the caller's vector; the cache retains its own copy
  (`loadBinaryBlobCached` returns an independent copy, :260-266).
- Duplicate loading: the texture loaders do NOT dedupe — one call = one load =
  one GL name (resources.h :23-27, documented constraint, not a defect). The
  byte cache dedupes by the RAW `fileName` key.

## 3. Findings (each: file:line, behaviour, impact, disposition)

F1. **Reason propagation missing through the cache** — resources.h :260-266:
    `loadBinaryBlobCached` has no reason overload, so cached-path consumers
    cannot learn WHY a load failed. Impact: low (console command only today).
    Fix: additive reason overload beside it. DISPOSITION: **FIXED and
    VERIFIED under PE-AUTO-003.10** — `loadBinaryBlobCached(fileName, out,
    ResourceFail* reason)` now sits beside the original two-argument
    signature (which stays, as a nullptr-reason wrapper). The cache-miss
    path propagates the underlying failure reason; a cache HIT reports
    `None` (a hit is a success — the underlying loader is not consulted on
    a hit). The pre-fix evidence is a **compile failure**, not a runtime
    assertion — the overload did not exist, so the test was written first
    and the build rejected it (`error C2660: 'pe::loadBinaryBlobCached':
    function does not take 3 arguments`). The runtime mutation proof:
    dropping the reason delegation made the new case fail with *"the
    cached path must report FileNotFound (got 0)"*.

F2. **Cache key is the raw name, not the resolved file** — resources.h
    :260-266 keys by `fileName`; two spellings that resolve to the same
    candidate (e.g. `beep.wav` and `assets/beep.wav`) cache separately.
    Impact: low (duplicate cache entries only; the 3-candidate probe
    preprocesses `assets/` onto the name, so passing an already-prefixed name
    probes `assets/assets/...` and MISSES — a caller-passing-prefix quirk).
    Fix: none now (documented contract: callers pass the bare asset name);
    a v2 pack/cache design should normalize keys. DISPOSITION: note; feeds
    the Phase-2 design.

F3. **`loadBinaryBlob` :160 `if (!in)` never fired for missing files** — the
    probe loop's trailing `in.clear()` (added by Step 101) resets the fail
    state after the third failed open, so missing files fell into the
    `sz < 0` → false path and (before PE-AUTO-001) misreported as ReadError.
    FIXED in this mission's predecessor (is_open() guard, PE-AUTO-001 Phase
    4); the bool result was always correct. Regression-covered by
    `checkResourceFailReasons` (FileNotFound assert).

F4. **`loadPackEntry` v1 pass-through** — resources.h :170-174: `entryName`
    is reserved and ignored; a v1 "pack" is just the pack file's own bytes;
    the fallback probes `entryName` as a direct file. Impact: the motivating
    gap for pack format v2. DISPOSITION: Phase 2 STEP A/B (golden v1 pin,
    then v2 beside v1).

F5. **Texture loaders have no reason-carrying wrapper at the renderer call
    sites** — renderer.h :202/:248/:1229 still call the bare signatures.
    Impact: none today (init failures are logged by the callers' own
    diagnostics); the reason surface is available when wanted. DISPOSITION:
    no change (additive surface exists; consumer migration is opt-in).

## 4. Failure-handling matrix (verified)

| Loader | Failure paths | Reasons reported |
|---|---|---|
| loadBinaryBlob | :160 all candidates fail to open → FileNotFound; :163 size query < 0 → ReadError; :167 read fails → ReadError | reason overload ✓ |
| loadPackEntry | pack probe reason, then entry probe reason; both-miss → last probe's reason (pack ReadError preserved over entry FileNotFound) | reason overload ✓ |
| loadRgbTexture / loadRgbaTexture | all-3-decodes-missed: no candidate OPENS → FileNotFound; a candidate opens but stbi rejects → BadFormat (ifstream re-probe) | reason overload ✓ |
| loadBinaryBlobCached | delegates; failures never cached (retry possible) | reason overload ✓ (PE-AUTO-003.10: the miss path propagates the reason; a HIT reports None) |

## 5. Test coverage (verified)

resources_test.cpp: blob failure/success (missing, directory-as-file, prior
content cleared, 0-byte success), probe priority, texture all-miss (headless,
no GL calls), fail reasons (FileNotFound/BadFormat/None + original
signatures), cache (empty start, hit, failure-not-cached, independence,
snapshot, pack bypass, clear), pack (v1 hit, fallback, both-miss), texture
lifetime. hostile_data_test checkResourceSystem: the Step-325 pins.
NOT COVERED (SKIP LEDGER): GL success paths (smoke-gated); pre-commit hook
(Git lacks bash.exe); empty-target-list live probe (no tool shape reaches
it - code-level deny exists).

UPGRADED 2026-12-13 (PE-AUTO-003.11): ReadError real-cause is now PROVEN -
a Windows byte-range lock (LockFile held by a second handle) makes the
loader's read fail while the open and the size query still succeed, which
is a real read failure (neither FileNotFound nor BadFormat). The check
also EXPOSED a contract defect on the same branch: the failed-read exit
returned with `out` still resized instead of empty, violating the header's
own FAILURE contract (:47-48); fixed in the same slice (one line), and the
out-empty assert is mutation-proven (M-2). Recovery is pinned too: with
the lock released the same fixture loads cleanly (None).

## 6. Verdict

The boundary is sound for its current scope: documented ownership, correct
bool behavior, failure paths GL-free, tests broad. The genuine gaps are the
v1 pass-through pack (F4 — Phase 2's target), the cached-path reason gap
(F1 — **closed under PE-AUTO-003.10**), and the cache-key normalization
note (F2 — design input, deliberately open).
