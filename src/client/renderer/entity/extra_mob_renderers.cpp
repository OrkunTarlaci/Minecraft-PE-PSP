// Models for the newer mobs (world/entity/extra_mobs.h). Boxes follow the Java
// Edition models; child parts are flattened into their parent's space.
#include "client/renderer/entity/extra_mob_renderers.h"
#include "client/renderer/entity/mob_model.h"
#include "platform/dcache.h"
#include "world/entity/extra_mobs.h"
#include "world/entity/entity_types.h"
#include "world/item/item.h"
#include "gpu/texture.h"
#include <math.h>
#include <stdio.h>
#include <pspgu.h>

static const float DEG2RAD = 3.14159265f / 180.0f;
static const float PIF = 3.14159265f;

extern bool g_mobBlend;

namespace {

struct LazyTex {
    Texture t;
    bool have;
    bool get(const char* path, int psm = GU_PSM_5551) {
        if (!have) have = textureLoad16(path, &t, psm);
        return have;
    }
};

void bx(MobPart& p, float x, float y, float z, int w, int h, int d, int u, int v,
        float grow, bool mirror, float W, float H) {
    mobBuildBox(p.base, x, y, z, x + w, y + h, z + d, u, v, w, h, d, mirror, grow, W, H);
    p.px = p.py = p.pz = 0; p.xRot = p.yRot = p.zRot = 0; p.head = false;
}

inline void pose(MobPart& p, float px, float py, float pz, float xr = 0, float yr = 0, float zr = 0) {
    p.px = px; p.py = py; p.pz = pz; p.xRot = xr; p.yRot = yr; p.zRot = zr;
}

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

}

// --- slime -------------------------------------------------------------------

static MobPart slIn[4], slOut[1];
static bool slBuilt = false;
static LazyTex slTex;

SlimeRenderer::SlimeRenderer() { shadowRadius = 0.25f; shadowStrength = 1.0f; }

void SlimeRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!slTex.get("data/images/mob/slime.png", GU_PSM_4444)) return;
    if (!slBuilt) {
        bx(slIn[0], -3, 17, -3, 6, 6, 6, 0, 16, 0, false, 64, 32);
        bx(slIn[1], -3.25f, 18, -3.5f, 2, 2, 2, 32, 0, 0, false, 64, 32);
        bx(slIn[2], 1.25f, 18, -3.5f, 2, 2, 2, 32, 4, 0, false, 64, 32);
        bx(slIn[3], 0, 21, -3.5f, 1, 1, 1, 32, 8, 0, false, 64, 32);
        bx(slOut[0], -4, 16, -4, 8, 8, 8, 0, 0, 0, false, 64, 32);
        dcacheFlush(slIn, sizeof(slIn)); dcacheFlush(slOut, sizeof(slOut));
        slBuilt = true;
    }
    Slime* s = (Slime*)e;
    shadowRadius = 0.25f * s->size;
    MobAnim m = mobAnimSetup(s, rot, a);
    const float sq = lerp(s->oSquish, s->squish, a) / (s->size * 0.5f + 1.0f);
    const float f2 = 1.0f / (sq + 1.0f);
    const float sxz = f2 * s->size, sy = s->size / f2;
    mobRenderParts(s, slIn, 4, &slTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4, sxz, 0, -1, sy);
    g_mobBlend = true;
    mobRenderParts(s, slOut, 1, &slTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4, sxz, 0, -1, sy);
    g_mobBlend = false;
}

// --- magma cube --------------------------------------------------------------

static MobPart mcParts[9];
static bool mcBuilt = false;
static LazyTex mcTex;

MagmaCubeRenderer::MagmaCubeRenderer() { shadowRadius = 0.25f; shadowStrength = 1.0f; }

void MagmaCubeRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!mcTex.get("data/images/mob/magmacube.png")) return;
    if (!mcBuilt) {
        for (int i = 0; i < 8; i++)
            bx(mcParts[i], -4, 16 + i, -4, 8, 1, 8, i < 4 ? 0 : 32, (i % 4) * 9, 0, false, 64, 64);
        bx(mcParts[8], -2, 18, -2, 4, 4, 4, 24, 40, 0, false, 64, 64);
        dcacheFlush(mcParts, sizeof(mcParts));
        mcBuilt = true;
    }
    Slime* s = (Slime*)e;
    shadowRadius = 0.25f * s->size;
    MobAnim m = mobAnimSetup(s, rot, a);
    float sq = lerp(s->oSquish, s->squish, a);
    const float f1 = sq / (s->size * 0.5f + 1.0f), f2 = 1.0f / (f1 + 1.0f);
    if (sq < 0) sq = 0;
    for (int i = 0; i < 8; i++) mcParts[i].py = -(4 - i) * sq * 1.7f;
    g_mobFullBright = true;
    mobRenderParts(s, mcParts, 9, &mcTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4,
                   f2 * s->size, 0, -1, s->size / f2);
    g_mobFullBright = false;
}

// --- zombie villager ---------------------------------------------------------

enum { ZV_HEAD, ZV_HAT, ZV_NOSE, ZV_BODY, ZV_JACKET, ZV_ARMR, ZV_ARML, ZV_LEGR, ZV_LEGL, ZV_COUNT };
static MobPart zvParts[ZV_COUNT];
static bool zvBuilt = false;
static LazyTex zvTex;

ZombieVillagerRenderer::ZombieVillagerRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void ZombieVillagerRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!zvTex.get("data/images/mob/zombie_villager.png")) return;
    if (!zvBuilt) {
        const float W = 64, H = 64;
        bx(zvParts[ZV_HEAD], -4, -10, -4, 8, 10, 8, 0, 0, 0, false, W, H);
        bx(zvParts[ZV_HAT], -4, -10, -4, 8, 10, 8, 32, 0, 0.5f, false, W, H);
        bx(zvParts[ZV_NOSE], -1, -3, -6, 2, 4, 2, 24, 0, 0, false, W, H);
        bx(zvParts[ZV_BODY], -4, 0, -3, 8, 12, 6, 16, 20, 0, false, W, H);
        bx(zvParts[ZV_JACKET], -4, 0, -3, 8, 18, 6, 0, 38, 0.5f, false, W, H);
        bx(zvParts[ZV_ARMR], -3, -2, -2, 4, 12, 4, 44, 22, 0, false, W, H);
        bx(zvParts[ZV_ARML], -1, -2, -2, 4, 12, 4, 44, 22, 0, true, W, H);
        bx(zvParts[ZV_LEGR], -2, 0, -2, 4, 12, 4, 0, 22, 0, false, W, H);
        bx(zvParts[ZV_LEGL], -2, 0, -2, 4, 12, 4, 0, 22, 0, true, W, H);
        zvParts[ZV_HEAD].head = zvParts[ZV_HAT].head = zvParts[ZV_NOSE].head = true;
        dcacheFlush(zvParts, sizeof(zvParts));
        zvBuilt = true;
    }
    Mob* mob = (Mob*)e;
    MobAnim m = mobAnimSetup(mob, rot, a);
    const float t = m.pos * 0.6662f;
    for (int i = ZV_HEAD; i <= ZV_NOSE; i++) pose(zvParts[i], 0, 0, 0, -m.pitch * DEG2RAD, m.headYaw * DEG2RAD);
    pose(zvParts[ZV_BODY], 0, 0, 0);
    pose(zvParts[ZV_JACKET], 0, 0, 0);
    const float aa = mob->getAttackAnim(a);
    const float atk = sinf(aa * PIF);
    const float bob = sinf((mob->tickCount + a) * 0.067f) * 0.05f;
    pose(zvParts[ZV_ARMR], -5, 2, 0, -PIF / 2.0f - atk * 1.2f + bob, 0.1f - atk * 0.6f);
    pose(zvParts[ZV_ARML], 5, 2, 0, -PIF / 2.0f - atk * 1.2f - bob, -0.1f + atk * 0.6f);
    pose(zvParts[ZV_LEGR], -2, 12, 0, cosf(t) * 1.4f * m.speed);
    pose(zvParts[ZV_LEGL], 2, 12, 0, cosf(t + PIF) * 1.4f * m.speed);
    mobRenderParts(mob, zvParts, ZV_COUNT, &zvTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
}

// --- witch -------------------------------------------------------------------

enum { WI_HEAD, WI_NOSE, WI_BRIM, WI_HAT2, WI_HAT3, WI_HAT4, WI_BODY, WI_ROBE, WI_ARMR, WI_ARML, WI_ARMM,
       WI_LEG0, WI_LEG1, WI_COUNT };
static MobPart wiParts[WI_COUNT];
static bool wiBuilt = false;
static LazyTex wiTex;

WitchRenderer::WitchRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void WitchRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!wiTex.get("data/images/mob/witch.png")) return;
    if (!wiBuilt) {
        const float W = 64, H = 128;
        bx(wiParts[WI_HEAD], -4, -10, -4, 8, 10, 8, 0, 0, 0, false, W, H);
        bx(wiParts[WI_NOSE], -1, -3, -6, 2, 4, 2, 24, 0, 0, false, W, H);
        bx(wiParts[WI_BRIM], -5, -10.03f, -5, 10, 2, 10, 0, 64, 0, false, W, H);
        bx(wiParts[WI_HAT2], -3.25f, -14.03f, -3, 7, 4, 7, 0, 76, 0, false, W, H);
        bx(wiParts[WI_HAT3], -1.5f, -18.03f, -1, 4, 4, 4, 0, 87, 0, false, W, H);
        bx(wiParts[WI_HAT4], 0.25f, -20.03f, 1, 1, 2, 1, 0, 95, 0.25f, false, W, H);
        for (int i = WI_HEAD; i <= WI_HAT4; i++) wiParts[i].head = true;
        bx(wiParts[WI_BODY], -4, 0, -3, 8, 12, 6, 16, 20, 0, false, W, H);
        bx(wiParts[WI_ROBE], -4, 0, -3, 8, 18, 6, 0, 38, 0.5f, false, W, H);
        bx(wiParts[WI_ARMR], -8, -2, -2, 4, 8, 4, 44, 22, 0, false, W, H);
        bx(wiParts[WI_ARML], 4, -2, -2, 4, 8, 4, 44, 22, 0, true, W, H);
        bx(wiParts[WI_ARMM], -4, 2, -2, 8, 4, 4, 40, 38, 0, false, W, H);
        bx(wiParts[WI_LEG0], -2, 0, -2, 4, 12, 4, 0, 22, 0, false, W, H);
        bx(wiParts[WI_LEG1], -2, 0, -2, 4, 12, 4, 0, 22, 0, true, W, H);
        dcacheFlush(wiParts, sizeof(wiParts));
        wiBuilt = true;
    }
    Witch* w = (Witch*)e;
    MobAnim m = mobAnimSetup(w, rot, a);
    const float t = m.pos * 0.6662f;
    for (int i = WI_HEAD; i <= WI_HAT4; i++) pose(wiParts[i], 0, 0, 0, -m.pitch * DEG2RAD, m.headYaw * DEG2RAD);
    // the nose twitches now and then
    if (((w->tickCount / 40) % 5) == 0) wiParts[WI_NOSE].zRot = sinf((w->tickCount + a) * 0.8f) * 0.1f;
    pose(wiParts[WI_BODY], 0, 0, 0);
    pose(wiParts[WI_ROBE], 0, 0, 0);
    const float armX = w->drinking > 0 ? -1.4f : -0.75f;
    for (int i = WI_ARMR; i <= WI_ARMM; i++) pose(wiParts[i], 0, 3, -1, armX);
    pose(wiParts[WI_LEG0], -2, 12, 0, cosf(t) * 1.4f * m.speed * 0.5f);
    pose(wiParts[WI_LEG1], 2, 12, 0, -cosf(t) * 1.4f * m.speed * 0.5f);
    mobRenderParts(w, wiParts, WI_COUNT, &wiTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
}

// --- silverfish --------------------------------------------------------------

static MobPart sfParts[10];
static float sfZ[7];
static bool sfBuilt = false;
static LazyTex sfTex;

SilverfishRenderer::SilverfishRenderer() { shadowRadius = 0.3f; shadowStrength = 1.0f; }

void SilverfishRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static const int SZ[7][3] = { {3,2,2}, {4,3,2}, {6,4,3}, {3,3,3}, {2,2,3}, {2,1,2}, {1,1,2} };
    static const int TX[7][2] = { {0,0}, {0,4}, {0,9}, {0,16}, {0,22}, {11,0}, {13,4} };
    if (!sfTex.get("data/images/mob/silverfish.png")) return;
    if (!sfBuilt) {
        float f = -3.5f;
        for (int i = 0; i < 7; i++) {
            bx(sfParts[i], SZ[i][0] * -0.5f, 0, SZ[i][2] * -0.5f, SZ[i][0], SZ[i][1], SZ[i][2],
               TX[i][0], TX[i][1], 0, false, 64, 32);
            sfZ[i] = f;
            if (i < 6) f += (SZ[i][2] + SZ[i + 1][2]) * 0.5f;
        }
        bx(sfParts[7], -5, 0, SZ[2][2] * -0.5f, 10, 8, SZ[2][2], 20, 0, 0, false, 64, 32);
        bx(sfParts[8], -3, 0, SZ[4][2] * -0.5f, 6, 4, SZ[4][2], 20, 11, 0, false, 64, 32);
        bx(sfParts[9], -3, 0, SZ[4][2] * -0.5f, 6, 5, SZ[1][2], 20, 18, 0, false, 64, 32);
        dcacheFlush(sfParts, sizeof(sfParts));
        sfBuilt = true;
    }
    Mob* mob = (Mob*)e;
    MobAnim m = mobAnimSetup(mob, rot, a);
    const float age = mob->tickCount + a;
    float yr[7], xo[7];
    for (int i = 0; i < 7; i++) {
        const float k = age * 0.9f + i * 0.15f * PIF;
        const float d = fabsf((float)(i - 2));
        yr[i] = cosf(k) * PIF * 0.05f * (1 + d);
        xo[i] = sinf(k) * PIF * 0.2f * d;
        pose(sfParts[i], xo[i], 24.0f - SZ[i][1], sfZ[i], 0, yr[i]);
    }
    pose(sfParts[7], xo[2], 16, sfZ[2], 0, yr[2]);
    pose(sfParts[8], xo[4], 20, sfZ[4], 0, yr[4]);
    pose(sfParts[9], xo[1], 19, sfZ[1], 0, yr[1]);
    mobRenderParts(mob, sfParts, 10, &sfTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
}

// --- ocelot / cat ------------------------------------------------------------

enum { OC_HEAD, OC_NOSE, OC_EAR1, OC_EAR2, OC_BODY, OC_TAIL1, OC_TAIL2, OC_BACKL, OC_BACKR, OC_FRONTL,
       OC_FRONTR, OC_COUNT };
static MobPart ocParts[OC_COUNT];
static bool ocBuilt = false;
static LazyTex ocTex, catTex[11];
static const char* const kCatTex[11] = {
    "data/images/mob/cat_tabby.png", "data/images/mob/cat_black.png", "data/images/mob/cat_red.png",
    "data/images/mob/cat_siamese.png", "data/images/mob/cat_british_shorthair.png",
    "data/images/mob/cat_calico.png", "data/images/mob/cat_persian.png", "data/images/mob/cat_ragdoll.png",
    "data/images/mob/cat_white.png", "data/images/mob/cat_jellie.png", "data/images/mob/cat_all_black.png",
};

OcelotRenderer::OcelotRenderer() { shadowRadius = 0.4f; shadowStrength = 1.0f; }

void OcelotRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    Ocelot* o = (Ocelot*)e;
    const int ct = ((unsigned)o->catType) % 11;
    LazyTex& tx = o->cat ? catTex[ct] : ocTex;
    if (!tx.get(o->cat ? kCatTex[ct] : "data/images/mob/ocelot.png")) return;
    if (!ocBuilt) {
        bx(ocParts[OC_HEAD], -2.5f, -2, -3, 5, 4, 5, 0, 0, 0, false, 64, 32);
        bx(ocParts[OC_NOSE], -1.5f, 0, -4, 3, 2, 2, 0, 24, 0, false, 64, 32);
        bx(ocParts[OC_EAR1], -2, -3, 0, 1, 1, 2, 0, 10, 0, false, 64, 32);
        bx(ocParts[OC_EAR2], 1, -3, 0, 1, 1, 2, 6, 10, 0, false, 64, 32);
        for (int i = OC_HEAD; i <= OC_EAR2; i++) ocParts[i].head = true;
        bx(ocParts[OC_BODY], -2, 3, -8, 4, 16, 6, 20, 0, 0, false, 64, 32);
        bx(ocParts[OC_TAIL1], -0.5f, 0, 0, 1, 8, 1, 0, 15, 0, false, 64, 32);
        bx(ocParts[OC_TAIL2], -0.5f, 0, 0, 1, 8, 1, 4, 15, 0, false, 64, 32);
        bx(ocParts[OC_BACKL], -1, 0, 1, 2, 6, 2, 8, 13, 0, false, 64, 32);
        bx(ocParts[OC_BACKR], -1, 0, 1, 2, 6, 2, 8, 13, 0, false, 64, 32);
        bx(ocParts[OC_FRONTL], -1, 0, 0, 2, 10, 2, 40, 0, 0, false, 64, 32);
        bx(ocParts[OC_FRONTR], -1, 0, 0, 2, 10, 2, 40, 0, 0, false, 64, 32);
        dcacheFlush(ocParts, sizeof(ocParts));
        ocBuilt = true;
    }
    MobAnim m = mobAnimSetup(o, rot, a);
    const float t = m.pos * 0.6662f, s = m.speed;
    const float hx = -m.pitch * DEG2RAD, hy = m.headYaw * DEG2RAD;
    if (o->sitting) {
        for (int i = OC_HEAD; i <= OC_EAR2; i++) pose(ocParts[i], 0, 15 - 3.3f, -9 + 1, hx, hy);
        pose(ocParts[OC_BODY], 0, 12 - 4, -10 + 5, PIF / 4.0f);
        pose(ocParts[OC_TAIL1], 0, 15 + 8, 8 - 2, 1.7278761f);
        pose(ocParts[OC_TAIL2], 0, 20 + 2, 14 - 0.8f, 2.670354f);
        pose(ocParts[OC_FRONTL], 1.2f, 15.8f, -7, -0.15707964f);
        pose(ocParts[OC_FRONTR], -1.2f, 15.8f, -7, -0.15707964f);
        pose(ocParts[OC_BACKL], 1.1f, 21, 1, -PIF / 2.0f);
        pose(ocParts[OC_BACKR], -1.1f, 21, 1, -PIF / 2.0f);
    } else {
        for (int i = OC_HEAD; i <= OC_EAR2; i++) pose(ocParts[i], 0, 15, -9, hx, hy);
        pose(ocParts[OC_BODY], 0, 12, -10, PIF / 2.0f);
        pose(ocParts[OC_TAIL1], 0, 15, 8, 0.9f);
        pose(ocParts[OC_TAIL2], 0, 20, 14, 1.7278761f + PIF / 4.0f * cosf(t) * s);
        pose(ocParts[OC_BACKL], 1.1f, 18, 5, cosf(t) * s);
        pose(ocParts[OC_BACKR], -1.1f, 18, 5, cosf(t + PIF) * s);
        pose(ocParts[OC_FRONTL], 1.2f, 13.8f, -5, cosf(t + PIF) * s);
        pose(ocParts[OC_FRONTR], -1.2f, 13.8f, -5, cosf(t) * s);
    }
    mobRenderParts(o, ocParts, OC_COUNT, &tx.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 10, 4);
}

// --- snow golem --------------------------------------------------------------

enum { SG_HEAD, SG_BODY, SG_BOTTOM, SG_ARMR, SG_ARML, SG_COUNT };
static MobPart sgParts[SG_COUNT], sgPumpkin[1];
static bool sgBuilt = false;
static LazyTex sgTex, sgPumpkinTex;

SnowGolemRenderer::SnowGolemRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void SnowGolemRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!sgTex.get("data/images/mob/snow_golem.png")) return;
    if (!sgBuilt) {
        bx(sgParts[SG_HEAD], -4, -8, -4, 8, 8, 8, 0, 0, -0.5f, false, 64, 64);
        sgParts[SG_HEAD].head = true;
        bx(sgParts[SG_BODY], -5, -10, -5, 10, 10, 10, 0, 16, -0.5f, false, 64, 64);
        bx(sgParts[SG_BOTTOM], -6, -12, -6, 12, 12, 12, 0, 36, -0.5f, false, 64, 64);
        bx(sgParts[SG_ARMR], -1, 0, -1, 12, 2, 2, 32, 0, -0.5f, false, 64, 64);
        bx(sgParts[SG_ARML], -1, 0, -1, 12, 2, 2, 32, 0, -0.5f, false, 64, 64);
        // Java draws the pumpkin block at 0.625 scale, 5.5 px above the head
        // pivot: a 10 px cube carrying the full 16 px block faces
        mobBuildBox(sgPumpkin[0].base, -5, -10.5f, -5, 5, -0.5f, 5, 0, 0, 16, 16, 16, false, 0.0f, 64.0f, 32.0f);
        sgPumpkin[0].head = true;
        dcacheFlush(sgParts, sizeof(sgParts)); dcacheFlush(sgPumpkin, sizeof(sgPumpkin));
        sgBuilt = true;
    }
    Mob* mob = (Mob*)e;
    MobAnim m = mobAnimSetup(mob, rot, a);
    const float hy = m.headYaw * DEG2RAD;
    const float by = hy * 0.25f, sb = sinf(by), cb = cosf(by);
    pose(sgParts[SG_HEAD], 0, 4, 0, -m.pitch * DEG2RAD, hy);
    pose(sgParts[SG_BODY], 0, 13, 0, 0, by);
    pose(sgParts[SG_BOTTOM], 0, 24, 0);
    pose(sgParts[SG_ARMR], cb * 5.0f, 6, -sb * 5.0f, 0, by, 1.0f);
    pose(sgParts[SG_ARML], -cb * 5.0f, 6, sb * 5.0f, 0, PIF + by, -1.0f);
    mobRenderParts(mob, sgParts, SG_COUNT, &sgTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
    if (sgPumpkinTex.get("data/images/mob/snow_golem_pumpkin.png")) {
        pose(sgPumpkin[0], 0, 4, 0, -m.pitch * DEG2RAD, hy);
        mobRenderParts(mob, sgPumpkin, 1, &sgPumpkinTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
    }
}

// --- horse / donkey / mule ---------------------------------------------------

enum { HO_BODY, HO_TAIL, HO_NECK, HO_HEAD, HO_MANE, HO_MOUTH, HO_EARL, HO_EARR,
       HO_LEG_LH, HO_LEG_RH, HO_LEG_LF, HO_LEG_RF, HO_SADDLE, HO_COUNT };
static MobPart hoParts[HO_COUNT], doParts[HO_COUNT];
static bool hoBuilt = false;
static LazyTex hoTex[7][3], doTex, muTex;

static void buildHorse(MobPart* p, bool donkey) {
    const float W = 64, H = 64;
    bx(p[HO_BODY], -5, -8, -17, 10, 10, 22, 0, 32, 0.05f, false, W, H);
    bx(p[HO_TAIL], -1.5f, 0, 0, 3, 14, 4, 42, 36, 0, false, W, H);
    bx(p[HO_NECK], -2, -11, -2, 4, 12, 7, 0, 35, 0, false, W, H);
    bx(p[HO_HEAD], -3, -11, -2, 6, 5, 7, 0, 13, 0, false, W, H);
    bx(p[HO_MANE], -1, -11, 5.01f, 2, 16, 2, 56, 36, 0, false, W, H);
    bx(p[HO_MOUTH], -2, -11, -7, 4, 5, 5, 0, 25, 0, false, W, H);
    if (donkey) {
        bx(p[HO_EARL], 0.25f, -17, 4, 2, 7, 1, 0, 12, 0, false, W, H);
        bx(p[HO_EARR], -2.25f, -17, 4, 2, 7, 1, 0, 12, 0, true, W, H);
    } else {
        bx(p[HO_EARL], 0.55f, -13, 4, 2, 3, 1, 19, 16, -0.001f, false, W, H);
        bx(p[HO_EARR], -2.55f, -13, 4, 2, 3, 1, 19, 16, -0.001f, false, W, H);
    }
    bx(p[HO_LEG_LH], -3, -1.01f, -1, 4, 11, 4, 48, 21, 0, true, W, H);
    bx(p[HO_LEG_RH], -1, -1.01f, -1, 4, 11, 4, 48, 21, 0, false, W, H);
    bx(p[HO_LEG_LF], -3, -1.01f, -1.9f, 4, 11, 4, 48, 21, 0, true, W, H);
    bx(p[HO_LEG_RF], -1, -1.01f, -1.9f, 4, 11, 4, 48, 21, 0, false, W, H);
    bx(p[HO_SADDLE], -5, -8, -9, 10, 9, 9, 26, 0, 0.5f, false, W, H);
    for (int i = HO_NECK; i <= HO_EARR; i++) p[i].head = true;
}

HorseRenderer::HorseRenderer() { shadowRadius = 0.75f; shadowStrength = 1.0f; }

void HorseRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static const char* const COL[7] = { "white", "creamy", "chestnut", "brown", "black", "gray", "darkbrown" };
    static const char* const MARK[3] = { "", "_white", "_dots" };
    Horse* h = (Horse*)e;
    LazyTex* tx;
    if (h->kind == Horse::DONKEY) {
        tx = &doTex;
        if (!tx->get("data/images/mob/donkey.png")) return;
    } else if (h->kind == Horse::MULE) {
        tx = &muTex;
        if (!tx->get("data/images/mob/mule.png")) return;
    } else {
        const int v = (h->variant >= 0 && h->variant < 7) ? h->variant : 0;
        const int k = (h->markings >= 0 && h->markings < 3) ? h->markings : 0;
        tx = &hoTex[v][k];
        if (!tx->have) {
            char path[64];
            snprintf(path, sizeof(path), "data/images/mob/horse_%s%s.png", COL[v], MARK[k]);
            if (!tx->get(path)) return;
        }
    }
    if (!hoBuilt) {
        buildHorse(hoParts, false);
        buildHorse(doParts, true);
        dcacheFlush(hoParts, sizeof(hoParts)); dcacheFlush(doParts, sizeof(doParts));
        hoBuilt = true;
    }
    MobPart* p = h->kind == Horse::HORSE ? hoParts : doParts;
    // Foals: the long neck and head shrink with the body (the shared baby
    // transform keeps heads full size, which suits cows but not horses).
    const bool foal = h->isBaby();
    for (int i = HO_NECK; i <= HO_EARR; i++) p[i].head = !foal;
    MobAnim m = mobAnimSetup(h, rot, a);
    const float t = m.pos * 0.6662f, s = m.speed;
    float headX = 0.5235988f - m.pitch * DEG2RAD;
    if (h->mouthOpen > 0.0f) headX += h->mouthOpen * 1.6f;   // grazing
    if (h->rearing > 0) headX -= 0.6f;
    const float headY = m.headYaw * DEG2RAD * (h->rider ? 0.3f : 1.0f);
    for (int i = HO_NECK; i <= HO_EARR; i++) pose(p[i], 0, 4, -12, headX, headY);
    pose(p[HO_BODY], 0, 11, 5);
    pose(p[HO_SADDLE], 0, 11, 5);
    pose(p[HO_TAIL], 0, 6, 7, 0.5235988f + s * 0.3f, cosf(t) * 0.4f * s);
    const float lf = cosf(t) * 0.8f * s, lb = cosf(t + PIF) * 0.8f * s;
    pose(p[HO_LEG_LH], 4, 14, 7, lf);
    pose(p[HO_LEG_RH], -4, 14, 7, lb);
    pose(p[HO_LEG_LF], 4, 14, -12, lb);
    pose(p[HO_LEG_RF], -4, 14, -12, lf);
    const int n = h->saddled ? HO_COUNT : HO_COUNT - 1;
    const float sc = h->kind == Horse::HORSE ? 1.1f : (h->kind == Horse::DONKEY ? 0.87f : 0.92f);
    mobRenderParts(h, p, n, &tx->t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 4, 4, sc);
}

// --- squid -------------------------------------------------------------------

static MobPart sqParts[9];
static bool sqBuilt = false;
static LazyTex sqTex;

SquidRenderer::SquidRenderer() { shadowRadius = 0.5f; shadowStrength = 0.5f; }

void SquidRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!sqTex.get("data/images/mob/squid.png")) return;
    if (!sqBuilt) {
        bx(sqParts[0], -6, -8, -6, 12, 16, 12, 0, 0, 0, false, 64, 32);
        for (int i = 1; i < 9; i++) bx(sqParts[i], -1, 0, -1, 2, 18, 2, 48, 0, 0, false, 64, 32);
        dcacheFlush(sqParts, sizeof(sqParts));
        sqBuilt = true;
    }
    WaterMob* w = (WaterMob*)e;
    MobAnim m = mobAnimSetup(w, rot, a);
    const float pitch = lerp(w->oBodyPitch, w->bodyPitch, a) * DEG2RAD * 0.5f;
    const float tent = lerp(w->oTentacle, w->tentacle, a);
    const float spread = 0.2f + (sinf(tent) * 0.5f + 0.5f) * 0.6f;
    // the whole body leans by `pitch` around its middle (y -1 in model space)
    const float cp = cosf(pitch), sp = sinf(pitch);
    const float cy = -1.0f;
    {
        const float py = -1.0f - cy, pz = 0.0f;
        pose(sqParts[0], 0, cy + py * cp - pz * sp, py * sp + pz * cp, pitch);
    }
    for (int j = 0; j < 8; j++) {
        const float ang = j * PIF * 2.0f / 8.0f + PIF / 2.0f;
        const float tx = cosf(ang) * 5.0f, tz = sinf(ang) * 5.0f;
        const float py = 6.0f - cy;
        const float ry = cy + py * cp - tz * sp, rz = py * sp + tz * cp;
        pose(sqParts[1 + j], tx, ry, rz, spread + pitch, j * PIF * -2.0f / 8.0f + PIF / 2.0f);
    }
    mobRenderParts(w, sqParts, 9, &sqTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
}

// --- fish and dolphin --------------------------------------------------------

static MobPart codP[5], salP[6], pufS[6], pufM[11], pufL[15], dolP[8], trA[5], trB[6], trAo[5], trBo[6];
static bool fishBuilt = false;
static LazyTex codTex, salTex, pufTex, dolTex, trTex[2], trPat[12];

// One pufferfish piece (from Mojang's pufferfish geometry, turned into
// Java model space): box at x,y,z of w*h*d with texture at u,v, hung on the
// pivot px,py,pz and turned by rx/ry (degrees). fin: 1 left, 2 right (flaps).
struct PufPiece { float x, y, z, w, h, d; short u, v; bool mir; float px, py, pz, rx, ry; signed char fin; };
static const PufPiece kPufS[6] = {
    { -1.5f, 22, -1.5f, 3, 2, 3, 0, 27, false, 0, 0, 0, 0, 0, 0 },
    { -1.5f, 21, -1.5f, 1, 1, 1, 24, 6, false, 0, 0, 0, 0, 0, 0 },
    {  0.5f, 21, -1.5f, 1, 1, 1, 28, 6, false, 0, 0, 0, 0, 0, 0 },
    { -1.5f, 23,  1.5f, 3, 0, 3, -3, 0, false, 0, 0, 0, 0, 0, 0 },
    { -2.5f, 23, -1.5f, 1, 1, 2, 25, 0, true, -1.5f, 23, 0, 0, 0, 1 },
    {  1.5f, 23, -1.5f, 1, 1, 2, 25, 0, false, 1.5f, 23, 0, 0, 0, 2 },
};
static const PufPiece kPufM[11] = {
    { -2.5f, 18, -2.5f, 5, 5, 5, 12, 22, false, 0, 0, 0, 0, 0, 0 },
    { -4.5f, 19, -1.5f, 2, 1, 2, 24, 3, false, -2.5f, 19, 0, 0, 0, 1 },
    {  2.5f, 19, -1.5f, 2, 1, 2, 24, 0, false, 2.5f, 19, 0, 0, 0, 2 },
    { -2.5f, 17, -2.5f, 5, 1, 0, 19, 17, false, 0, 18, -2.5f, 45, 0, 0 },
    { -2.5f, 17,  2.5f, 5, 1, 0, 11, 17, false, 0, 18, 2.5f, -45, 0, 0 },
    { -2.5f, 23, -2.5f, 5, 1, 0, 18, 20, false, 0, 23, -2.5f, -45, 0, 0 },
    { -2.5f, 23,  2.5f, 5, 1, 0, 18, 20, false, 0, 23, 2.5f, 45, 0, 0 },
    { -3.5f, 18, -2.5f, 1, 5, 0, 1, 17, false, -2.5f, 0, -2.5f, 0, -45, 0 },
    { -3.5f, 18,  2.5f, 1, 5, 0, 1, 17, false, -2.5f, 0, 2.5f, 0, 45, 0 },
    {  2.5f, 18, -2.5f, 1, 5, 0, 5, 17, false, 2.5f, 0, -2.5f, 0, 45, 0 },
    {  2.5f, 18,  2.5f, 1, 5, 0, 9, 17, false, 2.5f, 0, 2.5f, 0, -45, 0 },
};
static const PufPiece kPufL[15] = {
    { -4, 16, -4, 8, 8, 8, 0, 0, false, 0, 0, 0, 0, 0, 0 },
    { -6, 17, -3, 2, 1, 2, 24, 3, false, -4, 17, 0, 0, 0, 1 },
    {  4, 17, -3, 2, 1, 2, 24, 0, false, 4, 17, 0, 0, 0, 2 },
    { -4, 15, -4, 8, 1, 1, 14, 16, false, 0, 0, 0, 0, 0, 0 },
    { -4, 15,  0, 8, 1, 1, 14, 16, false, 0, 0, 0, 0, 0, 0 },
    { -4, 15,  4, 8, 1, 1, 14, 16, false, 0, 0, 0, 0, 0, 0 },
    { -4, 24, -4, 8, 1, 1, 14, 19, false, 0, 0, 0, 0, 0, 0 },
    { -4, 24,  0, 8, 1, 1, 14, 19, false, 0, 0, 0, 0, 0, 0 },
    { -4, 24,  4, 8, 1, 1, 14, 19, false, 0, 0, 0, 0, 0, 0 },
    { -5, 16, -4, 1, 8, 1, 0, 16, false, 0, 0, 0, 0, 0, 0 },
    { -5, 16,  0, 1, 8, 1, 4, 16, true, 0, 0, 0, 0, 0, 0 },
    { -5, 16,  4, 1, 8, 1, 8, 16, true, 0, 0, 0, 0, 0, 0 },
    {  4, 16, -4, 1, 8, 1, 4, 16, false, 0, 0, 0, 0, 0, 0 },
    {  4, 16,  0, 1, 8, 1, 8, 16, false, 0, 0, 0, 0, 0, 0 },
    {  4, 16,  4, 1, 8, 1, 8, 16, false, 0, 0, 0, 0, 0, 0 },
};
static void buildPuf(MobPart* out, const PufPiece* k, int n) {
    for (int i = 0; i < n; i++)
        bx(out[i], k[i].x - k[i].px, k[i].y - k[i].py, k[i].z - k[i].pz, k[i].w, k[i].h, k[i].d,
           k[i].u, k[i].v, 0, k[i].mir, 32, 32);
}
static void posePuf(MobPart* out, const PufPiece* k, int n, float flap) {
    for (int i = 0; i < n; i++) {
        float zr = 0.0f;
        if (k[i].fin == 1) zr = -0.2f + flap;
        else if (k[i].fin == 2) zr = 0.2f - flap;
        pose(out[i], k[i].px, k[i].py, k[i].pz, k[i].rx * DEG2RAD, k[i].ry * DEG2RAD, zr);
    }
}

// Java TropicalFishModelA / B: body, tail, two side fins, top (and bottom) fin.
static void buildTropical(MobPart* a, MobPart* b, float g) {
    bx(a[0], -1, -1.5f, -3, 2, 3, 6, 0, 0, g, false, 32, 32);
    bx(a[1], 0, -1.5f, 0, 0, 3, 6, 22, -6, g, false, 32, 32);
    bx(a[2], -2, -1, 0, 2, 2, 0, 2, 16, g, false, 32, 32);
    bx(a[3], 0, -1, 0, 2, 2, 0, 2, 12, g, false, 32, 32);
    bx(a[4], 0, -3, 0, 0, 3, 6, 10, -5, g, false, 32, 32);
    bx(b[0], -1, -3, -3, 2, 6, 6, 0, 20, g, false, 32, 32);
    bx(b[1], 0, -3, 0, 0, 6, 5, 21, 16, g, false, 32, 32);
    bx(b[2], -2, 0, 0, 2, 2, 0, 2, 16, g, false, 32, 32);
    bx(b[3], 0, 0, 0, 2, 2, 0, 2, 12, g, false, 32, 32);
    bx(b[4], 0, -4, 0, 0, 4, 6, 20, 11, g, false, 32, 32);
    bx(b[5], 0, 0, 0, 0, 4, 6, 20, 21, g, false, 32, 32);
}
static void poseTropical(MobPart* a, MobPart* b, bool shapeB, float tail, float flop) {
    if (!shapeB) {
        pose(a[0], 0, 22, 0, 0, 0, flop);
        pose(a[1], 0, 22, 3, 0, tail, flop);
        pose(a[2], -1, 22.5f, 0, 0, PIF / 4.0f, flop);
        pose(a[3], 1, 22.5f, 0, 0, -PIF / 4.0f, flop);
        pose(a[4], 0, 20.5f, -3, 0, 0, flop);
    } else {
        pose(b[0], 0, 19, 0, 0, 0, flop);
        pose(b[1], 0, 19, 3, 0, tail, flop);
        pose(b[2], -1, 20, 0, 0, PIF / 4.0f, flop);
        pose(b[3], 1, 20, 0, 0, -PIF / 4.0f, flop);
        pose(b[4], 0, 16, -3, 0, 0, flop);
        pose(b[5], 0, 22, -3, 0, 0, flop);
    }
}
// Java DyeColor texture colours, as ABGR tints
static const unsigned int kDyeTint[16] = {
    0xFFFEFFF9u, 0xFF1D80F9u, 0xFFBD4EC7u, 0xFFDAB33Au, 0xFF3DD8FEu, 0xFF1FC780u, 0xFFAA8BF3u, 0xFF524F47u,
    0xFF979D9Du, 0xFF9C9C16u, 0xFFB83289u, 0xFFAA443Cu, 0xFF325483u, 0xFF167C5Eu, 0xFF262EB0u, 0xFF211D1Du,
};

static void buildFish() {
    const float W = 32, H = 32;
    bx(codP[0], -1, -2, 0, 2, 4, 7, 0, 0, 0, false, W, H);
    bx(codP[1], -1, -2, -3, 2, 4, 3, 11, 0, 0, false, W, H);
    bx(codP[2], -1, -2, -1, 2, 3, 1, 0, 0, 0, false, W, H);
    bx(codP[3], -2, 0, -1, 2, 0, 2, 22, 1, 0, false, W, H);
    bx(codP[4], 0, -2, 0, 0, 4, 4, 22, 3, 0, false, W, H);

    bx(salP[0], -1.5f, -2.5f, 0, 3, 5, 8, 0, 0, 0, false, W, H);
    bx(salP[1], -1.5f, -2.5f, 0, 3, 5, 8, 0, 13, 0, false, W, H);
    bx(salP[2], -1, -2, -3, 2, 4, 3, 22, 0, 0, false, W, H);
    bx(salP[3], 0, -2.5f, 0, 0, 5, 6, 20, 10, 0, false, W, H);
    bx(salP[4], 0, 0, 0, 0, 2, 3, 2, 1, 0, false, W, H);
    bx(salP[5], 0, 0, 0, 0, 2, 4, 0, 2, 0, false, W, H);

    buildPuf(pufS, kPufS, 6);
    buildPuf(pufM, kPufM, 11);
    buildPuf(pufL, kPufL, 15);
    buildTropical(trA, trB, 0.0f);
    buildTropical(trAo, trBo, 0.01f);
    dcacheFlush(trA, sizeof(trA)); dcacheFlush(trB, sizeof(trB));
    dcacheFlush(trAo, sizeof(trAo)); dcacheFlush(trBo, sizeof(trBo));

    const float DW = 64, DH = 64;
    bx(dolP[0], -4, -7, 0, 8, 7, 13, 22, 0, 0, false, DW, DH);
    bx(dolP[1], -0.5f, 0, 8, 1, 4, 5, 51, 0, 0, false, DW, DH);
    bx(dolP[2], -0.5f, -4, 0, 1, 4, 7, 48, 20, 0, true, DW, DH);
    bx(dolP[3], -0.5f, -4, 0, 1, 4, 7, 48, 20, 0, false, DW, DH);
    bx(dolP[4], -2, -2.5f, 0, 4, 5, 11, 0, 19, 0, false, DW, DH);
    bx(dolP[5], -5, -0.5f, 0, 10, 1, 6, 19, 20, 0, false, DW, DH);
    bx(dolP[6], -4, -3, -3, 8, 7, 6, 0, 0, 0, false, DW, DH);
    bx(dolP[7], -1, 2, -7, 2, 2, 4, 0, 13, 0, false, DW, DH);
    dcacheFlush(codP, sizeof(codP)); dcacheFlush(salP, sizeof(salP));
    dcacheFlush(pufS, sizeof(pufS)); dcacheFlush(pufM, sizeof(pufM)); dcacheFlush(pufL, sizeof(pufL));
    dcacheFlush(dolP, sizeof(dolP));
    fishBuilt = true;
}

FishRenderer::FishRenderer() { shadowRadius = 0.3f; shadowStrength = 0.5f; }

void FishRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    WaterMob* w = (WaterMob*)e;
    if (!fishBuilt) buildFish();
    MobAnim m = mobAnimSetup(w, rot, a);
    const float sw = sinf((w->tickCount + a) * (w->isInWater() ? 0.6f : 1.7f));
    const float flop = w->isInWater() ? 0.0f : PIF / 2.0f;   // lies on its side on land
    switch (w->typeId) {
        case EntityTypes::IdSalmon: {
            if (!salTex.get("data/images/mob/salmon.png")) return;
            pose(salP[0], 0, 20, 0, 0, 0, flop);
            pose(salP[1], 0, 20, 8, 0, sw * 0.3f, flop);
            pose(salP[2], 0, 20, 0, 0, 0, flop);
            pose(salP[3], sinf(sw * 0.3f) * 8.0f, 20, 16, 0, sw * 0.5f, flop);
            pose(salP[4], 0, 15.5f, 5, 0, 0, flop);
            pose(salP[5], 0, 15.5f, 7, 0, sw * 0.3f, flop);
            mobRenderParts(w, salP, 6, &salTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
            break;
        }
        case EntityTypes::IdPufferfish: {
            if (!pufTex.get("data/images/mob/pufferfish.png")) return;
            // no flop: Java's pufferfish keeps upright out of water and bobs
            const float flap = 0.4f * sinf((w->tickCount + a) * 0.2f);
            const float bob = cosf((w->tickCount + a) * 0.05f) * 0.08f;
            if (w->puff == 0) {
                posePuf(pufS, kPufS, 6, flap);
                mobRenderParts(w, pufS, 6, &pufTex.t, x, y + bob, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
            } else if (w->puff == 1) {
                posePuf(pufM, kPufM, 11, flap);
                mobRenderParts(w, pufM, 11, &pufTex.t, x, y + bob, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
            } else {
                posePuf(pufL, kPufL, 15, flap);
                mobRenderParts(w, pufL, 15, &pufTex.t, x, y + bob, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
            }
            break;
        }
        case EntityTypes::IdTropicalFish: {
            static const char* const kBase[2] = { "data/images/mob/tropical_a.png", "data/images/mob/tropical_b.png" };
            static const char* const kPat[12] = {
                "data/images/mob/tropical_a_pattern_1.png", "data/images/mob/tropical_a_pattern_2.png",
                "data/images/mob/tropical_a_pattern_3.png", "data/images/mob/tropical_a_pattern_4.png",
                "data/images/mob/tropical_a_pattern_5.png", "data/images/mob/tropical_a_pattern_6.png",
                "data/images/mob/tropical_b_pattern_1.png", "data/images/mob/tropical_b_pattern_2.png",
                "data/images/mob/tropical_b_pattern_3.png", "data/images/mob/tropical_b_pattern_4.png",
                "data/images/mob/tropical_b_pattern_5.png", "data/images/mob/tropical_b_pattern_6.png" };
            const int v = w->variant;
            const int shape = v & 1, pat = ((v >> 8) & 0xFF) % 6;
            const unsigned int bc = kDyeTint[(v >> 16) & 15], pc = kDyeTint[(v >> 24) & 15];
            if (!trTex[shape].get(kBase[shape])) return;
            const float tail = -(w->isInWater() ? 1.0f : 1.5f) * 0.45f * sinf((w->tickCount + a) * 0.6f);
            MobPart* body = shape ? trB : trA;
            MobPart* over = shape ? trBo : trAo;
            const int n = shape ? 6 : 5;
            poseTropical(trA, trB, shape != 0, tail, flop);
            poseTropical(trAo, trBo, shape != 0, tail, flop);
            mobRenderParts(w, body, n, &trTex[shape].t, x, y, z, m.bodyRot, a, bc, 8, 4);
            LazyTex& pt = trPat[shape * 6 + pat];
            if (pt.get(kPat[shape * 6 + pat]))
                mobRenderParts(w, over, n, &pt.t, x, y, z, m.bodyRot, a, pc, 8, 4);
            break;
        }
        case EntityTypes::IdDolphin: {
            if (!dolTex.get("data/images/mob/dolphin.png")) return;
            const float bp = lerp(w->oBodyPitch, w->bodyPitch, a) * DEG2RAD * 0.5f;
            pose(dolP[0], 0, 22, -5, bp);
            pose(dolP[1], 0, 22, -5, 1.0471976f + bp);
            pose(dolP[2], 2, 20, -1, 1.0471976f + bp, 0, 2.0943952f);
            pose(dolP[3], -2, 20, -1, 1.0471976f + bp, 0, -2.0943952f);
            pose(dolP[4], 0, 19.5f, 6, -0.10471976f + sw * 0.2f + bp);
            pose(dolP[5], 0, 19.5f - sinf(sw * 0.2f) * 9.0f, 15, sw * 0.3f + bp);
            pose(dolP[6], 0, 18, -8, bp);
            pose(dolP[7], 0, 18, -8, bp);
            mobRenderParts(w, dolP, 8, &dolTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
            break;
        }
        default: {
            if (!codTex.get("data/images/mob/cod.png")) return;
            pose(codP[0], 0, 22, 0, 0, 0, flop);
            pose(codP[1], 0, 22, 0, 0, 0, flop);
            pose(codP[2], 0, 22, -3, 0, 0, flop);
            pose(codP[3], -1, 23, 0, 0, 0, -PIF / 4.0f + flop);
            pose(codP[4], 0, 22, 7, 0, sw * 0.45f, flop);
            mobRenderParts(w, codP, 5, &codTex.t, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8, 4);
            break;
        }
    }
}
