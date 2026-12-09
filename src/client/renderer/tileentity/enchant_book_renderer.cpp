// The open book floating over an enchanting table (Java's
// EnchantmentTableBlockEntity tick + EnchantTableRenderer + BookModel).
// Tables carry no tile entity here, so the ones near the player are found by
// a small periodic scan and animated from that list.
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/entity/local_player.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "gpu/gu.h"
#include "platform/path.h"
#include "client/player/player_state.h"
#include <math.h>
#include <stdlib.h>
#include <pspgu.h>
#include <pspgum.h>

extern World g_world;
extern int g_cloudTicks;

static Texture s_tex;
static bool s_loaded = false, s_ok = false;

static void ensureAssets() {
    if (s_loaded) return;
    s_loaded = true;
    s_ok = textureLoad16(assetPath("data/images/item/enchanting_table_book.png"), &s_tex, GU_PSM_5551)
        || textureLoad16("data/images/item/enchanting_table_book.png", &s_tex, GU_PSM_5551);
}

struct Book {
    int x, y, z;
    bool live;
    int time;
    float flip, oFlip, flipT, flipA;
    float open, oOpen;
    float rot, oRot, tRot;
};

static const int MAXB = 8;
static Book s_books[MAXB];
static int  s_lastTick = -1, s_scanTick = -1000;

static float frand() { return rand() / (float)RAND_MAX; }

static void scan(float px, float py, float pz) {
    bool keep[MAXB] = {};
    const int cx = (int)floorf(px), cy = (int)floorf(py), cz = (int)floorf(pz);
    for (int dy = -6; dy <= 6; dy++)
        for (int dz = -12; dz <= 12; dz++)
            for (int dx = -12; dx <= 12; dx++) {
                const int x = cx + dx, y = cy + dy, z = cz + dz;
                if (y < 0 || y >= WORLD_H) continue;
                if (worldBlock(&g_world, x, y, z) != BLOCK_ENCHANT_TABLE) continue;
                int found = -1, freeSlot = -1;
                for (int i = 0; i < MAXB; i++) {
                    if (s_books[i].live && s_books[i].x == x && s_books[i].y == y && s_books[i].z == z) { found = i; break; }
                    if (!s_books[i].live && !keep[i] && freeSlot < 0) freeSlot = i;
                }
                if (found < 0 && freeSlot >= 0) {
                    Book& b = s_books[freeSlot];
                    b = Book();
                    b.x = x; b.y = y; b.z = z; b.live = true;
                    b.time = rand() % 1000;
                    found = freeSlot;
                }
                if (found >= 0) keep[found] = true;
            }
    for (int i = 0; i < MAXB; i++) if (!keep[i]) s_books[i].live = false;
}

static void tickBook(Book& b, const LocalPlayer* p) {
    b.oOpen = b.open;
    b.oRot = b.rot;
    const float dx = p->x - (b.x + 0.5f), dz = p->z - (b.z + 0.5f);
    const float dy = (p->y - PLAYER_EYE) - (b.y + 0.5f);
    if (dx * dx + dy * dy + dz * dz < 3.0f * 3.0f) {
        b.tRot = atan2f(dz, dx);
        b.open += 0.1f;
        if (b.open < 0.5f || rand() % 40 == 0) {
            const float old = b.flipT;
            do { b.flipT += (float)(rand() % 4 - rand() % 4); } while (old == b.flipT);
        }
    } else {
        b.tRot += 0.02f;
        b.open -= 0.1f;
    }
    const float PI = 3.14159265f;
    while (b.rot >= PI) b.rot -= PI * 2;
    while (b.rot < -PI) b.rot += PI * 2;
    while (b.tRot >= PI) b.tRot -= PI * 2;
    while (b.tRot < -PI) b.tRot += PI * 2;
    float d = b.tRot - b.rot;
    while (d >= PI) d -= PI * 2;
    while (d < -PI) d += PI * 2;
    b.rot += d * 0.4f;
    if (b.open < 0.0f) b.open = 0.0f;
    if (b.open > 1.0f) b.open = 1.0f;
    b.time++;
    b.oFlip = b.flip;
    float f = (b.flipT - b.flip) * 0.4f;
    if (f < -0.2f) f = -0.2f;
    if (f > 0.2f) f = 0.2f;
    b.flipA += (f - b.flipA) * 0.9f;
    b.flip += b.flipA;
}

static MobVertex s_lidL[36], s_lidR[36], s_seam[36], s_pagesL[36], s_pagesR[36], s_flip[36];
static bool s_built = false;

static void buildModel() {
    if (s_built) return;
    s_built = true;
    const float S = 1.0f / 16.0f;
    mobBuildBox(s_lidL,  -6 * S, -5 * S, 0,       0,     5 * S, 0,        0,  0, 6, 10, 0, false, 0.0f, 64.0f, 32.0f);
    mobBuildBox(s_lidR,   0,     -5 * S, 0,       6 * S, 5 * S, 0,       16,  0, 6, 10, 0, false, 0.0f, 64.0f, 32.0f);
    mobBuildBox(s_seam,  -1 * S, -5 * S, 0,       1 * S, 5 * S, 0,       12,  0, 2, 10, 0, false, 0.0f, 64.0f, 32.0f);
    mobBuildBox(s_pagesL, 0,     -4 * S, -0.99f * S, 5 * S, 4 * S, 0.01f * S,  0, 10, 5, 8, 1, false, 0.0f, 64.0f, 32.0f);
    mobBuildBox(s_pagesR, 0,     -4 * S, -0.01f * S, 5 * S, 4 * S, 0.99f * S, 12, 10, 5, 8, 1, false, 0.0f, 64.0f, 32.0f);
    mobBuildBox(s_flip,   0,     -4 * S, 0,       5 * S, 4 * S, 0,       24, 10, 5, 8, 0, false, 0.0f, 64.0f, 32.0f);
}

static void part(const MobVertex* mesh, float px, float py, float pz, float yRot, unsigned int col) {
    sceGumPushMatrix();
    ScePspFVector3 to = { px / 16.0f, py / 16.0f, pz / 16.0f };
    sceGumTranslate(&to);
    if (yRot != 0.0f) sceGumRotateY(yRot);
    void* v = guFrameCopy((void*)mesh, 36 * sizeof(MobVertex));
    if (v) mobDrawPartLit((const MobVertex*)v, col);
    sceGumPopMatrix();
}

void renderEnchantBooks(Level* level, float a) {
    LocalPlayer* p = g_level.player;
    if (!p) return;
    if (g_cloudTicks != s_lastTick) {
        if (g_cloudTicks - s_scanTick >= 20 || g_cloudTicks < s_scanTick) {
            s_scanTick = g_cloudTicks;
            scan(p->x, p->y, p->z);
        }
        int steps = s_lastTick < 0 ? 1 : g_cloudTicks - s_lastTick;
        if (steps < 0 || steps > 4) steps = 1;
        for (int k = 0; k < steps; k++)
            for (int i = 0; i < MAXB; i++) if (s_books[i].live) tickBook(s_books[i], p);
        s_lastTick = g_cloudTicks;
    }
    ensureAssets();
    if (!s_ok) return;
    buildModel();
    const float PI = 3.14159265f;
    sceGuDisable(GU_CULL_FACE);
    textureBind(&s_tex);
    sceGumMatrixMode(GU_MODEL);
    for (int i = 0; i < MAXB; i++) {
        const Book& b = s_books[i];
        if (!b.live) continue;
        if (!worldColumnDrawn(&g_world, b.x + 0.5f, b.z + 0.5f)) continue;
        const unsigned int col = tileEntityLightColor(level, b.x, b.y + 1, b.z);
        const float tt = b.time + a;

        sceGumPushMatrix();
        sceGumLoadIdentity();
        ScePspFVector3 tr = { b.x + 0.5f - g_relBaseX,
                              b.y + 0.75f + 0.1f + sinf(tt * 0.1f) * 0.01f - g_relBaseY,
                              b.z + 0.5f - g_relBaseZ };
        sceGumTranslate(&tr);
        float d = b.rot - b.oRot;
        while (d >= PI) d -= PI * 2;
        while (d < -PI) d += PI * 2;
        const float yr = b.oRot + d * a;
        sceGumRotateY(-yr);
        sceGumRotateZ(80.0f * PI / 180.0f);

        float ff1 = b.oFlip + (b.flip - b.oFlip) * a + 0.25f;
        float ff2 = b.oFlip + (b.flip - b.oFlip) * a + 0.75f;
        ff1 = (ff1 - floorf(ff1)) * 1.6f - 0.3f;
        ff2 = (ff2 - floorf(ff2)) * 1.6f - 0.3f;
        if (ff1 < 0) ff1 = 0; if (ff1 > 1) ff1 = 1;
        if (ff2 < 0) ff2 = 0; if (ff2 > 1) ff2 = 1;
        const float o = b.oOpen + (b.open - b.oOpen) * a;

        // BookModel.setupAnim
        const float f = (sinf(tt * 0.02f) * 0.1f + 1.25f) * o;
        const float sx = sinf(f) * 16.0f;   // part x is in sixteenths
        part(s_lidL,   0, 0, -1, PI + f, col);
        part(s_lidR,   0, 0,  1, -f, col);
        part(s_seam,   0, 0,  0, PI / 2, col);
        part(s_pagesL, sx / 16.0f, 0, 0, f, col);
        part(s_pagesR, sx / 16.0f, 0, 0, -f, col);
        part(s_flip,   sx / 16.0f, 0, 0, f - f * 2 * ff1, col);
        part(s_flip,   sx / 16.0f, 0, 0, f - f * 2 * ff2, col);
        sceGumPopMatrix();
    }
    sceGuColor(0xFFFFFFFFu);
    sceGuEnable(GU_CULL_FACE);
}
