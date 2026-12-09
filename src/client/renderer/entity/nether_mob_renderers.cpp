// Blaze (64 x 32) and Enderman (64 x 32 + glowing eyes), Java model layouts.
#include "client/renderer/entity/nether_mob_renderers.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/mob.h"
#include "world/entity/monster/blaze.h"
#include "world/entity/monster/enderman.h"
#include "gpu/texture.h"
#include <math.h>
#include <pspgu.h>

static const float DEG2RAD = 3.14159265f / 180.0f;
static const float PIF = 3.14159265f;

// --- Blaze --------------------------------------------------------------------

enum { B_HEAD, B_ROD0, B_COUNT = B_ROD0 + 12 };
static MobPart bParts[B_COUNT];
static bool bBuilt = false;
static Texture bTex;
static bool bHave = false;

BlazeRenderer::BlazeRenderer() { shadowRadius = 0.5f; shadowStrength = 0.6f; }

void BlazeRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!bHave) { bHave = textureLoad16("data/images/mob/blaze.png", &bTex, GU_PSM_5551); if (!bHave) return; }
    if (!bBuilt) {
        mobBuildBox(bParts[B_HEAD].base, -4,-4,-4, 4,4,4, 0,0, 8,8,8, false, 0);
        bParts[B_HEAD].head = true;
        for (int i = 0; i < 12; i++) mobBuildBox(bParts[B_ROD0 + i].base, 0,0,0, 2,8,2, 0,16, 2,8,2, false, 0);
        dcacheFlush(bParts, sizeof(bParts));
        bBuilt = true;
    }
    Mob* mob = (Mob*)e;
    MobAnim m = mobAnimSetup(mob, rot, a);
    const float t = (float)mob->tickCount + a;

    for (int i = 0; i < B_COUNT; i++) bParts[i].xRot = bParts[i].yRot = bParts[i].zRot = 0;
    bParts[B_HEAD].xRot = -m.pitch * DEG2RAD;
    bParts[B_HEAD].yRot = m.headYaw * DEG2RAD;
    bParts[B_HEAD].px = bParts[B_HEAD].py = bParts[B_HEAD].pz = 0;

    // three rings of four rods spinning at different speeds and heights
    float f = t * PIF * -0.1f;
    for (int i = 0; i < 4; i++, f += 1.0f) {
        MobPart& r = bParts[B_ROD0 + i];
        r.py = -2.0f + cosf((i * 2 + t) * 0.25f); r.px = cosf(f) * 9.0f; r.pz = sinf(f) * 9.0f;
    }
    f = PIF / 4.0f + t * PIF * 0.03f;
    for (int i = 4; i < 8; i++, f += 1.0f) {
        MobPart& r = bParts[B_ROD0 + i];
        r.py = 2.0f + cosf((i * 2 + t) * 0.25f); r.px = cosf(f) * 7.0f; r.pz = sinf(f) * 7.0f;
    }
    f = 0.47123894f + t * PIF * -0.05f;
    for (int i = 8; i < 12; i++, f += 1.0f) {
        MobPart& r = bParts[B_ROD0 + i];
        r.py = 11.0f + cosf((i * 1.5f + t) * 0.5f); r.px = cosf(f) * 5.0f; r.pz = sinf(f) * 5.0f;
    }
    // the model's feet are at y 24; the blaze floats with its rods' tips there
    g_mobFullBright = true;
    mobRenderParts(mob, bParts, B_COUNT, &bTex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8.0f, 4.0f);
    g_mobFullBright = false;
}

// --- Enderman -----------------------------------------------------------------

enum { E_HEAD, E_JAW, E_BODY, E_ARMR, E_ARML, E_LEGR, E_LEGL, E_COUNT };
static MobPart eParts[E_COUNT];
static MobPart eEyes[1];
static bool eBuilt = false;
static Texture eTex, eEyeTex;
static bool eHave = false, eEyeHave = false;

EndermanRenderer::EndermanRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void EndermanRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!eHave) { eHave = textureLoad16("data/images/mob/enderman.png", &eTex, GU_PSM_5551); if (!eHave) return; }
    if (!eEyeHave) eEyeHave = textureLoad16("data/images/mob/enderman_eyes.png", &eEyeTex, GU_PSM_5551);
    if (!eBuilt) {
        mobBuildBox(eParts[E_HEAD].base, -4,-8,-4, 4,0,4, 0,0, 8,8,8, false, 0);
        mobBuildBox(eParts[E_JAW].base,  -4,-8,-4, 4,0,4, 0,16, 8,8,8, false, -0.5f);
        mobBuildBox(eParts[E_BODY].base, -4,0,-2, 4,12,2, 32,16, 8,12,4, false, 0);
        mobBuildBox(eParts[E_ARMR].base, -1,-2,-1, 1,28,1, 56,0, 2,30,2, false, 0);
        mobBuildBox(eParts[E_ARML].base, -1,-2,-1, 1,28,1, 56,0, 2,30,2, true, 0);
        mobBuildBox(eParts[E_LEGR].base, -1,0,-1, 1,30,1, 56,0, 2,30,2, false, 0);
        mobBuildBox(eParts[E_LEGL].base, -1,0,-1, 1,30,1, 56,0, 2,30,2, true, 0);
        mobBuildBox(eEyes[0].base, -4,-8,-4, 4,0,4, 0,0, 8,8,8, false, 0.05f);
        eParts[E_HEAD].head = eParts[E_JAW].head = eEyes[0].head = true;
        dcacheFlush(eParts, sizeof(eParts)); dcacheFlush(eEyes, sizeof(eEyes));
        eBuilt = true;
    }
    Enderman* en = (Enderman*)e;
    MobAnim m = mobAnimSetup(en, rot, a);
    const float t = m.pos * 0.6662f;
    for (int i = 0; i < E_COUNT; i++) eParts[i].xRot = eParts[i].yRot = eParts[i].zRot = 0;
    const float hx = -m.pitch * DEG2RAD, hy = m.headYaw * DEG2RAD;
    // angry: the top of the head lifts off the jaw (Java ModelEnderman)
    const float headY = -14.0f - (en->isAngry() ? 5.0f : 0.0f);
    eParts[E_HEAD].px = 0; eParts[E_HEAD].py = headY; eParts[E_HEAD].pz = 0;
    eParts[E_JAW].px = 0;  eParts[E_JAW].py = -14; eParts[E_JAW].pz = 0;
    eParts[E_HEAD].xRot = eParts[E_JAW].xRot = hx;
    eParts[E_HEAD].yRot = eParts[E_JAW].yRot = hy;
    eParts[E_BODY].px = 0; eParts[E_BODY].py = -14; eParts[E_BODY].pz = 0;
    eParts[E_ARMR].px = -5; eParts[E_ARMR].py = -12; eParts[E_ARMR].pz = 0;
    eParts[E_ARML].px =  5; eParts[E_ARML].py = -12; eParts[E_ARML].pz = 0;
    eParts[E_LEGR].px = -2; eParts[E_LEGR].py = -6;  eParts[E_LEGR].pz = 0;
    eParts[E_LEGL].px =  2; eParts[E_LEGL].py = -6;  eParts[E_LEGL].pz = 0;
    eParts[E_LEGR].xRot =  cosf(t) * 0.5f * m.speed;
    eParts[E_LEGL].xRot = -cosf(t) * 0.5f * m.speed;
    eParts[E_ARMR].xRot = -cosf(t) * 0.5f * m.speed;
    eParts[E_ARML].xRot =  cosf(t) * 0.5f * m.speed;
    eParts[E_ARMR].zRot =  0.05f; eParts[E_ARML].zRot = -0.05f;
    if (en->isAngry()) { eParts[E_ARMR].xRot -= 0.4f; eParts[E_ARML].xRot -= 0.4f; }
    mobRenderParts(en, eParts, E_COUNT, &eTex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8.0f, 4.0f);

    if (eEyeHave) {   // the purple eyes glow in the dark
        eEyes[0].px = 0; eEyes[0].py = headY; eEyes[0].pz = 0;
        eEyes[0].xRot = hx; eEyes[0].yRot = hy; eEyes[0].zRot = 0;
        g_mobFullBright = true;
        mobRenderParts(en, eEyes, 1, &eEyeTex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8.0f, 4.0f);
        g_mobFullBright = false;
    }
}
