#include "world/level/dimension.h"
#include "world/entity/monster/enderman.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include <cmath>

extern World g_world;

Enderman::Enderman(Level* level) : Monster(level), angerTime(0) {
    setSize(0.6f, 2.9f);
    entityRendererId = ER_ENDERMAN_RENDERER;
    runSpeed = 0.3f;
    attackDamage = 7;
    health = getMaxHealth();
}

int Enderman::getEntityTypeId() const { return EntityTypes::IdEnderman; }

// The player looks straight at its head (and can see it).
bool Enderman::playerStaring() {
    LocalPlayer* p = level->player;
    if (!p || !p->isAlive() || p->inventory->isCreative()) return false;
    const float d2r = 3.14159265f / 180.0f;
    const float lx = -sinf(p->yRot * d2r) * cosf(p->xRot * d2r);
    const float ly = -sinf(p->xRot * d2r);
    const float lz =  cosf(p->yRot * d2r) * cosf(p->xRot * d2r);
    float vx = x - p->x, vy = (y + 2.55f) - p->y, vz = z - p->z;
    const float dist = sqrtf(vx * vx + vy * vy + vz * vz);
    if (dist < 0.1f || dist > 64.0f) return false;
    vx /= dist; vy /= dist; vz /= dist;
    return lx * vx + ly * vy + lz * vz > 1.0f - 0.025f / dist && canSee((Entity*)p);
}

Entity* Enderman::findAttackTarget() {
    if (angerTime <= 0 && playerStaring()) {
        angerTime = 400;
        level->playSound(this, "mob.endermen.stare", 1.0f, 1.0f);
    }
    if (angerTime <= 0) return 0;
    LocalPlayer* p = level->player;
    if (!p || !p->isAlive() || p->inventory->isCreative()) return 0;
    if (distanceTo((Entity*)p) > 64.0f) return 0;
    return (Entity*)p;
}

void Enderman::aiStep() {
    // in the Nether they shrug off fire and lava and never catch alight
    fireImmune = g_dimension == DIM_NETHER;
    if (fireImmune) onFire = 0;
    if (angerTime > 0 && getTarget() == 0) angerTime--;
    if (isInWater()) { hurt(0, 1); teleportRandom(); }
    Entity* t = getTarget();
    if (t && sharedRandom.nextInt(30) == 0 && distanceToSqr(t) > 16.0f * 16.0f) teleportTowards(t);
    if (sharedRandom.nextInt(6) == 0)
        particlesSuspended(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth, y + sharedRandom.nextFloat() * bbHeight,
                           z + (sharedRandom.nextFloat() - 0.5f) * bbWidth);
    Monster::aiStep();
}

bool Enderman::hurt(Entity* source, int damage) {
    // dodges arrows, snowballs and the like
    if (source && !source->isMob() && !source->isPlayer()) {
        for (int i = 0; i < 64; i++) if (teleportRandom()) return false;
        return false;
    }
    if (!Monster::hurt(source, damage)) return false;
    if (source && source->isPlayer()) angerTime = 400;
    if (sharedRandom.nextInt(10) != 0) teleportRandom();
    return true;
}

bool Enderman::teleportRandom() {
    const float tx = x + (sharedRandom.nextFloat() - 0.5f) * 64.0f;
    const float ty = y + (float)(sharedRandom.nextInt(64) - 32);
    const float tz = z + (sharedRandom.nextFloat() - 0.5f) * 64.0f;
    return teleportTo(tx, ty, tz);
}

bool Enderman::teleportTowards(Entity* e) {
    float vx = x - e->x, vy = y - e->y, vz = z - e->z;
    const float l = sqrtf(vx * vx + vy * vy + vz * vz);
    if (l < 0.01f) return false;
    vx /= l; vy /= l; vz /= l;
    return teleportTo(x + (sharedRandom.nextFloat() - 0.5f) * 8.0f - vx * 16.0f,
                      y + (float)(sharedRandom.nextInt(16) - 8) - vy * 16.0f,
                      z + (sharedRandom.nextFloat() - 0.5f) * 8.0f - vz * 16.0f);
}

bool Enderman::teleportTo(float tx, float ty, float tz) {
    const int bx = (int)floorf(tx), bz = (int)floorf(tz);
    int by = (int)floorf(ty);
    if (!worldReady(&g_world, bx, bz)) return false;
    if (by >= WORLD_H - 4) by = WORLD_H - 4;
    while (by > 1 && !isSolidBlocking(worldBlock(&g_world, bx, by - 1, bz))) by--;
    if (by <= 1) return false;
    for (int k = 0; k < 3; k++) {
        const unsigned char b = worldBlock(&g_world, bx, by + k, bz);
        if (b != BLOCK_AIR && isSolidBlocking(b)) return false;
        if (isWaterId(b) || isLavaId(b)) return false;
    }
    const float ox = x, oy = y, oz = z;
    for (int i = 0; i < 16; i++)
        particlesSuspended(ox + (sharedRandom.nextFloat() - 0.5f), oy + sharedRandom.nextFloat() * 2.9f,
                           oz + (sharedRandom.nextFloat() - 0.5f));
    setPos(bx + 0.5f, (float)by, bz + 0.5f);
    xOld = x; yOld = y; zOld = z;
    level->playSound(this, "mob.endermen.portal", 1.0f, 1.0f);
    return true;
}

void Enderman::dropDeathLoot() {
    // nearly every enderman drops an Eye of Ender (9 in 10), plus the odd pearl
    if (sharedRandom.nextInt(10) != 0) spawnAtLocation(ITEM_EYE_OF_ENDER, 1);
    if (sharedRandom.nextInt(2) == 0)  spawnAtLocation(ITEM_ENDER_PEARL, 1);
}

void Enderman::addAdditonalSaveData(CompoundTag* tag) {
    Monster::addAdditonalSaveData(tag);
    tag->putShort("Anger", (short)angerTime);
}

void Enderman::readAdditionalSaveData(CompoundTag* tag) {
    Monster::readAdditionalSaveData(tag);
    angerTime = tag->getShort("Anger");
}

// The End and the Nether are always dim enough; the overworld uses the normal
// darkness rule (so up top they come out at night).
bool Enderman::canSpawn() {
    return g_dimension != DIM_OVERWORLD ? Mob::canSpawn() : Monster::canSpawn();
}
