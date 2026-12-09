#include "world/entity/extra_mobs.h"
#include "client/gui/screens/menu.h"
#include "world/entity/mob_category.h"
#include "world/item/enchant.h"
#include "client/gamemode/gamemode.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "client/player/player.h"
#include "client/gui/hud.h"
#include "platform/audio/sound.h"
#include "client/renderer/item_hand.h"
#include "world/entity/tripod_camera.h"
#include "client/player/player_state.h"
#include "world/level/world.h"
#include "world/level/tile/material.h"
#include "world/level/level.h"
#include "world/entity/entity.h"
#include "world/entity/arrow.h"
#include "world/entity/throwable.h"
#include "world/entity/animal/pig.h"
#include "world/entity/animal/sheep.h"
#include "world/entity/animal/cow.h"
#include "world/item/bucket_item.h"
#include "world/entity/entity_types.h"
#include "world/entity/npc/villager.h"
#include "world/entity/animal/animal.h"
#include "world/item/item.h"
#include "world/item/tile_item.h"
#include "world/item/food_item.h"
#include "world/item/bow_item.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/item/crafting/recipe.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/entity/reactor_tile_entity.h"
#include "world/level/tile/fire.h"
#include "world/entity/item_entity.h"
#include "platform/time.h"
#include <cstring>
#include "client/gamemode/click_repeat.h"

static Mob* nearbyTripodCamera() {
    if (!g_level.player) return 0;

    static EntityList nearby;
    g_level.getEntitiesOfType(EntityTypes::IdTripodCamera,
                              g_level.player->bb.grow(2.5f, 2.5f, 2.5f), nearby);
    for (size_t i = 0; i < nearby.size(); i++) {
        Entity* e = nearby[i];
        float dx = e->x - g_level.player->x;
        float dy = e->y - g_level.player->y;
        float dz = e->z - g_level.player->z;
        if (dx * dx + dy * dy + dz * dz < 2.5f * 2.5f) return (Mob*)e;
    }
    return 0;
}

static const int MAX_TRIPOD_CAMERAS = 4;

static int countTripodCameras() {
    int n = 0;
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (e && !e->removed && e->getEntityTypeId() == EntityTypes::IdTripodCamera) n++;
    }
    return n;
}

static bool tileNeedsTool(unsigned char id, unsigned char ) {
    return !materialOf(id).isAlwaysDestroyable();
}

MiningState g_mining = { false, 0, 0, 0, 0.0f };
int g_useItemDelay = 0;

void playerDropSelected(bool all) {
    if (!g_level.player || g_level.player->inventory->isCreative()) return;
    ItemInstance* held = g_level.player->inventory->getSelected();
    if (!held || held->isNull()) return;

    ItemInstance piece = g_level.player->inventory->removeSelected(all ? held->count : 1);
    if (piece.isNull()) return;

    LocalPlayer* p = g_level.player;
    const float D2R = 3.14159265f / 180.0f;
    float cy = cosf(p->yRot * D2R), sy = sinf(p->yRot * D2R);
    float cp = cosf(p->xRot * D2R), sp = sinf(p->xRot * D2R);

    const float pow = 0.3f;

    ItemEntity* e = new ItemEntity(&g_level, p->x, p->y - 0.3f, p->z, piece);
    e->xd = -cp * sy * pow;
    e->yd = sp * pow + 0.1f;
    e->zd = cp * cy * pow;

    float dir = (rand() / (float)RAND_MAX) * 6.2831853f;
    float j = 0.02f * (rand() / (float)RAND_MAX);
    e->xd += cosf(dir) * j;
    e->zd += sinf(dir) * j;
    e->yd += ((rand() / (float)RAND_MAX) - (rand() / (float)RAND_MAX)) * 0.1f;
    e->throwTime = 20 * 2;
    g_level.addEntity(e);
    soundPlay("random.pop", 0.3f, 1.0f);

    itemHandItemUsed();
}

#include "client/renderer/particle.h"
#include <cmath>
#include <pspkernel.h>
#include <cstdio>
#include <cstdlib>
#include <pspctrl.h>
#include "world/entity/npc/iron_golem.h"
#include "world/level/levelgen/stronghold.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/level/dimension.h"

extern World g_world;
extern Level g_level;
extern bool  g_worldBuilt;

void signStartEdit(SignTileEntity* ste);

static void playTileSoundAt(const char* name, const SoundType& s, int x, int y, int z) {
    if (!name) return;
    g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, name,
                      (s.volume + 1.0f) / 2.0f, s.pitch * 0.8f);
}

static void playTileBreakSound(int tileId, int x, int y, int z) {
    const SoundType& s = g_tileSounds[Tile::tiles[tileId & 0xFF]->soundType];
    playTileSoundAt(s.breakSound, s, x, y, z);
}

static Entity* pickEntityOnViewRay(float range, float maxT, bool mobsOnly) {
    if (!g_level.player) return 0;
    const float DEG2RAD = 3.14159265f / 180.0f;
    float cy = cosf(g_level.player->yRot * DEG2RAD), sy = sinf(g_level.player->yRot * DEG2RAD);
    float cp = cosf(g_level.player->xRot * DEG2RAD), sp = sinf(g_level.player->xRot * DEG2RAD);
    float dx = -cp * sy, dy = sp, dz = cp * cy;

    float px = g_level.player->x, py = g_level.player->y, pz = g_level.player->z;

    static EntityList candidates;
    g_level.getEntities(0, AABB(px - range, py - range, pz - range,
                                px + range, py + range, pz + range), candidates);

    Entity* best = 0;
    float bestT = maxT;
    for (size_t i = 0; i < candidates.size(); i++) {
        Entity* e = candidates[i];
        if (mobsOnly ? !e->isMob() : !e->isPickable()) continue;
        float t;
        if (e->bb.clip(px, py, pz, dx, dy, dz, range, t) && t < bestT) {
            bestT = t; best = e;
        }
    }
    return best;
}

// --- quiet aim help -----------------------------------------------------------
// With no second stick, fights are hard to aim. Two small, unseen helps:
// a swing that just misses a monster still lands if it was close to the
// crosshair, and the view drifts a little toward a monster that is already
// almost centred. Only monsters count, never animals or villagers.
static bool assistAnimal(Entity* e) {
    const int t = e->getEntityTypeId();
    return t == EntityTypes::IdCow || t == EntityTypes::IdPig || t == EntityTypes::IdSheep ||
           t == EntityTypes::IdChicken;
}
static bool assistCandidate(Entity* e) {
    if (!e || !e->isMob() || !e->isAlive()) return false;
    // Farm animals count too, so hunting them is not a chase around the
    // crosshair; villagers, golems, pets and horses never do.
    return MobCategory::baseTypeOf(e->getEntityTypeId()) == EntityTypes::BaseEnemy || assistAnimal(e);
}

// The monster nearest the centre of view within maxCosAngle and range, in
// front of any block (blockT).
static Entity* assistPick(float range, float blockT, float minCos, float* outCos) {
    LocalPlayer* p = g_level.player;
    if (!p) return 0;
    const float DEG2RAD = 3.14159265f / 180.0f;
    float cy = cosf(p->yRot * DEG2RAD), sy = sinf(p->yRot * DEG2RAD);
    float cp = cosf(p->xRot * DEG2RAD), sp = sinf(p->xRot * DEG2RAD);
    float dx = -cp * sy, dy = sp, dz = cp * cy;
    static EntityList near;
    g_level.getEntities(0, AABB(p->x - range, p->y - range, p->z - range,
                                p->x + range, p->y + range, p->z + range), near);
    Entity* best = 0;
    float bestCos = minCos;
    for (size_t i = 0; i < near.size(); i++) {
        Entity* e = near[i];
        if (!assistCandidate(e)) continue;
        const float tx = e->x - p->x, ty = (e->bb.y0 + e->bb.y1) * 0.5f - p->y, tz = e->z - p->z;
        const float d = sqrtf(tx * tx + ty * ty + tz * tz);
        if (d < 0.01f || d > range || d > blockT + 0.5f) continue;
        const float c = (tx * dx + ty * dy + tz * dz) / d;
        if (c > bestCos) { bestCos = c; best = e; }
    }
    if (outCos) *outCos = bestCos;
    return best;
}

void aimAssistTick() {
    LocalPlayer* p = g_level.player;
    if (!p || !p->isAlive() || p->isSleeping()) return;
    extern bool g_invOpen, g_paused;
    extern bool g_tradeOpen;
    if (g_invOpen || g_paused || g_craftOpen || g_chestOpen || g_furnaceOpen || g_enchOpen || g_tradeOpen || g_armorOpen) return;
    const float range = 6.0f;
    BlockHit bh = worldPick(&g_world, p->x, p->y, p->z, p->yRot, p->xRot, range);
    float blockT = range;
    if (bh.hit) {
        float hx = bh.x + bh.clickX - p->x, hy = bh.y + bh.clickY - p->y, hz = bh.z + bh.clickZ - p->z;
        blockT = sqrtf(hx * hx + hy * hy + hz * hz);
    }
    Entity* e = assistPick(range, blockT, 0.94f, 0);   // within about 20 degrees
    if (!e) return;
    // animals: only pull the view while actually fighting (a hit in the last 3 s)
    if (assistAnimal(e) && p->tickCount - p->lastAttackedTick > 60) return;
    const float RAD2DEG = 180.0f / 3.14159265f;
    const float tx = e->x - p->x, ty = (e->bb.y0 + e->bb.y1) * 0.5f - p->y, tz = e->z - p->z;
    const float h = sqrtf(tx * tx + tz * tz);
    const float wantYaw = atan2f(-tx, tz) * RAD2DEG;
    const float wantPitch = atan2f(ty, h) * RAD2DEG;
    float dYaw = wantYaw - p->yRot;
    while (dYaw > 180.0f) dYaw -= 360.0f;
    while (dYaw < -180.0f) dYaw += 360.0f;
    float dPitch = wantPitch - p->xRot;
    float sYaw = dYaw * 0.05f, sPitch = dPitch * 0.03f;
    if (sYaw > 1.0f) sYaw = 1.0f; if (sYaw < -1.0f) sYaw = -1.0f;
    if (sPitch > 0.5f) sPitch = 0.5f; if (sPitch < -0.5f) sPitch = -0.5f;
    p->yRot += sYaw;
    p->xRot += sPitch;
}

static bool breakHangingEntityUnderCrosshair() {
    const float range = 5.0f;

    float blockT = range;
    BlockHit bh = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z, g_level.player->yRot, g_level.player->xRot, range);
    if (bh.hit) {
        float hx = bh.x + bh.clickX, hy = bh.y + bh.clickY, hz = bh.z + bh.clickZ;
        float ddx = hx - g_level.player->x, ddy = hy - g_level.player->y, ddz = hz - g_level.player->z;
        blockT = sqrtf(ddx*ddx + ddy*ddy + ddz*ddz);
    }

    Entity* best = pickEntityOnViewRay(range, blockT, false);
    // a near miss on a monster still counts (about 14 degrees, 4 blocks)
    if (!best) best = assistPick(4.0f, blockT, 0.97f, 0);
    if (best) {

        g_level.player->attack(best);
        playerSwing();
        return true;
    }
    return false;
}

static bool interactMobUnderCrosshair() {
    const float range = 3.0f;
    Entity* best = pickEntityOnViewRay(range, range, true);
    return best ? ((Mob*)best)->playerInteract() : false;
}

static bool interactEntityUnderCrosshair() {
    const float range = 3.0f;
    Entity* best = pickEntityOnViewRay(range, range, false);
    return best ? best->interact() : false;
}

unsigned int g_breakRefuse = 0;
const char*  g_breakRefuseWhy = "";
const char*  g_breakRefuseFirst = "";
unsigned int g_breakRefuseFirstMin = 0;

void breakRefuse(const char* why) {
    g_breakRefuse++;
    g_breakRefuseWhy = why;
    if (!g_breakRefuseFirst[0] && std::strcmp(why, "nohit") != 0) {
        g_breakRefuseFirst = why;
        g_breakRefuseFirstMin = (unsigned int)(nowSeconds() / 60.0f);
    }
}
#define BREAK_REFUSE(w) breakRefuse(w)

static void breakTargetedBlock(const BlockHit& hit) {

    unsigned char brokenId = worldBlock(&g_world, hit.x, hit.y, hit.z);
    unsigned char brokenData = worldData(&g_world, hit.x, hit.y, hit.z);

    if ((brokenId == BLOCK_BEDROCK && hit.y <= 0) ||
        brokenId == BLOCK_INVISIBLE_BEDROCK ||
        !worldReady(&g_world, hit.x, hit.z) ||
        hit.y < 0 || hit.y >= WORLD_H) {
        BREAK_REFUSE(brokenId == BLOCK_INVISIBLE_BEDROCK ? "unloaded" :
                     !worldReady(&g_world, hit.x, hit.z) ? "notready" : "bedrock");
        return;
    }

    {

        ItemInstance* sel = g_level.player->inventory->getSelected();

        bool couldDestroy = true;
        if (!g_gameMode->isCreative() && tileNeedsTool(brokenId, brokenData)) {
            Item* it = (sel && sel->id > 0 && sel->id < 4096) ? Item::items[sel->id] : nullptr;
            couldDestroy = it && it->canDestroySpecial(brokenId);
        }

        particlesDestroyBlock(&g_world, hit.x, hit.y, hit.z, brokenId, brokenData);
        if (!worldSetBlockAndData(&g_world, hit.x, hit.y, hit.z, BLOCK_AIR, 0))
            BREAK_REFUSE("storage");
        playTileBreakSound(brokenId, hit.x, hit.y, hit.z);
        g_level.player->causeFoodExhaustion(0.005f);

        if (!g_gameMode->isCreative() && sel && !sel->isNull() && sel->getItem())
            sel->getItem()->mineBlock(sel, &g_world, brokenId, hit.x, hit.y, hit.z,
                                      g_level.player);
        bool normalDrops = true;
        if (couldDestroy)
            normalDrops = Tile::tiles[brokenId]->playerDestroy(
                              &g_world, hit.x, hit.y, hit.z, brokenData, sel);
        if (couldDestroy && normalDrops)
            worldSpawnResources(&g_world, hit.x, hit.y, hit.z, brokenId, brokenData);
            if (brokenId == BLOCK_STONE) ExtraMobs::stoneBroken(hit.x, hit.y, hit.z);
        if (couldDestroy && !g_gameMode->isCreative()) {
            int xp = 0;
            switch (brokenId) {
                case BLOCK_ORE_COAL:    xp = rand() % 3; break;
                case BLOCK_ORE_DIAMOND: xp = 3 + rand() % 5; break;
                case BLOCK_ORE_LAPIS:   case BLOCK_QUARTZ_ORE: xp = 2 + rand() % 4; break;
                case BLOCK_ORE_REDSTONE: case BLOCK_ORE_REDSTONE_LIT: xp = 1 + rand() % 5; break;
                case BLOCK_MOB_SPAWNER: xp = 15 + rand() % 29; break;
                default: break;
            }
            g_level.player->giveXp(xp);
        }

        if (couldDestroy && brokenId == BLOCK_TOPSNOW && !g_gameMode->isCreative())
            Tile::popResource(hit.x, hit.y, hit.z, ItemInstance(ITEM_SNOWBALL, 1, 0));
        worldNotifyNeighborsChanged(&g_world, hit.x, hit.y, hit.z);

        worldUpdateLights(&g_world);
        worldRebuildAroundNow(&g_world, hit.x, hit.y, hit.z);
    }
}

static unsigned int s_breakCooldownUs = 0;

static bool continueMining(const BlockHit& hit) {
    static unsigned int s_lastUs = 0;
    static float s_digTicks = 0.0f;
    unsigned int now = sceKernelGetSystemTimeLow();

    unsigned char id   = worldBlock(&g_world, hit.x, hit.y, hit.z);
    unsigned char data = worldData(&g_world, hit.x, hit.y, hit.z);

    if (!g_mining.active || hit.x != g_mining.x || hit.y != g_mining.y || hit.z != g_mining.z) {
        g_mining.active = true;
        g_mining.x = hit.x; g_mining.y = hit.y; g_mining.z = hit.z;
        g_mining.progress = 0.0f;
        s_lastUs = now; s_digTicks = 0.0f;
        playerSwing();
        Tile::tiles[id]->attack(&g_world, hit.x, hit.y, hit.z, g_level.player);
    }

    float dt = Tile::tiles[id]->destroySpeed;
    if (id == BLOCK_AIR || dt < 0.0f) {
        BREAK_REFUSE(id == BLOCK_AIR ? "air" :
                     id == BLOCK_INVISIBLE_BEDROCK ? "unloaded" : "unbreakable");
        g_mining.progress = 0.0f; return false;
    }
    if (dt == 0.0f) return true;

    playerSwing();

    ItemInstance* sel = g_level.player->inventory->getSelected();
    Item* it = (sel && sel->id > 0 && sel->id < 4096) ? Item::items[sel->id] : nullptr;
    bool canDestroy = !tileNeedsTool(id, data) || (it && it->canDestroySpecial(id));
    float speed = canDestroy ? (it ? it->getDestroySpeed(id) : 1.0f) : 1.0f;
    if (canDestroy && speed > 1.0f && sel)
        if (int ef = enchLevel(*sel, ENCH_EFFICIENCY)) speed += (float)(ef * ef + 1);

    float perTick = (speed / dt) / (canDestroy ? 30.0f : 100.0f);

    float ticks = (now - s_lastUs) / 50000.0f;
    s_lastUs = now;

    if (s_breakCooldownUs && !timeReached(now, s_breakCooldownUs)) { BREAK_REFUSE("cooldown"); return false; }
    g_mining.progress += perTick * ticks;

    s_digTicks += ticks;
    if (s_digTicks >= 4.0f) {
        s_digTicks -= 4.0f;
        particlesCrackHit(&g_world, hit.x, hit.y, hit.z, id, data, hit.face);
        const SoundType& s = g_tileSounds[Tile::tiles[id]->soundType];
        if (s.stepSound)
            g_level.playSound(hit.x + 0.5f, hit.y + 0.5f, hit.z + 0.5f, s.stepSound,
                              (s.volume + 1.0f) / 8.0f, s.pitch * 0.5f);
    }

    bool done = g_mining.progress >= 1.0f;
    if (done) {
        s_breakCooldownUs = now + 250000;
        if (!s_breakCooldownUs) s_breakCooldownUs = 1;
    }
    return done;
}

static bool sneakBlocksUse(ItemInstance* sel) {
    return g_level.player && g_level.player->isSneaking() && sel && !sel->isNull();
}

static bool placementWouldWork(const ItemInstance* sel, const BlockHit& hit);

bool GameMode::useItemOn(ItemInstance* item, const BlockHit& hit, bool* usedItem) {
    if (usedItem) *usedItem = false;
    unsigned char t = worldBlock(&g_world, hit.x, hit.y, hit.z);

    if (t == BLOCK_INVISIBLE_BEDROCK) return true;

    if (t > 0 && !sneakBlocksUse(item) &&
        Tile::tiles[t]->use(&g_world, hit.x, hit.y, hit.z, g_level.player)) return true;
    if (!item || item->isNull()) return false;
    if (!item->getItem()) return false;

    if (isCreative()) {

        short aux = item->data, count = item->count;
        bool ok = item->useOn(g_level.player, &g_world, hit.x, hit.y, hit.z, hit.face,
                              hit.clickX, hit.clickY, hit.clickZ);
        item->data = aux; item->count = count;
        if (usedItem) *usedItem = ok;
        return ok;
    }
    bool ok = item->useOn(g_level.player, &g_world, hit.x, hit.y, hit.z, hit.face,
                          hit.clickX, hit.clickY, hit.clickZ);
    if (usedItem) *usedItem = ok;
    return ok;
}

static ClickRepeat s_click[2];

static void clickPlacedBlock(bool placed) {
    s_click[1].placed(placed, g_level.player ? g_level.player->x : 0.0f,
                              g_level.player ? g_level.player->y : 0.0f,
                              g_level.player ? g_level.player->z : 0.0f);
}

static unsigned int autoRepeatClicks(unsigned int pressed, unsigned int held) {
    const unsigned int kMask[2] = { PSP_CTRL_RTRIGGER, PSP_CTRL_LTRIGGER };
    unsigned int now = sceKernelGetSystemTimeLow();
    LocalPlayer* p = g_level.player;
    unsigned int out = 0;
    for (int b = 0; b < 2; b++) {
        if (!(held & kMask[b]))  { s_click[b].release(); continue; }
        if (pressed & kMask[b])  { s_click[b].pressed(now); continue; }
        if (p && p->isSleeping()) continue;
        if (p && s_click[b].repeatDue(now, p->x, p->y, p->z)) out |= kMask[b];
    }
    return out;
}

// Eye of Ender: into an empty portal frame under the crosshair, otherwise
// thrown so it floats off towards the nearest portal room.
static bool lookingAtEmptyFrame(LocalPlayer* pl, BlockHit* out) {
    BlockHit bh = worldPick(&g_world, pl->x, pl->y, pl->z, pl->yRot, pl->xRot, 5.0f);
    if (!bh.hit || worldBlock(&g_world, bh.x, bh.y, bh.z) != BLOCK_END_PORTAL_FRAME) return false;
    if (worldData(&g_world, bh.x, bh.y, bh.z) & 4) return false;
    if (out) *out = bh;
    return true;
}

static bool useEyeOfEnder(LocalPlayer* pl) {
    BlockHit bh;
    if (lookingAtEmptyFrame(pl, &bh)) {
        worldSetBlockAndData(&g_world, bh.x, bh.y, bh.z, BLOCK_END_PORTAL_FRAME,
                             worldData(&g_world, bh.x, bh.y, bh.z) | 4);
        worldRebuildAroundNow(&g_world, bh.x, bh.y, bh.z);
        g_level.playSound(pl, "random.pop", 0.6f, 0.6f);
        if (endPortalTryActivate(&g_world, bh.x, bh.y, bh.z)) {
            g_level.playSound(pl, "random.explode", 0.8f, 0.6f);
            hudChatMessage("The End Portal has opened!");
        }
        return true;
    }
    if (g_dimension != DIM_OVERWORLD) return false;
    int sx, sz;
    strongholdNearest(worldGenSeed(), pl->x, pl->z, &sx, &sz);
    float dx = sx + 0.5f - pl->x, dz = sz + 0.5f - pl->z;
    const float d = sqrtf(dx * dx + dz * dz);
    Throwable* t = new Throwable(&g_level, pl->x, pl->y, pl->z, pl->yRot, pl->xRot,
                                 EntityTypes::IdEyeSignal);
    if (!t) return false;
    if (d > 0.01f) { dx /= d; dz /= d; }
    const bool close = d < 12.0f;               // right above it: the eye dives down
    const float sp = close ? d / 50.0f : 0.25f;
    t->xd = dx * sp; t->zd = dz * sp; t->yd = close ? -0.35f : 0.35f;
    g_level.addEntity(t);
    g_level.playSound(pl, "mob.endereye.launch", 1.0f, 1.0f);
    g_level.playSound(pl, "mob.endermen.portal", 0.6f, 1.2f);
    return true;
}

Villager* gameModeVillagerAhead() {
    if (!g_level.player) return 0;
    Entity* v = pickEntityOnViewRay(3.0f, 3.0f, true);
    return (v && v->getEntityTypeId() == EntityTypes::IdVillager && !v->removed) ? (Villager*)v : 0;
}

void GameMode::handleInput(unsigned int pressed, unsigned int held) {

    if (!g_level.player) return;

    // looking at a villager: say how to trade (again after half a minute)
    if (g_worldBuilt && !g_level.player->riding) {
        static int s_tradeTip = -100000;
        const int now = g_level.player->tickCount;
        if (now - s_tradeTip > 600 && gameModeVillagerAhead()) {
            hudChatMessage("Press START to trade with the villager");
            s_tradeTip = now;
        } else if (now < s_tradeTip) s_tradeTip = -100000;   // new world
    }

    // START while looking at a villager opens its trades (instead of jumping)
    if (g_worldBuilt && (pressed & PSP_CTRL_START) && !g_level.player->riding) {
        if (Villager* v = gameModeVillagerAhead()) {
            v->playerInteract();
            return;
        }
    }

    if (g_worldBuilt) pressed |= autoRepeatClicks(pressed, held);

    if (g_worldBuilt && g_level.player->isUsingItem()) {
        if (!(held & PSP_CTRL_LTRIGGER)) g_level.player->releaseUsingItem();
        pressed &= ~(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER);
        held    &= ~(PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER);
    }

    if (g_worldBuilt) {
        ItemInstance* sel = g_level.player->inventory->getSelected();
        if (sel && (sel->id == ITEM_ENDER_PEARL || sel->id == ITEM_EYE_OF_ENDER)) {
            if ((pressed & PSP_CTRL_LTRIGGER) && !g_useItemDelay) {
                g_useItemDelay = USE_ITEM_DELAY_TICKS;
                LocalPlayer* pl = g_level.player;
                bool used = false;
                if (sel->id == ITEM_EYE_OF_ENDER) used = useEyeOfEnder(pl);
                else {
                    g_level.addEntity(new Throwable(&g_level, pl->x, pl->y, pl->z,
                                                    pl->yRot, pl->xRot, EntityTypes::IdEnderPearl));
                    g_level.playSound(pl, "random.bow", 0.5f, 0.4f);
                    used = true;
                }
                if (used) {
                    playerSwing();
                    if (!isCreative()) pl->inventory->consumeSelected();
                }
            }
            pressed &= ~PSP_CTRL_LTRIGGER;
        }
        else if (sel && (sel->id == ITEM_SNOWBALL || sel->id == ITEM_EGG)) {
            if ((pressed & PSP_CTRL_LTRIGGER) && !g_useItemDelay) {
                g_useItemDelay = USE_ITEM_DELAY_TICKS;
                int type = (sel->id == ITEM_EGG) ? EntityTypes::IdThrownEgg
                                                 : EntityTypes::IdSnowball;
                g_level.addEntity(new Throwable(&g_level,
                    g_level.player->x, g_level.player->y, g_level.player->z,
                    g_level.player->yRot, g_level.player->xRot, type));
                playerSwing();

                g_level.playSound(g_level.player, "random.bow", 0.5f,
                                  (sel->id == ITEM_EGG ? 0.5f : 0.4f) /
                                  ((rand() / (float)RAND_MAX) * 0.4f + 0.8f));

                if (!isCreative()) g_level.player->inventory->consumeSelected();
            }
            pressed &= ~PSP_CTRL_LTRIGGER;
        }

        else if (sel && sel->id == ITEM_CAMERA) {
            if ((pressed & PSP_CTRL_LTRIGGER) && !g_useItemDelay) {
                g_useItemDelay = USE_ITEM_DELAY_TICKS;

                Mob* near = nearbyTripodCamera();
                if (near) {

                    if (!near->playerInteract())
                        hudChatMessage("There's already a camera here. Hold paper to take a picture.");
                } else if (countTripodCameras() >= MAX_TRIPOD_CAMERAS) {

                    hudChatMessage("Can't place the camera. The maximum number of "
                                   "cameras in a world has been reached.");
                } else {
                    g_level.addEntity(new TripodCamera(&g_level,
                        g_level.player->x, g_level.player->y, g_level.player->z,
                        g_level.player->yRot, g_level.player->xRot));

                    g_level.player->inventory->consumeSelected();
                }
                playerSwing();
            }
            pressed &= ~PSP_CTRL_LTRIGGER;
        }

        else if (sel && sel->id == ITEM_PAPER) {
            if ((pressed & PSP_CTRL_LTRIGGER) && !g_useItemDelay) {
                g_useItemDelay = USE_ITEM_DELAY_TICKS;
                bool handled = interactMobUnderCrosshair();
                if (!handled) {
                    Mob* near = nearbyTripodCamera();
                    if (near) handled = near->playerInteract();
                }
                if (handled) playerSwing();
            }
            pressed &= ~PSP_CTRL_LTRIGGER;
        }
    }

    if ((held & PSP_CTRL_RTRIGGER) && (!g_worldBuilt || !g_gameMode))
        BREAK_REFUSE(!g_worldBuilt ? "notbuilt" : "nomode");
    if (g_worldBuilt && g_gameMode && !g_gameMode->isCreative()) {
        ItemInstance* mineSel = g_level.player->inventory->getSelected();
        bool bow = mineSel && mineSel->id == ITEM_BOW;
        if ((held & PSP_CTRL_RTRIGGER) && bow) BREAK_REFUSE("bow");
        if ((held & PSP_CTRL_RTRIGGER) && !bow) {
            BlockHit hit = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z,
                                     g_level.player->yRot, g_level.player->xRot, 5.0f);
            if (hit.hit && continueMining(hit)) {
                breakTargetedBlock(hit);
                g_mining.active = false;
                g_mining.progress = 0.0f;
            } else if (!hit.hit) {
                BREAK_REFUSE("nohit");
                g_mining.active = false;
                g_mining.progress = 0.0f;
            }
        } else {
            g_mining.active = false;
            g_mining.progress = 0.0f;
        }
    }

    if (g_worldBuilt && (pressed & (PSP_CTRL_RTRIGGER | PSP_CTRL_LTRIGGER))) {

        if ((pressed & PSP_CTRL_RTRIGGER) && breakHangingEntityUnderCrosshair()) {
            BREAK_REFUSE("painting");
            return;
        }

        if ((pressed & PSP_CTRL_LTRIGGER) && interactMobUnderCrosshair()) {
            playerSwing();
            return;
        }

        if ((pressed & PSP_CTRL_LTRIGGER) && interactEntityUnderCrosshair()) {
            playerSwing();
            return;
        }
        if (pressed & PSP_CTRL_RTRIGGER) {
            playerSwing();
        }

        ItemInstance* held = g_level.player->inventory->getSelected();
        bool clipLiquids = (pressed & PSP_CTRL_LTRIGGER) && held && held->getItem() &&
                           held->getItem()->isLiquidClipItem(held->data);
        BlockHit hit = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z, g_level.player->yRot, g_level.player->xRot, 5.0f, clipLiquids);
        if (!hit.hit && (pressed & PSP_CTRL_RTRIGGER)) BREAK_REFUSE("nohit");
        if (hit.hit) {
            if (pressed & PSP_CTRL_RTRIGGER) {

                bool putOut = fireExtinguishAt(&g_world, hit.x, hit.y, hit.z, hit.face);

                if (putOut) BREAK_REFUSE("fire");
                if (g_gameMode->isCreative() && !putOut) breakTargetedBlock(hit);
            } else {

                bool placedBlock = false;
                bool consumed = g_gameMode->useItemOn(g_level.player->inventory->getSelected(),
                                                      hit, &placedBlock);

                clickPlacedBlock(g_gameMode->isCreative() && placedBlock);
                if (consumed) {
                    playerSwing();
                    return;
                }
            }
        }

        if (pressed & PSP_CTRL_LTRIGGER) {
            ItemInstance* sel = g_level.player->inventory->getSelected();
            if (sel && !sel->isNull() && sel->getItem()) {

                const int count = sel->count, id = sel->id, aux = sel->data;
                sel->getItem()->use(sel, g_level.player, &g_world);
                if (sel->count != count || sel->id != id || sel->data != aux)
                    itemHandItemUsed();
            }
        }
    }
}

GameMode* g_gameMode = 0;

void gameModeInit(int gameType) {
    delete g_gameMode;
    bool creative = (gameType == 1);
    g_gameMode = creative ? (GameMode*)new CreativeMode()
                          : (GameMode*)new SurvivalMode();

    g_level.player->inventory->reinit(creative);
}
void gameModeShutdown() {
    delete g_gameMode; g_gameMode = 0;

    s_breakCooldownUs = 0;
    s_click[0].release();
    s_click[1].release();
}

void gameModeHandleInput(unsigned int pressed, unsigned int held) {
    if (g_gameMode) g_gameMode->handleInput(pressed, held);
}

static bool isUsableBlockId(unsigned char id) {
    if (isDoor(id) || isTrapdoor(id) || isFenceGate(id) || isSign(id)) return true;
    switch (id) {
        case BLOCK_CRAFTING_TABLE: case BLOCK_STONECUTTER:
        case BLOCK_FURNACE:        case BLOCK_FURNACE_LIT:
        case BLOCK_CHEST:          case BLOCK_ENCHANT_TABLE:
            return true;
        default:
            return false;
    }
}

static bool placementWouldWork(const ItemInstance* sel, const BlockHit& hit) {
    if (!sel) return false;
    Item* it = sel->getItem();
    if (!it) return false;

    if (it->plantedTileId())
        return hit.face == F_TOP &&
               worldBlock(&g_world, hit.x, hit.y, hit.z) == BLOCK_FARMLAND &&
               worldBlock(&g_world, hit.x, hit.y + 1, hit.z) == BLOCK_AIR;
    const short tile = it->placedTileId();
    if (!tile) return true;
    int nx = hit.x, ny = hit.y, nz = hit.z;
    if (!isReplaceable(worldBlock(&g_world, nx, ny, nz))) {
        nx += kFaceNeighbor[hit.face][0];
        ny += kFaceNeighbor[hit.face][1];
        nz += kFaceNeighbor[hit.face][2];
    }

    return tileMayPlace(&g_world, (unsigned char)tile, nx, ny, nz, hit.face, sel->data);
}

CrosshairTarget gameModeCrosshairTarget() {
    CrosshairTarget t = { 0, 0 };
    if (!g_worldBuilt || !g_level.player) return t;

    ItemInstance* sel = g_level.player->inventory->getSelected();
    if (g_level.player->isUsingItem()) { t.useLabel = "Release"; return t; }
    if (sel && sel->id == ITEM_BOW && BowItem::hasArrow(g_level.player)) {
        t.useLabel = "Draw";
    }

    if (sel && sel->getItem() && sel->getItem()->isFood() && g_gameMode &&
        !g_gameMode->isCreative() &&
        g_level.player->health < g_level.player->getMaxHealth()) {
        t.useLabel = "Eat";
        return t;
    }

    if (sel && (sel->id == ITEM_EGG || sel->id == ITEM_SNOWBALL)) {
        t.useLabel = "Throw";
        return t;
    }
    if (sel && sel->id == ITEM_EYE_OF_ENDER) {
        t.useLabel = lookingAtEmptyFrame(g_level.player, 0) ? "Place" : "Throw";
        return t;
    }
    if (sel && sel->id == ITEM_ENDER_PEARL) { t.useLabel = "Throw"; return t; }

    if (sel && sel->id == ITEM_CAMERA) {

        t.useLabel = !nearbyTripodCamera() ? "Place"
                   : (g_gameMode && g_gameMode->isCreative()) ? "Take Picture" : 0;
        return t;
    }

    if (sel && sel->id == ITEM_PAPER) {
        t.useLabel = nearbyTripodCamera() ? "Take Picture" : 0;
        return t;
    }

    {
        Entity* v = pickEntityOnViewRay(3.0f, 3.0f, true);
        if (v && v->getEntityTypeId() == EntityTypes::IdVillager) { t.useLabel = "Trade"; return t; }
    }

    if (sel) {
        Entity* m = pickEntityOnViewRay(3.0f, 3.0f, true);
        switch (m ? m->getEntityTypeId() : 0) {
            case EntityTypes::IdCreeper:
                if (sel->id == ITEM_FLINT_AND_STEEL) t.useLabel = "Ignite";
                break;
            case EntityTypes::IdSheep: {
                Sheep* s = (Sheep*)m;
                if (s->isBaby()) break;
                if (sel->id == ITEM_BONEMEAL)              t.useLabel = "Dye";
                else if (sel->id == ITEM_SHEARS && !s->isSheared()) t.useLabel = "Shear";
                break;
            }
            case EntityTypes::IdCow:
                if (sel->id == ITEM_BUCKET && sel->data == BUCKET_EMPTY &&
                    !g_level.player->inventory->isCreative() && ((Cow*)m)->canBeMilked())
                    t.useLabel = "Milk";
                break;
        }
        if (t.useLabel) return t;
    }

    {
        Entity* e = pickEntityOnViewRay(3.0f, 3.0f, false);
        if (e && e->getEntityTypeId() == EntityTypes::IdMinecart && !e->rider) {
            t.useLabel = "Ride";
            return t;
        }
    }

    if (sel && sel->id == ITEM_BUCKET && sel->data == BUCKET_EMPTY) {
        BlockHit lh = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z,
                                g_level.player->yRot, g_level.player->xRot, 5.0f, true);
        if (lh.hit) {
            unsigned char lid = worldBlock(&g_world, lh.x, lh.y, lh.z);

            bool room = g_level.player->inventory->getFreeSlot() >= 0 ||
                        sel->count == 1 || g_level.player->inventory->isCreative();
            if (isLiquidId(lid) && worldData(&g_world, lh.x, lh.y, lh.z) == 0 && room)
                t.useLabel = "Collect";
        }
    }

    BlockHit hit = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z,
                             g_level.player->yRot, g_level.player->xRot, 5.0f);
    if (!hit.hit) return t;
    unsigned char id = worldBlock(&g_world, hit.x, hit.y, hit.z);

    if (id == BLOCK_INVISIBLE_BEDROCK) return t;

    t.breakLabel = Tile::tiles[id]->isShearable(sel) ? "Shear" : "Mine";

    if (!t.useLabel) {

        if (sel && sel->id == ITEM_BONEMEAL && sel->data == DYE_WHITE &&
            (id == BLOCK_SAPLING || isCropTile(id) || isStemTile(id) ||
             id == BLOCK_GRASS   || id == BLOCK_REEDS))                t.useLabel = "Grow";
        else if (id == BLOCK_TNT && sel && sel->id == ITEM_FLINT_AND_STEEL) t.useLabel = "Ignite";

        else if (sel && sel->id == ITEM_FLINT_AND_STEEL &&
                 worldBlock(&g_world, hit.x + kFaceNeighbor[hit.face][0],
                                      hit.y + kFaceNeighbor[hit.face][1],
                                      hit.z + kFaceNeighbor[hit.face][2]) == BLOCK_AIR &&
                 fireMayPlace(&g_world, hit.x + kFaceNeighbor[hit.face][0],
                                        hit.y + kFaceNeighbor[hit.face][1],
                                        hit.z + kFaceNeighbor[hit.face][2]))
                                                                       t.useLabel = "Ignite";

        else if (id == BLOCK_BED && !sneakBlocksUse(sel))               t.useLabel = "Sleep";
        else if (id == BLOCK_NETHER_REACTOR && !sneakBlocksUse(sel))    t.useLabel = "Activate";
        else if (isUsableBlockId(id) && !sneakBlocksUse(sel))           t.useLabel = "Use";

        else if (sel && sel->id == ITEM_BUCKET && sel->data != BUCKET_MILK) {
            const int px = hit.x + kFaceNeighbor[hit.face][0];
            const int py = hit.y + kFaceNeighbor[hit.face][1];
            const int pz = hit.z + kFaceNeighbor[hit.face][2];
            const unsigned char at = worldBlock(&g_world, px, py, pz);
            if ((at == BLOCK_AIR || !materialOf(at).isSolid()) && !liquidStopsWater(at))
                t.useLabel = "Empty";
        }

        else if (sel && sel->id == ITEM_PAINTING)                      t.useLabel = "Hang";

        else if (sel && sel->getItem() && sel->getItem()->isHoe() && hit.face != F_DOWN &&
                 (id == BLOCK_GRASS || id == BLOCK_DIRT) &&
                 worldBlock(&g_world, hit.x, hit.y + 1, hit.z) == BLOCK_AIR)
                                                                       t.useLabel = "Till";
        else if (sel && (sel->id == BLOCK_SAPLING || sel->id == BLOCK_FLOWER ||
                         sel->id == BLOCK_ROSE || sel->id == BLOCK_MUSHROOM_BROWN ||
                         sel->id == BLOCK_MUSHROOM_RED || sel->id == BLOCK_TALLGRASS ||
                         sel->id == BLOCK_CACTUS || sel->id == ITEM_REEDS ||
                         (sel->getItem() && sel->getItem()->plantedTileId())) &&
                 placementWouldWork(sel, hit))                         t.useLabel = "Plant";

        else if (sel && ((sel->getItem() && sel->getItem()->placesTile()) ||
                         sel->id == ITEM_SPAWN_EGG) &&
                 placementWouldWork(sel, hit))                         t.useLabel = "Place";
    }
    return t;
}
