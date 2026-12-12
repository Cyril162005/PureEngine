/**
 * PureEngine — Step 362: Shared Scene Mesh Attachment Helper
 * File: scene_mesh_attach.h
 *
 * This header contains the ACTUAL shared stage-and-attach implementation
 * used by production code (scene_reload and meshassign). Tests exercise
 * this exact helper — no copied or reimplemented test-only version.
 *
 * The helper implements the staged-commit atomicity model:
 * - All fallible operations (file I/O, allocations, parsing) happen during staging
 * - The commit phase consists ONLY of noexcept moves and integer assignments
 * - If staging fails, live state is unchanged
 */

#ifndef PUREENGINE_SCENE_MESH_ATTACH_H
#define PUREENGINE_SCENE_MESH_ATTACH_H

#include <vector>
#include <string>
#include <unordered_map>
#include <iostream>
#include <filesystem>

#include "renderer.h"
#include "scene.h"
#include "mesh3d_obj.h"  // for loadMeshFromObj

namespace pe {

// Result of the staging phase - contains everything needed for the noexcept commit
struct MeshAttachStagedResult {
    Renderer::MeshRegistry candidateRegistry;
    int base;
    int count;
    std::vector<std::string> newMeshFiles;
    std::vector<std::pair<int, int>> entityUpdates;  // (entityIndex, meshRef) - 1-based meshRef
    bool success = false;
    std::string error;
};

// Validate a bare filename (no paths, no special chars)
inline bool validateMeshFilename(const std::string& filename) {
    if (filename.empty()) return false;
    for (char c : filename) {
        // Reject path separators, drive letters, commas, and control chars
        if (c == '/' || c == '\\' || c == ':' || c == ',' ||
            (c >= 0 && c < 32) || c == 127) {
            return false;
        }
    }
    // Reject "." and ".."
    if (filename == "." || filename == "..") return false;
    return true;
}

// Check for duplicate meshfile entries in the staged list
inline bool hasDuplicateMeshFiles(const std::vector<std::string>& meshFiles) {
    for (size_t i = 0; i < meshFiles.size(); ++i) {
        for (size_t j = i + 1; j < meshFiles.size(); ++j) {
            if (meshFiles[i] == meshFiles[j]) return true;
        }
    }
    return false;
}

// STAGE 1-6: Parse, validate, load OBJs, build candidate (all fallible ops)
// Returns staged result on success, or error string on failure
inline MeshAttachStagedResult stageMeshAttach(
    Renderer& renderer,
    const std::vector<std::string>& meshFiles,
    const std::vector<std::pair<int, int>>& entityMeshRefs,
    int sceneMeshRefBase = 64)
{
    MeshAttachStagedResult result;

    // Validate mesh filenames and check for duplicates
    for (const auto& fn : meshFiles) {
        if (!validateMeshFilename(fn)) {
            result.error = "meshfile: invalid filename '" + fn + "'";
            return result;
        }
    }
    if (hasDuplicateMeshFiles(meshFiles)) {
        result.error = "meshfile: duplicate filename in table";
        return result;
    }

    // Stage: load ALL referenced OBJs into temporary vertex data
    std::vector<std::vector<float>> stagedMeshes;
    stagedMeshes.reserve(meshFiles.size());

    for (size_t i = 0; i < meshFiles.size(); ++i) {
        std::vector<float> meshData;
        if (!pe::loadMeshFromObj(meshFiles[i], meshData)) {
            result.error = "meshfile: failed to load '" + meshFiles[i] + "'";
            return result;
        }
        // Validate: must have at least one triangle (15 floats)
        if (meshData.size() < 15 || meshData.size() % 15 != 0) {
            result.error = "meshfile: '" + meshFiles[i] + "' produced invalid vertex data";
            return result;
        }
        stagedMeshes.push_back(std::move(meshData));
    }

    // Build candidate registry: copy live, then replace scene-owned range
    Renderer::MeshRegistry candidate = renderer.snapshotMeshRegistry();

    // Get previous scene-owned range
    int oldBase = 0, oldCount = 0;
    renderer.sceneMeshIdRange(oldBase, oldCount);

    // Remove old scene-owned entries that are outside the new range
    int newBase = sceneMeshRefBase;
    int newCount = static_cast<int>(meshFiles.size());

    for (int id = oldBase; id < oldBase + oldCount; ++id) {
        // If this id falls outside the new scene-owned range, erase it
        if (id < newBase || id >= newBase + newCount) {
            candidate.erase(id);
        }
    }

    // Insert staged meshes at new scene-owned IDs
    for (int i = 0; i < newCount; ++i) {
        candidate[newBase + i] = std::move(stagedMeshes[i]);
    }

    // Conflict scan: check for non-scene mesh on a new scene id
    // (i.e., a meshId that was registered by a non-scene caller but
    //  now falls inside our new scene-owned range)
    for (int i = 0; i < newCount; ++i) {
        int id = newBase + i;
        // Check if this id existed in the OLD registry AND was NOT scene-owned
        // (i.e., it was a non-scene registration that we'd be overwriting)
        // This requires checking the original live registry before our modifications
        // For the helper, we do this check during staging by examining the
        // ORIGINAL state passed to us. Since we already copied live to candidate,
        // we need the original state - so we check the renderer's current state.
        if (renderer.hasRegisteredMesh(id) && !renderer.isSceneMeshId(id)) {
            result.error = "meshfile: non-scene mesh already registered at id " + std::to_string(id);
            return result;
        }
    }

    // Build entity updates from the provided meshRefs
    // entityMeshRefs: pairs of (entityIndex, meshRef) where meshRef is 1-based index into meshFiles
    result.entityUpdates = entityMeshRefs;

    // Prepare the new meshFiles vector for the commit
    result.newMeshFiles = meshFiles;
    result.base = newBase;
    result.count = newCount;
    result.candidateRegistry = std::move(candidate);
    result.success = true;

    return result;
}

// COMMIT phase: noexcept moves only
// Returns true on success, false if any preconditions violated
inline bool commitMeshAttach(
    Renderer& renderer,
    Scene& scene,
    MeshAttachStagedResult&& staged,
    int sceneMeshRefBase = 64)
{
    if (!staged.success) return false;

    // Verify preconditions
    if (staged.base != sceneMeshRefBase) return false;
    if (staged.count != static_cast<int>(staged.newMeshFiles.size())) return false;
    // PE-AUTO-003.7 (F-5): the entity-index check is a PRECONDITION, so
    // it runs BEFORE the first mutation. The old order committed the
    // renderer registry and the scene mesh-file table first and only
    // THEN rejected an out-of-range entity index - returning false (the
    // caller is told the operation failed, and per the header contract
    // that the live state is unchanged) while the live state had ALREADY
    // changed. That was a half-commit. Validating every index up front
    // makes the commit phase below genuinely infallible: it is only
    // moves and integer assignments, exactly as the header promises.
    for (const auto& update : staged.entityUpdates) {
        if (update.first < 0 ||
            update.first >= static_cast<int>(scene.entities.size())) {
            return false;
        }
    }

    // 1. Commit renderer state (noexcept swap + range update)
    renderer.attachSceneMeshes(std::move(staged.candidateRegistry), staged.base, staged.count);

    // 2. Commit scene meshFiles (noexcept move)
    scene.meshFiles = std::move(staged.newMeshFiles);

    // 3. Apply entity meshRef/meshId updates (the indices were validated
    //    above, so this loop cannot fail)
    for (const auto& [entityIndex, meshRef] : staged.entityUpdates) {
        scene.entities[entityIndex].meshRef = meshRef;
        scene.entities[entityIndex].meshId = sceneMeshRefBase + meshRef - 1;
    }

    return true;
}

// High-level helper for scene reload: stage then commit atomically
// Returns true on success, false on failure (scene state unchanged)
inline bool attachSceneMeshesForReload(Renderer& renderer, Scene& scene, int sceneMeshRefBase = 64) {
    // Build entity meshRefs from the loaded scene
    std::vector<std::pair<int, int>> entityMeshRefs;
    entityMeshRefs.reserve(scene.entities.size());
    for (int i = 0; i < static_cast<int>(scene.entities.size()); ++i) {
        if (scene.entities[i].meshRef > 0) {
            entityMeshRefs.emplace_back(i, scene.entities[i].meshRef);
        }
    }

    auto staged = stageMeshAttach(renderer, scene.meshFiles, entityMeshRefs, 64);
    if (!staged.success) {
        return false;
    }

    return commitMeshAttach(renderer, scene, std::move(staged), 64);
}

// High-level helper for meshassign command
// entityIndex: 0-based index of entity to assign
// filename: bare filename to load and assign
// Returns true on success, false on failure (all state unchanged)
inline bool meshAssign(Renderer& renderer, Scene& scene, int entityIndex, const std::string& filename, int sceneMeshRefBase = 64) {
    if (entityIndex < 0 || entityIndex >= static_cast<int>(scene.entities.size())) {
        return false;
    }
    if (!validateMeshFilename(filename)) {
        return false;
    }

    // Build the new meshFiles table (dedup)
    std::vector<std::string> newMeshFiles = scene.meshFiles;
    int existingRef = 0;
    for (size_t i = 0; i < newMeshFiles.size(); ++i) {
        if (newMeshFiles[i] == filename) {
            existingRef = static_cast<int>(i) + 1; // 1-based
            break;
        }
    }
    if (existingRef == 0) {
        newMeshFiles.push_back(filename);
        existingRef = static_cast<int>(newMeshFiles.size());
    }

    // Build entity updates: only the target entity changes
    std::vector<std::pair<int, int>> entityMeshRefs = { {entityIndex, existingRef} };

    auto staged = stageMeshAttach(renderer, newMeshFiles, entityMeshRefs, 64);
    if (!staged.success) {
        return false;
    }

    return commitMeshAttach(renderer, scene, std::move(staged), 64);
}

// High-level helper for meshassign command (the name used by main.cpp)
// entityIndex: 0-based index of entity to assign
// filename: bare filename to load and assign
// Returns true on success, false on failure (all state unchanged)
inline bool attachSceneMeshesForMeshAssign(Renderer& renderer, Scene& scene, int entityIndex, const std::string& filename, int sceneMeshRefBase = 64) {
    return meshAssign(renderer, scene, entityIndex, filename, sceneMeshRefBase);
}

} // namespace pe

#endif // PUREENGINE_SCENE_MESH_ATTACH_H