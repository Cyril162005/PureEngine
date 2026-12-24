/**
 * PureEngine - Step 350: the seed/RNG foundation test (Core Foundation).
 * Deterministic value asserts ONLY - no timing, no GL, no window, no files.
 * SCOPE FOOTNOTE (PE-SAG-001-A.3, the mentor-directed fix): ONE printed
 * cost datum (the block at the file's end) prints timing with ZERO timing
 * asserts - its only assert is a 250 ms hang-guard ceiling (a guard, not a
 * contract pin). The datum lives here because this is the only test target
 * that both links seed.cpp AND includes particles.h (noise_test/
 * tilemap_gen_test/fbm_test link seed.cpp but not particles.h; the CMake
 * NEVER-list forbids extending hostile_data_test).
 * The five 350 pins, each with its quoted assert string:
 *   1. golden       - "golden: SplitMix64 state 0 must match the published
 *                      reference vector" / "golden: the first 8 xoshiro256**
 *                      outputs must equal the recorded constants"
 *                      (SplitMix64 state 0 was cross-checked against the
 *                      PUBLISHED reference vector BEFORE recording; fetched
 *                      2026-11-01 from the Cipher docs page "Vector 1 -
 *                      Seed 0: First 8 outputs (verified against reference C
 *                      implementation)" citing prng.di.unimi.it/splitmix64.c;
 *                      the seed-42 Rosetta Code vector pins a second state).
 *   2. determinism  - "determinism: the same seed must produce the identical
 *                      1000-value sequence"
 *   3. order        - "derivation: the derived seeds must not depend on the
 *                      derivation order"
 *   4. independence - "independence: the derived streams must differ from
 *                      the master and each other, and their first 64 outputs
 *                      must differ"
 *   5. range        - "range: 1e6 nextFloat01 values must all lie in [0,1)
 *                      and never reach 1.0"
 * Utility mode: seed_test --print-vectors prints the golden candidates (used
 * ONCE to record them; ctest never passes the flag).
 */
#include <cstdio>
#include <cstdint>
#include <chrono>   // PE-SAG-001-A.3: the emission cost datum (printed only - no timing asserts)
#include "seed.h"
#include "../src/particles.h"   // PE-AUTO-003.18: the seeded-emitter pins

static int g_fail = 0;
static void expect(bool ok, const char* name) {
    if (ok) { std::printf("PASS: %s\n", name); }
    else { std::printf("FAIL: %s\n", name); ++g_fail; }
}

namespace {

// --- PUBLISHED REFERENCE VECTOR (do not edit; the golden cross-check) ---
// SplitMix64, state 0, first 8 outputs. Fetched 2026-11-01:
// hawkynt.github.io/Cipher/docs/algorithms/random-number-generators/
// splitmix64.html "Vector 1 - Seed 0: First 8 outputs (verified against
// reference C implementation)" citing prng.di.unimi.it/splitmix64.c.
const std::uint64_t kPublishedState0[8] = {
    0xE220A8397B1DCDAFull, 0x6E789E6AA1B965F4ull,
    0x06C45D188009454Full, 0xF88BB8A8724C81ECull,
    0x1B39896A51A8749Bull, 0x53CB9F0C747EA2EAull,
    0x2C829ABE1F4532E1ull, 0xC584133AC916AB3Cull
};
// SplitMix64, seed 42, first 5 outputs (the Rosetta Code vector, same page).
const std::uint64_t kPublishedSeed42[5] = {
    0xBDD732262FEB6E95ull, 0x28EFE333B266F103ull,
    0x47526757130F9F52ull, 0x581CE1FF0E4AE394ull,
    0x09BC585A244823F2ull
};
// --- RECORDED GOLDEN CONSTANTS (filled once via seed_test --print-vectors) ---
const std::uint64_t kGoldenRng0[8] = {
    0x99EC5F36CB75F2B4ull, 0xBF6E1F784956452Aull,
    0x1A5F849D4933E6E0ull, 0x6AA594F1262D2D2Cull,
    0xBBA5AD4A1F842E59ull, 0xFFEF8375D9EBCACAull,
    0x6C160DEED2F54C98ull, 0x8920AD648FC30A3Full
};

} // namespace

int main(int argc, char** argv) {
    if (argc > 1) {
        // Utility mode: print the golden candidates, then exit.
        std::uint64_t st = 0ull;
        std::printf("splitmix64 state0 (the published cross-check):\n");
        for (int i = 0; i < 8; ++i) {
            std::printf("  %d 0x%016llX\n", i,
                static_cast<unsigned long long>(pe::splitMix64(st)));
        }
        pe::Rng r(0ull);
        std::printf("Rng(0) first 8 nextU64 (record as kGoldenRng0):\n");
        for (int i = 0; i < 8; ++i) {
            std::printf("  %d 0x%016llX\n", i,
                static_cast<unsigned long long>(r.nextU64()));
        }
        return 0;
    }

    // --- Pin 1: golden (the published cross-check + the recorded constants) ---
    {
        std::uint64_t st = 0ull;
        bool pub0 = true;
        for (int i = 0; i < 8; ++i) {
            if (pe::splitMix64(st) != kPublishedState0[i]) { pub0 = false; break; }
        }
        expect(pub0, "golden: SplitMix64 state 0 must match the published reference vector");
        std::uint64_t st42 = 42ull;
        bool pub42 = true;
        for (int i = 0; i < 5; ++i) {
            if (pe::splitMix64(st42) != kPublishedSeed42[i]) { pub42 = false; break; }
        }
        expect(pub42, "golden: SplitMix64 seed 42 must match the published Rosetta Code vector");
        pe::Rng r(0ull);
        bool gold = true;
        for (int i = 0; i < 8; ++i) {
            if (r.nextU64() != kGoldenRng0[i]) { gold = false; break; }
        }
        expect(gold, "golden: the first 8 xoshiro256** outputs must equal the recorded constants");
    }

    // --- Pin 2: determinism (1000 values across two instances) ---
    {
        const std::uint64_t seed = 0x0123456789ABCDEFull;
        pe::Rng a(seed);
        pe::Rng b(seed);
        bool det = true;
        for (int i = 0; i < 1000; ++i) {
            if (a.nextU64() != b.nextU64()) { det = false; break; }
        }
        expect(det, "determinism: the same seed must produce the identical 1000-value sequence");
    }

    // --- Pin 3: derivation order-independence ---
    {
        const std::uint64_t m = 0xDEADBEEFCAFEF00Dull;
        const std::uint64_t a1 = pe::deriveSeed(m, "terrain");
        const std::uint64_t b1 = pe::deriveSeed(m, "noise");
        const std::uint64_t b2 = pe::deriveSeed(m, "noise");
        const std::uint64_t a2 = pe::deriveSeed(m, "terrain");
        expect(a1 == a2 && b1 == b2,
            "derivation: the derived seeds must not depend on the derivation order");
    }

    // --- Pin 4: independence (seeds differ; the first 64 outputs differ) ---
    {
        const std::uint64_t m = 0xDEADBEEFCAFEF00Dull;
        const std::uint64_t dt = pe::deriveSeed(m, "terrain");
        const std::uint64_t dn = pe::deriveSeed(m, "noise");
        bool ind = (dt != dn) && (dt != m) && (dn != m);
        pe::Rng rt(dt);
        pe::Rng rn(dn);
        for (int i = 0; i < 64 && ind; ++i) {
            if (rt.nextU64() == rn.nextU64()) { ind = false; }
        }
        expect(ind,
            "independence: the derived streams must differ from the master and each other, and their first 64 outputs must differ");
    }

    // --- Pin 6 (PE-AUTO-003.18): the SEEDED EMITTER - determinism --- //
    // Two identically-configured Emitters driven by two Rng instances with
    // the SAME seed must produce IDENTICAL pools (the whole point of the
    // seeded overload: exact pins become possible). Then two DIFFERENT
    // seeds must produce DIFFERING pools (the stream actually matters).
    // The cap (drop-newest) must hold on the seeded path too.
    {
        auto makeEmitter = []() {
            pe::Emitter e;
            e.position = pe::Vec3(1.0f, 2.0f, 0.0f);
            e.spawnRate = 7.0f;
            e.speedMin = 0.5f; e.speedMax = 2.5f;
            e.lifeMin = 0.25f; e.lifeMax = 1.75f;
            e.size = 0.3f;
            e.color = pe::Vec3(1.0f, 0.5f, 0.25f);
            e.maxParticles = 64;
            return e;
        };
        const float dts[8] = { 0.0166f, 0.0333f, 0.05f, 0.0166f, 0.1f, 0.0166f, 0.025f, 0.04f };
        pe::Emitter e1 = makeEmitter();
        pe::Emitter e2 = makeEmitter();
        pe::Rng r1(0xABCD1234ull);
        pe::Rng r2(0xABCD1234ull);
        std::vector<pe::Particle> p1, p2;
        for (int f = 0; f < 40; ++f) {
            pe::emitSeeded(e1, p1, dts[f % 8], r1);
            pe::updateParticles(p1, dts[f % 8]);
            pe::emitSeeded(e2, p2, dts[f % 8], r2);
            pe::updateParticles(p2, dts[f % 8]);
        }
        bool same = (p1.size() == p2.size());
        for (std::size_t i = 0; same && i < p1.size(); ++i) {
            same = p1[i].position.x == p2[i].position.x &&
                   p1[i].position.y == p2[i].position.y &&
                   p1[i].velocity.x == p2[i].velocity.x &&
                   p1[i].velocity.y == p2[i].velocity.y &&
                   p1[i].life == p2[i].life;
        }
        expect(same, "seeded emitter: the same seed must produce the identical particle pool");
        // Different seeds: the pools must differ (the stream matters).
        pe::Emitter e3 = makeEmitter();
        pe::Rng r3(0xDEADBEEFull);
        std::vector<pe::Particle> p3;
        for (int f = 0; f < 40; ++f) {
            pe::emitSeeded(e3, p3, dts[f % 8], r3);
            pe::updateParticles(p3, dts[f % 8]);
        }
        bool differs = (p3.size() != p1.size());
        for (std::size_t i = 0; !differs && i < p1.size() && i < p3.size(); ++i) {
            differs = p3[i].position.x != p1[i].position.x ||
                      p3[i].velocity.y != p1[i].velocity.y;
        }
        expect(differs, "seeded emitter: a different seed must produce a different pool");
        // The cap holds on the seeded path (drop-newest, no backlog burst).
        bool capOk = p1.size() <= 64;
        expect(capOk, "seeded emitter: the pool must respect maxParticles (drop-newest)");
    }

    // --- Pin 5: range (1e6 values, all in [0,1), never 1.0) ---
    {
        pe::Rng r(0xC0FFEEull);
        bool ok = true;
        for (int i = 0; i < 1000000; ++i) {
            const float v = r.nextFloat01();
            if (!(v >= 0.0f && v < 1.0f)) { ok = false; break; }
        }
        expect(ok, "range: 1e6 nextFloat01 values must all lie in [0,1) and never reach 1.0");
    }

    // --- Pin 7 (PE-SAG-001-A.1 / System A3): the ARCADE DUST representative
    // double --- //
    // The arcade's EXACT dust-emitter configuration (src/main.cpp:1883-1891,
    // Step 110): spawnRate 3.0, speed 0.5-1.0, life 0.3-0.6, size 0.1,
    // maxParticles 10. This is the representative consumer double for the
    // seeded emission contract (System A gate d allows doubles): the real
    // game numbers, driven through emitSeeded with a deriveSeed stream. The
    // deriveSeed id "arcade-dust" is CLAIMED here for the C6 registry
    // (PE-SAG-001-A) - the id A4's production call will use.
    {
        auto makeDust = []() {
            pe::Emitter e;
            e.spawnRate = 3.0f;      // main.cpp:1885
            e.speedMin = 0.5f;       // :1886
            e.speedMax = 1.0f;       // :1887
            e.lifeMin = 0.3f;        // :1888
            e.lifeMax = 0.6f;        // :1889
            e.size = 0.1f;           // :1890
            e.maxParticles = 10;     // :1891
            return e;
        };
        auto runDust = [&makeDust](std::uint64_t master) {
            pe::Emitter e = makeDust();   // PE-SAG-001-A.4: the config dedup (the A.1 mentor's drift-risk note)
            pe::Rng rng(pe::deriveSeed(master, "arcade-dust"));
            std::vector<pe::Particle> pool;
            const float dt = 1.0f / 60.0f;
            for (int f = 0; f < 120; ++f) {   // 2 sim-seconds, the arcade cadence
                pe::emitSeeded(e, pool, dt, rng);
                pe::updateParticles(pool, dt);
            }
            return pool;
        };
        // 1. CROSS-RUN DETERMINISM through the real config (System A gate d:
        //    the representative double reproduces bit-identically).
        std::vector<pe::Particle> a = runDust(1234567890123ull);
        std::vector<pe::Particle> b = runDust(1234567890123ull);
        expect(!a.empty(), "arcade dust double: the double must actually spawn (non-empty pool)");
        bool same = (a.size() == b.size());
        for (std::size_t i = 0; same && i < a.size(); ++i) {
            same = a[i].position.x == b[i].position.x &&
                   a[i].position.y == b[i].position.y &&
                   a[i].position.z == b[i].position.z &&
                   a[i].velocity.x == b[i].velocity.x &&
                   a[i].velocity.y == b[i].velocity.y &&
                   a[i].velocity.z == b[i].velocity.z &&
                   a[i].life == b[i].life;
        }
        expect(same, "arcade dust double: the same derived seed must reproduce the identical pool across runs");
        // 2. A different master seed must produce a different pool.
        //    PE-SAG-001-A.4: the comparisons STRENGTHENED per the A.1
        //    mentor's named hole - position.x was DEAD (every particle
        //    copies e.position, so it never differs); velocity.x and life
        //    are unit-derived and now compared. Pin 6 keeps its original
        //    house-pattern form (its 003.18 mutation evidence covers it).
        std::vector<pe::Particle> c = runDust(1234567890124ull);
        bool differs = (c.size() != a.size());
        for (std::size_t i = 0; !differs && i < a.size() && i < c.size(); ++i) {
            differs = c[i].velocity.x != a[i].velocity.x ||
                      c[i].velocity.y != a[i].velocity.y ||
                      c[i].life != a[i].life;
        }
        expect(differs, "arcade dust double: a different master seed must produce a different pool");
        // 3. The game's drop-newest cap under burst: one dt=10 call attempts
        //    30 spawns (spawnRate 3.0); the pool must hold at exactly 10.
        pe::Emitter e3 = makeDust();
        pe::Rng r3(pe::deriveSeed(1234567890123ull, "arcade-dust"));
        std::vector<pe::Particle> p3;
        pe::emitSeeded(e3, p3, 10.0f, r3);
        expect(p3.size() == 10, "arcade dust double: the drop-newest cap must hold at the game's maxParticles=10 under burst");
        // 4. Negative dt must be a FULL no-op: no spawn AND the accumulator
        //    bit-untouched (the guard's documented semantics).
        pe::Emitter e4 = makeDust();
        pe::Rng r4(pe::deriveSeed(1234567890123ull, "arcade-dust"));
        std::vector<pe::Particle> p4;
        for (int f = 0; f < 40; ++f) {
            pe::emitSeeded(e4, p4, 1.0f / 60.0f, r4);
            pe::updateParticles(p4, 1.0f / 60.0f);
        }
        const std::size_t n4 = p4.size();
        const float acc4 = e4.accumulator;
        pe::emitSeeded(e4, p4, -0.05f, r4);
        pe::emitSeeded(e4, p4, -0.05f, r4);
        expect(p4.size() == n4 && e4.accumulator == acc4,
               "arcade dust double: negative dt must be a full no-op (no spawn, accumulator untouched)");
        // 5. A non-positive spawnRate must be a FULL no-op: the same shape.
        pe::Emitter e5 = makeDust();
        pe::Rng r5(pe::deriveSeed(1234567890123ull, "arcade-dust"));
        std::vector<pe::Particle> p5;
        for (int f = 0; f < 30; ++f) pe::emitSeeded(e5, p5, 1.0f / 60.0f, r5);
        const std::size_t n5 = p5.size();
        const float acc5 = e5.accumulator;
        e5.spawnRate = -2.0f;
        pe::emitSeeded(e5, p5, 1.0f / 60.0f, r5);
        expect(p5.size() == n5 && e5.accumulator == acc5,
               "arcade dust double: a non-positive spawnRate must be a full no-op (no spawn, accumulator untouched)");
        // 6. dt == 0 must be a no-op (jointly covered by MUT-A3-2: the dt==0
        //    arithmetic self-guards, so the mutation is caught by assert 4).
        pe::Emitter e6 = makeDust();
        pe::Rng r6(pe::deriveSeed(1234567890123ull, "arcade-dust"));
        std::vector<pe::Particle> p6;
        for (int f = 0; f < 30; ++f) pe::emitSeeded(e6, p6, 1.0f / 60.0f, r6);
        const std::size_t n6 = p6.size();
        const float acc6 = e6.accumulator;
        pe::emitSeeded(e6, p6, 0.0f, r6);
        expect(p6.size() == n6 && e6.accumulator == acc6,
               "arcade dust double: dt == 0 must be a no-op");
    }

    // --- PE-SAG-001-A.3 (System A gate i): the EMISSION COST DATUM --- //
    // A printed MEASUREMENT, not a contract pin (the 003.20 class: no
    // timing asserts). HOME NOTE (disclosed in PE-SAG-001-A.3, flagged to
    // the owner in Part A): this file's header comment said "no timing" -
    // the Step-350 scope line for THIS test file (amended by the
    // mentor-directed SCOPE FOOTNOTE above); the datum lives here
    // because seed_test is the only test target that both links seed.cpp
    // AND includes particles.h (noise_test/tilemap_gen_test/fbm_test link
    // seed.cpp but not particles.h; the CMake NEVER-list forbids extending
    // hostile_data_test), and the exception
    // is scoped to ONE printed datum with ZERO timing asserts - the file's
    // deterministic-assert discipline is preserved where it matters.
    // What it answers: does the opt-in seeded path (xoshiro256**) cost the
    // same class as the default std::rand path? Same emitter math (the
    // arcade dust numbers, cap lifted to 200000 for bulk spawns), same
    // spawn count both ways (the accumulator math is identical); only the
    // RNG source differs. 5 windows per path, the MEDIAN ns/spawn printed.
    {
        const int kWindows = 5;
        const float kDt = 6000.0f;   // 3.0 * 6000 = 18000 spawn attempts/window
        double randNs[kWindows] = {0, 0, 0, 0, 0};
        double seedNs[kWindows] = {0, 0, 0, 0, 0};
        std::size_t randCount = 0, seedCount = 0;
        for (int w = 0; w < kWindows; ++w) {
            {
                pe::Emitter e;
                e.spawnRate = 3.0f;
                e.speedMin = 0.5f; e.speedMax = 1.0f;
                e.lifeMin = 0.3f; e.lifeMax = 0.6f;
                e.size = 0.1f;
                e.maxParticles = 200000;   // the cap lifted: bulk spawns
                std::vector<pe::Particle> pool;
                const auto t0 = std::chrono::steady_clock::now();
                pe::emit(e, pool, kDt);    // the default std::rand path
                const auto t1 = std::chrono::steady_clock::now();
                randNs[w] = std::chrono::duration<double, std::nano>(t1 - t0).count();
                if (w == 0) randCount = pool.size();
            }
            {
                pe::Emitter e;
                e.spawnRate = 3.0f;
                e.speedMin = 0.5f; e.speedMax = 1.0f;
                e.lifeMin = 0.3f; e.lifeMax = 0.6f;
                e.size = 0.1f;
                e.maxParticles = 200000;
                pe::Rng rng(pe::deriveSeed(1234567890123ull, "arcade-dust"));
                std::vector<pe::Particle> pool;
                const auto t0 = std::chrono::steady_clock::now();
                pe::emitSeeded(e, pool, kDt, rng);   // the derived-stream path
                const auto t1 = std::chrono::steady_clock::now();
                seedNs[w] = std::chrono::duration<double, std::nano>(t1 - t0).count();
                if (w == 0) seedCount = pool.size();
            }
        }
        auto med5 = [](double v[5]) {
            double s[5] = {v[0], v[1], v[2], v[3], v[4]};
            for (int i = 0; i < 4; ++i) for (int j = i + 1; j < 5; ++j) if (s[j] < s[i]) { double t = s[i]; s[i] = s[j]; s[j] = t; }
            return s[2];
        };
        const double randMed = med5(randNs);
        const double seedMed = med5(seedNs);
        std::printf("COST-DATUM: spawns/window %zu (std::rand) vs %zu (seeded)\n", randCount, seedCount);
        std::printf("COST-DATUM: emit (std::rand)  median %.0f ns/spawn\n", randCount ? randMed / static_cast<double>(randCount) : 0.0);
        std::printf("COST-DATUM: emitSeeded (xoshiro) median %.0f ns/spawn\n", seedCount ? seedMed / static_cast<double>(seedCount) : 0.0);
        std::printf("COST-DATUM: seeded/rand ratio %.2fx (host- and load-dependent; a datum, not a contract)\n",
                    randMed > 0.0 ? seedMed / randMed : 0.0);
        // The disclosed GUARD (not a contract pin - the 003.20 hang-guard
        // class): a pathological regression (e.g. an accidental per-spawn
        // allocation) fails loudly. No timing asserts beyond this.
        expect(randMed < 250.0e6 && seedMed < 250.0e6,
               "cost datum: the emission windows must stay under the 250 ms hang-guard ceiling (a guard, not a contract pin)");
        // PE-SAG-001-A.4: the COUNT PIN (the A.3 mentor's named gap - a
        // no-op regression in either path would otherwise print '0 spawns'
        // and still pass the guard). 3.0 * 6000 = 18000 attempts, all under
        // the lifted cap, so both paths must perform exactly 18000.
        expect(randCount == 18000 && seedCount == 18000 && randCount == seedCount,
               "cost datum: both paths must perform the same 18000 spawn attempts (the datum self-validates its work)");
    }

    if (g_fail == 0) { std::printf("seed_test: ALL PASS\n"); }
    else { std::printf("seed_test: %d FAIL\n", g_fail); }
    return g_fail == 0 ? 0 : 1;
}
