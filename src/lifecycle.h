/**
 * PureEngine — Step 18: Entity Lifecycle Boundary
 * File: lifecycle.h
 *
 * The engine's sixth SYSTEM boundary. Before Step 18 the entity
 * lifecycle lived inline in main.cpp: six push_backs assembled the
 * world, one assignment restored it on reset, and "removal" existed
 * only IMPLICITLY — the snapshot restore discards accumulated play
 * state. Step 18 makes those responsibilities EXPLICIT by relocating
 * the OPERATIONS into this header — without replacing the
 * vector-based entity representation, and without inventing the
 * lifecycle machinery this game has never had.
 *
 * What this boundary is (and nothing more):
 *   - buildInitialEntities(): the six entity constructions, in their
 *     EXACT pre-Step-18 order and with their EXACT values — relocated
 *     whole from main.cpp, comments included. Index conventions are
 *     load-bearing across the whole project (0 = player, 1-2 =
 *     scenery with the collision bound of 3, 3+ = hostiles chased at
 *     moveSpeed, textures selected by index), so creation
 *     ORDER is part of the contract, not an accident.
 *   - resetEntities(entities, snapshot): the snapshot-restoration
 *     ASSIGNMENT — the ONLY place the explicit "removal" of the old
 *     run's state happens. The engine never erases or adds entities
 *     at runtime; restoration IS its removal semantics.
 *   - flagsForCount(n): the per-entity collision-flag sizing
 *     expression, so creation and flag sizing live under one named
 *     responsibility.
 *
 * What it deliberately is NOT (the blueprint's explicit constraint):
 *   - no ECS, no registry, no component scheduler, no object pool,
 *     no generational handles, no spawning system, no destruction
 *     machinery. The game has never added or removed an entity after
 *     startup, and this boundary does not pretend otherwise.
 *
 * Ownership rule (unchanged): main.cpp OWNS the collections —
 * entities, initialEntities, colliding — and keeps resetGame() as ONE
 * atomic block that calls resetEntities() alongside the camera,
 * clear-color, collision-history, and timer resets. The boundary
 * performs operations; it owns no state and makes no decisions about
 * when a reset happens or what an entity MEANS (player, scenery, or
 * hostile — that stays game meaning in main.cpp).
 *
 * Header-only, same discipline as src/math/, entity.h, collision.h,
 * gamestate.h, resources.h, camera.h, input.h, and time.h: no
 * lifecycle.cpp, no CMakeLists.txt change. Free functions in
 * namespace pe, the resources.h precedent — a stateless class would
 * add nothing.
 */
#ifndef PUREENGINE_LIFECYCLE_H
#define PUREENGINE_LIFECYCLE_H
// Include guard, same pattern as every other project header.

#include <cstddef>   // std::size_t — the flag-sizing parameter
#include <vector>    // the entity container type (owned by the CALLER)

#include "entity.h"       // the pure data type — untouched by Step 18
#include "hostile_data.h"  // the one-current-archetype defaults used at startup

namespace pe {

// --- Step 54: game-side role identities (NOT engine vocabulary) ---
// The engine stores roleId as an opaque int; THIS game assigns meaning:
// 0 = player, 1 = scenery, 2 = hostile. These values are passed
// explicitly to every engine filter that compares roles — the engine
// itself never names them.
enum class ArcadeRole { Player = 0, Scenery = 1, Hostile = 2,
                        Sandbox = 3 };   // Step 232: the debug3d drop role

// --- Build the initial world: the player and scenery constructions,
// relocated whole from main.cpp (Step 7 / Step 12 / Phase 1 /
// balance tuning). Order is CONTRACT: 0 = player, 1-2 = scenery,
// 3+ = hostiles — supplied by the selected scene profile, chased at
// moveSpeed, caught by the role-based loop, textured by index,
// collision-bounded by the literal 3.
inline std::vector<Entity> buildInitialEntities(const HostileDefaults& hostile = HostileDefaults()) {
    std::vector<Entity> entities;
    // Instances 1 & 2 — the Step 6 pair, exactly preserved: same world
    // positions, same 0.9 rad/s counter-clockwise spin (~7 s/revolution),
    // same unit scale.
    entities.push_back(Entity(pe::Vec3(-1.5f, 0.0f, 0.0f), 0.9f,
                              pe::Vec3(1.0f, 1.0f, 1.0f)));
    entities.back().depth = 3;   // player — draws last (foreground layer, always visible)
    entities.back().roleId = static_cast<int>(ArcadeRole::Player);
    entities.back().textureId = 0;   // slot 0 = player
    entities.back().moveSpeed = 0.0f;
    entities.push_back(Entity(pe::Vec3( 1.5f, 0.0f, 0.0f), 0.9f,
                              pe::Vec3(1.0f, 1.0f, 1.0f)));
    entities.back().depth = 1;   // scenery
    entities.back().roleId = static_cast<int>(ArcadeRole::Scenery);
    entities.back().textureId = 1;   // slot 1 = scenery
    entities.back().moveSpeed = 0.0f;
    // Instance 3 — the proof that the loop scales without code
    // duplication: new position, new speed AND DIRECTION (-1.4 rad/s =
    // clockwise, ~4.5 s/revolution), new scale (60% size). None of this
    // required a single new rendering line — behavior comes from DATA.
    entities.push_back(Entity(pe::Vec3(0.0f, 1.5f, 0.0f), -1.4f,
                              pe::Vec3(0.6f, 0.6f, 1.0f)));
    entities.back().depth = 1;   // scenery
    entities.back().roleId = static_cast<int>(ArcadeRole::Scenery);
    entities.back().textureId = 1;   // slot 1 = scenery
    entities.back().moveSpeed = 0.0f;
    // The hostile count and per-hostile values come from the selected
    // scene profile; each entry still uses the same representation.
    for (const HostileDefinition& definition : hostile.hostiles) {
        entities.push_back(Entity(definition.spawnPosition, definition.rotationSpeed,
                                  pe::Vec3(1.0f, 1.0f, 1.0f),
                                  pe::Vec3(0.5f, 0.5f, 0.0f),
                                  definition.textureId));
        entities.back().depth = 2;  // hostile — draws last (foreground layer)
        entities.back().roleId = static_cast<int>(ArcadeRole::Hostile);
        entities.back().moveSpeed = definition.baseSpeed;
        entities.back().currentClipName = "walk_left"; // Step 106: keep clip name for rebuild
    }
    // --- Integration sprint: the hierarchy companion ---
    // A small spinning satellite PARENTED to the player (index 0 by the
    // construction order above): the first rendered consumer of Step 65.
    // roleId 99 is deliberately outside Player/Scenery/Hostile, so the
    // chase, catch, and scenery scans — all role-filtered — ignore it by
    // construction; it is pure visual attachment, owned by the snapshot
    // and reset flows like every other entity (no special-casing).
    entities.push_back(Entity(pe::Vec3(0.9f, 0.5f, 0.0f), 2.0f,
                              pe::Vec3(0.4f, 0.4f, 1.0f),
                              pe::Vec3(0.3f, 0.3f, 0.0f),
                              0));
    entities.back().depth = 3;
    entities.back().roleId = 99;
    entities.back().textureId = 0;
    entities.back().moveSpeed = 0.0f;
    entities.back().parentIndex = 0;
    return entities;
}

// --- Restore a run's entities to the initial snapshot ---
// The explicit form of what reset always WAS: one assignment that
// replaces the entire accumulated play state (positions, rotations)
// with the start configuration. This is the boundary's ONLY
// "removal" — nothing is ever erased element-by-element, and
// nothing is ever spawned at runtime. The CALLER keeps the
// collection and decides WHEN restoration happens (resetGame() in
// main.cpp stays one atomic block).
inline void resetEntities(std::vector<Entity>& entities,
                          const std::vector<Entity>& initialSnapshot) {
    entities = initialSnapshot;
}

// --- Size a per-entity collision-flag buffer ---
// The sizing expression the collision system has used since Step 10:
// one char per entity, zero-initialized. Kept here so creation and
// flag sizing share one named responsibility; the CALLER owns the
// buffer.
inline std::vector<char> flagsForCount(std::size_t count) {
    return std::vector<char>(count, 0);
}

// --- Keep a per-entity collision-flag buffer in step with the entity list ---
// The F-04 contract (src/renderer.h): one flag per entity, 1:1 with the
// entity list. When the list grows (a runtime spawn) or shrinks, the
// buffer must follow it. The EXISTING flags are PRESERVED - PAUSED keeps
// the last PLAYING frame's frozen tint, so a resize must never zero them -
// and a new slot starts zeroed (a fresh entity is not colliding until the
// next collision scan says so). The CALLER still owns the buffer.
inline void resizeFlagsToCount(std::vector<char>& flags, std::size_t count) {
    flags.resize(count, 0);
}

} // namespace pe

#endif // PUREENGINE_LIFECYCLE_H
