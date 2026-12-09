#include "world/level/levelgen/temples.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/extra_mobs.h"
#include "world/entity/mob_factory.h"
#include "client/gui/hud.h"
#include "client/gui/screens/menu.h"
#include "world/level/levelgen/nether_fortress.h"
#include "client/achievement/achievements.h"
#include "world/entity/npc/village_life.h"
#include "world/entity/npc/villager.h"
#include "world/entity/npc/iron_golem.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/dimension.h"
#include <math.h>
#include "world/entity/local_player.h"
#include <stdio.h>
#include "world/level/levelgen/stronghold.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/entity/animal/animal.h"
#include "world/entity/mob_category.h"
#include "world/entity/entity_types.h"

extern World g_world;

namespace {
struct Pending { signed char kind, profession; int x, y, z; };
const int QN = 512;                   // single producer (generator), single consumer (game loop)
Pending s_q[QN];
volatile unsigned int s_head = 0, s_tail = 0;
}

void villageQueueSpawn(int kind, int profession, int x, int y, int z) {
    const unsigned int t = s_tail;
    if (t - s_head >= (unsigned int)QN) return;   // full: a quiet village is fine
    Pending& p = s_q[t % QN];
    p.kind = (signed char)kind; p.profession = (signed char)profession;
    p.x = x; p.y = y; p.z = z;
    __sync_synchronize();
    s_tail = t + 1;
}

// Entries whose chunk is still being generated (or whose chest block is not
// down yet) wait here and are tried again each tick, instead of being lost:
// the generator queues them while it builds, before the chunk counts as ready.
namespace {
struct Waiting { Pending p; int age; };
const int WN = 256;
Waiting s_wait[WN];
int s_waitN = 0;
const int WAIT_TICKS = 20 * 60;   // give up after a minute (chunk unloaded, block gone)
}

void villageQueueClear() { s_head = s_tail; s_waitN = 0; }

static void waitLater(const Pending& p, int age) {
    if (age >= WAIT_TICKS || s_waitN >= WN) return;
    s_wait[s_waitN].p = p; s_wait[s_waitN].age = age;
    s_waitN++;
}

// true when the entry was handled (or can never be), false to try again later
static bool villageHandle(const Pending& p);

void villageLifeTick() {
    if (g_dimension != DIM_OVERWORLD) { villageQueueClear(); return; }
    // retry the waiting ones first
    const int n = s_waitN;
    static Waiting old[WN];
    for (int i = 0; i < n; i++) old[i] = s_wait[i];
    s_waitN = 0;
    for (int i = 0; i < n; i++)
        if (!villageHandle(old[i].p)) waitLater(old[i].p, old[i].age + 1);
    int budget = 4;
    while (s_head != s_tail && budget-- > 0) {
        const Pending p = s_q[s_head % QN];
        __sync_synchronize();
        s_head = s_head + 1;
        if (!villageHandle(p)) waitLater(p, 0);
    }
}

static bool villageHandle(const Pending& p) {
    {
        if (!worldReady(&g_world, p.x, p.z)) return false;
        if (p.kind == VL_CHEST) {
            if (worldBlock(&g_world, p.x, p.y, p.z) != BLOCK_CHEST) return false;
            TileEntity* te = g_level.getTileEntity(p.x, p.y, p.z);
            // the generator may ask once per piece of the building it lays
            // down: fill a chest only while it is still empty
            bool empty = true;
            if (te && te->type == TE_CHEST)
                for (int i = 0; i < ChestTileEntity::CONTAINER_SIZE && empty; i++) {
                    ItemInstance* it = ((ChestTileEntity*)te)->getItem(i);
                    if (it && !it->isNull()) empty = false;
                }
            if (te && te->type == TE_CHEST && empty)
                templeFillChest((ChestTileEntity*)te, (unsigned)(p.x * 73856093) ^ (unsigned)(p.z * 19349663) ^ (unsigned)p.y,
                                p.profession);
        } else if (p.kind == VL_WILD) {
            // stand it on the ground of its column (trees may have grown since)
            int y = g_level.getTopSolidBlock(p.x, p.z);
            const int below = worldBlock(&g_world, p.x, y - 1, p.z);
            if (below != BLOCK_GRASS && below != BLOCK_DIRT && below != BLOCK_SNOW_BLOCK) return true;
            const int here = worldBlock(&g_world, p.x, y, p.z);
            if (isWaterId((unsigned char)here) || isLavaId((unsigned char)here)) return true;
            Mob* a = MobFactory::createMob(p.profession, &g_level);
            if (!a) return true;
            a->moveTo(p.x + 0.5f, (float)y, p.z + 0.5f, Entity::sharedRandom.nextFloat() * 360.0f, 0.0f);
            const int t = p.profession;
            if ((t == EntityTypes::IdWolf || t == EntityTypes::IdHorse || t == EntityTypes::IdDonkey ||
                 t == EntityTypes::IdOcelot) && !a->canSpawn()) { delete a; return true; }
            if (Entity::sharedRandom.nextInt(10) == 0) ((Animal*)a)->setAge(-24000);   // now and then a young one
            g_level.addEntity(a);
        } else if (p.kind == VL_ANIMAL) {
            Mob* a = MobFactory::createMob(p.profession, &g_level);
            if (!a) return true;
            a->moveTo(p.x + 0.5f, (float)p.y, p.z + 0.5f, Entity::sharedRandom.nextFloat() * 360.0f, 0.0f);
            if (MobCategory::baseTypeOf(p.profession) == EntityTypes::BaseCreature) ((Animal*)a)->setDespawnProtected();
            g_level.addEntity(a);
        } else if (p.kind == VL_GOLEM) {
            IronGolem* g = new IronGolem(&g_level);
            g->moveTo(p.x + 0.5f, (float)p.y, p.z + 0.5f, Entity::sharedRandom.nextFloat() * 360.0f, 0.0f);
            g->setHome(p.x, p.z);
            g_level.addEntity(g);
        } else {
            Villager* v = new Villager(&g_level);
            v->setProfession(p.profession);
            v->moveTo(p.x + 0.5f, (float)p.y, p.z + 0.5f, Entity::sharedRandom.nextFloat() * 360.0f, 0.0f);
            v->setHome(p.x, p.y, p.z);
            g_level.addEntity(v);
        }
    }
    return true;
}

#ifdef AUTOSTART_WORLD
// Test builds only: line up every profession, a golem and a zombie in front of
// the player shortly after the world opens.
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/entity/animal/wolf.h"
void villageAutotest() {
    // test build only: list the portal rooms, and if the player stands in one,
    // put eyes in all frames and light the portal
    static int ticks = 0;
    if (!g_level.player) return;
    if (ticks == 1) {
        // swamps.txt: swamp chunk centres near the start, nearest first
        FILE* sf = fopen("swamps.txt", "w");
        if (sf) {
            int found = 0;
            for (int r = 0; r <= 60 && found < 12; r++)
                for (int dz = -r; dz <= r && found < 12; dz++)
                    for (int dx = -r; dx <= r && found < 12; dx++) {
                        if (dx != -r && dx != r && dz != -r && dz != r) continue;
                        const int x = dx * 16 + 8, z = dz * 16 + 8;
                        if (worldSwampWeight(x, z) >= 0.95f) { fprintf(sf, "%d %d\n", x, z); found++; r += 3; break; }
                    }
            fclose(sf);
        }
    }
    if (ticks % 200 == 0 && ticks > 0) {
        // animals.txt: creatures in the loaded area over time
        int n = 0;
        for (size_t i = 0; i < g_level.entities.size(); i++) {
            Entity* e = g_level.entities[i];
            if (e && !e->removed && e->isMob() && e->getCreatureBaseType() == EntityTypes::BaseCreature &&
                g_level.isLoadedAt(e->x, e->z)) n++;
        }
        FILE* af = fopen("animals.txt", "a");
        if (af) { fprintf(af, "tick %d creatures %d\n", ticks, n); fclose(af); }
    }
    if (++ticks == 2) {
        FILE* f = fopen("strongholds.txt", "w");
        if (f) {
            for (int i = 0; i < STRONGHOLD_COUNT; i++) {
                int x, z; strongholdPos(worldGenSeed(), i, &x, &z);
                fprintf(f, "%d %d %d\n", x, (int)STRONGHOLD_Y, z);
            }
            fclose(f);
        }
    }
    LocalPlayer* p = g_level.player;
    // viewpoint.txt "x y z yaw pitch" (re-read every second) pins the camera
    static float vp[5]; static bool haveVp = false;
    if (ticks % 20 == 0) {
        FILE* vf = fopen("viewpoint.txt", "r");
        haveVp = vf && fscanf(vf, "%f %f %f %f %f", &vp[0], &vp[1], &vp[2], &vp[3], &vp[4]) == 5;
        if (vf) fclose(vf);
    }
    if (haveVp && ticks > 60) {
        p->setPos(vp[0], vp[1], vp[2]); p->xd = p->yd = p->zd = 0;
        p->yRot = vp[3]; p->xRot = vp[4]; p->health = 20;
    }
    // enchtest.txt: an enchanting table with a full bookshelf ring in front of
    // the player, gear, lapis and 30 levels; then two offers are taken
    static bool ench = false;
    static bool bookOnly = false;   // enchtest.txt starting with 'b': just look at the book
    if (ticks == 70) { FILE* ef = fopen("enchtest.txt", "r"); ench = ef != nullptr;
                       if (ef) { bookOnly = fgetc(ef) == 'b'; fclose(ef); } }
    if (ench) {
        extern void enchantOpen(int, int, int);
        extern void enchantTestApply(int item, int offer);
        extern bool g_enchOpen;
        static int tx, ty, tz;
        if (ticks == 80) {
            tx = (int)floorf(p->x); ty = (int)floorf(p->y - 1.62f); tz = (int)floorf(p->z) + (bookOnly ? 2 : 4);
            for (int dz = -2; dz <= 2; dz++)
                for (int dx = -2; dx <= 2; dx++)
                    for (int dy = 0; dy <= 1; dy++) {
                        bool ring = (dx == -2 || dx == 2 || dz == -2 || dz == 2) && !(dz == -2 && dx == 0);
                        worldSetBlockAndData(&g_world, tx + dx, ty + dy, tz + dz, ring ? BLOCK_BOOKSHELF : BLOCK_AIR, 0);
                    }
            worldSetBlockAndData(&g_world, tx, ty, tz, BLOCK_ENCHANT_TABLE, 0);
            worldUpdateLights(&g_world);
            worldRebuildAroundNow(&g_world, tx, ty, tz);
            Inventory* inv = p->inventory;
            ItemInstance a(ITEM_SWORD_DIAMOND, 1, 0), b(ITEM_PICKAXE_DIAMOND, 1, 0), c(ITEM_BOW, 1, 0),
                         d(ITEM_BOOTS_IRON, 1, 0), e(ITEM_BONEMEAL, 64, 4);
            inv->add(a); inv->add(b); inv->add(c); inv->add(d); inv->add(e);
            p->xpLevel = 30; p->xpProgress = 0.4f;
        }
        if (bookOnly) { if (ticks > 80) { p->yRot = 0.0f; p->xRot = -25.0f; } }
        else if (ticks == 100) enchantOpen(tx, ty, tz);
        if (!bookOnly && ticks == 200) enchantTestApply(0, 2);
        if (!bookOnly && ticks == 260) enchantTestApply(0, 1);
        if (ticks == 320) g_enchOpen = false;
    }

    // tradetest.txt: a smith two blocks ahead; its trade screen opens, one trade is made
    {
        static bool s_tt = false; static Villager* s_tv = nullptr;
        if (ticks == 75) { FILE* tf = fopen("tradetest.txt", "r"); s_tt = tf != nullptr; if (tf) fclose(tf); }
        if (s_tt && ticks == 80) {
            Villager* v = new Villager(&g_level);
            v->setProfession(Villager::SMITH);
            v->moveTo(p->x, p->y - 1.62f, p->z + 2.0f, 180.0f, 0.0f);
            v->addRecipes(3);
            g_level.addEntity(v);
            s_tv = v;
        }
        if (s_tt && ticks > 80) { p->yRot = 0.0f; p->xRot = -5.0f; }
        if (s_tt && ticks == 120 && s_tv) { extern void tradeOpen(Villager*); tradeOpen(s_tv); }
    }
    // horsetest.txt: an adult horse and a foal side by side five blocks ahead
    {
        static bool s_ht = false;
        if (ticks == 75) { FILE* hf = fopen("horsetest.txt", "r"); s_ht = hf != nullptr; if (hf) fclose(hf); }
        if (s_ht && ticks == 80) {
            for (int i = 0; i < 2; i++) {
                Horse* h = new Horse(&g_level, Horse::HORSE);
                h->moveTo(p->x + (i ? 1.5f : -1.5f), p->y - 1.62f, p->z + 5.0f, 90.0f, 0.0f);
                if (i) h->setAge(-24000);
                g_level.addEntity(h);
            }
        }
        if (s_ht && ticks > 80) { p->yRot = 0.0f; p->xRot = 10.0f; }
    }
    // creditstest.txt: roll the end credits
    if (ticks == 80) { FILE* tf = fopen("creditstest.txt", "r"); if (tf) { fclose(tf); creditsOpen(); } }
    // portaltest.txt: a lit nether portal four blocks ahead, seen at an angle
    {
        static bool s_pt = false; static int bx, by, bz;
        if (ticks == 75) { FILE* tf = fopen("portaltest.txt", "r"); s_pt = tf != nullptr; if (tf) fclose(tf); }
        if (s_pt && ticks == 80) {
            bx = (int)floorf(p->x) - 1; by = (int)floorf(p->y - 1.62f); bz = (int)floorf(p->z) + 4;
            for (int i = -1; i <= 2; i++)
                for (int j = -1; j <= 3; j++) {
                    const bool frame = i == -1 || i == 2 || j == -1 || j == 3;
                    worldSetBlockAndData(&g_world, bx + i, by + j, bz, frame ? BLOCK_OBSIDIAN : BLOCK_PORTAL, 0);
                }
            worldUpdateLights(&g_world);
            worldRebuildAroundNow(&g_world, bx, by, bz);
        }
        if (s_pt && ticks > 80) { p->yRot = 20.0f; p->xRot = 5.0f; }
    }
    // endtest.txt: go to the End and keep looking at the dragon ("k": kill it after a while)
    {
        static int s_et = 0, s_en = 0; static bool s_kill = false, s_high = false, s_exit = false, s_fount = false; static int s_eggT = 0;
        if (ticks == 80) { FILE* ef = fopen("endtest.txt", "r"); if (ef) { const int c = fgetc(ef); s_kill = c == 'k' || c == 'c'; s_exit = c == 'c'; s_high = s_kill || c == 'p' || c == 'f'; s_fount = c == 'f'; fclose(ef); s_et = 1; } }
        if (s_et == 1 && g_dimension == DIM_OVERWORLD && ticks == 100) {
            void dimensionRequest(int, float, float, float, bool);
            dimensionRequest(DIM_END, 100.5f, 49.0f, 0.5f, false);
            s_et = 2;
        }
        if (s_et == 2 && g_dimension == DIM_END) {
            ++s_en;
            // pinned (on the landing platform, or for "k" in the air near the
            // middle) so the wings cannot throw it off
            float px = s_high ? 24.5f : 100.5f, py = s_high ? 95.0f : 49.0f, pz = 0.5f;
            int eggY = -1;
            if (s_exit && s_en > 400)
                for (int y = WORLD_H - 2; y > 1; y--) if (worldBlock(&g_world, 0, y, 0) == BLOCK_DRAGON_EGG) { eggY = y; break; }
            if (eggY > 0) {
                ++s_eggT;
                // look at the egg from close by, then step into the exit portal
                if (s_eggT < 260) { px = 5.5f; py = (float)eggY; pz = 3.5f; }
                else { px = 2.5f; py = (float)(eggY - 4); pz = 0.5f; }
            }
            p->setPos(px, py + 1.62f, pz);
            p->xd = p->yd = p->zd = 0.0f; p->fallDistance = 0.0f;
            if (p->health < 10) p->health = 20;
            Entity* look = 0; Entity* dragon = 0; float best = 1e30f;
            for (size_t i = 0; i < g_level.entities.size(); i++) {
                Entity* e = g_level.entities[i];
                if (!e || e->removed) continue;
                if (e->getEntityTypeId() == EntityTypes::IdEnderDragon) dragon = e;
                if (e->getEntityTypeId() == EntityTypes::IdEnderCrystal) {
                    const float d = e->distanceToSqr(p);
                    if (d < best) { best = d; look = e; }
                }
            }
            if (!(s_kill && s_en < 160)) look = dragon;
            if (s_kill && dragon && s_en == 400) dragon->hurt(0, 1000);
            float tx = 0.5f, ty = 60.0f, tz = 0.5f;
            if (eggY > 0) { look = 0; ty = eggY + 0.5f; }
            if (s_fount) { look = 0; px = 14.5f; py = 70.0f; }
            if (look) { tx = look->x; ty = look->y + (look == dragon ? 2.0f : 1.0f); tz = look->z; }
            const float dx = tx - p->x, dy = ty - p->y, dz = tz - p->z;
            p->yRot = atan2f(-dx, dz) * 180.0f / 3.14159265f;
            p->xRot = atan2f(dy, sqrtf(dx * dx + dz * dz)) * 180.0f / 3.14159265f;
        }
    }
    // climatetest.txt: write climate.txt (see biomeClimateDump)
    if (ticks == 90) {
        FILE* cf = fopen("climatetest.txt", "r");
        if (cf) { fclose(cf); void biomeClimateDump(); biomeClimateDump(); }
    }
    // savetest.txt: press Save twice, like the pause menu does
    {
        static bool s_st = false;
        if (ticks == 80) { FILE* sf = fopen("savetest.txt", "r"); s_st = sf != nullptr; if (sf) fclose(sf); }
        extern bool g_saveRequested;
        if (s_st && (ticks == 400 || ticks == 1400)) g_saveRequested = true;
        if (s_st && ticks > 100 && ticks < 1400) { p->yRot += 0.0f; p->xd = 0.25f; }   // walk to stream chunks
    }
    // fortresstest.txt: go to the Nether and stand on a fortress bridge
    {
        static int s_ft = 0, s_nt = 0;
        if (ticks == 80) { FILE* ff = fopen("fortresstest.txt", "r"); if (ff) { fclose(ff); s_ft = 1; } }
        if (s_ft == 1 && g_dimension == DIM_OVERWORLD && ticks == 100) {
            void dimensionRequest(int, float, float, float, bool);
            dimensionRequest(DIM_NETHER, p->x / 8.0f, 64.0f, p->z / 8.0f, false);
            s_ft = 2;
        }
        if (s_ft == 2 && g_dimension == DIM_NETHER && ++s_nt == 60) {
            int cx, cz; fortressNearest(worldGenSeed(), (int)p->x, (int)p->z, &cx, &cz);
            p->moveTo(cx + 20.5f, (float)FORTRESS_DECK + 1.0f, cz + 0.5f, 90.0f, 5.0f);
            char buf[64]; snprintf(buf, sizeof(buf), "fortress %d %d", cx, cz); hudChatMessage(buf);
        }
        if (s_ft == 2 && g_dimension == DIM_NETHER && s_nt > 60) { p->yRot = 90.0f; p->xRot = 5.0f; }
    }
    // achtest.txt: earn two achievements (toasts), then show the list
    {
        static bool s_ach = false;
        if (ticks == 80) { FILE* af = fopen("achtest.txt", "r"); if (af) { fclose(af); s_ach = true; } }
        if (s_ach && ticks == 90) { achUnlock(ACH_OPEN_INVENTORY); achUnlock(ACH_DIAMONDS); }
        if (s_ach && ticks == 400) { extern bool g_paused, g_achOpen; g_paused = true; g_achOpen = true; }
    }
    // icontest.txt: the blocks with new isometric inventory icons, in the hotbar
    if (ticks == 80) {
        FILE* icf = fopen("icontest.txt", "r");
        if (icf) {
            fclose(icf);
            const short ids[] = { BLOCK_SOUL_SAND, BLOCK_QUARTZ_ORE, BLOCK_END_STONE, BLOCK_END_PORTAL_FRAME,
                                  BLOCK_MOB_SPAWNER, BLOCK_ENCHANT_TABLE, BLOCK_GLOWSTONE };
            for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
                ItemInstance it(ids[i], 1, 0);
                p->inventory->add(it);
            }
            ItemInstance lava(ITEM_BUCKET, 1, BLOCK_LAVA);
            p->inventory->add(lava);
        }
    }
    // wolftest.txt: a wild wolf, a sitting tame one and a standing tame one
    // on a platform in front of the player
    if (ticks == 80) {
        FILE* wf = fopen("wolftest.txt", "r");
        if (wf) {
            fclose(wf);
            const int bx = (int)floorf(p->x), by = (int)floorf(p->y - 1.62f), bz = (int)floorf(p->z);
            for (int dx = -4; dx <= 4; dx++)
                for (int dz = 1; dz <= 6; dz++) {
                    worldSetBlockAndData(&g_world, bx + dx, by - 1, bz + dz, BLOCK_GRASS, 0);
                    for (int dy = 0; dy <= 2; dy++) worldSetBlockAndData(&g_world, bx + dx, by + dy, bz + dz, BLOCK_AIR, 0);
                }
            worldUpdateLights(&g_world);
            worldRebuildAroundNow(&g_world, bx, by, bz + 3);
            for (int i = 0; i < 3; i++) {
                Wolf* w = new Wolf(&g_level);
                w->tamed = i > 0; w->sitting = i == 1;
                w->health = w->getMaxHealth();
                w->moveTo(bx - 2 + i * 2 + 0.5f, (float)by, bz + 4.5f, 180.0f + (i - 1) * 40.0f, 0.0f);
                g_level.addEntity(w);
            }
        }
    }

    // mobtest.txt (holding 1, 2 or 3): a fenced platform in front of the player
    // with one group of the newer mobs on it (3 = a pool with the water mobs)
    // mobtest.txt 5/6/7: a pyramid, a swamp hut, or the pyramid's treasure room
    static bool s_templeTest = false;
    if (ticks == 80) {
        FILE* tf = fopen("mobtest.txt", "r");
        int group = 0, camDx = 0;
        if (tf) { if (fscanf(tf, "%d %d", &group, &camDx) < 1) group = 0; fclose(tf); }
        if (group >= 5) {
            s_templeTest = true;
            const int bx = (int)floorf(p->x), bz = (int)floorf(p->z);
            int gy = g_level.getTopSolidBlock(bx, bz + 8) + 1;
            if (gy < 65) gy = 65;
            for (int dx = -3; dx <= 3; dx++)
                for (int dz = -12; dz <= -6; dz++)
                    for (int dy = -1; dy <= 3; dy++)
                        worldSetBlockAndData(&g_world, bx + dx, gy + dy, bz + 8 + dz, dy < 0 ? BLOCK_SANDSTONE : BLOCK_AIR, 0);
            const int x0 = bx - (group == 6 ? 3 : 10), z0 = bz + 8;
            if (group == 12) {
                // fish tanks at eye level: small and blown-up pufferfish, a
                // clownfish, a type B tropical fish, a salmon and a cod
                for (int dx = -7; dx <= 7; dx++)
                    for (int dz = -4; dz <= 5; dz++)
                        for (int dy = -1; dy <= 4; dy++)
                            worldSetBlockAndData(&g_world, bx + dx, gy + dy, bz + dz, dy < 0 ? BLOCK_SANDSTONE : BLOCK_AIR, 0);
                static const int T[6] = { EntityTypes::IdPufferfish, EntityTypes::IdPufferfish, EntityTypes::IdTropicalFish,
                                          EntityTypes::IdTropicalFish, EntityTypes::IdSalmon, EntityTypes::IdCod };
                for (int i = 0; i < 6; i++) {
                    const int cx = bx - 5 + i * 2, cz = bz + 2;
                    for (int ox = -1; ox <= 1; ox++)
                        for (int oz = -1; oz <= 1; oz++)
                            for (int dy = 0; dy <= 3; dy++) {
                                const bool in = ox == 0 && oz == 0 && dy < 3;
                                if (camDx == 1) {   // dry: one block per fish to lie on
                                    worldSetBlockAndData(&g_world, cx + ox, gy + dy, cz + oz,
                                                         (ox == 0 && oz == 0 && dy == 0) ? BLOCK_SANDSTONE : BLOCK_AIR, 0);
                                    worldSetBlockAndData(&g_world, cx + ox, gy + 1 + dy, cz + oz, BLOCK_AIR, 0);
                                    continue;
                                }
                                worldSetBlockAndData(&g_world, cx + ox, gy + 1 + dy, cz + oz, in ? BLOCK_CALM_WATER : BLOCK_GLASS, 0);
                            }
                    Mob* fm = MobFactory::createMob(T[i], &g_level, 0);
                    if (!fm) continue;
                    WaterMob* wm = (WaterMob*)fm;
                    if (i == 1) { wm->puff = 2; wm->puffTimer = 1000000; }
                    if (camDx == 1) wm->outOfWater = -1000000;   // on show, not dying
                    if (i == 2) wm->variant = 0 | (0 << 8) | (1 << 16) | (0 << 24);    // clownfish
                    if (i == 3) wm->variant = 1 | (4 << 8) | (14 << 16) | (0 << 24);   // betty, red/white
                    fm->moveTo(cx + 0.5f, gy + (camDx == 1 ? 1.0f : 2.2f), cz + 0.5f, 90.0f, 0.0f);
                    g_level.addEntity(fm);
                }
            } else if (group == 11) {
                // horse ride: a long grass strip, a tame saddled horse with the
                // player on it, pushed forward for a while (camDx = view mode)
                for (int dx = -14; dx <= 14; dx++)
                    for (int dz = -22; dz <= 14; dz++)
                        for (int dy = -1; dy <= 4; dy++)
                            worldSetBlockAndData(&g_world, bx + dx, gy + dy, bz + 8 + dz, dy < 0 ? BLOCK_GRASS : BLOCK_AIR, 0);
                Mob* hm = MobFactory::createMob(EntityTypes::IdHorse, &g_level, 0);
                if (hm) {
                    ((Horse*)hm)->tamed = true; ((Horse*)hm)->saddled = true;
                    hm->moveTo(bx + 0.5f, (float)gy, bz + 0.5f, 0.0f, 0.0f);
                    g_level.addEntity(hm);
                    p->setPos(bx + 0.5f, gy + 2.0f, bz + 0.5f);
                    p->ride(hm);
                }
                extern int g_testForward; g_testForward = 100000;
                extern int g_thirdPerson; g_thirdPerson = camDx;
            } else if (group == 10) {
                // a row of flower pots with every plant and three cauldrons
                // (empty, half, full) in front of the player
                for (int dx = -6; dx <= 6; dx++)
                    for (int dz = -12; dz <= 5; dz++)
                        for (int dy = -1; dy <= 3; dy++)
                            worldSetBlockAndData(&g_world, bx + dx, gy + dy, bz + 8 + dz, dy < 0 ? BLOCK_GRASS : BLOCK_AIR, 0);
                for (int i = 0; i < 12; i++)
                    worldSetBlockAndData(&g_world, bx - 6 + i, gy, bz + 3, BLOCK_FLOWER_POT, (unsigned char)i);
                for (int i = 0; i < 3; i++)
                    worldSetBlockAndData(&g_world, bx - 3 + i * 3, gy, bz + 1, BLOCK_CAULDRON, (unsigned char)(i == 0 ? (8 | 3) : i == 1 ? 2 : 3));
            } else if (group == 9) {
                // pressure plates: one under the player with a door beside it,
                // a loose one ahead and a fence table with a wooden plate
                for (int dx = -4; dx <= 4; dx++)
                    for (int dz = -12; dz <= 5; dz++)
                        for (int dy = -1; dy <= 3; dy++)
                            worldSetBlockAndData(&g_world, bx + dx, gy + dy, bz + 8 + dz, dy < 0 ? BLOCK_SANDSTONE : BLOCK_AIR, 0);
                const int pz0 = bz + 8 - 8;
                worldSetBlockAndData(&g_world, bx, gy, pz0, BLOCK_STONE_PLATE, 0);
                worldSetBlockAndData(&g_world, bx + 1, gy, pz0 + 1, BLOCK_DOOR_WOOD, 1);
                worldSetBlockAndData(&g_world, bx + 1, gy + 1, pz0 + 1, BLOCK_DOOR_WOOD, 8);
                worldSetBlockAndData(&g_world, bx - 1, gy, pz0 + 2, BLOCK_STONE_PLATE, 0);
                worldSetBlockAndData(&g_world, bx + 1, gy, pz0 + 3, BLOCK_FENCE, 0);
                worldSetBlockAndData(&g_world, bx + 1, gy + 1, pz0 + 3, BLOCK_WOOD_PLATE, 0);
                worldSetBlockAndData(&g_world, bx - 1, gy, pz0 + 4, BLOCK_WOOD_PLATE, 0);
            } else if (group == 8) {
                for (int dx = -8; dx <= 80; dx++)
                    for (int dz = -18; dz <= 12; dz++) {
                        worldSetBlockAndData(&g_world, bx + dx, gy - 1, bz + 8 + dz, BLOCK_GRASS, 0);
                        for (int dy = 0; dy <= 16; dy++) worldSetBlockAndData(&g_world, bx + dx, gy + dy, bz + 8 + dz, BLOCK_AIR, 0);
                    }
                villageDebugBuild(&g_world, bx + 2, gy, z0);
            } else
            templeDebugBuild(&g_world, group == 6 ? 1 : 0, x0, gy, z0);
            worldUpdateLights(&g_world);
            for (int dx = -16; dx <= (group == 8 ? 88 : 16); dx += 8)
                for (int dz = 0; dz <= 32; dz += 8) worldRebuildAroundNow(&g_world, bx + dx, gy, bz + dz);
            g_world.dayTime = (g_world.dayTime / TICKS_PER_DAY) * TICKS_PER_DAY + TICKS_PER_DAY / 4;
            float px = bx + 0.5f, py = (float)gy, pz = bz + 8 - (group == 6 ? 5.5f : 10.5f);
            p->yRot = 0.0f; p->xRot = group == 6 ? 0.0f : 8.0f;
            if (group == 8) { px = bx - 3.5f + camDx; pz = bz - 7.5f; py = gy + 6.0f; worldSetBlockAndData(&g_world, bx - 4 + camDx, gy + 5, bz - 8, BLOCK_GLASS, 0); p->yRot = -62.0f; p->xRot = -14.0f; }
            if (group == 12) { px = bx - 0.5f; py = (float)gy; pz = bz - 1.5f; p->yRot = 0.0f; p->xRot = -14.0f; }
            if (group == 11) { px = bx + 0.5f; py = gy + 1.5f; pz = bz + 0.5f; p->yRot = 0.0f; p->xRot = 5.0f; }
            if (group == 10) { px = bx + 0.5f; py = (float)gy; pz = bz - 1.5f; p->yRot = 0.0f; p->xRot = -30.0f;
                if (camDx == 1) { pz = bz + 1.5f; py = gy + 5.0f / 16.0f; p->xRot = -10.0f; } }   // inside the middle cauldron
            if (group == 9) { px = bx + 0.5f; py = (float)gy; pz = bz + 0.5f; p->yRot = -10.0f; p->xRot = -35.0f; }
            if (group == 7) { px = x0 + 10.5f; py = gy - 15.0f; pz = z0 + 9.5f; p->xRot = -20.0f; }
            p->setPos(px, py + 1.62f, pz);
            p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
        }
    }
    if (ticks == 80 && !s_templeTest) {
        FILE* mf = fopen("mobtest.txt", "r");
        if (mf) {
            int group = 1;
            if (fscanf(mf, "%d", &group) != 1) group = 1;
            fclose(mf);
            const int bx = (int)floorf(p->x), bz = (int)floorf(p->z);
            const int by = g_level.getTopSolidBlock(bx, bz) + 3;   // up in the open air
            p->setPos(bx + 0.5f, by + 1.62f, bz + 0.5f);
            p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
            g_world.dayTime = (g_world.dayTime / TICKS_PER_DAY) * TICKS_PER_DAY + TICKS_PER_DAY / 4;
            p->yRot = 0.0f; p->xRot = -12.0f;
            for (int dx = -9; dx <= 9; dx++)
                for (int dz = -9; dz <= 12; dz++) {
                    const bool edge = dx == -9 || dx == 9 || dz == 12;
                    worldSetBlockAndData(&g_world, bx + dx, by - 1, bz + dz, BLOCK_GRASS, 0);
                    for (int dy = 0; dy <= 6; dy++)
                        worldSetBlockAndData(&g_world, bx + dx, by + dy, bz + dz, (edge && dy < 2) ? BLOCK_GLASS : BLOCK_AIR, 0);
                    if (group == 4 && dz >= 2) {
                        const bool rim = edge || dz == 2;
                        for (int dy = -5; dy <= -1; dy++)
                            worldSetBlockAndData(&g_world, bx + dx, by + dy, bz + dz,
                                                 rim ? BLOCK_GLASS : dy == -5 ? BLOCK_SAND : BLOCK_CALM_WATER, 0);
                    }
                }
            worldUpdateLights(&g_world);
            for (int dz = 0; dz <= 12; dz += 4) worldRebuildAroundNow(&g_world, bx, by, bz + dz);
            static const int G1[] = { EntityTypes::IdSlime, EntityTypes::IdMagmaCube, EntityTypes::IdWitherSkeleton,
                                      EntityTypes::IdZombieVillager, EntityTypes::IdWitch, EntityTypes::IdSilverfish };
            static const int G2[] = { EntityTypes::IdOcelot, EntityTypes::IdCat, EntityTypes::IdSnowGolem,
                                      EntityTypes::IdHorse, EntityTypes::IdDonkey, EntityTypes::IdMule };
            static const int G3[] = { EntityTypes::IdSquid, EntityTypes::IdCod, EntityTypes::IdSalmon,
                                      EntityTypes::IdPufferfish, EntityTypes::IdDolphin, EntityTypes::IdTropicalFish };
            const int* ids = group == 2 ? G2 : group >= 3 ? G3 : G1;
            // a glass cell with a plank roof per mob, so they stay put (and the
            // zombie villager keeps out of the sun)
            for (int i = 0; i < 6 && group != 4; i++) {
                const int cx = bx - 8 + i * 3;
                for (int ox = -1; ox <= 2; ox++)
                    for (int oz = 5; oz <= 8; oz++)
                        for (int dy = 0; dy <= 3; dy++) {
                            const bool wall = ox == -1 || ox == 2 || oz == 5 || oz == 8;
                            unsigned char id = BLOCK_AIR;
                            if (dy == 3) id = BLOCK_PLANKS;
                            else if (wall) id = BLOCK_GLASS;
                            worldSetBlockAndData(&g_world, cx + ox, by + dy, bz + oz, id, 0);
                        }
            }
            worldUpdateLights(&g_world);
            for (int dz = 0; dz <= 12; dz += 4) worldRebuildAroundNow(&g_world, bx, by, bz + dz);
            p->setPos(bx + 0.5f, by + 1.62f, bz - 5.5f);
            if (group == 4) { p->xRot = -40.0f; p->setPos(bx + 0.5f, by + 1.62f, bz + 1.5f); p->zo = p->zOld = p->z; }
            p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
            for (int i = 0; i < 6; i++) {
                Mob* m = MobFactory::createMob(ids[i], &g_level, 0);
                if (!m) continue;
                if (ids[i] == EntityTypes::IdSlime || ids[i] == EntityTypes::IdMagmaCube) ((Slime*)m)->setSlimeSize(2);
                if (ids[i] == EntityTypes::IdHorse) { ((Horse*)m)->tamed = true; ((Horse*)m)->saddled = true; }
                const float y = group == 4 ? by - 3.0f : (float)by;
                m->moveTo(bx - 7.0f + i * 3.0f, y, bz + (group == 4 ? 4.5f : 7.0f), 180.0f, 0.0f);
                g_level.addEntity(m);
            }
        }
    }

    if (ticks < 120 || ticks % 60 != 0 || ticks > 1200) return;
    int sx, sz; strongholdNearest(worldGenSeed(), p->x, p->z, &sx, &sz);
    if (fabsf(sx - p->x) > 10 || fabsf(sz - p->z) > 10) return;
    const int y = STRONGHOLD_PORTAL_Y;
    p->yRot = 0.0f; p->xRot = 25.0f;
    for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++)
            if (worldBlock(&g_world, sx + dx, y, sz + dz) == BLOCK_END_PORTAL_FRAME)
                worldSetBlockAndData(&g_world, sx + dx, y, sz + dz, BLOCK_END_PORTAL_FRAME, 4);
    const bool ok = endPortalTryActivate(&g_world, sx + 2, y, sz);
    FILE* f = fopen("portal_test.txt", "a");
    if (f) {
        fprintf(f, "t=%d activate=%d player %.1f %.1f %.1f centre %d %d\n", ticks, ok ? 1 : 0, p->x, p->y, p->z, sx, sz);
        for (int yy = STRONGHOLD_Y; yy <= STRONGHOLD_PORTAL_Y; yy++) {
            fprintf(f, "y=%d\n", yy);
            for (int dz = -4; dz <= 4; dz++) {
                for (int dx = -4; dx <= 4; dx++)
                    fprintf(f, "%4d", worldBlock(&g_world, sx + dx, yy, sz + dz) * 10 + (worldData(&g_world, sx + dx, yy, sz + dz) & 7) % 10);
                fprintf(f, "\n");
            }
        }
        fclose(f);
    }
}
#endif
