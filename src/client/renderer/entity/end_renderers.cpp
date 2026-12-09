// Ender Dragon (Java 1.8 ModelDragon, 256 x 256 texture, glowing eyes, the
// healing beam and the death rays) and End Crystal (ModelEnderCrystal).
#include "client/renderer/entity/end_renderers.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/render.h"
#include "platform/dcache.h"
#include "world/entity/boss/ender_dragon.h"
#include "gpu/texture.h"
#include <math.h>
#include <pspgu.h>
#include <pspgum.h>

static const float PIF = 3.14159265f;
static const float D2R = PIF / 180.0f;

static float wrapDeg(float a) {
    while (a >= 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

// One ModelRenderer step: move to the rotation point, then Z, Y, X.
static inline void joint(float px, float py, float pz, float rx, float ry, float rz) {
    ScePspFVector3 p = { px, py, pz }; sceGumTranslate(&p);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
}

static void beginModel(float x, float y, float z) {
    sceGumMatrixMode(GU_MODEL);
    sceGumPushMatrix();
    sceGumLoadIdentity();
    ScePspFVector3 t = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ }; sceGumTranslate(&t);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_BLEND);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuEnable(GU_ALPHA_TEST);
    sceGuAlphaFunc(GU_GREATER, 0, 0xff);
}

static void endModel() {
    sceGuColor(0xFFFFFFFFu);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGumPopMatrix();
    sceGuEnable(GU_CULL_FACE);
}

// --- Ender Dragon -------------------------------------------------------------

enum {
    D_LIP, D_UPPERHEAD, D_SCALE_L, D_NOSTRIL_L, D_SCALE_R, D_NOSTRIL_R, D_JAW,
    D_NECK, D_NECK_SCALE,
    D_BODY, D_BODY_SCALE0, D_BODY_SCALE1, D_BODY_SCALE2,
    D_WING_BONE, D_WING_SKIN, D_TIP_BONE, D_TIP_SKIN,
    D_FLEG, D_FLEGTIP, D_FFOOT, D_RLEG, D_RLEGTIP, D_RFOOT,
    D_COUNT
};
static MobVertex dBox[D_COUNT][36];
static bool dBuilt = false;
static Texture dTex, dEyes, beamTex;
static bool dHave = false, dEyesHave = false, beamHave = false;

static void box(int i, float x0, float y0, float z0, int w, int h, int d, int tx, int ty, bool mirror = false) {
    mobBuildBox(dBox[i], x0, y0, z0, x0 + w, y0 + h, z0 + d, tx, ty, w, h, d, mirror, 0.0f, 256.0f, 256.0f);
}

static void buildDragon() {
    box(D_LIP,       -6, -1, -24, 12, 5, 16, 176, 44);
    box(D_UPPERHEAD, -8, -8, -10, 16, 16, 16, 112, 30);
    box(D_SCALE_L,   -5, -12, -4, 2, 4, 6, 0, 0, true);
    box(D_NOSTRIL_L, -5, -3, -22, 2, 2, 4, 112, 0, true);
    box(D_SCALE_R,    3, -12, -4, 2, 4, 6, 0, 0);
    box(D_NOSTRIL_R,  3, -3, -22, 2, 2, 4, 112, 0);
    box(D_JAW,       -6, 0, -16, 12, 4, 16, 176, 65);
    box(D_NECK,      -5, -5, -5, 10, 10, 10, 192, 104);
    box(D_NECK_SCALE,-1, -9, -3, 2, 4, 6, 48, 0);
    box(D_BODY,      -12, 0, -16, 24, 24, 64, 0, 0);
    box(D_BODY_SCALE0, -1, -6, -10, 2, 6, 12, 220, 53);
    box(D_BODY_SCALE1, -1, -6, 10, 2, 6, 12, 220, 53);
    box(D_BODY_SCALE2, -1, -6, 30, 2, 6, 12, 220, 53);
    box(D_WING_BONE, -56, -4, -4, 56, 8, 8, 112, 88);
    box(D_WING_SKIN, -56, 0, 2, 56, 0, 56, -56, 88);
    box(D_TIP_BONE,  -56, -2, -2, 56, 4, 4, 112, 136);
    box(D_TIP_SKIN,  -56, 0, 2, 56, 0, 56, -56, 144);
    box(D_FLEG,      -4, -4, -4, 8, 24, 8, 112, 104);
    box(D_FLEGTIP,   -3, -1, -3, 6, 24, 6, 226, 138);
    box(D_FFOOT,     -4, 0, -12, 8, 4, 16, 144, 104);
    box(D_RLEG,      -8, -4, -8, 16, 32, 16, 0, 0);
    box(D_RLEGTIP,   -6, -2, 0, 12, 32, 12, 196, 0);
    box(D_RFOOT,     -9, 0, -20, 18, 6, 24, 112, 0);
    dcacheFlush(dBox, sizeof(dBox));
    dBuilt = true;
}

static inline void draw(int i, unsigned int col) { mobDrawPartLit(dBox[i], col); }

// The whole Java ModelDragon.render(); eyesOnly draws just the head again.
static void drawDragon(EnderDragon* d, float a, unsigned int col, bool eyesOnly) {
    const float f = d->oAnimTime + (d->animTime - d->oAnimTime) * a;
    const float jawX = (sinf(f * PIF * 2.0f) + 1.0f) * 0.2f;
    float f1 = sinf(f * PIF * 2.0f - 1.0f) + 1.0f;
    f1 = (f1 * f1 + f1 * 2.0f) * 0.05f;

    sceGumPushMatrix();
    ScePspFVector3 t0 = { 0.0f, (f1 - 2.0f) * 16.0f, -3.0f * 16.0f }; sceGumTranslate(&t0);
    sceGumRotateX(f1 * 2.0f * D2R);

    const float f5 = 1.5f;
    float l6[2], l5[2], l10[2], lt[2];
    d->latencyPos(6, a, l6);
    d->latencyPos(5, a, l5);
    d->latencyPos(10, a, l10);
    const float f6 = wrapDeg(l5[0] - l10[0]);
    const float f7 = wrapDeg(l5[0] + f6 / 2.0f);
    const float f8 = f * PIF * 2.0f;

    // neck: five segments trailing the head's recent turns
    float py = 20.0f, pz = -12.0f, px = 0.0f;
    for (int i = 0; i < 5; i++) {
        d->latencyPos(5 - i, a, lt);
        const float f9 = cosf(i * 0.45f + f8) * 0.15f;
        const float ry = wrapDeg(lt[0] - l6[0]) * D2R * f5;
        const float rx = f9 + (lt[1] - l6[1]) * D2R * f5 * 5.0f;
        const float rz = -wrapDeg(lt[0] - f7) * D2R * f5;
        if (!eyesOnly) {
            sceGumPushMatrix(); joint(px, py, pz, rx, ry, rz);
            draw(D_NECK, col); draw(D_NECK_SCALE, col);
            sceGumPopMatrix();
        }
        py += sinf(rx) * 10.0f;
        pz -= cosf(ry) * cosf(rx) * 10.0f;
        px -= sinf(ry) * cosf(rx) * 10.0f;
    }
    // head and jaw
    d->latencyPos(0, a, lt);
    sceGumPushMatrix();
    joint(px, py, pz, 0.0f, wrapDeg(lt[0] - l6[0]) * D2R, -wrapDeg(lt[0] - f7) * D2R);
    for (int i = D_LIP; i <= D_NOSTRIL_R; i++) draw(i, col);
    sceGumPushMatrix(); joint(0, 4, -8, jawX, 0, 0); draw(D_JAW, col); sceGumPopMatrix();
    sceGumPopMatrix();
    if (eyesOnly) { sceGumPopMatrix(); return; }

    // body, wings and legs (drawn twice, the second time mirrored)
    sceGumPushMatrix();
    ScePspFVector3 up = { 0, 16.0f, 0 }, down = { 0, -16.0f, 0 };
    sceGumTranslate(&up); sceGumRotateZ(-f6 * f5 * D2R); sceGumTranslate(&down);
    sceGumPushMatrix(); joint(0, 4, 8, 0, 0, 0);
    draw(D_BODY, col); draw(D_BODY_SCALE0, col); draw(D_BODY_SCALE1, col); draw(D_BODY_SCALE2, col);
    sceGumPopMatrix();
    const float f11 = f * PIF * 2.0f;
    const float wingX = 0.125f - cosf(f11) * 0.2f, wingY = 0.25f, wingZ = (sinf(f11) + 0.125f) * 0.8f;
    const float tipZ = -(sinf(f11 + 2.0f) + 0.5f) * 0.75f;
    for (int side = 0; side < 2; side++) {
        sceGumPushMatrix(); joint(-12, 5, 2, wingX, wingY, wingZ);
        draw(D_WING_BONE, col); draw(D_WING_SKIN, col);
        joint(-56, 0, 0, 0, 0, tipZ);
        draw(D_TIP_BONE, col); draw(D_TIP_SKIN, col);
        sceGumPopMatrix();

        sceGumPushMatrix(); joint(-12, 20, 2, 1.3f + f1 * 0.1f, 0, 0); draw(D_FLEG, col);
        joint(0, 20, -1, -0.5f - f1 * 0.1f, 0, 0); draw(D_FLEGTIP, col);
        joint(0, 23, 0, 0.75f + f1 * 0.1f, 0, 0); draw(D_FFOOT, col);
        sceGumPopMatrix();

        sceGumPushMatrix(); joint(-16, 16, 42, 1.0f + f1 * 0.1f, 0, 0); draw(D_RLEG, col);
        joint(0, 32, -4, 0.5f + f1 * 0.1f, 0, 0); draw(D_RLEGTIP, col);
        joint(0, 31, 4, 0.75f + f1 * 0.1f, 0, 0); draw(D_RFOOT, col);
        sceGumPopMatrix();

        ScePspFVector3 mir = { -1.0f, 1.0f, 1.0f }; sceGumScale(&mir);
    }
    sceGumPopMatrix();

    // tail: twelve segments of the neck piece
    float f10 = 0.0f;
    py = 10.0f; pz = 60.0f; px = 0.0f;
    float l11[2];
    d->latencyPos(11, a, l11);
    for (int k = 0; k < 12; k++) {
        d->latencyPos(12 + k, a, lt);
        f10 += sinf(k * 0.45f + f8) * 0.05f;
        const float ry = (wrapDeg(lt[0] - l11[0]) * f5 + 180.0f) * D2R;
        const float rx = f10 + (lt[1] - l11[1]) * D2R * f5 * 5.0f;
        const float rz = wrapDeg(lt[0] - f7) * D2R * f5;
        sceGumPushMatrix(); joint(px, py, pz, rx, ry, rz);
        draw(D_NECK, col); draw(D_NECK_SCALE, col);
        sceGumPopMatrix();
        py += sinf(rx) * 10.0f;
        pz -= cosf(ry) * cosf(rx) * 10.0f;
        px -= sinf(ry) * cosf(rx) * 10.0f;
    }
    sceGumPopMatrix();
}

// Java RenderDragon beam: a tube from the dragon to its crystal.
static void drawBeam(float x, float y, float z, float cx, float cy, float cz, float t) {
    const float dx = cx - x, dy = cy - y, dz = cz - z;
    const float len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.5f) return;
    const float ux = dx / len, uy = dy / len, uz = dz / len;
    // two axes across the beam
    float ax = -uz, ay = 0.0f, az = ux;
    float al = sqrtf(ax * ax + az * az);
    if (al < 1e-3f) { ax = 1; az = 0; al = 1; }
    ax /= al; az /= al;
    const float bx = uy * az - uz * ay, by = uz * ax - ux * az, bz = ux * ay - uy * ax;
    const int SEG = 8;
    SkinVertex* v = (SkinVertex*)sceGuGetMemory(sizeof(SkinVertex) * (SEG + 1) * 2);
    const float v0 = -t * 0.01f, v1 = v0 + len / 32.0f;
    for (int i = 0; i <= SEG; i++) {
        const float ang = (i % SEG) * PIF * 2.0f / SEG;
        const float s = sinf(ang) * 0.75f, c = cosf(ang) * 0.75f;
        const float ox = ax * c + bx * s, oy = ay * c + by * s, oz = az * c + bz * s;
        const float u = (float)i / SEG;
        SkinVertex& p = v[i * 2];      // dragon end: thin and dark
        p.u = u; p.v = v0; p.color = 0xFF000000u;
        p.x = x + ox * 0.2f - g_relBaseX; p.y = y + oy * 0.2f - g_relBaseY; p.z = z + oz * 0.2f - g_relBaseZ;
        SkinVertex& q = v[i * 2 + 1];  // crystal end
        q.u = u; q.v = v1; q.color = 0xFFFFFFFFu;
        q.x = cx + ox - g_relBaseX; q.y = cy + oy - g_relBaseY; q.z = cz + oz - g_relBaseZ;
    }
    sceKernelDcacheWritebackRange(v, sizeof(SkinVertex) * (SEG + 1) * 2);
    sceGumMatrixMode(GU_MODEL);
    sceGumPushMatrix();
    sceGumLoadIdentity();
    textureBind(&beamTex);
    sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                    (SEG + 1) * 2, 0, v);
    sceGumPopMatrix();
    sceGuEnable(GU_CULL_FACE);
}

// Java LayerEnderDragonDeath: light rays bursting from the body.
static void drawDeathRays(float x, float y, float z, float ticks) {
    const float f = ticks / 200.0f;
    const float f1 = f > 0.8f ? (f - 0.8f) / 0.2f : 0.0f;
    int n = (int)((f + f * f) / 2.0f * 60.0f);
    if (n <= 0) return;
    if (n > 60) n = 60;
    unsigned int seed = 432u;
    #define RNG() ((seed = seed * 1103515245u + 12345u), (float)((seed >> 8) & 0xFFFF) / 65536.0f)
    struct CV { unsigned int color; float x, y, z; };
    CV* v = (CV*)sceGuGetMemory(sizeof(CV) * n * 9);
    const unsigned int centre = ((unsigned int)((1.0f - f1) * 255.0f) << 24) | 0xFFFFFFu;
    const unsigned int edge = 0x00FF00FFu;
    int k = 0;
    for (int i = 0; i < n; i++) {
        ScePspFMatrix4 m;
        sceGumMatrixMode(GU_MODEL);
        sceGumPushMatrix();
        sceGumLoadIdentity();
        sceGumRotateX(RNG() * 2 * PIF); sceGumRotateY(RNG() * 2 * PIF); sceGumRotateZ(RNG() * 2 * PIF);
        sceGumRotateX(RNG() * 2 * PIF); sceGumRotateY(RNG() * 2 * PIF);
        sceGumRotateZ(RNG() * 2 * PIF + f * PIF * 0.5f);
        sceGumStoreMatrix(&m);
        sceGumPopMatrix();
        const float len = (RNG() * 20.0f + 5.0f + f1 * 10.0f) * 0.5f;
        const float w = (RNG() * 2.0f + 1.0f + f1 * 2.0f) * 0.5f;
        const float pts[4][3] = { { -0.866f * w, len, -0.5f * w }, { 0.866f * w, len, -0.5f * w },
                                  { 0.0f, len, w }, { -0.866f * w, len, -0.5f * w } };
        float o[4][3];
        for (int p = 0; p < 4; p++) {
            o[p][0] = m.x.x * pts[p][0] + m.y.x * pts[p][1] + m.z.x * pts[p][2];
            o[p][1] = m.x.y * pts[p][0] + m.y.y * pts[p][1] + m.z.y * pts[p][2];
            o[p][2] = m.x.z * pts[p][0] + m.y.z * pts[p][1] + m.z.z * pts[p][2];
        }
        for (int s = 0; s < 3; s++) {
            CV& c = v[k++]; c.color = centre; c.x = 0; c.y = 0; c.z = 0;
            CV& a1 = v[k++]; a1.color = edge; a1.x = o[s][0]; a1.y = o[s][1]; a1.z = o[s][2];
            CV& a2 = v[k++]; a2.color = edge; a2.x = o[s + 1][0]; a2.y = o[s + 1][1]; a2.z = o[s + 1][2];
        }
    }
    #undef RNG
    sceKernelDcacheWritebackRange(v, sizeof(CV) * k);
    sceGumMatrixMode(GU_MODEL);
    sceGumPushMatrix();
    sceGumLoadIdentity();
    ScePspFVector3 t = { x - g_relBaseX, y + 2.0f - g_relBaseY, z - g_relBaseZ }; sceGumTranslate(&t);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFFFFu);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDepthMask(GU_TRUE);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, k, 0, v);
    sceGuDepthMask(GU_FALSE);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuEnable(GU_ALPHA_TEST);
    sceGuEnable(GU_CULL_FACE);
    sceGumPopMatrix();
}

EnderDragonRenderer::EnderDragonRenderer() { shadowRadius = 0.0f; shadowStrength = 0.0f; }

void EnderDragonRenderer::render(Entity* e, float x, float y, float z, float , float a) {
    if (!dHave) { dHave = textureLoad16("data/images/mob/dragon.png", &dTex, GU_PSM_5551); if (!dHave) return; }
    if (!dEyesHave) dEyesHave = textureLoad16("data/images/mob/dragon_eyes.png", &dEyes, GU_PSM_5551);
    if (!beamHave) beamHave = textureLoad16("data/images/mob/endercrystal_beam.png", &beamTex, GU_PSM_5551);
    if (!dBuilt) buildDragon();
    EnderDragon* d = (EnderDragon*)e;

    float l7[2], l5[2], l10[2];
    d->latencyPos(7, a, l7);
    d->latencyPos(5, a, l5);
    d->latencyPos(10, a, l10);

    // red flash when hit
    unsigned int col = 0xFFFFFFFFu;
    if (d->hurtTime > 0) col = 0xFF8C8CFFu;

    beginModel(x, y, z);
    sceGumRotateY(-l7[0] * D2R);
    sceGumRotateX((l5[1] - l10[1]) * 10.0f * D2R);
    ScePspFVector3 fwd = { 0, 0, 1.0f }; sceGumTranslate(&fwd);
    ScePspFVector3 sc = { -1.0f / 16.0f, -1.0f / 16.0f, 1.0f / 16.0f }; sceGumScale(&sc);
    ScePspFVector3 gnd = { 0.0f, -24.125f, 0.0f }; sceGumTranslate(&gnd);

    textureBind(&dTex);
    drawDragon(d, a, col, false);
    if (dEyesHave && d->deathTicks == 0) {
        textureBind(&dEyes);
        sceGuEnable(GU_BLEND);
        sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xFFFFFFFFu, 0xFFFFFFFFu);
        drawDragon(d, a, 0xFFFFFFFFu, true);   // same faces again, depth test GEQUAL passes
        sceGuDisable(GU_BLEND);
    }
    endModel();

    if (d->healingCrystalId && beamHave && d->deathTicks == 0)
        drawBeam(x, y + 2.0f, z, d->beamX, d->beamY + 0.6f, d->beamZ, (float)d->tickCount + a);
    if (d->deathTicks > 0) drawDeathRays(x, y, z, (float)d->deathTicks + a);
}

// --- End Crystal --------------------------------------------------------------

static MobVertex cGlass[36], cCube[36], cBase[36];
static bool cBuilt = false;
static Texture cTex;
static bool cHave = false;

EnderCrystalRenderer::EnderCrystalRenderer() { shadowRadius = 0.5f; shadowStrength = 0.6f; }

static void rot60() {   // rotate 60 degrees about (1, 0, 1) / sqrt 2
    sceGumRotateY(-45.0f * D2R); sceGumRotateX(60.0f * D2R); sceGumRotateY(45.0f * D2R);
}

static void drawUnits(const MobVertex* b) {
    sceGumPushMatrix();
    ScePspFVector3 s = { 1.0f / 16.0f, 1.0f / 16.0f, 1.0f / 16.0f }; sceGumScale(&s);
    mobDrawPartLit(b, 0xFFFFFFFFu);
    sceGumPopMatrix();
}

void EnderCrystalRenderer::render(Entity* e, float x, float y, float z, float , float a) {
    if (!cHave) { cHave = textureLoad16("data/images/mob/endercrystal.png", &cTex, GU_PSM_5551); if (!cHave) return; }
    if (!cBuilt) {
        mobBuildBox(cGlass, -4, -4, -4, 4, 4, 4, 0, 0, 8, 8, 8, false, 0.0f, 64.0f, 32.0f);
        mobBuildBox(cCube,  -4, -4, -4, 4, 4, 4, 32, 0, 8, 8, 8, false, 0.0f, 64.0f, 32.0f);
        mobBuildBox(cBase,  -6, 0, -6, 6, 4, 6, 0, 16, 12, 4, 12, false, 0.0f, 64.0f, 32.0f);
        dcacheFlush(cGlass, sizeof(cGlass)); dcacheFlush(cCube, sizeof(cCube)); dcacheFlush(cBase, sizeof(cBase));
        cBuilt = true;
    }
    EnderCrystal* c = (EnderCrystal*)e;
    const float t = (float)c->innerRotation + a;
    float bob = sinf(t * 0.2f) / 2.0f + 0.5f;
    bob = (bob * bob + bob) * 0.2f;
    const float spin = t * 3.0f * D2R;

    beginModel(x, y, z);
    textureBind(&cTex);
    ScePspFVector3 two = { 2.0f, 2.0f, 2.0f }; sceGumScale(&two);
    ScePspFVector3 dn = { 0.0f, -0.5f, 0.0f }; sceGumTranslate(&dn);
    drawUnits(cBase);
    sceGumRotateY(spin);
    ScePspFVector3 lift = { 0.0f, 0.8f + bob, 0.0f }; sceGumTranslate(&lift);
    rot60();
    drawUnits(cGlass);
    ScePspFVector3 sh = { 0.875f, 0.875f, 0.875f };
    sceGumScale(&sh); rot60(); sceGumRotateY(spin);
    drawUnits(cGlass);
    sceGumScale(&sh); rot60(); sceGumRotateY(spin);
    drawUnits(cCube);
    endModel();
}
