// Villager (64 x 64 skin, one per profession) and iron golem (128 x 128).
#include "client/renderer/entity/villager_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/npc/villager.h"
#include "world/entity/npc/iron_golem.h"
#include "gpu/texture.h"
#include <math.h>
#include <pspgu.h>

static const float DEG2RAD = 3.14159265f / 180.0f;

// --- villager ----------------------------------------------------------------

enum { V_HEAD, V_NOSE, V_BODY, V_ROBE, V_ARMR, V_ARML, V_ARMM, V_LEG0, V_LEG1, V_COUNT };
static MobPart vParts[V_COUNT];
static bool    vBuilt = false;
static Texture vTex[Villager::PROFESSIONS];
static bool    vHave[Villager::PROFESSIONS];

static void buildVillager() {
    if (vBuilt) return;
    const float W = 64.0f, H = 64.0f;
    mobBuildBox(vParts[V_HEAD].base, -4,-10,-4, 4,0,4,  0,0, 8,10,8, false, 0, W, H);
    mobBuildBox(vParts[V_NOSE].base, -1,-3,-6, 1,1,-4, 24,0, 2,4,2, false, 0, W, H);
    vParts[V_HEAD].head = vParts[V_NOSE].head = true;
    mobBuildBox(vParts[V_BODY].base, -4,0,-3, 4,12,3, 16,20, 8,12,6, false, 0, W, H);
    mobBuildBox(vParts[V_ROBE].base, -4,0,-3, 4,18,3, 0,38, 8,18,6, false, 0.5f, W, H);
    // folded arms: two hands and the crossed forearms, all around one pivot
    mobBuildBox(vParts[V_ARMR].base, -8,-2,-2, -4,6,2, 44,22, 4,8,4, false, 0, W, H);
    mobBuildBox(vParts[V_ARML].base,  4,-2,-2,  8,6,2, 44,22, 4,8,4, true,  0, W, H);
    mobBuildBox(vParts[V_ARMM].base, -4,2,-2,   4,6,2, 40,38, 8,4,4, false, 0, W, H);
    for (int i = V_ARMR; i <= V_ARMM; i++) { vParts[i].px = 0; vParts[i].py = 3; vParts[i].pz = -1; }
    mobBuildBox(vParts[V_LEG0].base, -2,0,-2, 2,12,2, 0,22, 4,12,4, false, 0, W, H);
    mobBuildBox(vParts[V_LEG1].base, -2,0,-2, 2,12,2, 0,22, 4,12,4, true,  0, W, H);
    vParts[V_LEG0].px = -2; vParts[V_LEG0].py = 12; vParts[V_LEG0].pz = 0;
    vParts[V_LEG1].px =  2; vParts[V_LEG1].py = 12; vParts[V_LEG1].pz = 0;
    dcacheFlush(vParts, sizeof(vParts));
    vBuilt = true;
}

VillagerRenderer::VillagerRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void VillagerRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static const char* const kTex[Villager::PROFESSIONS] = {
        "data/images/mob/villager_farmer.png", "data/images/mob/villager_librarian.png",
        "data/images/mob/villager_priest.png", "data/images/mob/villager_smith.png",
        "data/images/mob/villager_butcher.png", "data/images/mob/villager_nitwit.png" };
    Villager* v = (Villager*)e;
    const int p = (v->profession >= 0 && v->profession < Villager::PROFESSIONS) ? v->profession : 0;
    if (!vHave[p]) { vHave[p] = textureLoad16(kTex[p], &vTex[p], GU_PSM_5551); if (!vHave[p]) return; }
    buildVillager();

    MobAnim m = mobAnimSetup(v, rot, a);
    const float t = m.pos * 0.6662f;
    const float hx = -m.pitch * DEG2RAD, hy = m.headYaw * DEG2RAD;
    vParts[V_HEAD].xRot = vParts[V_NOSE].xRot = hx;
    vParts[V_HEAD].yRot = vParts[V_NOSE].yRot = hy;
    vParts[V_HEAD].zRot = vParts[V_NOSE].zRot = 0;
    vParts[V_BODY].xRot = vParts[V_BODY].yRot = vParts[V_BODY].zRot = 0;
    vParts[V_ROBE].xRot = vParts[V_ROBE].yRot = vParts[V_ROBE].zRot = 0;
    for (int i = V_ARMR; i <= V_ARMM; i++) { vParts[i].xRot = -0.75f; vParts[i].yRot = vParts[i].zRot = 0; }
    vParts[V_LEG0].xRot =  cosf(t) * 1.4f * m.speed * 0.5f;
    vParts[V_LEG1].xRot = -cosf(t) * 1.4f * m.speed * 0.5f;
    vParts[V_LEG0].yRot = vParts[V_LEG0].zRot = vParts[V_LEG1].yRot = vParts[V_LEG1].zRot = 0;

    mobRenderParts(v, vParts, V_COUNT, &vTex[p], x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8.0f, 4.0f);
}

// --- iron golem --------------------------------------------------------------

enum { G_HEAD, G_NOSE, G_BODY, G_WAIST, G_ARMR, G_ARML, G_LEGR, G_LEGL, G_COUNT };
static MobPart gParts[G_COUNT];
static bool    gBuilt = false;
static Texture gTex;
static bool    gHave = false;

static void buildGolem() {
    if (gBuilt) return;
    const float W = 128.0f, H = 128.0f;
    mobBuildBox(gParts[G_HEAD].base, -4,-12,-5.5f, 4,-2,2.5f, 0,0, 8,10,8, false, 0, W, H);
    mobBuildBox(gParts[G_NOSE].base, -1,-5,-7.5f, 1,-1,-5.5f, 24,0, 2,4,2, false, 0, W, H);
    gParts[G_HEAD].px = gParts[G_NOSE].px = 0;
    gParts[G_HEAD].py = gParts[G_NOSE].py = -7;
    gParts[G_HEAD].pz = gParts[G_NOSE].pz = -2;
    gParts[G_HEAD].head = gParts[G_NOSE].head = true;
    mobBuildBox(gParts[G_BODY].base, -9,-2,-6, 9,10,5, 0,40, 18,12,11, false, 0, W, H);
    gParts[G_BODY].px = 0; gParts[G_BODY].py = -7; gParts[G_BODY].pz = 0;
    mobBuildBox(gParts[G_WAIST].base, -4.5f,10,-3, 4.5f,15,3, 0,70, 9,5,6, false, 0.5f, W, H);
    gParts[G_WAIST].px = 0; gParts[G_WAIST].py = -7; gParts[G_WAIST].pz = 0;
    mobBuildBox(gParts[G_ARMR].base, -13,-2.5f,-3, -9,27.5f,3, 60,21, 4,30,6, false, 0, W, H);
    mobBuildBox(gParts[G_ARML].base,   9,-2.5f,-3, 13,27.5f,3, 60,58, 4,30,6, false, 0, W, H);
    gParts[G_ARMR].px = gParts[G_ARML].px = 0;
    gParts[G_ARMR].py = gParts[G_ARML].py = -7;
    gParts[G_ARMR].pz = gParts[G_ARML].pz = 0;
    mobBuildBox(gParts[G_LEGR].base, -3.5f,-3,-3, 2.5f,13,2, 37,0, 6,16,5, false, 0, W, H);
    mobBuildBox(gParts[G_LEGL].base, -3.5f,-3,-3, 2.5f,13,2, 60,0, 6,16,5, true,  0, W, H);
    gParts[G_LEGR].px = -4; gParts[G_LEGR].py = 11; gParts[G_LEGR].pz = 0;
    gParts[G_LEGL].px =  5; gParts[G_LEGL].py = 11; gParts[G_LEGL].pz = 0;
    dcacheFlush(gParts, sizeof(gParts));
    gBuilt = true;
}

static float tri(float f, float period) {
    return (fabsf(fmodf(f, period) - period * 0.5f) - period * 0.25f) / (period * 0.25f);
}

IronGolemRenderer::IronGolemRenderer() { shadowRadius = 1.0f; shadowStrength = 1.0f; }

void IronGolemRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!gHave) { gHave = textureLoad16("data/images/mob/iron_golem.png", &gTex, GU_PSM_5551); if (!gHave) return; }
    buildGolem();
    IronGolem* g = (IronGolem*)e;

    MobAnim m = mobAnimSetup(g, rot, a);
    const float hx = -m.pitch * DEG2RAD, hy = m.headYaw * DEG2RAD;
    for (int i = 0; i < G_COUNT; i++) gParts[i].xRot = gParts[i].yRot = gParts[i].zRot = 0;
    gParts[G_HEAD].xRot = gParts[G_NOSE].xRot = hx;
    gParts[G_HEAD].yRot = gParts[G_NOSE].yRot = hy;

    const float walk = tri(m.pos, 13.0f) * m.speed;
    gParts[G_LEGR].xRot = -1.5f * walk;
    gParts[G_LEGL].xRot =  1.5f * walk;
    if (g->attackAnim > 0) {
        const float s = tri((float)g->attackAnim - a, 10.0f);
        gParts[G_ARMR].xRot = gParts[G_ARML].xRot = -2.0f + 1.5f * s;
    } else {
        gParts[G_ARMR].xRot = (-0.2f + 1.5f * tri(m.pos, 13.0f)) * m.speed;
        gParts[G_ARML].xRot = (-0.2f - 1.5f * tri(m.pos, 13.0f)) * m.speed;
    }

    mobRenderParts(g, gParts, G_COUNT, &gTex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 8.0f, 4.0f);
}
