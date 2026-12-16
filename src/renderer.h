/**
 * PureEngine — Step 13: Renderer Module Boundary
 * File: renderer.h
 *
 * The engine's first SYSTEM boundary. Before this step, the ENTIRE
 * rendering flow lived directly in main.cpp: shader compile/link,
 * uniform lookups, two VAO/VBO pairs, five texture objects, the entity
 * draw loop, the Phase 3/4 UI digit path, and FOUR duplicated GL
 * cleanup chains on the error paths. main.cpp was simultaneously the
 * window owner, the audio owner, the game-logic owner, AND the renderer.
 *
 * Step 13 moves the rendering responsibility OUT into this class, and
 * nothing else. main.cpp now asks the renderer to initialize GPU
 * resources and to submit frames; HOW the pixels are produced is the
 * renderer's business. The boundary is justified by the existing code,
 * not by engine fashion: every resource below already existed, every
 * draw call below already ran — they are RELOCATED, byte-compatible,
 * not redesigned.
 *
 * What this class deliberately does NOT introduce (the project's
 * kill criterion applies to architecture too):
 *   - no scene graph, no material system, no render graph
 *   - no general graphics abstraction over OpenGL
 *   - no interfaces/virtuals, no renderer registry, no ECS
 * One concrete shader, one concrete triangle, one concrete digit font.
 *
 * Seams extracted by later continuation steps:
 *   - texture LOADING was split into its own boundary by Step 14
 *     (src/resources.h — this class now OBTAINS textures through it
 *     and never touches a file itself);
 *   - camera STATE and MATH were split into their own boundary by
 *     Step 15 (src/camera.h — drawWorld now RECEIVES the view matrix
 *     and constructs nothing camera-related);
 *   - the digit path stays a renderer method; Step 21 gave the UI
 *     its own boundary (src/ui.h — it formats the numbers and hands
 *     them to drawDigitString, owning no GL objects itself).
 *
 * Header-only, same as src/math/, entity.h, collision.h, gamestate.h:
 * every method is defined here, no renderer.cpp exists, and
 * CMakeLists.txt needs no change.
 *
 * Behavior preservation checklist (the step's contract; the two bullets
 * later superseded by follow-up steps are updated to match the code as
 * it now stands — the rest are unchanged since Step 13):
 *   - shader sources, uniform names, and locations: unchanged
 *   - vertex layout (position xyz + UV st, stride 5 floats): unchanged
 *   - texture sampling parameters (CLAMP_TO_EDGE + LINEAR): unchanged
 *   - per-entity texture selection: entity.textureId addresses the slot
 *     array directly (Step 50/89 — the raw index convention is gone)
 *   - collision tint: Entity.tint (white by default) with the colliding
 *     flag overriding to red (1,0,0) (Step 86 — plain-white-only is gone)
 *   - screen-space digits (projection * model, NO view; blending ON
 *     for text only): unchanged
 */
#ifndef PUREENGINE_RENDERER_H
#define PUREENGINE_RENDERER_H
// Include guard, same pattern as entity.h and the math headers.

#include <algorithm>     // Step 49: std::stable_sort for depth-based draw order
#include "mesh3d.h"      // Step 211: unitCubeVertices (the drawEntity3D path)
#include <cassert>       // F-04: drawWorld contract assert
#include <glad/gl.h>     // every GL call below goes through the GLAD loader
#include <iostream>      // the same stderr diagnostics main.cpp always used
#include <set>           // Step 109: track warned OOB textureIds
#include <string>        // drawDigitString takes formatted game text
#include <unordered_map> // Step 244: the mesh registry (meshId -> vertex data)
#include <vector>        // entity list + collision flags arrive by reference

#include "resources.h"   // Step 14: texture LOADING lives in the resource
                         // boundary now — this class obtains textures from
                         // it and never calls stb_image itself (stb's ONE
                         // implementation stays in src/stb_impl.cpp).
#include "shader.h"      // Step 77: program compile/link lives in the
                         // shader boundary now — this class obtains the
                         // program from it and never embeds GLSL itself.
#include "font.h"        // Step 66: fontCellFor/align math for drawTextString
#include "lighting.h"    // Step 79: LightingState for lit drawWorld overload
#include "math/vec3.h"   // Vec3 types used by the entity/math interfaces
#include "math/mat4.h"   // view/MVP construction
#include "entity.h"      // drawWorld reads pe::Entity data

namespace pe {

// --- Step 57: spritesheet frame UVs (namespace scope, no GL state) ---
// A normalized sub-rectangle of a texture: what one animation frame
// samples. Full texture is {0,0,1,1} — the only rect Step 57 ever
// produces in practice (no multi-frame art exists yet).
struct UVRect {
    float minU, minV, maxU, maxV;
};

// Layout of the sprite sheet every entity is assumed to share for now
// (per-entity sheets arrive with data-driven animation in Step 58).
// totalFrames = 1 means "no animation": full-texture sampling.
struct SpritesheetMetadata {
    int framesPerRow = 8;
    int totalFrames = 1;
};

// Which sub-rect frame `frameIndex` occupies. Degenerate inputs
// (non-positive row count, 0/1 total frames) and out-of-range indices
// all resolve to the full texture — never an error, never empty.
// Row 0 is the image TOP row: stb decodes top-first with no vertical
// flip (no stbi_set_flip_vertically_on_load anywhere — same convention
// as the digit path, whose glyph UVs put v=1 at the quad bottom).
inline UVRect calculateFrameUV(int frameIndex, int framesPerRow, int totalFrames) {
    if (framesPerRow <= 0 || totalFrames <= 1) {
        return UVRect{0.0f, 0.0f, 1.0f, 1.0f};
    }
    if (frameIndex < 0) {
        frameIndex = 0;
    }
    if (frameIndex > totalFrames - 1) {
        frameIndex = totalFrames - 1;
    }
    const int col = frameIndex % framesPerRow;
    const int row = frameIndex / framesPerRow;
    const int totalRows = (totalFrames + framesPerRow - 1) / framesPerRow;
    const float w = 1.0f / static_cast<float>(framesPerRow);
    const float h = 1.0f / static_cast<float>(totalRows);
    UVRect rect;
    rect.maxV = 1.0f - static_cast<float>(row) * h;
    rect.minV = rect.maxV - h;
    rect.minU = static_cast<float>(col) * w;
    rect.maxU = rect.minU + w;
    return rect;
}

class Renderer {
public:
    // --- Step 13: create every GPU resource the game renders with ---
    // One call replaces main.cpp's entire pre-loop rendering section:
    // shader compile/link, uniform lookups, the triangle and text
    // VAO/VBO pairs, all five textures (checker legacy, player,
    // scenery, hostile, font atlas), and the sampler-uniform bind.
    // Returns false on ANY failure — with the exact stderr message the
    // old inline code printed — after deleting every GL object it had
    // already created (deleting GL name 0 is a safe no-op, so ONE
    // cleanup path serves every failure point). main.cpp then handles
    // the NON-rendering teardown (audio, window, GLFW).
    bool init() {
        // --- Step 77: shader program from files, not string literals ---
        // assets/shaders/default.vert/.frag hold the EXACT Step 4 GLSL
        // (moved byte-identical — proven by decode-compare, not by eye);
        // pe::loadShader probes, compiles, and links with the same checks
        // and messages the inline code had. Uniform lookups below are
        // unchanged: same names (transform/color/tex), same program role.
        // Failure contract unchanged: stderr message, destroyAll(), false.
        shaderProgram = pe::loadShader("default.vert", "default.frag");
        if (shaderProgram == 0) {
            destroyAll();
            return false;
        }

        // --- Step 5 / Step 8: uniform locations, checked like always ---
        // -1 means the name is missing (typo or optimized away); without
        // the check the per-frame uploads would fail SILENTLY.
        transformLocation = glGetUniformLocation(shaderProgram, "transform");
        if (transformLocation < 0) {
            std::cerr << "Uniform 'transform' not found in shader program" << std::endl;
            destroyAll();
            return false;
        }
        colorLocation = glGetUniformLocation(shaderProgram, "color");
        if (colorLocation < 0) {
            std::cerr << "Uniform 'color' not found in shader program" << std::endl;
            destroyAll();
            return false;
        }

        // --- Step 4: triangle geometry, VBO + VAO ---
        // Interleaved position (xyz) + UV (st), same array the world has
        // rendered since Step 10: bottom corners take the texture's
        // bottom UV corners, the apex takes (0.5, 1).
        float vertices[] = {
            // position              // UV
            -0.5f, -0.5f, 0.0f,     0.0f, 0.0f,   // bottom-left
             0.5f, -0.5f, 0.0f,     1.0f, 0.0f,   // bottom-right
             0.0f,  0.5f, 0.0f,     0.5f, 1.0f    // top
        };
        glGenVertexArrays(1, &worldVAO);
        glGenBuffers(1, &worldVBO);
        glBindVertexArray(worldVAO);
        glBindBuffer(GL_ARRAY_BUFFER, worldVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        // Attribute 0 = position: 3 floats, stride 5 floats, offset 0.
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        // Attribute 1 = UV: 2 floats, same stride, offset 3 floats in.
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        // --- Step 10: the checker texture (legacy asset since Phase 5) ---
        // Same 3-candidate CWD probe every asset uses: relative paths
        // resolve against wherever the exe was launched from (repo root,
        // build/, or build/Release/). Step 14: the load/upload pattern
        // itself moved to the resource boundary (pe::loadRgbTexture).
        const char* checkerCandidates[3] = {
            "assets/checker.png", "../assets/checker.png", "../../assets/checker.png"
        };
        checkerTexture = pe::loadRgbTexture(checkerCandidates);
        if (checkerTexture == 0) {
            std::cerr << "Failed to load assets/checker.png (tried: assets/, ../assets/, ../../assets/)" << std::endl;
            destroyAll();
            return false;
        }

        // --- Game Build Phase 5: the three per-type entity textures ---
        // pe::loadRgbTexture is the extracted third copy of the checker's
        // load/upload pattern (Phase 5's ruling), relocated to the
        // resource boundary by Step 14. Tint rule reminder:
        // every palette color keeps red-channel content, or it would
        // render BLACK under the collision tint.
        // Step 89: growable registry — 0..4 legacy identical, 5+ via registerTexture
        entityTextures.clear();
        entityTextures.reserve(8);
        entityTextures.push_back(loadRgbAsset("tex_player.png"));       // 0
        entityTextures.push_back(loadRgbAsset("tex_scenery.png"));      // 1
        entityTextures.push_back(loadRgbAsset("tex_hostile.png"));      // 2
        entityTextures.push_back(loadRgbAsset("tex_hostile_alt.png"));  // 3
        entityTextures.push_back(loadRgbAsset("paddle_spritesheet.png")); // 4
        if (entityTextures.size() < 5 || entityTextures[0] == 0 || entityTextures[1] == 0 || entityTextures[2] == 0 || entityTextures[3] == 0 || entityTextures[4] == 0) {
            std::cerr << "Failed to load Phase 5 entity textures (tried: assets/, ../assets/, ../../assets/)" << std::endl;
            destroyAll();
            return false;
        }
        // Step 89 proof: 6th texture reusing existing asset under new id 5
        {
            int id5 = registerTexture("tex_player.png");
            if (id5 != 5 || entityTextures.size() != 6 || entityTextures[5] == 0) {
                std::cerr << "Failed to register 6th texture (proof)\n";
                destroyAll();
                return false;
            }
        }

        // --- Game Build Phase 3: the digit font atlas ---
        // assets/font_digits.png, generated by make_font.ps1: one row of
        // eleven 16x16 cells (digits 0-9 then '.'), white 5x7 glyphs on
        // a TRANSPARENT background. Four FORCED CHANNELS — the alpha is
        // what lets glyphs blend over the scene instead of painting solid
        // backing rectangles. Step 14: the load/upload moved to the
        // resource boundary (pe::loadRgbaTexture).
        const char* fontCandidates[3] = {
            "assets/font_digits.png", "../assets/font_digits.png", "../../assets/font_digits.png"
        };
        fontTexture = pe::loadRgbaTexture(fontCandidates);
        if (fontTexture == 0) {
            std::cerr << "Failed to load assets/font_digits.png (tried: assets/, ../assets/, ../../assets/)" << std::endl;
            destroyAll();
            return false;
        }

        // --- Phase 3: quad geometry for text glyphs ---
        // The triangle's pattern repeated for a unit QUAD (two triangles),
        // SAME interleaved layout so the SAME shader consumes it. The
        // initial upload only establishes the buffer's SIZE with NULL
        // data; the real per-glyph vertices ride in every draw.
        // GL_DYNAMIC_DRAW: re-uploaded every text draw — tiny (six
        // vertices), honest about its use.
        glGenVertexArrays(1, &textVAO);
        glGenBuffers(1, &textVBO);
        glBindVertexArray(textVAO);
        glBindBuffer(GL_ARRAY_BUFFER, textVBO);
        glBufferData(GL_ARRAY_BUFFER, 6 * 5 * sizeof(float), NULL, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        // --- Step 42: debug AABB line-loop geometry (unit square, 4 verts) ---
        // Same interleaved 5-float layout so the SAME shader + attribute
        // pointers consume it. UVs are set to (0,0) — sampled, irrelevant.
        // Step 268 (the (c) fix): the four corners visit a +-0.5 unit
        // square (the SAME native convention as the 3D meshes), which
        // the draw method scales by halfExtents*2 to get the real box
        // size - the pre-268 +-1 quad drew the outline 2x the collision
        // box.
        float aabbVertices[] = {
            // position              // UV
            -0.5f, -0.5f, 0.0f,     0.0f, 0.0f,   // bottom-left
             0.5f, -0.5f, 0.0f,     0.0f, 0.0f,   // bottom-right
             0.5f,  0.5f, 0.0f,     0.0f, 0.0f,   // top-right
            -0.5f,  0.5f, 0.0f,     0.0f, 0.0f    // top-left
        };
        glGenVertexArrays(1, &aabbVAO);
        glGenBuffers(1, &aabbVBO);
        glBindVertexArray(aabbVAO);
        glBindBuffer(GL_ARRAY_BUFFER, aabbVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(aabbVertices), aabbVertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        // --- Step 10: bind the sampler uniform to TEXTURE UNIT 0 ---
        // A sampler2D uniform holds a unit INDEX, not image data; set
        // once (uniforms persist in the program) while the program is
        // current. Every per-frame texture switch is then just a rebind
        // of unit 0's contents.
        glUseProgram(shaderProgram);
        GLint texLocation = glGetUniformLocation(shaderProgram, "tex");
        if (texLocation < 0) {
            std::cerr << "Uniform 'tex' not found in shader program" << std::endl;
            destroyAll();
            return false;
        }
        glUniform1i(texLocation, 0);   // sampler reads from GL_TEXTURE0

        // --- Step 79: lit shader program (non-fatal) ---
        // Same load pattern as default; failure degrades to flat rendering
        // so existing games never break on a missing lit shader.
        litProgram = pe::loadShader("lit.vert", "lit.frag");
        if (litProgram == 0) {
            std::cerr << "Warning: lit shader not loaded (lit.vert/lit.frag) — lighting disabled" << std::endl;
        } else {
            litTransformLocation = glGetUniformLocation(litProgram, "transform");
            litColorLocation = glGetUniformLocation(litProgram, "color");
            if (litTransformLocation < 0 || litColorLocation < 0) {
                std::cerr << "Warning: lit shader missing 'transform' or 'color' — lighting disabled" << std::endl;
                glDeleteProgram(litProgram);
                litProgram = 0;
                litTransformLocation = -1;
                litColorLocation = -1;
            } else {
                glUseProgram(litProgram);
                GLint litTexLoc = glGetUniformLocation(litProgram, "tex");
                if (litTexLoc >= 0) {
                    glUniform1i(litTexLoc, 0);
                }
            }
        }

        return true;
    }

    // --- Step 13: release every GPU resource, reverse order of creation ---
    // Replaces the four duplicated cleanup chains that used to follow
    // every error path in main.cpp. GL delete calls on name 0 are safe
    // no-ops, so one method serves both the fatal-exit and the
    // normal-shutdown case. Called exactly once by main.cpp after the
    // loop (audio teardown stays there — it is not rendering).
    void shutdown() {
        destroyAll();
    }

    // --- Per-frame: clear the color buffer ---
    // The STATE-DEPENDENT choice of color stays in main.cpp (it is game
    // logic: menu purple, game-over dark red, the Step 3 black/blue
    // toggle); the renderer only performs the clear it is given.
    void clear(float r, float g, float b) {
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    // --- Per-frame: the world pass (PLAYING, PAUSED, GAME_OVER) ---
    // The Step 7 draw loop, relocated whole. projection AND view
    // arrive as DATA from main.cpp — since Step 15 the view comes
    // prebuilt from pe::Camera, and this method performs no camera
    // math at all; it only submits.
    // --- Draw/submit contract (consolidated; each rule lives in the
    // inline comment at its implementation site) ---
    //
    // SUBMISSION SPLIT (Step 13): main.cpp decides WHAT draws and WHEN
    // (state-dependent clear color, which pass, which entities); the
    // renderer only submits. drawWorld receives projection AND view as
    // data and constructs nothing camera-related.
    //
    // THE RULES (in draw order of concern, not call order):
    //   - F-04: entities.size() == colliding.size() — flags 1:1 with
    //     entities, asserted every drawWorld call. The flag LOOKUP is
    //     bounds-checked (collisionFlagAt): the assert is compiled out
    //     in a Release build, so a caller that breaks the contract must
    //     never turn into an out-of-bounds read of the flag vector.
    //   - Step 49 depth sort: a stable_sort of INDEX permutations by
    //     entity.depth; entities/colliding never reorder in place (the
    //     colliding[] lookup addresses by ORIGINAL index). Ties keep
    //     construction order.
    //   - Step 113 dead entities draw nothing (skipped before batching).
    //   - Step 84 OOB textureId: out-of-range slots fall back to the
    //     checker texture, with a warn-once log in debug builds only.
    //   - Step 78 batching: consecutive same-textureId entities share
    //     ONE VBO upload + ONE texture bind per group; per-entity
    //     uniform updates + offset draws within the group.
    //   - Step 86 tint: Entity.tint (white default) per entity; the
    //     colliding flag overrides to red (1,0,0). Text paths reset
    //     to white before drawing.
    //   - Step 112 blending: ON for the whole world pass, OFF again
    //     after — opaque sprites unaffected.
    //
    // VERIFICATION STATUS (honest split):
    //   - Headless (hostile_data_test, no GL): calculateFrameUV edge
    //     cases (Step 57), Particle.color -> Entity.tint carry (Step 86,
    //     via particlesToEntities), LightingState cap (Step 79),
    //     screen<->world conversions (Steps 125/126).
    //   - GL-only — HUMAN/SMOKE gate (window required; listed for the
    //     release checklist): batch visual correctness, depth-order
    //     visuals, OOB fallback visual, dead-entity skip, blend state,
    //     the F-04 assert, the warn-once log. Not headless-testable
    //     without a GL context; do not claim them from CI alone.
    void drawWorld(const Mat4& projection, const Mat4& view,
                   const std::vector<Entity>& entities,
                   const std::vector<char>& colliding) {
        drawWorldInternal(projection, view, entities, colliding,
                          shaderProgram, transformLocation, colorLocation, nullptr);
    }

    void drawWorld(const Mat4& projection, const Mat4& view,
                   const std::vector<Entity>& entities,
                   const std::vector<char>& colliding,
                   const LightingState& lights) {
        if (litProgram == 0) {
            drawWorldInternal(projection, view, entities, colliding,
                              shaderProgram, transformLocation, colorLocation, nullptr);
            return;
        }
        setLightUniforms(lights, projection * view);
        drawWorldInternal(projection, view, entities, colliding,
                          litProgram, litTransformLocation, litColorLocation, &lights);
    }

    // --- F-04: the collision flag of one entity, read safely ---
    // The CALLER contract is one flag per entity (flags 1:1 with the
    // entity list) - asserted at the top of drawWorldInternal, and kept
    // by the callers (main.cpp sizes the buffer with pe::flagsForCount /
    // pe::resizeFlagsToCount; the games size it right before the draw).
    // The LOOKUP is bounds-checked anyway: the assert is compiled out in
    // a Release build (NDEBUG), so a caller that breaks the contract must
    // not turn into an out-of-bounds READ of the flag vector. A flag that
    // is not there means "not colliding" - the same answer a zeroed flag
    // gives, and the honest one for an entity the collision scan has not
    // reached yet.
    static bool collisionFlagAt(const std::vector<char>& flags, std::size_t index) {
        return index < flags.size() && flags[index] != 0;
    }

private:
    void setLightUniforms(const LightingState& lights, const Mat4& /*projView*/) {
        glUseProgram(litProgram);
        glUniform3f(glGetUniformLocation(litProgram, "u_ambientColor"),
                    lights.ambient.color.x, lights.ambient.color.y, lights.ambient.color.z);
        glUniform1f(glGetUniformLocation(litProgram, "u_ambientIntensity"),
                    lights.ambient.intensity);
        glUniform1i(glGetUniformLocation(litProgram, "u_lightCount"),
                    lights.lightCount());
        for (int i = 0; i < LightingState::MAX_LIGHTS; ++i) {
            char name[32];
            Vec3 pos = (i < lights.lightCount()) ? lights.lights[i].position : Vec3(0,0,0);
            snprintf(name, sizeof(name), "u_lightPos[%d]", i);
            glUniform3f(glGetUniformLocation(litProgram, name), pos.x, pos.y, pos.z);
            Vec3 col = (i < lights.lightCount()) ? lights.lights[i].color : Vec3(0,0,0);
            snprintf(name, sizeof(name), "u_lightColor[%d]", i);
            glUniform3f(glGetUniformLocation(litProgram, name), col.x, col.y, col.z);
            float rad = (i < lights.lightCount()) ? lights.lights[i].radius : 1.0f;
            snprintf(name, sizeof(name), "u_lightRadius[%d]", i);
            glUniform1f(glGetUniformLocation(litProgram, name), rad);
            float intens = (i < lights.lightCount()) ? lights.lights[i].intensity : 0.0f;
            snprintf(name, sizeof(name), "u_lightIntensity[%d]", i);
            glUniform1f(glGetUniformLocation(litProgram, name), intens);
        }
    }

    void drawWorldInternal(const Mat4& projection, const Mat4& view,
                           const std::vector<Entity>& entities,
                           const std::vector<char>& colliding,
                           GLuint program, GLint transformLoc, GLint colorLoc,
                           const LightingState* /*lights*/) {
        assert(entities.size() == colliding.size()); // F-04: contract — flags 1:1 with entities
        glUseProgram(program);

        // --- Step 112: world-sprite alpha blending ---
        // The world never enabled blending (only the text paths did), so
        // sprites with transparent texels rendered opaque. Enable for the
        // whole world pass; opaque sprites are unaffected (alpha == 1).
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Bind the world VAO ONCE: every entity shares this vertex data —
        // only the transform differs per instance.
        glBindVertexArray(worldVAO);

        // --- Step 10: select the texture unit for this frame ---
        // The sampler uniform points at unit 0 (set once in init), so
        // whichever texture is bound below is what every draw samples.
        glActiveTexture(GL_TEXTURE0);

        // --- Step 7: ONE draw loop for ALL entities ---
        // projection * view * model, acting RIGHT-TO-LEFT on the vertex.
        // The loop neither knows nor cares how many entities exist.
        //
        // Step 49: draw order is now explicit, not accidental. Previously
        // (Step 45's comment, relocated below) this relied entirely on
        // buildInitialEntities() constructing the vector in depth order.
        // A permutation of INDICES is sorted by entity.depth (stable, so
        // entities sharing a depth keep their existing relative order) —
        // neither entities nor colliding is reordered in place, because
        // the colliding[] lookup addresses by ORIGINAL index, not by
        // sorted position. Texture selection needs no index at all:
        // entity.textureId addresses the slot array directly.
        // On the CURRENT entity set this permutation is
        // a no-op (construction order already matches depth order), so
        // today's visual draw order is unchanged. It becomes load-bearing
        // only if a future step reorders the underlying vector (dynamic
        // spawn, removal).
        std::vector<size_t> drawOrder(entities.size());
        for (size_t i = 0; i < entities.size(); ++i) {
            drawOrder[i] = i;
        }
        std::stable_sort(drawOrder.begin(), drawOrder.end(),
            [&entities](size_t a, size_t b) {
                return entities[a].depth < entities[b].depth;
            });

        // --- Step 78: texture-group batching ---
        // Group consecutive entities in depth order by textureId.
        // For each group: one VBO upload, one texture bind, then per-entity
        // uniform updates + offset draw calls. This reduces VBO uploads
        // and texture binds from O(n) to O(texture groups) while keeping
        // per-entity MVP and collision tint (shader unchanged).
        struct BatchGroup {
            int textureId = -2;
            GLuint texture = 0;
            std::vector<size_t> indices;  // indices into drawOrder
        };
        std::vector<BatchGroup> groups;
        groups.reserve(8);
        // PE-AUTO-003.16: this call is one world pass - the drawn-entity
        // count is per-pass, and the frame counter advances once here.
        ++frameCount;
        drawnEntityCount = 0;

        for (size_t k = 0; k < drawOrder.size(); ++k) {
            const Entity& entity = entities[drawOrder[k]];
            if (!entity.alive) continue;  // Step 113: dead entities draw nothing
            // Step 232 (THE SINGLE CLEAR RULE): meshId>0 entities draw
            // ONLY in the 3D path (drawEntity3D) - skipped entirely in
            // the 2D pass (no 2D/3D double-draw of the same entity).
            if (entity.meshId != 0) continue;
            const int slot = entity.textureId;
            if (groups.empty() || groups.back().textureId != slot) {
                // Invalid-slot rule: OOB AND released slots (a runtime
                // unload zeroes the GL name but keeps the registry
                // slot) both fall back to the checker — a stale
                // textureId can never bind GL name 0 and draw
                // undefined texture content.
                const bool oob = (slot < 0 || slot >= static_cast<int>(entityTextures.size()));
                const bool released = (!oob && entityTextures[slot] == 0);
#ifndef NDEBUG
                if (oob || released) {
                    static std::set<int> warned;
                    if (warned.find(slot) == warned.end()) {
                        std::cerr << "[PureEngine] Warning: textureId "
                                  << slot
                                  << (released ? " released (slot kept, GL name 0)"
                                               : " out of range [0,"
                                                 + std::to_string(static_cast<int>(entityTextures.size()) - 1) + "]")
                                  << ", using checker fallback\n";
                        warned.insert(slot);
                    }
                }
#endif
                const GLuint tex = (!oob && !released) ? entityTextures[slot] : checkerTexture;
                groups.push_back({slot, tex, {}});
            }
            groups.back().indices.push_back(k);
            ++drawnEntityCount;   // PE-AUTO-003.16: this entity WILL draw
        }

        // Per-entity draw info (MVP + color + world pos for lighting) — built during batch construction.
        struct DrawInfo {
            Mat4 mvp;
            float color[3];
            Vec3 worldPos;
        };

        for (const auto& group : groups) {
            if (group.indices.empty()) continue;

            // Build combined vertex buffer for this texture group.
            const size_t vertexCount = group.indices.size() * 3;
            std::vector<float> batchVerts;
            batchVerts.reserve(vertexCount * 5);  // 5 floats per vertex (pos3 + uv2)

            std::vector<DrawInfo> drawInfos;
            drawInfos.reserve(group.indices.size());

            for (size_t idx : group.indices) {
                const size_t i = drawOrder[idx];
                const Entity& entity = entities[i];

                // --- Animation frame UVs (same as before) ---
                int frame = 0;
                if (entity.animationState.isPlaying) {
                    const AnimationFrame* clipFrame = entity.animationState.getCurrentFrame();
                    if (clipFrame) frame = clipFrame->frameIndex;
                }
                const UVRect frameUV = calculateFrameUV(frame, entity.cols,
                                                        entity.cols * entity.rows);
                const float midU = (frameUV.minU + frameUV.maxU) * 0.5f;
                const float frameVerts[] = {
                    -0.5f, -0.5f, 0.0f,     frameUV.minU, frameUV.minV,
                     0.5f, -0.5f, 0.0f,     frameUV.maxU, frameUV.minV,
                     0.0f,  0.5f, 0.0f,     midU, frameUV.maxV
                };
                for (int v = 0; v < 15; ++v) batchVerts.push_back(frameVerts[v]);

                // --- MVP (same logic as before) ---
                Mat4 model = entity.modelMatrix();
                if (entity.parentIndex != -1) {
                    model = Mat4::translation(worldPosition(entities, i))
                          * Mat4::rotationZ(entity.rotationAngle)
                          * Mat4::scale(entity.scale);
                }
                Mat4 mvp = projection * view * model;

                // --- Collision tint + per-entity tint (Step 86) ---
                // colliding overrides to red; otherwise use Entity.tint (white by
                // default, Particle.color for particles) — burst path unchanged.
                // The lookup is bounds-checked (F-04): a flag vector shorter
                // than the entity list can never be read past its end.
                float r = entity.tint.x, g = entity.tint.y, b = entity.tint.z;
                if (collisionFlagAt(colliding, i)) { r = 1.0f; g = 0.0f; b = 0.0f; }

                Vec3 wp = (entity.parentIndex != -1) ? worldPosition(entities, i) : entity.position;
                drawInfos.push_back({mvp, {r, g, b}, wp});
            }

            // One VBO upload for the entire texture group.
            glBindTexture(GL_TEXTURE_2D, group.texture);
            glBindBuffer(GL_ARRAY_BUFFER, worldVBO);
            glBufferData(GL_ARRAY_BUFFER,
                         batchVerts.size() * sizeof(float),
                         batchVerts.data(),
                         GL_DYNAMIC_DRAW);

            // One draw call per entity (offset into batched VBO), uniforms per entity.
            GLint entityWorldLoc = -1;
            if (program == litProgram) {
                entityWorldLoc = glGetUniformLocation(program, "u_entityWorldPos");
            }
            for (size_t e = 0; e < drawInfos.size(); ++e) {
                glUniformMatrix4fv(transformLoc, 1, GL_FALSE, &drawInfos[e].mvp.m[0][0]);
                glUniform3f(colorLoc,
                            drawInfos[e].color[0],
                            drawInfos[e].color[1],
                            drawInfos[e].color[2]);
                if (entityWorldLoc >= 0) {
                    glUniform2f(entityWorldLoc, drawInfos[e].worldPos.x, drawInfos[e].worldPos.y);
                }
                glDrawArrays(GL_TRIANGLES, static_cast<GLint>(e * 3), 3);
            }
        }

        // --- Step 112: restore opaque state for anything after the world ---
        glDisable(GL_BLEND);
    }

public:

    // --- Per-frame: one digit string in SCREEN SPACE (Phase 3/4 UI) ---
    // The Phase 4-extracted glyph path, relocated whole — with one
    // ownership improvement the boundary makes natural: the UI state
    // setup that main.cpp used to perform around the lambda (white
    // tint, blending ON, font atlas bound, text VAO bound, blending
    // OFF again after) now lives HERE with the only code that needs
    // it. Behavior is identical: the world never renders with blending,
    // and the digits are projection * model with NO VIEW, so they stay
    // fixed to the window while the camera pans. Step 21 gave this
    // path its UI boundary (src/ui.h formats the numbers and calls
    // here); Step 13 moved the glyph mechanics intact.
    void drawDigitString(const std::string& text, float originX, float originY,
                         const Mat4& projection) {
        // Screen-space layout constants: glyph quad 0.7 units square
        // (~47 px at 66.7 px/unit — comfortably readable); advance 0.52
        // leaves a small gap between cells. Same values as Phases 3/4.
        const float glyphSize = 0.7f;
        const float glyphAdvance = 0.52f;

        glUseProgram(shaderProgram);
        // The last world draw may have left the tint uniform RED
        // (collision feedback) — text must start from white.
        glUniform3f(colorLocation, 1.0f, 1.0f, 1.0f);
        // Alpha blending: fragment alpha (the atlas is transparent
        // between glyph pixels) mixes the glyph over the finished
        // scene. Enabled for text ONLY, switched back off before return.
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        // The atlas on the sampler's unit — the sampler uniform still
        // points at unit 0, so rebinding the unit's contents is the
        // ENTIRE texture switch.
        glBindTexture(GL_TEXTURE_2D, fontTexture);
        glBindVertexArray(textVAO);

        for (size_t c = 0; c < text.size(); ++c) {
            // Character -> atlas cell: '0'..'9' -> 0..9, '.' -> 10;
            // anything else is skipped (digit-only font).
            int cell = -1;
            if (text[c] >= '0' && text[c] <= '9') {
                cell = text[c] - '0';
            } else if (text[c] == '.') {
                cell = 10;
            }
            if (cell < 0) {
                continue;   // digit-only font: anything else is skipped
            }
            // This cell's horizontal slice of the atlas. V FLIP:
            // stb_image decodes PNG rows TOP-down and GL texel row 0 is
            // v = 0, so v = 0 addresses the image's TOP edge — the
            // bottom corners of the quad take v = 1, or the glyphs
            // would render upside down.
            // Step 243 FIX: the divisor is the atlas's REAL cell count
            // (37) - the frozen Phase-3 cell/11 divisor predates the
            // Step-66 atlas extension (11 -> 37 cells) and made every
            // digit sample ~3.4 atlas cells squished into one glyph
            // (the HUD digits rendered as mashed blobs since Step 66).
            // cell/37 = one exact 16px cell per digit - the intent the
            // frozen contract was preserving, restored.
            const float u0 = static_cast<float>(cell) / FONT_TEXT_CELL_COUNT;
            const float u1 = static_cast<float>(cell + 1) / FONT_TEXT_CELL_COUNT;
            // Six vertices: unit quad as two triangles, UVs set for THIS
            // cell. Re-uploaded per glyph — six vertices, and clarity
            // beats a cleverer mechanism at this scale.
            float quadVertices[6][5] = {
                { -0.5f, -0.5f, 0.0f, u0, 1.0f },
                {  0.5f, -0.5f, 0.0f, u1, 1.0f },
                {  0.5f,  0.5f, 0.0f, u1, 0.0f },
                { -0.5f, -0.5f, 0.0f, u0, 1.0f },
                {  0.5f,  0.5f, 0.0f, u1, 0.0f },
                { -0.5f,  0.5f, 0.0f, u0, 0.0f }
            };
            glBindBuffer(GL_ARRAY_BUFFER, textVBO);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_DYNAMIC_DRAW);
            // projection * model — NO VIEW (the screen-space rule).
            // Model = translate to this character's slot, then scale
            // the unit quad to glyph size (right-to-left, Steps 5/6).
            const Mat4 uiMvp = projection
                * Mat4::translation(Vec3(originX + static_cast<float>(c) * glyphAdvance,
                                         originY, 0.0f))
                * Mat4::scale(Vec3(glyphSize, glyphSize, 1.0f));
            glUniformMatrix4fv(transformLocation, 1, GL_FALSE, &uiMvp.m[0][0]);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }

        // UI state back off — the next frame's world pass expects the
        // pipeline exactly as Steps 1-12 left it.
        glDisable(GL_BLEND);
    }

    // --- Step 66: full-text strings in SCREEN SPACE ---
    // --- Step 194: opt-in 3D debug mesh draw (SMOKE-ONLY; SMOKE_TEST 7.9) ---

    // --- Step 211: the 3D Entity render path (the meshId consumer) ---
    // meshId == 0 -> IMMEDIATE no-op (no matrix work on the hot path).
    // meshId > 0 -> model = translation * rotationY * scale (Step 214:
    // rotationAngle REINTERPRETED as YAW — the 2D path reads the same
    // number as a Z-rotation (spin in the XY plane); the 3D path reads
    // it as a heading about +Y. SAME FIELD, AXIS PER MODE — documented
    // here as the explicit choice), drawn via the unit-cube path under
    // the caller's camera (perspective when the caller enables it).
    // NOT called from any game render pass (Pong/Platformer never) —
    // the opt-in diagnostic path only (main's debug3d block).
    // --- Step 237: the loaded-mesh slot (the first real 3D mesh load) ---
    // --- Step 244: the mesh REGISTRY (multiple loaded OBJs) ---
    // The texture-registry precedent (Step 89: growable slots; Step 94:
    // non-core unload) scaled to meshes: a meshId -> vertex-data map
    // for LOADED meshes. meshId 1 (the cube) and 2 (the pyramid) stay
    // the HARDCODED Step 230 paths - the registry serves ONLY meshIds
    // registered here (3+; a re-register REPLACES the slot's data, the
    // Step 89 growable-slot rule). One member + two calls:
    // registerMesh (loadMeshFromObj -> register) and
    // clearRegisteredMeshes (the optional non-core clear - the
    // registered slots only; the hardcoded 1/2 are untouchable).
    using MeshRegistry = std::unordered_map<int, std::vector<float>>;
    MeshRegistry meshRegistry_;

    // Step 362: scene-owned mesh id reservation
    int sceneMeshIdBase_ = 0;
    int sceneMeshIdCount_ = 0;

    // PE-AUTO-003.16: the RENDERING OBSERVABLE - the draw path measures
    // itself. frameCount advances once per world pass (both drawWorld
    // overloads funnel into drawWorldInternal, exactly once per frame);
    // drawnEntityCount is reset at the top of each pass and counts the
    // entities that PASSED the draw-skip rules (alive, meshId == 0) - the
    // same rules the pixel output follows. Read-only alongside the draw:
    // no GL calls, nothing in the draw path reads them back.
    unsigned long long frameCount = 0;
    unsigned long long drawnEntityCount = 0;

    void registerMesh(int meshId, std::vector<float> vertices) {
        // Step 362: refuse scene-owned ids before any insertion/allocation
        if (isSceneMeshId(meshId)) {
            std::cerr << "[renderer] registerMesh refused: meshId " << meshId
                      << " is scene-owned (range [" << sceneMeshIdBase_
                      << "," << sceneMeshIdBase_ + sceneMeshIdCount_ << "))\n";
            return;
        }
        meshRegistry_[meshId] = std::move(vertices);
    }
    std::size_t clearRegisteredMeshes() {
        const std::size_t n = meshRegistry_.size();
        meshRegistry_.clear();
        // Step 362: also reset the scene-owned range
        sceneMeshIdBase_ = 0;
        sceneMeshIdCount_ = 0;
        return n;
    }

    // Step 362: scene-owned mesh id API (additive, guard only)
    bool isSceneMeshId(int id) const {
        return sceneMeshIdCount_ > 0 && id >= sceneMeshIdBase_ && id < sceneMeshIdBase_ + sceneMeshIdCount_;
    }
    bool hasRegisteredMesh(int id) const {
        const auto it = meshRegistry_.find(id);
        return it != meshRegistry_.end() && !it->second.empty();
    }
    MeshRegistry snapshotMeshRegistry() const { return meshRegistry_; }
    void sceneMeshIdRange(int& outBase, int& outCount) const {
        outBase = sceneMeshIdBase_;
        outCount = sceneMeshIdCount_;
    }

    // Step 362: the ONLY way to change the scene-owned range and commit staged meshes
    void attachSceneMeshes(MeshRegistry&& candidate, int base, int count) noexcept {
        static_assert(noexcept(std::declval<MeshRegistry&>().swap(std::declval<MeshRegistry&>())),
                      "MeshRegistry swap must be noexcept for atomic commit");
        meshRegistry_.swap(candidate);
        sceneMeshIdBase_ = base;
        sceneMeshIdCount_ = count;
    }

    // Step 249: clearDepth forwarded (the Step 201 opt-in - default
    // false; the debug3d pass's FIRST 3D draw issues the one clear).
    void drawEntity3D(const Entity& e, const Mat4& view, const Mat4& projection,
                      bool clearDepth = false) {
        if (e.meshId == 0) {
            return;   // 2D-only entity: no 3D draw, no matrix work
        }
        // Step 261 (the (b) capability): ONE sizing source of truth -
        // the model scale = halfExtents * scale * 2, the EXACT expression
        // the 2D AABB debug draw uses (below, ~1084-1088: "halfExtents *
        // scale, doubled" - the collision box collision.h:116 builds).
        // The drawn footprint now matches the collision extents for every
        // meshId; with unit halfExtents (0.5,0.5,0.5) this is BIT-IDENTICAL
        // to the pre-261 e.scale (0.5*1*2 = 1), so every existing 3D
        // pixel/strip/depth assert holds unchanged.
        const Mat4 model = Mat4::translation(e.position.x, e.position.y, e.position.z) *
                           Mat4::rotationY(e.rotationAngle) *
                           Mat4::scale(e.halfExtents.x * e.scale.x * 2.0f,
                                       e.halfExtents.y * e.scale.y * 2.0f,
                                       e.halfExtents.z * e.scale.z * 2.0f);
        // Step 217: the entity tint drives the debug cube color
        // (drawEntityMesh3D's color param; the unit-cube path's blue
        // tint is the no-entity default). White default = the
        // texel.rgb * white pass-through. Step 230: meshId 1 = cube,
        // meshId 2 = pyramid, meshId > 2 FALLS BACK to the cube.
        // Step 244: the REGISTRY lookup — a registered meshId draws its
        // loaded vertex data; every unregistered meshId > 2 still falls
        // back to the cube (1/2 untouched by the registry).
        const std::vector<float>* registered = nullptr;
        {
            const auto it = meshRegistry_.find(e.meshId);
            if (it != meshRegistry_.end() && !it->second.empty()) {
                registered = &it->second;
            }
        }
        const std::vector<float>& mesh =
            (e.meshId == 2) ? pyramidVertices() :
            (registered != nullptr) ? *registered :
                unitCubeVertices();
        // Step 246: REGISTERED meshes sample entity.textureId when
        // valid - the SAME validation the 2D path uses (above, lines
        // ~524-540: OOB and released slots fall back to the checker).
        // A valid textureId's texture binds INSTEAD of the checker;
        // invalid or released falls back. meshId 1/2 (the hardcoded
        // primitives) and the unregistered cube fallback NEVER read
        // textureId - still the checker. Silent fallback (no warned
        // set here - the 2D path owns that diagnostic).
        GLuint meshTex = checkerTexture;
        if (registered != nullptr) {
            const int slot = e.textureId;
            const bool oob = (slot < 0 || slot >= static_cast<int>(entityTextures.size()));
            const bool released = (!oob && entityTextures[slot] == 0);
            if (!oob && !released) {
                meshTex = entityTextures[slot];
            }
        }
        drawEntityMesh3D(mesh, model, view, projection,
                         e.tint.x, e.tint.y, e.tint.z, meshTex, clearDepth);
    }

    // Step 217: the tinted 3D entity mesh draw (the unit-cube path's
    // color made explicit). Same GL state handling as drawDebugMesh3D
    // (checker bind + depth save/enable/restore + depth-only clear);
    // the color uniform comes from the caller instead of the fixed
    // debug blue. White = texel.rgb * white pass-through.
    void drawEntityMesh3D(const std::vector<float>& vertices, const Mat4& model,
                          const Mat4& view, const Mat4& projection,
                          float r, float g, float b, GLuint texture = 0,
                          bool clearDepth = false) {
        if (vertices.empty()) {
            return;
        }
        glActiveTexture(GL_TEXTURE0);
        // Step 246: the texture comes from the caller (drawEntity3D
        // resolves entity.textureId per the 2D path's validation);
        // 0 (the default) = the checker - every existing caller and
        // the meshId 1/2 paths unchanged.
        glBindTexture(GL_TEXTURE_2D, texture != 0 ? texture : checkerTexture);
        glUseProgram(shaderProgram);
        glUniform3f(colorLocation, r, g, b);
        const GLboolean depthWasOn = glIsEnabled(GL_DEPTH_TEST);
        glEnable(GL_DEPTH_TEST);
        // Step 249: the depth-only clear is the Step 201 OPT-IN param
        // (the SAME mechanism as drawDebugMesh3D) - NOT the per-entity
        // always-clear the path had since Step 237 (the `if (true)`
        // vestigial conditional): each per-entity draw wiped the depth,
        // so entities never occluded each other. The debug3d pass
        // issues ONE clearDepth=true (the frame's first 3D draw, the
        // debug cube) and the entity draws default to false - the
        // inter-entity occlusion is correct with several meshes on
        // screen. Color buffer never touched either way.
        if (clearDepth) {
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        GLuint vao = 0, vbo = 0;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        // Step 247: no whole-mesh upload - the per-face loop below
        // re-uploads each face's 15 floats (the digit-path pattern).
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        const Mat4 mvp = projection * view * model;
        glUniformMatrix4fv(transformLocation, 1, GL_FALSE, &mvp.m[0][0]);
        // Step 247: CPU per-face lighting - one FIXED directional light
        // + ambient modulating the existing diffuse texture/tint (the
        // u_color uniform). NO shader change (the world shader is the
        // 2D path's too); the lit program (lit.vert/lit.frag, Step 79)
        // is the 2D POINT-light model - a different model, not reused.
        // Per-face normal computed from the vertices (oriented outward
        // via the mesh's centroid - robust to any winding), the
        // per-face color = tint * (ambient + diffuse * max(0, n.L)),
        // one draw call per face (the digit path's per-glyph re-upload
        // pattern - clarity beats a cleverer mechanism at this scale;
        // the registered meshes' face counts are small, Step 150).
        const Vec3 lightDir = Vec3(0.32f, 0.74f, 0.42f).normalized();   // from above-right-front
        const float ambient = 0.35f;
        const std::size_t vertCount = vertices.size() / 5;
        Vec3 centroid(0.0f, 0.0f, 0.0f);
        for (std::size_t v = 0; v < vertCount; ++v) {
            centroid = centroid + Vec3(vertices[v * 5], vertices[v * 5 + 1], vertices[v * 5 + 2]);
        }
        centroid = centroid * (1.0f / static_cast<float>(vertCount));
        // Step 260: the WORLD-SPACE normal transform - the inverse-
        // transpose of the model's R*S (for orthonormal R and diagonal
        // S: (RS)^-T = R * S^-1): the normal is scaled by 1/s THEN
        // rotated by the model's rotation. Extracted from the model
        // matrix's upper-left 3x3 (column i = s_i * R's column i), so
        // the s here is the MODEL's scale - (b) (the sizing source of
        // truth) cannot break this when it adopts halfExtents*scale.
        // At rotation 0 and uniform scale this is BIT-IDENTICAL to the
        // pre-260 raw normal (R = I, s = 1 -> n' = n).
        // Step 261 (Decision 2 follow-up): the transformed normal is
        // NORMALIZED below (the v4 prompt's stated formula) - the
        // diffuse term is now SIZE-INVARIANT; the tetra's slanted-face
        // factors shift ~2-3% at rotation 0 (F+@0 0.851 -> 0.831), the
        // expectations recalibrated in checkMeshWorldLighting (the
        // computed formula in the test).
        const Vec3 mc0(model.m[0][0], model.m[0][1], model.m[0][2]);
        const Vec3 mc1(model.m[1][0], model.m[1][1], model.m[1][2]);
        const Vec3 mc2(model.m[2][0], model.m[2][1], model.m[2][2]);
        const float ms0 = mc0.length(), ms1 = mc1.length(), ms2 = mc2.length();
        const Vec3 mr0 = ms0 > 0.0f ? mc0 * (1.0f / ms0) : mc0;
        const Vec3 mr1 = ms1 > 0.0f ? mc1 * (1.0f / ms1) : mc1;
        const Vec3 mr2 = ms2 > 0.0f ? mc2 * (1.0f / ms2) : mc2;
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (std::size_t f = 0; f + 2 < vertCount; f += 3) {
            const Vec3 p0(vertices[f * 5], vertices[f * 5 + 1], vertices[f * 5 + 2]);
            const Vec3 p1(vertices[(f + 1) * 5], vertices[(f + 1) * 5 + 1], vertices[(f + 1) * 5 + 2]);
            const Vec3 p2(vertices[(f + 2) * 5], vertices[(f + 2) * 5 + 1], vertices[(f + 2) * 5 + 2]);
            Vec3 nrm = (p1 - p0).cross(p2 - p0);
            const Vec3 toFace = (p0 + p1 + p2) * (1.0f / 3.0f) - centroid;
            if (nrm.dot(toFace) < 0.0f) {
                nrm = nrm * (-1.0f);   // outward, robust to any winding
            }
            // The world-space normal: n' = normalize(R * (n / s)), the
            // general inverse-transpose form. Step 261 (Decision 2): the
            // normalize makes the diffuse SIZE-INVARIANT (without it the
            // raw n/s magnitude - and so the diffuse - changes with
            // entity size: the tetra's +X face at the model scales
            // (1,1,1) vs (3,2,2) computes 0.851 vs 0.567 for the SAME
            // orientation). vec3.h's normalized() maps the zero vector
            // to itself, so a fully-flattened entity stays NaN-free.
            const Vec3 ns(nrm.x * (ms0 > 0.0f ? 1.0f / ms0 : 0.0f),
                          nrm.y * (ms1 > 0.0f ? 1.0f / ms1 : 0.0f),
                          nrm.z * (ms2 > 0.0f ? 1.0f / ms2 : 0.0f));
            const Vec3 wn = (mr0 * ns.x + mr1 * ns.y + mr2 * ns.z).normalized();
            const float ndl = wn.dot(lightDir);
            const float diffuse = ndl > 0.0f ? ndl : 0.0f;
            const float factor = ambient + (1.0f - ambient) * diffuse;
            glUniform3f(colorLocation, r * factor, g * factor, b * factor);
            // This face's 15 floats re-uploaded per face (the digit
            // path's pattern); the attribute pointers above are set
            // once - the same 5-float layout every face.
            glBufferData(GL_ARRAY_BUFFER,
                         15 * sizeof(float),
                         vertices.data() + f * 5, GL_DYNAMIC_DRAW);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        if (depthWasOn == GL_FALSE) {
            glDisable(GL_DEPTH_TEST);
        }
        glBindVertexArray(0);
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    }

    // Step 195: depth state (opt-in). THE POLICY: save the caller's
    // depth-test enable state, enable depth for the occlusion, restore
    // EXACTLY after — the 2D pass assumes depth OFF (no game ever sees
    // a change), and a 3D caller's prior state survives. Depth-clear
    // policy: the debug path does NOT clear the depth buffer — a 3D
    // caller adds GL_DEPTH_BUFFER_BIT to its own clear (documented,
    // not done here). Depth mask untouched (default TRUE; irrelevant
    // without depth test on the 2D path). The save/restore invariant
    // is CI-proven under a real hidden-window GL context
    // (checkDepthState); on-screen occlusion is SMOKE-only
    // (SMOKE_TEST 7.10).
    //
    // Step 201: OPT-IN DEPTH-ONLY CLEAR. clearDepth=true clears ONLY
    // GL_DEPTH_BUFFER_BIT — GL_COLOR_BUFFER_BIT is NEVER touched, so
    // the 2D frame's color content survives underneath the 3D debug
    // draw (the invariant checkDebugFrameDepth proves: a depth clear
    // that leaked into color would silently erase every 2D game's
    // frame). Default false — existing callers unchanged; the 2D clear
    // path (color-only) is byte-identical when unused.
    void drawDebugMesh3D(const std::vector<float>& vertices, const Mat4& model,
                         const Mat4& view, const Mat4& projection,
                         bool clearDepth = false) {
        if (vertices.empty()) {
            return;
        }
        // Step 203 bugfix: bind the checker texture (deterministic —
        // before this the sampler read whatever GL_TEXTURE0 last held,
        // possibly nothing) and set an EXPLICIT tint. The default
        // shader is texel.rgb * color with GL uniform defaults of 0 —
        // an unset color uniform rendered the cube BLACK.
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, checkerTexture);
        glUseProgram(shaderProgram);
        glUniform3f(colorLocation, 0.25f, 0.55f, 1.0f);  // debug blue tint
        const GLboolean depthWasOn = glIsEnabled(GL_DEPTH_TEST);
        glEnable(GL_DEPTH_TEST);
        // Step 201: depth-ONLY clear (opt-in) - color never touched.
        if (clearDepth) {
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        GLuint vao = 0, vbo = 0;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                     vertices.data(), GL_STATIC_DRAW);
        // Same layout as the world/text VAOs: aPos (location 0, 3f) +
        // aTexCoord (location 1, 2f), 5-float stride.
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        const Mat4 mvp = projection * view * model;
        glUniformMatrix4fv(transformLocation, 1, GL_FALSE, &mvp.m[0][0]);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 5));
        // Step 195: restore the caller's prior depth state EXACTLY.
        if (depthWasOn == GL_FALSE) {
            glDisable(GL_DEPTH_TEST);
        }
        glBindVertexArray(0);
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    }

    // drawDigitString's twin for real text (A-Z plus the digit cells):
    // identical setup, identical glyph mechanics, identical screen-space
    // contract (projection * model, NO view), white only. The digit
    // function above is INTENTIONALLY not refactored to share code —
    // its body stays character-for-character identical so the proven
    // digit path cannot regress. Differences from the digit path: the
    // cell map comes from pe::fontCellFor (src/font.h, cells 0-36 over
    // FONT_TEXT_CELL_COUNT) and the origin shifts by
    // pe::alignOffsetX for centered text.
    void drawTextString(const std::string& text, float originX, float originY,
                        const Mat4& projection, TextAlign align = TextAlign::Left) {
        // Same layout constants as the digit path: glyph quad 0.7 units
        // square, 0.52 advance — new text matches the HUD's proven size.
        const float glyphSize = 0.7f;
        const float glyphAdvance = 0.52f;

        glUseProgram(shaderProgram);
        glUniform3f(colorLocation, 1.0f, 1.0f, 1.0f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D, fontTexture);
        glBindVertexArray(textVAO);

        const float startX =
            originX + alignOffsetX(align, textWidth(text, glyphAdvance));
        for (size_t c = 0; c < text.size(); ++c) {
            // Character -> atlas cell via the font boundary; -1 = no
            // glyph (skip the draw, keep the slot — the digit-path rule,
            // so spaces gap correctly).
            const int cell = fontCellFor(text[c]);
            if (cell < 0) {
                continue;
            }
            // Same slice math and V-flip convention as the digit path,
            // over the EXTENDED 37-cell row.
            const float u0 = static_cast<float>(cell) / FONT_TEXT_CELL_COUNT;
            const float u1 = static_cast<float>(cell + 1) / FONT_TEXT_CELL_COUNT;
            float quadVertices[6][5] = {
                { -0.5f, -0.5f, 0.0f, u0, 1.0f },
                {  0.5f, -0.5f, 0.0f, u1, 1.0f },
                {  0.5f,  0.5f, 0.0f, u1, 0.0f },
                { -0.5f, -0.5f, 0.0f, u0, 1.0f },
                {  0.5f,  0.5f, 0.0f, u1, 0.0f },
                { -0.5f,  0.5f, 0.0f, u0, 0.0f }
            };
            glBindBuffer(GL_ARRAY_BUFFER, textVBO);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_DYNAMIC_DRAW);
            const Mat4 uiMvp = projection
                * Mat4::translation(Vec3(startX + static_cast<float>(c) * glyphAdvance,
                                         originY, 0.0f))
                * Mat4::scale(Vec3(glyphSize, glyphSize, 1.0f));
            glUniformMatrix4fv(transformLocation, 1, GL_FALSE, &uiMvp.m[0][0]);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }

        glDisable(GL_BLEND);
    }

    // --- F-04/F-4: the debug AABB overlay's per-entity decision ---
    // PURE, so the rule is testable without GL (the same pattern as the
    // bounds-checked collision-flag lookup below). Returns true and the
    // box centre when the entity HAS an overlay box, false when it has
    // none.
    //
    // The rule is "the overlay shows what the 2D pass actually draws":
    //   - a DEAD entity (alive == false) has NO box. entity.h:191-197
    //     says a dead entity is skipped by rendering, collision, physics
    //     and chase loops, and the 2D sprite pass skips it (the
    //     `if (!entity.alive) continue;` in the grouping loop). Drawing
    //     its box showed a wireframe for an entity that is not rendered
    //     and no longer collides.
    //   - a PARENTED entity's box is drawn at its WORLD position - the
    //     sprite path draws the sprite at worldPosition (the same rule
    //     the lighting world position follows), so the local position
    //     put the overlay on top of the parent's box instead of on the
    //     sprite it is meant to explain.
    static bool aabbOverlayBox(const std::vector<Entity>& entities, std::size_t index,
                               Vec3& outCenter) {
        if (index >= entities.size()) return false;
        const Entity& entity = entities[index];
        if (!entity.alive) return false;
        outCenter = (entity.parentIndex != -1) ? worldPosition(entities, index)
                                               : entity.position;
        return true;
    }

    // --- Step 42: TEMPORARY debug AABB wireframe overlay ---
    // Draws each entity's ACTUAL collision AABB as a thin line loop —
    // the EXACT scaled, NON-rotated rectangle that aabbOverlap() tests
    // against in collision.h. Purpose: visually resolve the Step 37
    // open question (is collision perception wrong, or is the sprite
    // visually smaller than the rotation-safe hitbox?).
    // Design rules obeyed: no new shader, no new texture asset, no new
    // uniforms — reuse the existing pipeline with a solid-color tint
    // and the existing checker texture (sampled, irrelevant because
    // the tint saturates everything visible).
    //
    // PE-AUTO-003.8 (F-4): the per-entity decision lives in
    // aabbOverlayBox above - a dead entity is skipped and a parented
    // entity's box is drawn at its WORLD position, so the overlay agrees
    // with the sprite pass.
    void drawAABBs(const Mat4& projection, const Mat4& view,
                   const std::vector<Entity>& entities,
                   int playerRoleId) {
        glUseProgram(shaderProgram);
        glBindVertexArray(aabbVAO);
        // Checker texture on sampler unit 0 — any valid texture works;
        // the fragment shader samples it regardless, but the strong
        // uniform tint below dominates the visual output completely.
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, checkerTexture);

        for (size_t i = 0; i < entities.size(); ++i) {
            const Entity& entity = entities[i];
            Vec3 boxCenter;
            if (!aabbOverlayBox(entities, i, boxCenter)) continue;
            // Model transform for the AABB: translate to the entity's
            // world position, SCALE to (halfExtent*2, halfExtent*2, 1)
            // so the +-0.5 unit square (the Step 268 quad, the 3D meshes'
            // native convention) maps to the actual full-sized box, NO
            // rotation — AABBs are axis-aligned by definition. This is
            // the exact same box collision.h uses: halfExtents * scale,
            // doubled. Drawn as a thin GL_LINE_LOOP outline (not a
            // filled quad).
            const Mat4 aabbModel =
                Mat4::translation(boxCenter)
                * Mat4::scale(Vec3(entity.halfExtents.x * entity.scale.x * 2.0f,
                                   entity.halfExtents.y * entity.scale.y * 2.0f,
                                   1.0f));
            const Mat4 aabbMvp = projection * view * aabbModel;
            glUniformMatrix4fv(transformLocation, 1, GL_FALSE, &aabbMvp.m[0][0]);

    // Tint: player = bright orange (distinguish from
    // collision-red 1,0,0), everything else = yellow. Two hues
    // are enough: scenery and hostiles share yellow, since the
    // debug question is "does this rotating triangle fill its
    // square hitbox?", not "which type is which?" — textures
    // already show that.
    if (entity.roleId == playerRoleId) {
        glUniform3f(colorLocation, 1.0f, 0.5f, 0.0f);   // orange — player
    } else {
        glUniform3f(colorLocation, 1.0f, 1.0f, 0.0f);   // yellow — scenery / hostiles
    }

    glDrawArrays(GL_LINE_LOOP, 0, 4);
        }
    }

    // --- Step 133: console-proof accessors (thin, additive) ---
    // Thin public wrappers over the PRIVATE Step 89/94 unload APIs so a
    // console command can prove the registry end-to-end. SAFETY RULE
    // (enforced inside the private paths AND the draw path): core
    // texture slots 0..4 are protected by the id < 5 guard in
    // releaseTexture AND clearNonCoreTextures — a runtime unload can
    // never break the running frame. unloadNonCoreTextures returns how
    // many non-core slots were released (clearNonCoreTextures itself
    // stays void and byte-identical).
    //
    // TEXTURE LIFETIME CONTRACT (end-to-end, documented 2026-09-22;
    // load side in src/resources.h CONTRACT, registry side here):
    //   LOAD    — pe::loadRgbTexture/loadRgbaTexture hand back a GL name
    //             and forget it. pe::Renderer is the caller for init
    //             (checker, entityTextures 0..4, font atlas) and owns
    //             every name it receives; the game/console is the caller
    //             for registerNonCoreTexture.
    //   REGISTER— registerNonCoreTexture returns the new slot id (or -1
    //             on load failure — nothing is registered, no GL call on
    //             that path). The caller owns only the INDEX; the GL
    //             object belongs to the renderer's registry and is
    //             deleted by the renderer, never by the caller.
    //   DRAW    — entity.textureId addresses the slot array directly.
    //             OOB and released (zeroed) slots both fall back to the
    //             checker texture; a stale id can never bind GL name 0.
    //   RELEASE — releaseTexture serves slots >= 5 only (core 0..4 are
    //             refuse-only); it refuses OOB and already-released ids,
    //             deletes the GL name, and zeroes the slot (the registry
    //             keeps its size, so ids stay stable).
    //   CLEAR   — clearNonCoreTextures/unloadNonCoreTextures release
    //             every non-core slot at once; re-registering after an
    //             unload appends a fresh slot and works.
    //   TEARDOWN— destroyAll deletes every owned GL object and resets
    //             all names to 0; safe at ANY point of a partial init
    //             (with a live context — headless GLAD pointers are
    //             unloaded, so it is NOT callable without one).
    //   STALE IDS — entities holding a released id keep drawing (via
    //             the checker) with no crash and no texture-0 bind; the
    //             caller may assume no state corruption from an unload.
    int textureCount() const { return static_cast<int>(entityTextures.size()); }

    // --- Rendering-observable accessors (PE-AUTO-003.16, thin, additive)
    // ---: how many world passes this renderer has executed, and how many
    // entities the LAST pass actually drew (after the documented skip
    // rules: dead entities and meshId != 0 entities draw nothing). These
    // make "the game rendered" a MEASURED claim - launch is not render.
    // They read two plain integers; they make no GL calls and change no
    // state.
    unsigned long long framesDrawn() const { return frameCount; }
    unsigned long long entitiesDrawnLastFrame() const { return drawnEntityCount; }

    // --- Teardown-proof accessor (thin, additive) ---
    // The TEARDOWN contract above says destroyAll "deletes every owned GL
    // object and resets all names to 0". This accessor makes that
    // contract OBSERVABLE without GL-framebuffer work: it reports how
    // many owned GL names are still set. 0 means the renderer owns no GL
    // object any more - the state a caller must be able to observe after
    // shutdown() and after every init() failure path (they all run
    // destroyAll). It reads only the member names; it makes no GL call
    // and changes no state.
    int ownedGlNameCount() const {
        int count = 0;
        if (shaderProgram != 0) ++count;
        if (litProgram != 0) ++count;
        if (worldVAO != 0) ++count;
        if (worldVBO != 0) ++count;
        if (textVAO != 0) ++count;
        if (textVBO != 0) ++count;
        if (aabbVAO != 0) ++count;
        if (aabbVBO != 0) ++count;
        if (fontTexture != 0) ++count;
        if (checkerTexture != 0) ++count;
        for (GLuint id : entityTextures) {
            if (id != 0) ++count;
        }
        return count;
    }
    int registerNonCoreTexture(const std::string& baseFilename) {
        return registerTexture(baseFilename);
    }
    int unloadNonCoreTextures() {
        int released = 0;
        for (int i = 5; i < static_cast<int>(entityTextures.size()); ++i) {
            if (entityTextures[i] != 0) ++released;
        }
        clearNonCoreTextures();
        return released;
    }

private:
    GLuint loadRgbAsset(const char* baseFilename) {
        const std::string candidate0 = "assets/" + std::string(baseFilename);
        const std::string candidate1 = "../assets/" + std::string(baseFilename);
        const std::string candidate2 = "../../assets/" + std::string(baseFilename);
        const char* candidates[3] = {
            candidate0.c_str(), candidate1.c_str(), candidate2.c_str()
        };
        return pe::loadRgbTexture(candidates);
    }

    // Step 89: thin register helper — growable, returns new textureId (or -1 on failure)
    int registerTexture(const std::string& baseFilename) {
        GLuint tex = loadRgbAsset(baseFilename.c_str());
        if (tex == 0) return -1;
        entityTextures.push_back(tex);
        return static_cast<int>(entityTextures.size() - 1);
    }
    // Step 94: basic unload — release non-core ids (keep 0..4 alive)
    bool releaseTexture(int id) {
        if (id < 5 || id < 0 || id >= static_cast<int>(entityTextures.size())) return false;
        if (entityTextures[id] == 0) return false;
        glDeleteTextures(1, &entityTextures[id]);
        entityTextures[id] = 0;
        return true;
    }
    void clearNonCoreTextures() {
        for (int i = 5; i < static_cast<int>(entityTextures.size()); ++i) {
            if (entityTextures[i] != 0) { glDeleteTextures(1, &entityTextures[i]); entityTextures[i] = 0; }
        }
    }

    // Delete every owned GL object. All names default to 0 and GL
    // delete calls on 0 are no-ops, so this is safe at ANY point of a
    // partial init — the property that replaces main.cpp's four
    // hand-written cleanup chains with one.
    void destroyAll() {
        glDeleteVertexArrays(1, &textVAO);
        glDeleteBuffers(1, &textVBO);
        glDeleteVertexArrays(1, &aabbVAO);
        glDeleteBuffers(1, &aabbVBO);
        glDeleteVertexArrays(1, &worldVAO);
        glDeleteBuffers(1, &worldVBO);
        glDeleteProgram(shaderProgram);
        glDeleteProgram(litProgram);
        glDeleteTextures(1, &fontTexture);
        for (GLuint id : entityTextures) glDeleteTextures(1, &id);
        glDeleteTextures(1, &checkerTexture);
        textVAO = 0;
        textVBO = 0;
        // PE-AUTO-003.9 (F-7): the reset block must cover EVERY owned
        // name. The delete calls above free the AABB VAO/VBO, but their
        // names were left set - the renderer kept claiming to own two
        // objects it had already deleted. The documented contract
        // (:1256-1257) says destroyAll "resets all names to 0", and a
        // SECOND teardown would delete the stale name - which, after GL
        // recycled it, can be a LIVE unrelated object.
        aabbVAO = 0;
        aabbVBO = 0;
        worldVAO = 0;
        worldVBO = 0;
        shaderProgram = 0;
        litProgram = 0;
        litTransformLocation = -1;
        litColorLocation = -1;
        fontTexture = 0;
        entityTextures.clear();
        checkerTexture = 0;
    }

    // --- GPU resources owned by the renderer ---
    GLuint shaderProgram = 0;        // Step 4: the ONE program everything uses
    GLint transformLocation = -1;    // Step 5: per-draw MVP upload target
    GLint colorLocation = -1;        // Step 8/10: per-draw tint upload target
    GLuint litProgram = 0;           // Step 79: lit program
    GLint litTransformLocation = -1;
    GLint litColorLocation = -1;
    GLuint worldVAO = 0, worldVBO = 0;  // Step 4/10: the triangle geometry
    GLuint textVAO = 0, textVBO = 0;    // Phase 3: the glyph quad geometry
    GLuint aabbVAO = 0, aabbVBO = 0;    // Step 42: debug unit-square line loop
    GLuint checkerTexture = 0;       // Step 10: legacy, out-of-range fallback
    std::vector<GLuint> entityTextures; // Step 89: growable registry (0..4 legacy, 5+ dynamic)
    GLuint fontTexture = 0;          // Phase 3: the RGBA digit atlas

    // The atlas's geometry, known FROM THE GENERATOR (not queried):
    // 37 equal cells across the atlas width (digits 0-9, '.', A-Z).
    // Step 243: the STALE Phase-3 FONT_CELL_COUNT (11) is GONE - the
    // Step-66 atlas extension (11 -> 37 cells) left the digit path
    // dividing by 11 over a 37-cell atlas: every digit sampled ~3.4
    // atlas cells squished into one glyph (the HUD digits rendered as
    // mashed blobs since Step 66). One count, used by both paths.
    static const int FONT_TEXT_CELL_COUNT = 37;
};

} // namespace pe

#endif // PUREENGINE_RENDERER_H
