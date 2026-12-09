// Wolf (64 x 32, Java ModelWolf layout) with a red collar once tamed.
#include "client/renderer/entity/wolf_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/animal/wolf.h"
#include "gpu/texture.h"
#include <math.h>
#include <pspgu.h>

static const float DEG2RAD = 3.14159265f / 180.0f;
static const float PIF = 3.14159265f;

enum { W_HEAD, W_EAR_L, W_EAR_R, W_NOSE, W_BODY, W_MANE, W_LEG0, W_LEG1, W_LEG2, W_LEG3, W_TAIL, W_COUNT };
static MobPart parts[W_COUNT];
static MobPart collar[1];
static bool    s_built = false;
static Texture s_tex, s_collarTex;
static bool    s_have = false, s_haveCollar = false;

static void build() {
    if (s_built) return;
    mobBuildBox(parts[W_HEAD].base,  -3,-3,-2,  3,3,2,     0,0,  6,6,4, false, 0);
    mobBuildBox(parts[W_EAR_L].base, -3,-5,0,  -1,-3,1,   16,14, 2,2,1, false, 0);
    mobBuildBox(parts[W_EAR_R].base,  1,-5,0,   3,-3,1,   16,14, 2,2,1, false, 0);
    mobBuildBox(parts[W_NOSE].base, -1.5f,0,-5, 1.5f,3,-1, 0,10, 3,3,4, false, 0);
    mobBuildBox(parts[W_BODY].base,  -4,-2,-3,  2,7,3,    18,14, 6,9,6, false, 0);
    mobBuildBox(parts[W_MANE].base,  -4,-3,-3,  4,3,4,    21,0,  8,6,7, false, 0);
    for (int i = 0; i < 4; i++)
        mobBuildBox(parts[W_LEG0 + i].base, -1,0,-1, 1,8,1, 0,18, 2,8,2, false, 0);
    mobBuildBox(parts[W_TAIL].base, -1,0,-1, 1,8,1, 9,18, 2,8,2, false, 0);
    mobBuildBox(collar[0].base, -4,-3,-3, 4,3,4, 21,0, 8,6,7, false, 0.1f);
    for (int i = W_HEAD; i <= W_NOSE; i++) parts[i].head = true;
    dcacheFlush(parts, sizeof(parts)); dcacheFlush(collar, sizeof(collar));
    s_built = true;
}

static inline void place(MobPart& p, float x, float y, float z, float xr) {
    p.px = x; p.py = y; p.pz = z; p.xRot = xr; p.yRot = 0; p.zRot = 0;
}

WolfRenderer::WolfRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void WolfRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!s_have) { s_have = textureLoad16("data/images/mob/wolf.png", &s_tex, GU_PSM_5551); if (!s_have) return; }
    if (!s_haveCollar) s_haveCollar = textureLoad16("data/images/mob/wolf_collar.png", &s_collarTex, GU_PSM_5551);
    build();
    Wolf* w = (Wolf*)e;
    MobAnim m = mobAnimSetup(w, rot, a);
    const float t = m.pos * 0.6662f, s = m.speed;

    for (int i = W_HEAD; i <= W_NOSE; i++) {
        place(parts[i], -1.0f, 13.5f, -7.0f, -m.pitch * DEG2RAD);
        parts[i].yRot = m.headYaw * DEG2RAD;
    }
    if (w->sitting) {
        place(parts[W_MANE], -1, 16, -3, PIF * 2.0f / 5.0f);
        place(parts[W_BODY],  0, 18,  0, PIF / 4.0f);
        place(parts[W_TAIL], -1, 21,  6, w->tailAngle());
        place(parts[W_LEG0], -2.5f, 22, 2, PIF * 1.5f);
        place(parts[W_LEG1],  0.5f, 22, 2, PIF * 1.5f);
        place(parts[W_LEG2], -2.49f, 17, -4, 5.811947f);
        place(parts[W_LEG3],  0.51f, 17, -4, 5.811947f);
    } else {
        place(parts[W_BODY],  0, 14,  2, PIF / 2.0f);
        place(parts[W_MANE], -1, 14, -3, PIF / 2.0f);
        place(parts[W_TAIL], -1, 12,  8, w->tailAngle());
        parts[W_TAIL].yRot = cosf(t) * 1.4f * s * 0.5f;
        place(parts[W_LEG0], -2.5f, 16,  7,  cosf(t) * 1.4f * s);
        place(parts[W_LEG1],  0.5f, 16,  7,  cosf(t + PIF) * 1.4f * s);
        place(parts[W_LEG2], -2.5f, 16, -4,  cosf(t + PIF) * 1.4f * s);
        place(parts[W_LEG3],  0.5f, 16, -4,  cosf(t) * 1.4f * s);
    }
    mobRenderParts(w, parts, W_COUNT, &s_tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 5.0f, 2.0f);

    if (w->tamed && s_haveCollar) {
        collar[0].px = parts[W_MANE].px; collar[0].py = parts[W_MANE].py; collar[0].pz = parts[W_MANE].pz;
        collar[0].xRot = parts[W_MANE].xRot; collar[0].yRot = collar[0].zRot = 0;
        collar[0].head = false;
        mobRenderParts(w, collar, 1, &s_collarTex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 5.0f, 2.0f);
    }
}
