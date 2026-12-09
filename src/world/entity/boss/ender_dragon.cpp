// Ender Dragon and End Crystal, after Java Edition 1.8 (EntityDragon,
// EntityEnderCrystal): the same flight steering, ring buffer for the neck and
// tail, crystal healing, wing knockback, head bite and the 200 tick death that
// opens the exit portal.
#include "world/entity/boss/ender_dragon.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/dimension.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/particle.h"
#include "client/achievement/achievements.h"
#include "client/player/player_state.h"
#include "nbt/compound_tag.h"
#include <math.h>
#include <stdlib.h>

extern World g_world;
extern Level g_level;
void endPillar(long seed, int i, int* x, int* z, int* radius, int* height);
void endPillarOld(long seed, int i, int* x, int* z, int* radius, int* height);
bool endPillarCovers(int dx, int dz, int r);
long worldGenSeed();

int g_endFlags = 0;

static const float PIF = 3.14159265f;
static const float D2R = PIF / 180.0f;

static float wrapDeg(float a) {
    while (a >= 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}
static float frand() { return (float)rand() / (float)RAND_MAX; }

static Entity* entityById(int id) {
    if (id <= 0) return 0;
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (e && !e->removed && e->entityId == id) return e;
    }
    return 0;
}

// --- End Crystal --------------------------------------------------------------

EnderCrystal::EnderCrystal(Level* level) : Entity(level) {
    setSize(2.0f, 2.0f);
    heightOffset = 0.0f;
    blocksBuilding = true;
    entityRendererId = ER_ENDERCRYSTAL_RENDERER;
    innerRotation = rand() % 100000;
    fireImmune = true;
}

int EnderCrystal::getEntityTypeId() const { return EntityTypes::IdEnderCrystal; }

void EnderCrystal::tick() {
    xo = xOld = x; yo = yOld = y; zo = zOld = z;
    tickCount++;
    innerRotation++;
    // keeps the fire burning under it (Java does the same in the End)
    if (g_dimension == DIM_END) {
        const int bx = (int)floorf(x), by = (int)floorf(y), bz = (int)floorf(z);
        if (worldBlock(&g_world, bx, by, bz) == BLOCK_AIR &&
            worldBlock(&g_world, bx, by - 1, bz) == BLOCK_BEDROCK)
            worldSetBlockAndData(&g_world, bx, by, bz, BLOCK_FIRE, 0);
    }
}

bool EnderCrystal::hurt(Entity* , int ) {
    if (removed) return false;
    remove();
    worldExplode(level->w, x, y, z, 4.7f, false);   // Java power 6, this port's scale
    return true;
}

// --- Ender Dragon -------------------------------------------------------------

// The exit fountain in the middle of the island (Java 1.9+): a bedrock bowl
// with a four-high pillar the dragon rests on. Empty while the dragon lives,
// filled with portal blocks (and the egg on top) once it dies. Returns false
// when the middle of the island is not there to build on.
static int fountainBase() {
    int top = WORLD_H - 3;
    for (;;) {
        if (top <= 1) return -1;
        const unsigned char b = worldBlock(&g_world, 0, top, 0);
        if (b != BLOCK_AIR && b != BLOCK_END_PORTAL && b != BLOCK_TORCH && b != BLOCK_FIRE &&
            b != BLOCK_DRAGON_EGG) break;
        top--;
    }
    if (worldBlock(&g_world, 0, top, 0) == BLOCK_BEDROCK) {
        // an existing fountain: the pillar runs down into the bowl floor
        while (top > 1 && worldBlock(&g_world, 0, top - 1, 0) == BLOCK_BEDROCK) top--;
        return top + 1;
    }
    return top + 1;
}

static bool endFountain(bool active) {
    const int py = fountainBase();
    if (py < 2) return false;
    for (int j = -1; j <= 32 && py + j < WORLD_H; j++)
        for (int k = -4; k <= 4; k++)
            for (int l = -4; l <= 4; l++) {
                const int d = k * k + l * l;
                if (d > 12) continue;
                unsigned char b;
                if (j < 0)       { if (d > 6) continue; b = BLOCK_BEDROCK; }
                else if (j > 0)  b = BLOCK_AIR;
                else             b = d > 6 ? BLOCK_BEDROCK : (active ? BLOCK_END_PORTAL : BLOCK_AIR);
                worldSetBlockAndData(&g_world, k, py + j, l, b, 0);
            }
    for (int j = 0; j <= 3; j++) worldSetBlockAndData(&g_world, 0, py + j, 0, BLOCK_BEDROCK, 0);
    worldSetBlockAndData(&g_world,  1, py + 2,  0, BLOCK_TORCH, 1);
    worldSetBlockAndData(&g_world, -1, py + 2,  0, BLOCK_TORCH, 2);
    worldSetBlockAndData(&g_world,  0, py + 2,  1, BLOCK_TORCH, 3);
    worldSetBlockAndData(&g_world,  0, py + 2, -1, BLOCK_TORCH, 4);
    if (active) worldSetBlockAndData(&g_world, 0, py + 4, 0, BLOCK_DRAGON_EGG, 0);
    return true;
}

EnderDragon::EnderDragon(Level* level)
:   Mob(level), animTime(0), oAnimTime(0), deathTicks(0), healingCrystalId(0),
    beamX(0), beamY(0), beamZ(0), ringIdx(-1), targetX(0), targetY(80), targetZ(0),
    chasePlayer(false), forceNewTarget(false), randomYawVelocity(0), growlTime(200),
    perchState(0), perchTime(0), perchCooldown(500 + rand() % 400), perchY(64) {
    setSize(9.0f, 5.0f);
    heightOffset = 0.0f;
    entityRendererId = ER_ENDERDRAGON_RENDERER;
    fireImmune = true;
    noPhysics = true;
    health = getMaxHealth();
    for (int i = 0; i < 64; i++) { ring[i][0] = 0; ring[i][1] = 0; }
}

int EnderDragon::getEntityTypeId() const { return EntityTypes::IdEnderDragon; }

void EnderDragon::latencyPos(int step, float a, float out[2]) const {
    if (health <= 0) a = 0.0f;
    a = 1.0f - a;
    const int j = (ringIdx - step) & 63, k = (ringIdx - step - 1) & 63;
    float d0 = ring[j][0];
    out[0] = d0 + wrapDeg(ring[k][0] - d0) * a;
    d0 = ring[j][1];
    out[1] = d0 + (ring[k][1] - d0) * a;
}

// Sounds the whole island should hear (Java plays them at volume 5).
void EnderDragon::sound(const char* name, float volume, float pitch) {
    LocalPlayer* p = level->player;
    if (!p) return;
    const float dx = x - p->x, dy = y - p->y, dz = z - p->z;
    float v = volume * (1.0f - sqrtf(dx * dx + dy * dy + dz * dz) / 150.0f);
    if (v <= 0.05f) return;
    if (v > 1.0f) v = 1.0f;
    level->playSound(p->x, p->y, p->z, name, v, pitch);
}

void EnderDragon::headPos(float* hx, float* hy, float* hz) const {
    const float r = yRot * D2R;
    *hx = x + sinf(r) * 6.0f;
    *hy = y + 2.5f;
    *hz = z - cosf(r) * 6.0f;
}

// The hit box follows the body and head (Java uses several part entities).
void EnderDragon::setDragonBB() {
    const float r = yRot * D2R;
    const float cx = x + sinf(r) * 2.0f, cz = z - cosf(r) * 2.0f;
    bb.set(AABB(cx - 4.5f, y + 0.5f, cz - 4.5f, cx + 4.5f, y + 5.0f, cz + 4.5f));
}

void EnderDragon::newTarget() {
    forceNewTarget = false;
    // it only circles the island and rests; it never turns to dive at the player
    chasePlayer = false;
    for (int tries = 0; tries < 20; tries++) {
        targetX = frand() * 120.0f - 60.0f;
        targetY = 62.0f + frand() * 50.0f;
        targetZ = frand() * 120.0f - 60.0f;
        const float dx = x - targetX, dy = y - targetY, dz = z - targetZ;
        if (dx * dx + dy * dy + dz * dz > 100.0f) break;
    }
}

void EnderDragon::tick() {
    xOld = x; yOld = y; zOld = z;
    Entity::baseTick();
    if (hurtTime > 0) hurtTime--;
    if (invulnerableTime > 0) invulnerableTime--;
    yBodyRotO = yBodyRot;
    yHeadRotO = yHeadRot;
    if (health <= 0) { deathStep(); return; }
    aiStep();
}

void EnderDragon::aiStep() {
    // wing beat sound once per flap
    const float c0 = cosf(oAnimTime * PIF * 2.0f), c1 = cosf(animTime * PIF * 2.0f);
    if (c0 <= -0.3f && c1 >= -0.3f) sound("mob.enderdragon.wings", 1.0f, 0.8f + frand() * 0.3f);
    if (--growlTime <= 0) { growlTime = 160 + rand() % 400; sound("mob.enderdragon.growl", 1.0f, 0.8f + frand() * 0.4f); }

    oAnimTime = animTime;
    float f = 0.2f / (sqrtf(xd * xd + zd * zd) * 10.0f + 1.0f);
    f *= powf(2.0f, yd);
    animTime += f;
    yRot = wrapDeg(yRot);

    if (ringIdx < 0) for (int i = 0; i < 64; i++) { ring[i][0] = yRot; ring[i][1] = y; }
    if (++ringIdx == 64) ringIdx = 0;
    ring[ringIdx][0] = yRot; ring[ringIdx][1] = y;

    LocalPlayer* p = level->player;

    // the empty fountain stands in the middle while the dragon lives (worlds
    // made before it was generated get it once the middle is loaded)
    if (g_dimension == DIM_END && tickCount % 100 == 1 && level->isLoadedAt(0.5f, 0.5f)) {
        bool have = false, ground = false;
        for (int y = 10; y < WORLD_H && !have; y++) {
            const unsigned char b = worldBlock(&g_world, 0, y, 0);
            if (b == BLOCK_BEDROCK) have = true;
            else if (b != BLOCK_AIR) ground = true;
        }
        if (!have && ground) endFountain(false);
    }

    // resting: settles on the middle of the island, flaps slowly, turns to face
    // the player and stays a good while before it flies off again
    if (perchState == 0 && --perchCooldown <= 0 && !startPerch()) perchCooldown = 100;
    if (perchState == 2) {
        animTime += 0.02f;
        xd = xd * 0.6f + (0.5f - x) * 0.02f;
        zd = zd * 0.6f + (0.5f - z) * 0.02f;
        yd = (perchY - y) * 0.1f;
        if (p && p->isAlive()) {
            const float want = 180.0f - atan2f(p->x - x, p->z - z) * 180.0f / PIF;
            float t = wrapDeg(want - yRot);
            if (t > 3.0f) t = 3.0f;
            if (t < -3.0f) t = -3.0f;
            yRot = wrapDeg(yRot + t);
        }
        x += xd; y += yd; z += zd;
        if (--perchTime <= 0) {
            perchState = 0;
            perchCooldown = 700 + rand() % 600;
            yd = 0.4f;
            forceNewTarget = true;
            chasePlayer = false;
        }
        yBodyRot = yHeadRot = yRot;
        setDragonBB();
        updateCrystal();
        if (hurtTime == 0) touchPlayer();
        return;
    }
    if (perchState == 1) {
        chasePlayer = false;
        targetX = 0.5f; targetY = perchY + 4.0f; targetZ = 0.5f;
        const float cx = x - 0.5f, cz = z - 0.5f;
        if (cx * cx + cz * cz < 12.0f * 12.0f && fabsf(y - targetY) < 10.0f) {
            perchState = 2;
            perchTime = 400 + rand() % 200;    // 20 to 30 seconds
        }
    }

    if (chasePlayer && (!p || !p->isAlive() || g_dimension != DIM_END)) { chasePlayer = false; forceNewTarget = true; }
    float dX = targetX - x, dY = targetY - y, dZ = targetZ - z;
    const float dist2 = dX * dX + dY * dY + dZ * dZ;
    if (chasePlayer) {
        targetX = p->x; targetZ = p->z;
        const float hx = targetX - x, hz = targetZ - z;
        float up = 0.4f + sqrtf(hx * hx + hz * hz) / 80.0f - 1.0f;
        if (up > 10.0f) up = 10.0f;
        targetY = (p->y - PLAYER_EYE) + up;
    } else {
        targetX += (frand() - 0.5f) * 2.0f;   // Java: nextGaussian() * 2
        targetZ += (frand() - 0.5f) * 2.0f;
    }
    if (perchState == 0 && (forceNewTarget || dist2 < 100.0f || dist2 > 22500.0f)) newTarget();

    dX = targetX - x; dY = targetY - y; dZ = targetZ - z;
    float hd = sqrtf(dX * dX + dZ * dZ);
    float climb = hd > 0.001f ? dY / hd : 0.0f;
    if (climb < -0.6f) climb = -0.6f;
    if (climb > 0.6f) climb = 0.6f;
    yd += climb * 0.1f;

    yRot = wrapDeg(yRot);
    const float want = 180.0f - atan2f(dX, dZ) * 180.0f / PIF;
    float turn = wrapDeg(want - yRot);
    if (turn > 50.0f) turn = 50.0f;
    if (turn < -50.0f) turn = -50.0f;

    float tl = sqrtf(dX * dX + dY * dY + dZ * dZ);
    float tx = 0, ty = 0, tz = 0;
    if (tl > 1e-4f) { tx = dX / tl; ty = dY / tl; tz = dZ / tl; }
    const float yr = yRot * D2R;
    float hx = sinf(yr), hy = yd, hz = -cosf(yr);
    float hl = sqrtf(hx * hx + hy * hy + hz * hz);
    hx /= hl; hy /= hl; hz /= hl;
    float facing = (hx * tx + hy * ty + hz * tz + 0.5f) / 1.5f;
    if (facing < 0.0f) facing = 0.0f;

    randomYawVelocity *= 0.8f;
    const float sp = sqrtf(xd * xd + zd * zd) + 1.0f;
    float sp2 = sp; if (sp2 > 40.0f) sp2 = 40.0f;
    randomYawVelocity += turn * (0.7f / sp2 / sp);
    yRot += randomYawVelocity * 0.1f;

    const float f6 = 2.0f / (sp2 + 1.0f);
    const float acc = 0.06f * (facing * f6 + (1.0f - f6));
    const float r2 = yRot * D2R;
    xd += acc * sinf(r2);
    zd -= acc * cosf(r2);

    x += xd; y += yd; z += zd;
    if (y < 8.0f) { y = 8.0f; if (yd < 0) yd = 0; forceNewTarget = true; }
    if (y > WORLD_H - 4) { y = (float)(WORLD_H - 4); if (yd > 0) yd = 0; }

    float ml = sqrtf(xd * xd + yd * yd + zd * zd);
    float slow = 0.8f;
    if (ml > 1e-5f) slow = 0.8f + 0.15f * (((xd * hx + yd * hy + zd * hz) / ml + 1.0f) / 2.0f);
    xd *= slow; zd *= slow; yd *= 0.91f;

    yBodyRot = yHeadRot = yRot;
    setDragonBB();
    updateCrystal();
    if (hurtTime == 0) touchPlayer();
}

void EnderDragon::updateCrystal() {
    if (healingCrystalId) {
        Entity* c = entityById(healingCrystalId);
        if (!c) {
            // its crystal blew up while healing: Java hurts the head for 10
            healingCrystalId = 0;
            Mob::hurt(0, 10);
        } else {
            beamX = c->x; beamY = c->y; beamZ = c->z;
            if (tickCount % 10 == 0 && health < getMaxHealth()) health++;
        }
    }
    if (rand() % 10 == 0) {
        static EntityList found;
        level->getEntitiesOfType(EntityTypes::IdEnderCrystal,
                                 AABB(x - 32, y - 32, z - 32, x + 32, y + 32, z + 32), found);
        Entity* best = 0; float bd = 1e30f;
        for (size_t i = 0; i < found.size(); i++) {
            Entity* c = found[i];
            if (c->removed) continue;
            const float d = c->distanceToSqr(this);
            if (d < bd) { bd = d; best = c; }
        }
        healingCrystalId = best ? best->entityId : 0;
        if (best) { beamX = best->x; beamY = best->y; beamZ = best->z; }
    }
}

// The head bites for 10 (no wing knockback: it threw the player off the island).
void EnderDragon::touchPlayer() {
    LocalPlayer* p = level->player;
    if (!p || !p->isAlive()) return;
    const float feet = p->y - PLAYER_EYE;
    float hx, hy, hz;
    headPos(&hx, &hy, &hz);
    const float ex = p->x - hx, ey = (feet + 0.9f) - hy, ez = p->z - hz;
    if (ex * ex + ey * ey + ez * ez < 4.0f * 4.0f) p->hurt(this, 10);
}

bool EnderDragon::hurt(Entity* source, int damage) {
    if (health <= 0 || removed) return false;
    // Java: a hit anywhere but the head does damage / 4 + 1
    bool head = false;
    float hx, hy, hz;
    headPos(&hx, &hy, &hz);
    if (source) {
        float sx = source->x, sy = source->y, sz = source->z;
        if (source == (Entity*)level->player) {
            // the point on the player's view ray closest to the head
            const float cy = cosf(source->yRot * D2R), sy2 = sinf(source->yRot * D2R);
            const float cp = cosf(source->xRot * D2R), spp = sinf(source->xRot * D2R);
            const float vx = -cp * sy2, vy = spp, vz = cp * cy;
            float t = (hx - sx) * vx + (hy - sy) * vy + (hz - sz) * vz;
            if (t < 0) t = 0;
            sx += vx * t; sy += vy * t; sz += vz * t;
        }
        const float dx = sx - hx, dy = sy - hy, dz = sz - hz;
        head = dx * dx + dy * dy + dz * dz < 3.5f * 3.5f;
    }
    damage = head ? damage + damage / 2 : damage / 2 + 1;

    // flinches away from the hit (not while resting or coming in to rest)
    if (perchState != 0) return Mob::hurt(source, damage);
    const float r = yRot * D2R;
    targetX = x + sinf(r) * 5.0f + (frand() - 0.5f) * 2.0f;
    targetY = y + frand() * 3.0f + 1.0f;
    targetZ = z - cosf(r) * 5.0f + (frand() - 0.5f) * 2.0f;
    chasePlayer = false;
    return Mob::hurt(source, damage);
}

// Heads for the middle of the island to rest; needs that part loaded.
bool EnderDragon::startPerch() {
    if (!level->isLoadedAt(0.5f, 0.5f)) return false;
    int top = WORLD_H - 3;
    while (top > 1) {
        const unsigned char b = worldBlock(&g_world, 0, top, 0);
        if (b != BLOCK_AIR && b != BLOCK_END_PORTAL && b != BLOCK_TORCH && b != BLOCK_FIRE) break;
        top--;
    }
    if (top <= 1) return false;
    perchY = (float)(top + 2);
    perchState = 1;
    chasePlayer = false;
    return true;
}

void EnderDragon::deathStep() {
    ++deathTicks;
    if (deathTicks == 1) {
        achUnlock(ACH_KILL_DRAGON);
        healingCrystalId = 0;
    }
    if (deathTicks >= 180 && deathTicks <= 200)
        particlesExplosion(&g_world, x + (frand() - 0.5f) * 8.0f, y + 2.0f + (frand() - 0.5f) * 4.0f,
                           z + (frand() - 0.5f) * 8.0f);
    LocalPlayer* p = level->player;
    if (p && deathTicks > 150 && deathTicks % 5 == 0) p->giveXp(1000);
    y += 0.1f;
    yRot += 20.0f;
    yBodyRot = yHeadRot = yRot;
    setDragonBB();
    if (deathTicks >= 200) {
        // the portal needs the middle of the island loaded
        if (!level->isLoadedAt(0.5f, 0.5f)) { deathTicks = 200; y -= 0.1f; return; }
        if (p) p->giveXp(2000);
        // the exit portal lights up in the fountain, as in Java Edition
        endFountain(true);
        g_endFlags |= END_FLAG_DRAGON_KILLED;
        remove();
    }
}

void EnderDragon::addAdditonalSaveData(CompoundTag* tag) {
    Mob::addAdditonalSaveData(tag);
    tag->putInt("DragonDeath", deathTicks);
}

void EnderDragon::readAdditionalSaveData(CompoundTag* tag) {
    Mob::readAdditionalSaveData(tag);
    deathTicks = tag->getInt("DragonDeath");
    if (health <= 0 && deathTicks == 0) deathTicks = 1;
}

// --- spawning -----------------------------------------------------------------

// Worlds whose End was made with the first, tall pillars: swap each for the
// round, lower one in the same spot once all ten spots are loaded. The crystals
// still standing move up or down onto the new tops.
static bool rebuildOldPillars() {
    const long seed = worldGenSeed();
    for (int i = 0; i < 10; i++) {
        int px, pz, r, h;
        endPillarOld(seed, i, &px, &pz, &r, &h);
        for (int c = 0; c < 4; c++) {
            const float cx = px + ((c & 1) ? 7.0f : -7.0f), cz = pz + ((c & 2) ? 7.0f : -7.0f);
            if (!g_level.isLoadedAt(cx, cz)) return false;
        }
    }
    bool alive[10] = { false };
    for (size_t e = 0; e < g_level.entities.size(); e++) {
        Entity* c = g_level.entities[e];
        if (!c || c->removed || c->getEntityTypeId() != EntityTypes::IdEnderCrystal) continue;
        for (int i = 0; i < 10; i++) {
            int px, pz, r, h;
            endPillarOld(seed, i, &px, &pz, &r, &h);
            const float dx = c->x - (px + 0.5f), dz = c->z - (pz + 0.5f);
            if (dx * dx + dz * dz < 9.0f) { alive[i] = true; c->remove(); break; }
        }
    }
    for (int i = 0; i < 10; i++) {
        int px, pz, orr, oh, nr, nh;
        endPillarOld(seed, i, &px, &pz, &orr, &oh);
        endPillar(seed, i, &px, &pz, &nr, &nh);
        // the island's top next to the pillar
        int ground = 56;
        for (int y = WORLD_H - 1; y > 1; y--)
            if (worldBlock(&g_world, px + 7, y, pz) == BLOCK_END_STONE) { ground = y; break; }
        const int R = (orr > nr ? orr : nr) + 1;
        for (int dx = -R; dx <= R; dx++)
            for (int dz = -R; dz <= R; dz++) {
                const bool inOld = dx * dx + dz * dz <= orr * orr + 1;
                const bool inNew = endPillarCovers(dx, dz, nr);
                if (!inOld && !inNew) continue;
                const bool mid = dx == 0 && dz == 0;
                for (int y = 40; y < WORLD_H; y++) {
                    const unsigned char b = worldBlock(&g_world, px + dx, y, pz + dz);
                    const bool pillarBlock = b == BLOCK_OBSIDIAN || b == BLOCK_BEDROCK || b == BLOCK_FIRE;
                    unsigned char want = b;
                    if (inNew && y < nh)                        want = BLOCK_OBSIDIAN;
                    else if (inNew && mid && y == nh)           want = BLOCK_BEDROCK;
                    else if (inNew && mid && y == nh + 1)       want = alive[i] ? BLOCK_FIRE : (pillarBlock ? BLOCK_AIR : b);
                    else if (pillarBlock)                       want = y <= ground ? BLOCK_END_STONE : BLOCK_AIR;
                    if (want != b) worldSetBlockAndData(&g_world, px + dx, y, pz + dz, want, 0);
                }
            }
        if (alive[i]) {
            EnderCrystal* c = new EnderCrystal(&g_level);
            c->moveTo(px + 0.5f, (float)(nh + 1), pz + 0.5f, (float)(rand() % 360), 0.0f);
            g_level.addEntity(c);
        }
    }
    return true;
}

void endBossTick() {
    if (g_dimension != DIM_END || !g_level.player) return;
    if ((g_endFlags & END_FLAG_SETUP) && !(g_endFlags & END_FLAG_ROUND_PILLARS)) {
        static int wait = 0;
        if (wait-- <= 0) {
            wait = 20;
            if (rebuildOldPillars()) g_endFlags |= END_FLAG_ROUND_PILLARS;
        }
    }
    if (!(g_endFlags & END_FLAG_SETUP)) {
        g_endFlags |= END_FLAG_SETUP | END_FLAG_ROUND_PILLARS;
        for (int i = 0; i < 10; i++) {
            int px, pz, r, h;
            endPillar(worldGenSeed(), i, &px, &pz, &r, &h);
            EnderCrystal* c = new EnderCrystal(&g_level);
            c->moveTo(px + 0.5f, (float)(h + 1), pz + 0.5f, (float)(rand() % 360), 0.0f);
            g_level.addEntity(c);
        }
    }
    if (g_endFlags & END_FLAG_DRAGON_KILLED) return;
    static int check = 0;
    if (check-- > 0) return;
    check = 100;
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (e && !e->removed && e->getEntityTypeId() == EntityTypes::IdEnderDragon) return;
    }
    EnderDragon* d = new EnderDragon(&g_level);
    d->moveTo(0.5f, 100.0f, 0.5f, frand() * 360.0f, 0.0f);
    g_level.addEntity(d);
}
