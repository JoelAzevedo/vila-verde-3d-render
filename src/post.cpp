#include "post.h"

#include "shaders_post.h"
#include "shaders_sky.h"

namespace vv {

void Post::start() {
    using namespace glsl;
    const std::string V = VIEW_LIB;
    if (plain) return pFinal.start(FULL_VS, FINAL_FS, "#define PLAIN\n");
    pCorners.start(FULL_VS, V + CORNERS_FS);
    pSoften.start(FULL_VS, SOFTEN_FS);
    pAir.start(FULL_VS, V + AIR_FS);
    pBlend.start(FULL_VS, BLEND_FS);
    pDown.start(FULL_VS, DOWN_FS);
    pUp.start(FULL_VS, UP_FS);
    pEye.start(FULL_VS, EYE_FS);
    pFinal.start(FULL_VS, FINAL_FS);
}

static float halton(int i, int b) {
    float f = 1, r = 0;
    for (; i > 0; i /= b) {
        f /= float(b);
        r += f * float(i % b);
    }
    return r;
}
vec2 Post::shift(int frame) const { return {halton(frame % 64 + 1, 2) - .5f, halton(frame % 64 + 1, 3) - .5f}; }

void Post::open(int w, int h) {
    if (plain) {
        scene.size(w, h, HDR, nullptr, 0, true);
        if (!vEmpty) glGenVertexArrays(1, &vEmpty);
        return scene.bind();
    }
    if (scene.size(w, h, HDR, &RGBA8, 0, true, &MOVED)) {
        blended = 0;
        corners.size((w + 1) / 2, (h + 1) / 2, HDR);
        soft.size((w + 1) / 2, (h + 1) / 2, HDR);
        lit.free();
        lit.size(w, h, HDR, nullptr, scene.depth);
        for (Target& t : past) t.size(w, h, HDR);
        int a = w, b = h;
        for (Target& t : glow) {
            a = (a + 1) / 2;
            b = (b + 1) / 2;
            t.size(a, b, HDR);
        }
        for (Target& t : eye) t.size(1, 1, HDR);
        if (!vEmpty) glGenVertexArrays(1, &vEmpty);
    }
    scene.bind();
}

void Post::pass(const Program& p, const Target& t) const {
    p.use();
    t.bind();
    glDrawArrays(GL_TRIANGLES, 0, 3);
}
static void lens(const Program& p, const View& v, const Sunlight& s, float frame) {
    p.use();
    p.set("uInv", v.inverse);
    p.set("uVP", v.moved);
    const float r[9] = {v.turn.m[0], v.turn.m[1], v.turn.m[2], v.turn.m[4], v.turn.m[5],
                        v.turn.m[6], v.turn.m[8], v.turn.m[9], v.turn.m[10]};
    glUniformMatrix3fv(p.loc("uTurn"), 1, GL_FALSE, r);
    p.set("uEye", v.eye);
    p.set("uSun", s.dir);
    p.set("uSunCol", s.colour);
    p.set("uLens", vec4{v.tanX, v.tanY, v.near, v.far});
    p.set("uFrame", frame);
}

void Post::light(const View& v, const PostSettings& s, const Sunlight& sun, GLuint shadow, const mat4* shM, GLuint env,
                 float frame) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(vEmpty);
    lens(pCorners, v, sun, frame);
    bindTex(0, GL_TEXTURE_2D, scene.depth);
    bindTex(1, GL_TEXTURE_2D, scene.tex[1]);
    bindTex(3, GL_TEXTURE_2D_ARRAY, shadow);
    pCorners.set("uDepth", 0);
    pCorners.set("uAuxG", 1);
    pCorners.set("uShadow", 3);
    glUniformMatrix4fv(pCorners.loc("uShM"), 4, GL_FALSE, shM[0].m);
    pCorners.set("uAo", vec4{1.7f, float(s.aoSlices), float(s.aoSteps), float(s.beams)});
    pCorners.set("uTexel", 1.f / float(scene.h));
    pass(pCorners, corners);
    bindTex(0, GL_TEXTURE_2D, corners.tex[0]);
    pSoften.use();
    pSoften.set("uSrc", 0);
    pass(pSoften, soft);
    lens(pAir, v, sun, frame);
    bindTex(0, GL_TEXTURE_2D, scene.depth);
    bindTex(1, GL_TEXTURE_2D, scene.tex[1]);
    bindTex(2, GL_TEXTURE_2D, scene.tex[0]);
    bindTex(4, GL_TEXTURE_2D, soft.tex[0]);
    bindTex(5, GL_TEXTURE_2D, env);
    pAir.set("uDepth", 0);
    pAir.set("uAuxG", 1);
    pAir.set("uSrc", 2);
    pAir.set("uSoft", 4);
    pAir.set("uEnv", 5);
    pAir.set("uHaze", vec4{s.haze, s.hazeBase, s.hazeThick, s.hazeGlow});
    pAir.set("uTouch", float(s.touch));
    pAir.set("uHalf", vec2(float(soft.w), float(soft.h)));
    // the depth is read here and is attached to this picture as well: only later passes test against it
    glBindFramebuffer(GL_FRAMEBUFFER, lit.fb);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
    pass(pAir, lit);
    bindTex(0, GL_TEXTURE_2D, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, scene.depth, 0);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

void Post::finish(const View& v, const PostSettings& s, GLuint out, int w, int h, float dt, bool exact, float night,
                  float frame) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(vEmpty);
    const bool still = length(v.eye - beforeEye) < 1e-4f && dot(v.dir, beforeDir) > .9999999f;
    const mat4 back = before * mat4(inverse(v.plain));
    before = v.plain;
    beforeEye = v.eye;
    beforeDir = v.dir;
    if (!still && blended > 8) blended = 8;  // what was gathered while standing still fades out quickly
    const float n = float(blended);
    Target &from = past[turn], &to = past[1 - turn];
    pBlend.use();
    bindTex(0, GL_TEXTURE_2D, lit.tex[0]);
    bindTex(1, GL_TEXTURE_2D, from.tex[0]);
    bindTex(2, GL_TEXTURE_2D, scene.depth);
    pBlend.set("uNow", 0);
    pBlend.set("uWas", 1);
    pBlend.set("uDepth", 2);
    bindTex(3, GL_TEXTURE_2D, scene.tex[2]);
    pBlend.set("uMoves", 3);
    pBlend.set("uBack", back);
    const float weight = exact ? 1 / (n + 1) : std::max(1 / (n + 1), still ? .05f : .1f);
    pBlend.set("uMix", vec4{weight, still ? 1.7f : 1.05f, exact ? 1.f : 0.f, s.exposure * 1.5f});
    pass(pBlend, to);
    turn = 1 - turn;
    blended = std::min(blended + 1, 4096);
    const Target* seen = &to;
    if (s.shutter > 0 && !exact && blended > 1) {  // only films need this one, so it is made when a film begins
        std::string err;
        if (!pTrace.id) pTrace.start(glsl::FULL_VS, glsl::TRACE_FS), pTrace.finish(err);
        pTrace.use();
        bindTex(0, GL_TEXTURE_2D, to.tex[0]);
        bindTex(1, GL_TEXTURE_2D, scene.depth);
        bindTex(2, GL_TEXTURE_2D, scene.tex[2]);
        pTrace.set("uSrc", 0);
        pTrace.set("uDepth", 1);
        pTrace.set("uMoves", 2);
        pTrace.set("uBack", back);
        pTrace.set("uOpen", vec2(s.shutter, frame));
        pass(pTrace, from);  // what it holds is not needed any more
        seen = &from;
    }

    pDown.use();
    pDown.set("uSrc", 0);
    for (int k = 0; k < LEVELS; k++) {
        bindTex(0, GL_TEXTURE_2D, k ? glow[k - 1].tex[0] : seen->tex[0]);
        pDown.set("uFirst", k ? 0.f : s.exposure);
        pass(pDown, glow[k]);
    }
    pEye.use();
    bindTex(0, GL_TEXTURE_2D, glow[4].tex[0]);
    bindTex(1, GL_TEXTURE_2D, eye[eyeTurn].tex[0]);
    pEye.set("uSrc", 0);
    pEye.set("uWas", 1);
    pEye.set("uPace", blended < 3 || exact ? 1.f : 1 - std::exp(-dt * 1.4f));
    pass(pEye, eye[1 - eyeTurn]);
    eyeTurn = 1 - eyeTurn;
    pUp.use();
    pUp.set("uSrc", 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (int k = LEVELS - 1; k > 0; k--) {
        bindTex(0, GL_TEXTURE_2D, glow[k].tex[0]);
        pass(pUp, glow[k - 1]);
    }
    glDisable(GL_BLEND);

    pFinal.use();
    bindTex(0, GL_TEXTURE_2D, seen->tex[0]);
    bindTex(1, GL_TEXTURE_2D, glow[0].tex[0]);
    bindTex(2, GL_TEXTURE_2D, eye[eyeTurn].tex[0]);
    pFinal.set("uSrc", 0);
    pFinal.set("uGlow", 1);
    pFinal.set("uAdapt", 2);
    pFinal.set("uLook", vec4{s.exposure, s.glow, s.sharpness, s.adapt});
    pFinal.set("uFrame", frame);
    pFinal.set("uNight", night);
    glBindFramebuffer(GL_FRAMEBUFFER, out);
    glViewport(0, 0, w, h);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

void Post::show(const PostSettings& s, GLuint out, int w, int h, float night) const {
#ifdef __EMSCRIPTEN__
    const GLenum depth = GL_DEPTH_ATTACHMENT;
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &depth);  // nobody reads it, so it need not be kept
#endif
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(vEmpty);
    pFinal.use();
    bindTex(0, GL_TEXTURE_2D, scene.tex[0]);
    pFinal.set("uSrc", 0);
    pFinal.set("uLook", vec4{s.exposure, 0, 0, 0});
    pFinal.set("uFrame", 0.f);
    pFinal.set("uNight", night);
    glBindFramebuffer(GL_FRAMEBUFFER, out);
    glViewport(0, 0, w, h);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    bindTex(0, GL_TEXTURE_2D, 0);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

}  // namespace vv
