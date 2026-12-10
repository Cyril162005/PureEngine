/**
 * PureEngine — Step 14: Resource Loading Boundary
 * File: resources.h
 *
 * The engine's second SYSTEM boundary. Step 13 moved every GPU
 * concern into pe::Renderer — including texture LOADING, which the
 * renderer's own header flagged as the seam this step splits out.
 * Before Step 14, file I/O and stb_image decoding lived inside the
 * renderer's init; after it, the renderer OBTAINS its textures
 * through this small boundary and never touches a file itself.
 *
 * What this boundary is (and nothing more):
 *   - two free functions that turn an asset file into a GL texture
 *     name, using the EXACT load/upload pattern the game has run
 *     since Step 10 (checker) and Phase 3 (font atlas);
 *   - the same 3-candidate CWD probe every asset uses (assets/,
 *     ../assets/, ../../assets/), so the exe keeps working from the
 *     repo root, build/, or build/Release/;
 *   - the same forced-channel stbi_load calls, the same
 *     CLAMP_TO_EDGE + LINEAR sampling parameters, the same RGB /
 *     RGBA uploads. Relocated byte-compatible, not redesigned.
 *
 * What it deliberately is NOT (the blueprint's explicit constraint):
 *   - no resource cache, no asset database, no registry, no handles
 *     table, no async loading. One call = one load = one texture
 *     name. A cache is justified only when the project gains more
 *     assets than it currently has — it does not.
 *
 * Ownership rule (unchanged): the functions hand back a GL texture
 * name and forget it. The CALLER owns the name and deletes it — for
 * the six loaded textures that is still pe::Renderer::destroyAll(),
 * exactly as Step 13 left it. Returning 0 on failure keeps working
 * with that pattern because deleting GL name 0 is a safe no-op.
 *
 * Header-only, same discipline as src/math/, entity.h, collision.h,
 * gamestate.h, and renderer.h: no resources.cpp, no CMakeLists.txt
 * change. stb_image follows the Step 10 declare-everywhere /
 * define-once pattern — declarations here, the ONE implementation in
 * src/stb_impl.cpp.
 *
 * CONTRACT (verified 2026-09-22, MSVC 19.44 / C++17; locked by
 * tests/resources_test.cpp + hostile_data_test checkResourceSystem):
 *   PROBE  — every loader probes the same 3 CWD-relative candidates in
 *            order (assets/<name>, ../assets/<name>, ../../assets/<name>);
 *            the first open that succeeds wins; a directory is never a
 *            success (MSVC ifstream.open on a directory fails).
 *   FAILURE— loadBinaryBlob/loadPackEntry return false and leave `out`
 *            empty; a failed load never enters the cache (retry stays
 *            possible). loadRgbTexture/loadRgbaTexture return GL name 0
 *            when all three decodes missed; that path makes NO GL calls,
 *            so it is headless-safe.
 *   CACHE  — binaryCache() is process-lifetime and single-threaded; it
 *            holds exactly the successfully loaded blobs, keyed by the
 *            requested name. loadBinaryBlobCached returns an independent
 *            copy. Cached bytes are a snapshot: file changes are not
 *            re-read until clearBinaryCache(). A 0-byte file is a
 *            successful load with an empty out.
 *   OWNERSHIP — GPU: texture loaders hand back a GL name and forget it;
 *            the caller owns and deletes it (deleting 0 is a safe
 *            no-op); the loaded texture is left bound to GL_TEXTURE_2D.
 *            The registry-side lifetime (who the caller is at each hop:
 *            Renderer init loads, game/console register ids, release/
 *            clear/teardown) is documented end-to-end in renderer.h.
 *            CPU: blob/pack fill the caller's vector; the caller owns
 *            its copy and the cache retains its own.
 *   CALLERS MAY ASSUME — success needs only the CWD-relative assets
 *            bundle (no absolute paths, no env vars); pack v1 hit = the
 *            pack file's own bytes (entryName ignored); pack fallback =
 *            entryName as a direct file; both missing = false.
 */
#ifndef PUREENGINE_RESOURCES_H
#define PUREENGINE_RESOURCES_H
// Include guard, same pattern as every other project header.

#include <glad/gl.h>     // glGenTextures / upload calls go through GLAD
#include <stb_image.h>   // declarations only — implementation lives in
                         // src/stb_impl.cpp (Step 10's pattern), so PNG
                         // decoding compiles exactly once in the program.
#include <cstdint>       // Step 101: binary blob bytes
#include <fstream>       // Step 101: binary file reading
#include <unordered_map> // Step 101: optional cache
#include <vector>        // Step 101: blob storage

namespace pe {

// --- PE-AUTO-001 Phase 4: additive failure-reason surface ---
// Consumers could not distinguish missing-file / read-error / undecodable
// content from the bare false/0 returns. This enum is reported through the
// NEW overloads below (each with a trailing ResourceFail* out-param); the
// ORIGINAL bool/0 signatures are unchanged wrappers that pass nullptr, so
// every existing caller compiles and behaves identically. Only reasons the
// loaders actually produce are enumerated (file:line in the bodies):
//   FileNotFound - every probed candidate failed to OPEN
//   ReadError    - opened but the size query or the read failed
//                  (not deterministically triggerable in a test)
//   BadFormat    - a candidate OPENED but the decode was rejected
enum class ResourceFail {
    None = 0,
    FileNotFound,
    ReadError,
    BadFormat
};

// --- The shared RGB load/upload pattern (Step 10 checker, extracted
// in Phase 5, relocated whole from pe::Renderer in Step 14) ---
// Probes the three candidate paths in order, forces 3-channel decode,
// uploads RGB with CLAMP_TO_EDGE + LINEAR sampling. Returns the GL
// texture name, or 0 on failure (0 is never a valid texture name, and
// deleting it is a safe no-op — which is exactly what the caller's
// cleanup path relies on).
inline GLuint loadRgbTexture(const char* candidates[3], ResourceFail* reason) {
    if (reason) *reason = ResourceFail::None;
    int w = 0, h = 0, c = 0;
    unsigned char* px = NULL;
    for (int k = 0; k < 3; ++k) {
        px = stbi_load(candidates[k], &w, &h, &c, 3);
        if (px) {
            break;
        }
    }
    if (!px) {
        if (reason) {
            bool anyOpened = false;
            for (int k = 0; k < 3 && !anyOpened; ++k) {
                std::ifstream f(candidates[k]);
                anyOpened = static_cast<bool>(f);
            }
            *reason = anyOpened ? ResourceFail::BadFormat : ResourceFail::FileNotFound;
        }
        return 0;
    }
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, px);
    stbi_image_free(px);
    return id;
}

// PE-AUTO-001: the ORIGINAL signature, unchanged - a nullptr-reason wrapper.
inline GLuint loadRgbTexture(const char* candidates[3]) {
    return loadRgbTexture(candidates, nullptr);
}

// --- The RGBA atlas load/upload pattern (Phase 3 font, relocated
// whole from pe::Renderer in Step 14) ---
// Same 3-candidate probe, but FOUR forced channels: the alpha is what
// lets the digit glyphs blend over the scene instead of painting solid
// backing rectangles. Same CLAMP_TO_EDGE + LINEAR sampling as every
// other game texture. Returns the GL texture name, or 0 on failure.
inline GLuint loadRgbaTexture(const char* candidates[3], ResourceFail* reason) {
    if (reason) *reason = ResourceFail::None;
    int w = 0, h = 0, c = 0;
    unsigned char* px = NULL;
    for (int k = 0; k < 3; ++k) {
        px = stbi_load(candidates[k], &w, &h, &c, 4);
        if (px) {
            break;
        }
    }
    if (!px) {
        if (reason) {
            bool anyOpened = false;
            for (int k = 0; k < 3 && !anyOpened; ++k) {
                std::ifstream f(candidates[k]);
                anyOpened = static_cast<bool>(f);
            }
            *reason = anyOpened ? ResourceFail::BadFormat : ResourceFail::FileNotFound;
        }
        return 0;
    }
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // RGBA, not RGB: the alpha channel is the point of this texture.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    stbi_image_free(px);
    return id;
}

// PE-AUTO-001: the ORIGINAL signature, unchanged - a nullptr-reason wrapper.
inline GLuint loadRgbaTexture(const char* candidates[3]) {
    return loadRgbaTexture(candidates, nullptr);
}

// --- Step 101: binary blob + optional pack loader (read-only, header-only) ---
// Keeps existing text/PNG/WAV probe unchanged. New path is opt-in, no cache
// required for correctness; a tiny static cache is provided for reuse.
inline bool loadBinaryBlob(const std::string& fileName, std::vector<uint8_t>& out, ResourceFail* reason) {
    if (reason) *reason = ResourceFail::None;
    out.clear();
    const std::string candidates[3] = {std::string("assets/") + fileName, std::string("../assets/") + fileName, std::string("../../assets/") + fileName};
    std::ifstream in;
    for (int k = 0; k < 3; ++k) {
        in.open(candidates[k], std::ios::binary);
        if (in) break;
        in.clear();
    }
    // is_open() (not !in): the probe loop's trailing in.clear() resets the
    // fail state after 3 failed opens - !in never fired for missing files
    // and they misreported as ReadError via the sz<0 path. The bool result
    // is unchanged (false either way).
    if (!in || !in.is_open()) {
        if (reason) *reason = ResourceFail::FileNotFound;
        return false;
    }
    in.seekg(0, std::ios::end);
    std::streamsize sz = in.tellg();
    if (sz < 0) {
        if (reason) *reason = ResourceFail::ReadError;
        return false;
    }
    in.seekg(0, std::ios::beg);
    out.resize(static_cast<std::size_t>(sz));
    if (sz > 0) in.read(reinterpret_cast<char*>(out.data()), sz);
    const bool ok = static_cast<bool>(in);
    if (!ok && reason) *reason = ResourceFail::ReadError;
    return ok;
}

// PE-AUTO-001: the ORIGINAL signature, unchanged - a nullptr-reason wrapper.
inline bool loadBinaryBlob(const std::string& fileName, std::vector<uint8_t>& out) {
    return loadBinaryBlob(fileName, out, nullptr);
}

// Pack entry: for v1 pack format is just the pack file itself (read-only).
// If packFile exists, returns its bytes; entryName is reserved for future
// indexed packs and currently ignored (keeps pack API stable). Fallback:
// if packFile not found, tries entryName as direct file (so existing assets
// continue to work even if pack is absent).
inline bool loadPackEntry(const std::string& packFile, const std::string& entryName, std::vector<uint8_t>& out, ResourceFail* reason) {
    if (reason) *reason = ResourceFail::None;
    if (loadBinaryBlob(packFile, out, reason)) return true;
    const ResourceFail packReason = reason ? *reason : ResourceFail::None;
    if (!entryName.empty()) {
        if (loadBinaryBlob(entryName, out, reason)) return true;
        if (reason && packReason != ResourceFail::FileNotFound) *reason = packReason;
        return false;
    }
    return false;
}

// PE-AUTO-001: the ORIGINAL signature, unchanged - a nullptr-reason wrapper.
inline bool loadPackEntry(const std::string& packFile, const std::string& entryName, std::vector<uint8_t>& out) {
    return loadPackEntry(packFile, entryName, out, nullptr);
}

inline std::unordered_map<std::string, std::vector<uint8_t>>& binaryCache() {
    static std::unordered_map<std::string, std::vector<uint8_t>> cache;
    return cache;
}
inline bool loadBinaryBlobCached(const std::string& fileName, std::vector<uint8_t>& out) {
    auto& cache = binaryCache();
    auto it = cache.find(fileName);
    if (it != cache.end()) { out = it->second; return true; }
    if (!loadBinaryBlob(fileName, out)) return false;
    cache[fileName] = out;
    return true;
}
inline void clearBinaryCache() { binaryCache().clear(); }

} // namespace pe

#endif // PUREENGINE_RESOURCES_H
