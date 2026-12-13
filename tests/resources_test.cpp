/**
 * PureEngine — resources session: resource system contract test (headless)
 * File: resources_test.cpp
 *
 * Dedicated CTest target for the pe::resources boundary (src/resources.h).
 * hostile_data_test already locks the blob/cache/pack half (Step 163
 * checkResourceSystem) alongside its parser focus; this target owns the
 * WHOLE contract as one coherent system, and adds the coverage that was
 * still open there:
 *   - the texture load FAILURE path is headless-safe: all three decodes
 *     missed -> GL name 0, and that path makes NO GL calls (so the test
 *     needs no GL context or window);
 *   - probe-path behavior: a file present at candidate 1 (assets/ of the
 *     CWD) wins; a miss falls through to the deeper candidates (the real
 *     repo assets resolve that way from the build CWD); a directory is
 *     never a successful load (MSVC ifstream.open on a directory fails,
 *     verified 2026-09-22);
 *   - a 0-byte file is a successful load with an empty out;
 *   - a failed load empties `out` even when the caller passed prior
 *     content;
 *   - the cache snapshot contract: cached bytes are not re-read after a
 *     file change until clearBinaryCache(); pack loads never touch the
 *     cache.
 * Cross-candidate probe ORDER (candidate 2 before candidate 3) is
 * guaranteed by construction — every loader shares the same literal
 * candidate list — and is not observable headlessly without writing
 * outside the repo.
 *
 * No game content, no level art: fixtures are runtime-written temp files
 * (same pattern as checkKeysForAllActions) plus the two committed assets
 * the blob tests read (beep.wav, prefabs/enemy.txt).
 */
// PE-AUTO-003.11: the ReadError check drives the Windows byte-range lock
// API directly, so windows.h comes FIRST (WIN32_LEAN_AND_MEAN + NOMINMAX
// keep it from clashing with the glad/GL and std headers below).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../src/resources.h"
#include "../src/renderer.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

// Write a fixture into the CWD's assets/ (candidate 1), falling back to
// ../assets/ (candidate 2) if that directory does not exist yet — same
// pattern as checkKeysForAllActions in hostile_data_test.
static std::string writeFixture(const std::string& name, const std::string& content) {
    std::filesystem::create_directories("assets");
    std::ofstream out("assets/" + name, std::ios::binary);
    if (!out) {
        std::filesystem::create_directories("../assets");
        out.open("../assets/" + name, std::ios::binary);
    }
    if (!out) {
        std::cerr << "Failed to write fixture " << name << "\n";
        return std::string();
    }
    out << content;
    return std::string("assets/") + name;
}

// Remove a fixture from every candidate location the probe could have
// written it to (CWD-relative), so no temp file survives the test.
static void removeFixture(const std::string& name) {
    std::error_code ec;
    std::filesystem::remove("assets/" + name, ec);
    std::filesystem::remove("../assets/" + name, ec);
    std::filesystem::remove("../../assets/" + name, ec);
}

// --- INDEPENDENT read of the boundary's candidate probe. This is NOT
// pe::loadBinaryBlob: the golden v1 pin must compare the loader against an
// independent implementation of the documented PROBE contract, not against
// itself. Same candidate order as src/resources.h, first open wins.
// CWD-independent by construction: ctest runs this target with CWD = build/
// (CMakeLists.txt:252 sets no WORKING_DIRECTORY), where 'assets/beep.wav'
// does NOT exist while '../assets/beep.wav' (the repo bundle) does - a raw
// CWD-relative read would abort the pin before its first assert.
// (Limitation, same as the file header: a change to the candidate ORDER
// would not be observable here - only the ORDER of the two real bundles.) ---
static bool readFirstCandidate(const std::string& name, std::vector<uint8_t>& out) {
    const std::string candidates[3] = {
        "assets/" + name, "../assets/" + name, "../../assets/" + name
    };
    for (int k = 0; k < 3; ++k) {
        std::ifstream f(candidates[k], std::ios::binary);
        if (!f) continue;
        out.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        return true;
    }
    return false;
}

// --- BINARY fixture writer: the CWD's assets/ (candidate 1), falling back to
// ../assets/ (candidate 2) - the same pattern as writeFixture. The name is
// BARE, because every loader prepends 'assets/' itself: passing an
// already-prefixed name probes 'assets/assets/...' and misses every
// candidate (the F2 quirk recorded in docs/resource_audit.md). ---
static bool writeBinaryFixture(const std::string& name, const std::vector<uint8_t>& bytes) {
    std::filesystem::create_directories("assets");
    std::ofstream out("assets/" + name, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::filesystem::create_directories("../assets");
        out.open("../assets/" + name, std::ios::binary | std::ios::trunc);
    }
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out);
}

// --- Blob failure: missing file, directory-as-file, out emptied even
// when the caller passed prior content. ---
static bool checkBlobFailure() {
    bool ok = true;
    std::vector<uint8_t> out;
    if (pe::loadBinaryBlob("res_test_no_such.bin", out)) {
        std::cerr << "Missing blob must fail\n";
        ok = false;
    }
    if (!out.empty()) {
        std::cerr << "Failed blob load must leave out empty\n";
        ok = false;
    }
    // Directory instead of file: the probe must treat it as a miss
    // (MSVC ifstream.open on a directory fails — verified), not a
    // successful load of garbage.
    std::error_code ec;
    std::filesystem::create_directories("assets/res_test_dir.bin");
    std::vector<uint8_t> dirOut;
    if (pe::loadBinaryBlob("res_test_dir.bin", dirOut)) {
        std::cerr << "Directory-as-file must fail\n";
        ok = false;
    }
    if (!dirOut.empty()) {
        std::cerr << "Directory-as-file must leave out empty\n";
        ok = false;
    }
    std::filesystem::remove_all("assets/res_test_dir.bin", ec);
    // Prior content in out: a failed load still empties it.
    out.push_back('X');
    out.push_back('Y');
    if (pe::loadBinaryBlob("res_test_no_such.bin", out)) {
        std::cerr << "Missing blob must fail\n";
        ok = false;
    }
    if (!out.empty()) {
        std::cerr << "Failed blob load must empty prior out content\n";
        ok = false;
    }
    return ok;
}

// --- Blob success: real committed assets via the probe fallthrough,
// full-read byte count + content prefix, 0-byte file = success + empty. ---
static bool checkBlobSuccess() {
    // Real asset: whatever CWD the test runs from, the 3-candidate probe
    // must fall through to the committed assets bundle.
    std::vector<uint8_t> txt;
    if (!pe::loadBinaryBlob("prefabs/enemy.txt", txt) || txt.size() < 16) {
        std::cerr << "Blob prefabs/enemy.txt failed\n";
        return false;
    }
    if (std::string(reinterpret_cast<const char*>(txt.data()), 16) != "# PureEngine pre") {
        std::cerr << "Blob full-read prefix mismatch\n";
        return false;
    }
    std::vector<uint8_t> wav;
    if (!pe::loadBinaryBlob("beep.wav", wav) || wav.empty()) {
        std::cerr << "Blob beep.wav failed\n";
        return false;
    }
    // 0-byte file: opens good, tellg()==0, stream stays good -> a
    // successful load with an empty out (MSVC verified).
    std::ofstream empty("assets/res_test_empty.tmp", std::ios::binary);
    if (!empty) {
        std::cerr << "Failed to create 0-byte fixture\n";
        return false;
    }
    empty.close();
    std::vector<uint8_t> zero;
    if (!pe::loadBinaryBlob("res_test_empty.tmp", zero)) {
        std::cerr << "0-byte file must load successfully\n";
        return false;
    }
    if (!zero.empty()) {
        std::cerr << "0-byte file must give empty out\n";
        return false;
    }
    removeFixture("res_test_empty.tmp");
    return true;
}

// --- Probe priority: candidate 1 (assets/ of the CWD) wins when the
// file exists there; a miss falls through (the load then fails, since
// no deeper candidate has the fixture). ---
static bool checkProbePriority() {
    const std::string path = writeFixture("res_test_probe.tmp", "C1");
    if (path.empty()) return false;
    std::vector<uint8_t> out;
    if (!pe::loadBinaryBlob("res_test_probe.tmp", out) || out.size() != 2 ||
        out[0] != 'C' || out[1] != '1') {
        std::cerr << "Candidate 1 (assets/ of CWD) must win the probe\n";
        return false;
    }
    removeFixture("res_test_probe.tmp");
    // Miss on candidate 1: the probe falls through to candidates 2/3,
    // which lack the fixture -> false, out emptied.
    if (pe::loadBinaryBlob("res_test_probe.tmp", out)) {
        std::cerr << "Missing fixture must fail after candidate 1 removal\n";
        return false;
    }
    if (!out.empty()) {
        std::cerr << "Failed probe must empty out\n";
        return false;
    }
    return true;
}

// --- Texture failure path is headless-safe: all three decodes missed
// -> GL name 0, NO GL calls on that path (so this runs with no GL
// context). Both the RGB and RGBA variants honor it. ---
static bool checkTextureFailureHeadless() {
    const char* missing[3] = {
        "res_test_missing_a.png", "res_test_missing_b.png", "res_test_missing_c.png"
    };
    if (pe::loadRgbTexture(missing) != 0) {
        std::cerr << "loadRgbTexture all-miss must return 0\n";
        return false;
    }
    if (pe::loadRgbaTexture(missing) != 0) {
        std::cerr << "loadRgbaTexture all-miss must return 0\n";
        return false;
    }
    return true;
}

// --- PE-AUTO-001 Phase 4: the additive failure-reason surface. One assert
// per reason, each fired by its REAL cause:
//   FileNotFound — no probed candidate opens (blob, pack, texture loaders)
//   BadFormat    — a candidate OPENS but stbi rejects the content
//                  (texture loaders only; a garbage-byte fixture)
//   None         — a successful load reports no failure
//   ReadError    — the code produces it (resources.h :163/:167) but no
//                  portable test can trigger a real read fault -> the
//                  reason ships with verification NOT PROVEN (no assert
//                  here; do not count it as proven).
static bool checkResourceFailReasons() {
    bool ok = true;
    pe::ResourceFail r = pe::ResourceFail::BadFormat;

    // 1. blob FileNotFound: no candidate opens; out emptied; reason set.
    std::vector<uint8_t> out;
    out.push_back(7); // prior content must be cleared even on failure
    if (pe::loadBinaryBlob("res_test_no_reason_zz.bin", out, &r)) {
        std::cerr << "reasons: missing blob must fail\n";
        ok = false;
    }
    if (r != pe::ResourceFail::FileNotFound) {
        std::cerr << "reasons: missing blob must report FileNotFound\n";
        ok = false;
    }
    if (!out.empty()) {
        std::cerr << "reasons: failed blob must leave out empty\n";
        ok = false;
    }

    // 2. blob success: reason None (the overload agrees with the bool).
    r = pe::ResourceFail::FileNotFound;
    if (!pe::loadBinaryBlob("prefabs/enemy.txt", out, &r) || out.size() < 16) {
        std::cerr << "reasons: real blob must load\n";
        ok = false;
    }
    if (r != pe::ResourceFail::None) {
        std::cerr << "reasons: successful load must report None\n";
        ok = false;
    }

    // 3. pack both-missing: FileNotFound (pack probe, then direct probe).
    r = pe::ResourceFail::None;
    if (pe::loadPackEntry("res_test_no_pack_zz.bin", "res_test_no_entry_zz.bin", out, &r)) {
        std::cerr << "reasons: missing pack+entry must fail\n";
        ok = false;
    }
    if (r != pe::ResourceFail::FileNotFound) {
        std::cerr << "reasons: pack both-missing must report FileNotFound\n";
        ok = false;
    }

    // 4. texture FileNotFound: all three candidates miss (headless-safe
    // path - no GL calls on failure).
    const char* missing[3] = {
        "res_test_reason_a_zz.png", "res_test_reason_b_zz.png", "res_test_reason_c_zz.png"
    };
    r = pe::ResourceFail::BadFormat;
    if (pe::loadRgbTexture(missing, &r) != 0) {
        std::cerr << "reasons: missing texture must return 0\n";
        ok = false;
    }
    if (r != pe::ResourceFail::FileNotFound) {
        std::cerr << "reasons: all-miss texture must report FileNotFound\n";
        ok = false;
    }

    // 5. texture BadFormat: a candidate OPENS (garbage bytes) but stbi
    // rejects it -> the reason must distinguish this from FileNotFound.
    {
        std::ofstream garbage("assets/res_test_badformat_zz.png", std::ios::binary);
        garbage << "this is not a png, it is text that stbi must reject";
        garbage.close();
    }
    const char* badfmt[3] = {
        "assets/res_test_badformat_zz.png", "res_test_reason_b_zz.png", "res_test_reason_c_zz.png"
    };
    r = pe::ResourceFail::FileNotFound;
    if (pe::loadRgbTexture(badfmt, &r) != 0) {
        std::cerr << "reasons: garbage texture must return 0\n";
        ok = false;
    }
    if (r != pe::ResourceFail::BadFormat) {
        std::cerr << "reasons: openable-but-undecodable texture must report BadFormat\n";
        ok = false;
    }
    r = pe::ResourceFail::FileNotFound;
    if (pe::loadRgbaTexture(badfmt, &r) != 0) {
        std::cerr << "reasons: garbage rgba texture must return 0\n";
        ok = false;
    }
    if (r != pe::ResourceFail::BadFormat) {
        std::cerr << "reasons: rgba openable-but-undecodable must report BadFormat\n";
        ok = false;
    }
    removeFixture("res_test_badformat_zz.png");

    // 6. the ORIGINAL signatures still work beside the overloads (no
    // consumer migration): same calls, no reason pointer.
    if (pe::loadBinaryBlob("res_test_no_reason_zz.bin", out)) {
        std::cerr << "original blob signature must still fail on missing file\n";
        ok = false;
    }
    if (pe::loadRgbTexture(missing) != 0) {
        std::cerr << "original rgb signature must still return 0 on all-miss\n";
        ok = false;
    }
    return ok;
}

// --- PE-AUTO-003.10: the CACHED path must propagate the failure reason
// (the resource audit finding F1). The cache-miss path used to call the
// BOOL loadBinaryBlob, so the reason the underlying loader computed was
// discarded and a cached-path consumer could never learn WHY a load
// failed. The overload is additive: the original two-argument signature
// stays and keeps its exact behaviour. ---
static bool checkCachedFailReasons() {
    bool ok = true;
    pe::clearBinaryCache();
    pe::ResourceFail r = pe::ResourceFail::BadFormat;

    // 1. a MISSING file through the cached path: the reason must survive.
    std::vector<uint8_t> miss;
    if (pe::loadBinaryBlobCached("res_test_no_cached_reason_zz.bin", miss, &r)) {
        std::cerr << "cached reasons: a missing file must fail\n";
        ok = false;
    }
    if (r != pe::ResourceFail::FileNotFound) {
        std::cerr << "cached reasons: the cached path must report FileNotFound (got "
                  << static_cast<int>(r) << ")\n";
        ok = false;
    }
    // The failure is never cached (unchanged contract).
    if (pe::binaryCache().size() != 0) {
        std::cerr << "cached reasons: a failed load must not enter the cache\n";
        ok = false;
    }

    // 2. a REAL file through the cached path (cache MISS): None + bytes.
    r = pe::ResourceFail::FileNotFound;
    std::vector<uint8_t> hit;
    if (!pe::loadBinaryBlobCached("prefabs/enemy.txt", hit, &r) || hit.empty()) {
        std::cerr << "cached reasons: the cached load of a real file must succeed\n";
        ok = false;
    }
    if (r != pe::ResourceFail::None) {
        std::cerr << "cached reasons: a successful cached load must report None\n";
        ok = false;
    }
    if (pe::binaryCache().size() != 1) {
        std::cerr << "cached reasons: the successful load must be cached\n";
        ok = false;
    }

    // 3. the cache HIT path: None (a hit is a success) + the same bytes.
    r = pe::ResourceFail::BadFormat;
    std::vector<uint8_t> hit2;
    if (!pe::loadBinaryBlobCached("prefabs/enemy.txt", hit2, &r) || hit2 != hit) {
        std::cerr << "cached reasons: the cache hit must return the cached bytes\n";
        ok = false;
    }
    if (r != pe::ResourceFail::None) {
        std::cerr << "cached reasons: a cache hit must report None\n";
        ok = false;
    }

    // 4. the ORIGINAL signature still works beside the overload (no
    // consumer migration): the same call, no reason pointer.
    pe::clearBinaryCache();
    std::vector<uint8_t> legacy;
    if (!pe::loadBinaryBlobCached("prefabs/enemy.txt", legacy) || legacy.empty()) {
        std::cerr << "cached reasons: the original cached signature must still load\n";
        ok = false;
    }
    std::vector<uint8_t> legacyMiss;
    if (pe::loadBinaryBlobCached("res_test_no_cached_reason_zz.bin", legacyMiss)) {
        std::cerr << "cached reasons: the original cached signature must still fail on a missing file\n";
        ok = false;
    }
    pe::clearBinaryCache();
    return ok;
}

// --- PE-AUTO-003.11 (Q2): the ReadError branch, PROVEN reachable. ---
// The read-failure branch (src/resources.h:217-232) has two ReadError
// exits: a failed size query (tellg < 0) and a FAILED READ. The read
// failure is reachable with a disposable fixture: a Windows byte-range
// lock (LockFile) held by a second handle in THIS process makes the
// loader's ifstream read fail with ERROR_LOCK_VIOLATION, while the open
// and the size query still succeed. That is a real read failure - not
// FileNotFound, not BadFormat - the trigger the audit's SKIP LEDGER
// called unreachable. The lock is released before the check returns and
// a follow-up load proves the fixture is still readable (so the lock was
// the sole cause).
static bool checkReadErrorReachable() {
    bool ok = true;
    // 4 KiB so the read is one call across the locked range.
    const std::string content(4096, 'A');
    const std::string name = "res_test_readerror_lock.bin";
    const std::string path = writeFixture(name, content);
    if (path.empty()) return false;

    // The second handle shares read/write so the loader's ifstream can
    // still OPEN the file - the range lock blocks the DATA READ, not the
    // open.
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        std::cerr << "readerror: the lock handle must open the fixture\n";
        removeFixture(name);
        return false;
    }
    if (!LockFile(h, 0, 0, 4096, 0)) {
        std::cerr << "readerror: LockFile must lock the fixture range\n";
        CloseHandle(h);
        removeFixture(name);
        return false;
    }

    pe::ResourceFail r = pe::ResourceFail::FileNotFound;
    std::vector<uint8_t> out;
    out.push_back(7);   // prior content must be cleared even on failure
    if (pe::loadBinaryBlob(name, out, &r)) {
        std::cerr << "readerror: the locked read must fail\n";
        ok = false;
    }
    if (r != pe::ResourceFail::ReadError) {
        std::cerr << "readerror: a failed read must report ReadError (got "
                  << static_cast<int>(r) << ")\n";
        ok = false;
    }
    if (!out.empty()) {
        std::cerr << "readerror: a failed read must leave out empty\n";
        ok = false;
    }

    UnlockFile(h, 0, 0, 4096, 0);
    CloseHandle(h);

    // Recovery: with the lock released the same fixture loads cleanly.
    std::vector<uint8_t> again;
    if (!pe::loadBinaryBlob(name, again, &r) || again.size() != 4096) {
        std::cerr << "readerror: the unlocked fixture must load again\n";
        ok = false;
    } else if (r != pe::ResourceFail::None) {
        std::cerr << "readerror: the recovered load must report None\n";
        ok = false;
    }
    removeFixture(name);
    return ok;
}

// --- PE-AUTO-002 STEP A: golden v1 pack pin. The v1 loader is a
// PASS-THROUGH (resources.h: the pack file's OWN bytes; entryName ignored;
// fallback = entryName as a direct file; both missing = false + empty out).
// This pin locks that behavior byte-for-byte BEFORE v2 lands beside it.
static bool checkPackV1Golden() {
    bool ok = true;
    // Independent reads (no pe:: loader involved) define "the file's bytes".
    // The helper implements the documented PROBE contract independently, so
    // the pin is valid from ANY CWD (build/ under ctest, build/Release when
    // run by hand, the repo root).
    std::vector<uint8_t> expected;
    if (!readFirstCandidate("beep.wav", expected)) {
        std::cerr << "golden v1: independent read of beep.wav failed (no candidate opened)\n";
        return false;
    }
    if (expected.empty()) {
        std::cerr << "golden v1: beep.wav read as empty\n";
        return false;
    }

    std::vector<uint8_t> packBytes;
    if (!pe::loadBinaryBlob("beep.wav", packBytes) || packBytes != expected) {
        std::cerr << "golden v1: loadBinaryBlob(beep.wav) != independent read\n";
        ok = false;
    }

    std::vector<uint8_t> packHit;
    if (!pe::loadPackEntry("beep.wav", "prefabs/enemy.txt", packHit)) {
        std::cerr << "golden v1: pack hit must succeed\n";
        ok = false;
    } else if (packHit != expected) {
        std::cerr << "golden v1: pack hit bytes != the pack file's own bytes (entryName must be ignored)\n";
        ok = false;
    }

    std::vector<uint8_t> expectedEntry;
    if (!readFirstCandidate("prefabs/enemy.txt", expectedEntry) || expectedEntry.empty()) {
        std::cerr << "golden v1: independent read of prefabs/enemy.txt failed\n";
        return false;
    }
    std::vector<uint8_t> packFall;
    if (!pe::loadPackEntry("res_test_no_such_pack_v1.bin", "prefabs/enemy.txt", packFall) || packFall != expectedEntry) {
        std::cerr << "golden v1: fallback bytes != the entry file's own bytes\n";
        ok = false;
    }

    std::vector<uint8_t> none;
    none.push_back(1);
    if (pe::loadPackEntry("res_test_no_such_pack_v1.bin", "res_test_no_such_entry_v1.bin", none) || !none.empty()) {
        std::cerr << "golden v1: both-missing must fail with empty out\n";
        ok = false;
    }
    return ok;
}

// --- PE-AUTO-003 Phase 1: pack v2 tests. One check per validation branch,
// each reachable from the pin's observable inputs (a built v2 image, then
// deterministic byte-level malformations of it). ---
// Field positions inside a built v2 image (see the layout in src/resources.h):
//   [0,4) magic, [4,6) version, [6,8) entryCount,
//   then per record: nameLen u16, name bytes, type u16, offset u32, size u32.
static std::size_t v2OffsetFieldPos(std::size_t nameLen) { return 8 + 2 + nameLen + 2; }
static std::size_t v2SizeFieldPos(std::size_t nameLen) { return v2OffsetFieldPos(nameLen) + 4; }

static bool checkPackV2() {
    bool ok = true;
    const std::vector<uint8_t> hello = {'h', 'e', 'l', 'l', 'o'};
    const std::vector<uint8_t> wave = {'w', 'a', 'v', 'e'};
    std::vector<std::pair<std::string, std::vector<uint8_t>>> entries;
    entries.push_back({"greeting.txt", hello});
    entries.push_back({"wave.bin", wave});

    std::vector<uint8_t> image;
    pe::buildPackV2(entries, image);
    // exact layout: 8 header + (2+12+2+4+4) + (2+8+2+4+4) + 5 + 4 bytes
    const std::size_t kDirEnd = 8 + (2 + 12 + 2 + 4 + 4) + (2 + 8 + 2 + 4 + 4);
    if (image.size() != kDirEnd + 5 + 4) {
        std::cerr << "pack v2: built image has an unexpected layout (" << image.size() << " bytes)\n";
        return false;
    }

    // Fixture: the BARE name - every loader prepends 'assets/' itself, so an
    // already-prefixed name would probe 'assets/assets/...' and miss.
    const std::string fixture = "res_test_pack_v2.bin";
    if (!writeBinaryFixture(fixture, image)) {
        std::cerr << "pack v2: fixture write failed\n";
        return false;
    }
    auto rewrite = [&](const std::vector<uint8_t>& b) { return writeBinaryFixture(fixture, b); };
    auto expectBad = [&](const std::vector<uint8_t>& b, const char* what) {
        if (!writeBinaryFixture(fixture, b)) {
            std::cerr << "pack v2: fixture rewrite failed (" << what << ")\n";
            ok = false;
            return;
        }
        pe::ResourceFail r = pe::ResourceFail::None;
        std::vector<uint8_t> out;
        if (pe::loadPackEntryV2(fixture, "greeting.txt", out, &r)) {
            std::cerr << "pack v2: " << what << " must reject the load\n";
            ok = false;
        } else if (r != pe::ResourceFail::BadFormat) {
            std::cerr << "pack v2: " << what << " must report BadFormat\n";
            ok = false;
        } else if (!out.empty()) {
            std::cerr << "pack v2: " << what << " must leave out empty\n";
            ok = false;
        }
        // Restore the VALID image so the next case starts from the known-good
        // pack (each case must be independent of the previous one).
        if (!writeBinaryFixture(fixture, image)) {
            std::cerr << "pack v2: fixture restore failed after " << what << "\n";
            ok = false;
        }
    };

    // 1. Valid pack: both entries extract byte-for-byte; reason None.
    //    wave.bin ends EXACTLY at EOF - the accepted boundary case.
    {
        pe::ResourceFail r = pe::ResourceFail::BadFormat;
        std::vector<uint8_t> out;
        if (!pe::loadPackEntryV2(fixture, "greeting.txt", out, &r)) {
            std::cerr << "pack v2: valid pack must load\n";
            ok = false;
        } else if (out != hello) {
            std::cerr << "pack v2: entry bytes must match the payload\n";
            ok = false;
        } else if (r != pe::ResourceFail::None) {
            std::cerr << "pack v2: successful load must report None\n";
            ok = false;
        }
        std::vector<uint8_t> out2;
        if (!pe::loadPackEntryV2(fixture, "wave.bin", out2, &r) || out2 != wave) {
            std::cerr << "pack v2: second entry must load byte-for-byte\n";
            ok = false;
        }
    }
    // 2. A successful load REPLACES prior content in out (it never appends).
    {
        std::vector<uint8_t> out;
        out.push_back(0xAB);
        out.push_back(0xCD);
        if (!pe::loadPackEntryV2(fixture, "greeting.txt", out) || out != hello) {
            std::cerr << "pack v2: a successful load must replace prior out content\n";
            ok = false;
        }
    }
    // 3. Magic mismatch -> BadFormat.
    {
        std::vector<uint8_t> b = image; b[0] = 'X';
        expectBad(b, "magic mismatch");
    }
    // 4. Version mismatch (a v3 image) -> BadFormat.
    {
        std::vector<uint8_t> b = image; b[4] = 3; b[5] = 0;
        expectBad(b, "version mismatch");
    }
    // 5. Duplicate names -> BadFormat.
    {
        std::vector<std::pair<std::string, std::vector<uint8_t>>> dup;
        dup.push_back({"same.txt", hello});
        dup.push_back({"same.txt", wave});
        std::vector<uint8_t> b;
        pe::buildPackV2(dup, b);
        expectBad(b, "duplicate names");
    }
    // 6. Truncated directory: the file ends exactly at the directory end while
    //    entryCount claims one more record -> the record's nameLen cannot be
    //    read. Zero-payload entries keep the remaining records' bounds valid,
    //    so this case exercises the TRUNCATION branch alone.
    {
        std::vector<std::pair<std::string, std::vector<uint8_t>>> zero;
        zero.push_back({"a.bin", {}});
        zero.push_back({"b.bin", {}});
        std::vector<uint8_t> b;
        pe::buildPackV2(zero, b);
        const std::size_t zeroDirEnd = 8 + (2 + 5 + 2 + 4 + 4) * 2;
        b.resize(zeroDirEnd);            // cut the file at the directory end
        b[6] = 3; b[7] = 0;              // ... but claim a third record
        expectBad(b, "truncated directory");
    }
    // 7. Empty name (nameLen 0) -> BadFormat.
    {
        std::vector<std::pair<std::string, std::vector<uint8_t>>> emptyName;
        emptyName.push_back({"", hello});
        std::vector<uint8_t> b;
        pe::buildPackV2(emptyName, b);
        expectBad(b, "empty name");
    }
    // 8. Name length beyond EOF -> BadFormat (the name must fit in the file).
    {
        std::vector<uint8_t> b = image;
        b[8] = 0xFF; b[9] = 0xFF;        // nameLen 65535, file is far smaller
        expectBad(b, "name beyond EOF");
    }
    // 9. Data region overlapping the directory -> BadFormat. The offset field
    //    of the FIRST record (name "greeting.txt", 12 bytes) points at 8,
    //    which is inside the directory itself.
    {
        std::vector<uint8_t> b = image;
        const std::size_t offPos = v2OffsetFieldPos(12);
        b[offPos] = 8; b[offPos + 1] = 0; b[offPos + 2] = 0; b[offPos + 3] = 0;
        expectBad(b, "data overlapping the directory");
    }
    // 10. Entry data past EOF -> BadFormat. The first entry's data starts at
    //     offset 52 and the file is 61 bytes, so a size above 9 runs past the
    //     end of the file. The offset stays valid, so this exercises the
    //     overflow clause, not the offset clause. (A size that stays INSIDE
    //     the file but overlaps the next entry is legal in this format and is
    //     NOT rejected - see the layout note in src/resources.h.)
    {
        std::vector<uint8_t> b = image;
        b.reserve(b.size() + 64);        // slack: a weakened bounds check must
        const std::size_t sizePos = v2SizeFieldPos(12);
        b[sizePos] = 10; b[sizePos + 1] = 0; b[sizePos + 2] = 0; b[sizePos + 3] = 0;
        expectBad(b, "entry data past EOF");
    }
    // 11. Absurd size (0xFFFFFFFF) -> BadFormat, no crash, no allocation.
    {
        std::vector<uint8_t> b = image;
        const std::size_t sizePos = v2SizeFieldPos(12);
        b[sizePos] = 0xFF; b[sizePos + 1] = 0xFF; b[sizePos + 2] = 0xFF; b[sizePos + 3] = 0xFF;
        expectBad(b, "absurd entry size");
    }
    // 12. Entry-count cap: 4097 well-formed entries exceed the sanity cap
    //     (4096) even though the directory itself is complete.
    {
        std::vector<std::pair<std::string, std::vector<uint8_t>>> many;
        for (int i = 0; i < 4097; ++i) {
            many.push_back({"e" + std::to_string(i), {}});
        }
        std::vector<uint8_t> b;
        pe::buildPackV2(many, b);
        expectBad(b, "entry-count cap");
    }
    // 13. EntryMissing: a VALID pack without the requested name.
    {
        pe::ResourceFail r = pe::ResourceFail::BadFormat;
        std::vector<uint8_t> out;
        out.push_back(0x5A);
        if (pe::loadPackEntryV2(fixture, "no_such_entry_zz.txt", out, &r)) {
            std::cerr << "pack v2: missing entry must fail\n";
            ok = false;
        } else if (r != pe::ResourceFail::EntryMissing) {
            std::cerr << "pack v2: valid-pack missing entry must report EntryMissing\n";
            ok = false;
        } else if (!out.empty()) {
            std::cerr << "pack v2: a failed entry lookup must empty out\n";
            ok = false;
        }
    }
    // 14. Pack file missing -> FileNotFound, and prior out content is cleared
    //     (the same failure contract the v1 loaders keep).
    {
        pe::ResourceFail r = pe::ResourceFail::None;
        std::vector<uint8_t> out;
        out.push_back(0x5A);
        if (pe::loadPackEntryV2("res_test_no_such_pack_v2.bin", "greeting.txt", out, &r)) {
            std::cerr << "pack v2: missing pack must fail\n";
            ok = false;
        } else if (r != pe::ResourceFail::FileNotFound) {
            std::cerr << "pack v2: missing pack must report FileNotFound\n";
            ok = false;
        } else if (!out.empty()) {
            std::cerr << "pack v2: a missing pack must empty prior out content\n";
            ok = false;
        }
    }
    // 15. Empty pack file (0 bytes) -> BadFormat (no header at all).
    {
        expectBad(std::vector<uint8_t>(), "empty pack file");
    }
    // 16. A valid pack with ZERO entries parses; any name is EntryMissing.
    {
        std::vector<uint8_t> b;
        pe::buildPackV2({}, b);
        if (!writeBinaryFixture(fixture, b)) {
            std::cerr << "pack v2: fixture rewrite failed (empty directory)\n";
            ok = false;
        } else {
            pe::ResourceFail r = pe::ResourceFail::None;
            std::vector<uint8_t> out;
            if (pe::loadPackEntryV2(fixture, "anything.txt", out, &r)) {
                std::cerr << "pack v2: an empty directory must not yield an entry\n";
                ok = false;
            } else if (r != pe::ResourceFail::EntryMissing) {
                std::cerr << "pack v2: an empty directory must report EntryMissing\n";
                ok = false;
            }
        }
    }
    // 17. A zero-length payload is a valid entry (an empty out, reason None).
    {
        std::vector<std::pair<std::string, std::vector<uint8_t>>> zero;
        zero.push_back({"empty.bin", {}});
        std::vector<uint8_t> b;
        pe::buildPackV2(zero, b);
        if (!writeBinaryFixture(fixture, b)) {
            std::cerr << "pack v2: fixture rewrite failed (zero payload)\n";
            ok = false;
        } else {
            pe::ResourceFail r = pe::ResourceFail::BadFormat;
            std::vector<uint8_t> out;
            out.push_back(0x77);
            if (!pe::loadPackEntryV2(fixture, "empty.bin", out, &r)) {
                std::cerr << "pack v2: a zero-length payload is a valid entry\n";
                ok = false;
            } else if (!out.empty()) {
                std::cerr << "pack v2: a zero-length payload must give an empty out\n";
                ok = false;
            } else if (r != pe::ResourceFail::None) {
                std::cerr << "pack v2: a zero-length payload must report None\n";
                ok = false;
            }
        }
    }

    // Restore the VALID fixture image, then remove it (self-cleanup).
    rewrite(image);
    removeFixture(fixture);
    return ok;
}

// --- Cache: empty start, holds exactly the loaded entries, failure is
// never cached (retry stays possible), returned copy is independent,
// bytes are a SNAPSHOT (not re-read after a file change until clear),
// pack loads never touch the cache, clear empties it. ---
static bool checkCache() {
    bool ok = true;
    pe::clearBinaryCache();
    if (pe::binaryCache().size() != 0) {
        std::cerr << "Cache must start empty after clear\n";
        ok = false;
    }
    std::vector<uint8_t> txt;
    if (!pe::loadBinaryBlob("prefabs/enemy.txt", txt) || txt.empty()) {
        std::cerr << "Blob enemy.txt failed\n";
        return false;
    }
    std::vector<uint8_t> c1;
    if (!pe::loadBinaryBlobCached("prefabs/enemy.txt", c1) || c1 != txt) {
        std::cerr << "Cached enemy.txt failed\n";
        ok = false;
    }
    if (pe::binaryCache().size() != 1) {
        std::cerr << "Cache must hold exactly 1 entry\n";
        ok = false;
    }
    // Failure is never cached: size stays 1, retry stays possible.
    std::vector<uint8_t> miss;
    if (pe::loadBinaryBlobCached("res_test_no_such.bin", miss)) {
        std::cerr << "Cached missing blob must fail\n";
        ok = false;
    }
    if (pe::binaryCache().size() != 1) {
        std::cerr << "Failed load must not enter the cache\n";
        ok = false;
    }
    // Copy independence: mutating the returned copy must not corrupt
    // the cache.
    if (!c1.empty()) c1[0] = 'X';
    std::vector<uint8_t> c2;
    if (!pe::loadBinaryBlobCached("prefabs/enemy.txt", c2) || c2.empty() || c2[0] != '#') {
        std::cerr << "Cache copy must be independent of caller mutation\n";
        ok = false;
    }
    // Snapshot: cached bytes are NOT re-read after a file change until
    // clearBinaryCache().
    const std::string path = writeFixture("res_test_snap.tmp", "V1");
    if (path.empty()) return false;
    std::vector<uint8_t> s1;
    if (!pe::loadBinaryBlobCached("res_test_snap.tmp", s1) || s1.size() != 2 || s1[0] != 'V') {
        std::cerr << "Snapshot first load failed\n";
        return false;
    }
    {
        std::ofstream overwrite(path, std::ios::binary | std::ios::trunc);
        overwrite << "V2-longer";
    }
    std::vector<uint8_t> s2;
    if (!pe::loadBinaryBlobCached("res_test_snap.tmp", s2) || s2 != s1) {
        std::cerr << "Cached bytes must be a snapshot until clear\n";
        ok = false;
    }
    pe::clearBinaryCache();
    std::vector<uint8_t> s3;
    if (!pe::loadBinaryBlobCached("res_test_snap.tmp", s3) || s3 == s1 ||
        std::string(reinterpret_cast<const char*>(s3.data()), s3.size()) != "V2-longer") {
        std::cerr << "After clear, cache must re-read the changed file\n";
        ok = false;
    }
    removeFixture("res_test_snap.tmp");
    // Pack loads never touch the cache.
    pe::clearBinaryCache();
    std::vector<uint8_t> packOut;
    if (!pe::loadPackEntry("res_test_no_such_pack.bin", "prefabs/enemy.txt", packOut) || packOut.empty()) {
        std::cerr << "Pack fallback failed\n";
        return false;
    }
    if (pe::binaryCache().size() != 0) {
        std::cerr << "Pack loads must not enter the cache\n";
        ok = false;
    }
    pe::clearBinaryCache();
    if (pe::binaryCache().size() != 0) {
        std::cerr << "clearBinaryCache must empty the cache\n";
        ok = false;
    }
    return ok;
}

// --- Pack v1: hit = the pack file's own bytes (entryName ignored),
// fallback = entryName as a direct file, both missing = false + empty. ---
static bool checkPack() {
    std::vector<uint8_t> wav;
    if (!pe::loadBinaryBlob("beep.wav", wav) || wav.empty()) {
        std::cerr << "Blob beep.wav failed\n";
        return false;
    }
    std::vector<uint8_t> txt;
    if (!pe::loadBinaryBlob("prefabs/enemy.txt", txt) || txt.empty()) {
        std::cerr << "Blob enemy.txt failed\n";
        return false;
    }
    std::vector<uint8_t> packHit;
    if (!pe::loadPackEntry("beep.wav", "prefabs/enemy.txt", packHit) || packHit != wav) {
        std::cerr << "Pack hit must return the pack file's bytes\n";
        return false;
    }
    std::vector<uint8_t> packFall;
    if (!pe::loadPackEntry("res_test_no_such_pack.bin", "prefabs/enemy.txt", packFall) || packFall != txt) {
        std::cerr << "Pack fallback must return the entry's bytes\n";
        return false;
    }
    std::vector<uint8_t> none;
    if (pe::loadPackEntry("res_test_no_such_pack.bin", "res_test_no_such_entry.bin", none) || !none.empty()) {
        std::cerr << "Pack both-missing must fail with empty out\n";
        return false;
    }
    return true;
}

// --- Texture lifetime contract, headless GL-free half (renderer.h
// registry side). A DEFAULT-CONSTRUCTED pe::Renderer (no init(), no GL
// context — GLAD pointers are unloaded) may safely exercise the public
// paths that make no GL calls: register failure (all-miss -> -1,
// nothing registered) and unloadNonCoreTextures on an empty registry
// (its guards and its clearNonCoreTextures loop over no slots return
// before any GL call). releaseTexture/clearNonCoreTextures are private
// — their core-slot guards are enforced inside those paths and covered
// by the console textures command (main.cpp); the live-context half
// (register success, release of a real slot, destroyAll, the draw-path
// checker fallback for stale ids) is covered by that command plus the
// alive probe.
static bool checkTextureLifetime() {
    // Default construction is GL-free: all names default to 0.
    pe::Renderer renderer;
    if (renderer.textureCount() != 0) {
        std::cerr << "Fresh renderer registry must be empty\n";
        return false;
    }
    // Register failure: all three probes miss -> -1, and the failure
    // path makes NO GL calls (loadRgbTexture all-miss is GL-free —
    // locked above). Nothing enters the registry.
    if (renderer.registerNonCoreTexture("res_test_missing_lifetime.png") != -1) {
        std::cerr << "Register with missing asset must return -1\n";
        return false;
    }
    if (renderer.textureCount() != 0) {
        std::cerr << "Failed register must not grow the registry\n";
        return false;
    }
    // Unload on an empty registry: every guard (core ids, negative,
    // out-of-range) returns BEFORE any GL call — 0 released, and this
    // is safe with no context.
    if (renderer.unloadNonCoreTextures() != 0) {
        std::cerr << "Unload on empty registry must release 0\n";
        return false;
    }
    if (renderer.textureCount() != 0) {
        std::cerr << "Unload must not grow the registry\n";
        return false;
    }
    return true;
}

int main() {
    // PE-AUTO-003.2: create this target's fixture directory up front. CTest
    // runs the target with CWD = build/ (CMakeLists.txt:252 sets no
    // WORKING_DIRECTORY) and the POST_BUILD step creates build/Release/assets
    // - a different directory. Without this statement the direct fixture
    // writes (the 0-byte fixture and the garbage-PNG fixture) depend on an
    // unrelated earlier check having created the directory first.
    std::filesystem::create_directories("assets");
    const bool blobFailureOk = checkBlobFailure();
    const bool blobSuccessOk = checkBlobSuccess();
    const bool probePriorityOk = checkProbePriority();
    const bool textureFailureOk = checkTextureFailureHeadless();
    const bool failReasonsOk = checkResourceFailReasons();
    const bool cachedReasonsOk = checkCachedFailReasons();
    const bool readErrorOk = checkReadErrorReachable();
    const bool packV1GoldenOk = checkPackV1Golden();
    const bool packV2Ok = checkPackV2();
    const bool cacheOk = checkCache();
    const bool packOk = checkPack();
    const bool textureLifetimeOk = checkTextureLifetime();
    pe::clearBinaryCache();

    if (!blobFailureOk || !blobSuccessOk || !probePriorityOk ||
        !textureFailureOk || !failReasonsOk || !cachedReasonsOk || !readErrorOk ||
        !packV1GoldenOk || !packV2Ok ||
        !cacheOk || !packOk || !textureLifetimeOk) {
        std::cerr << "resources_test: FAILED\n";
        return 1;
    }

    std::cout << "resources_test: PASS\n";
    return 0;
}
