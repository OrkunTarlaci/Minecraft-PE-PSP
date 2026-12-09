#include "world/entity/throwable.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/animal/chicken.h"
#include "world/entity/mob.h"
#include "world/entity/local_player.h"
#include "client/player/player_state.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/particle.h"
#include "util/mth.h"
#include <cmath>
#include "client/gui/hud.h"
#include "world/level/tile/fire.h"
#include "world/inventory/inventory.h"

static const float RAD = 180.0f / Mth::PI;
static const float DEG = Mth::PI / 180.0f;

void Throwable::configure(int t) {
    type = t;
    setSize(0.25f, 0.25f);
    if (t == EntityTypes::IdThrownEgg) {
        itemId = ITEM_EGG;      entityRendererId = ER_THROWNEGG_RENDERER;
    } else if (t == EntityTypes::IdSmallFireball) {
        itemId = ITEM_FIRE_CHARGE; entityRendererId = ER_SNOWBALL_RENDERER;
        setSize(0.3125f, 0.3125f);
    } else if (t == EntityTypes::IdEnderPearl) {
        itemId = ITEM_ENDER_PEARL; entityRendererId = ER_SNOWBALL_RENDERER;
    } else if (t == EntityTypes::IdWitchPotion) {
        itemId = ITEM_GLASS_BOTTLE; entityRendererId = ER_SNOWBALL_RENDERER;
    } else if (t == EntityTypes::IdEyeSignal) {
        itemId = ITEM_EYE_OF_ENDER; entityRendererId = ER_SNOWBALL_RENDERER;
    } else {
        itemId = ITEM_SNOWBALL; entityRendererId = ER_SNOWBALL_RENDERER;
    }
}

Throwable::Throwable(Level* level, int t) : super(level), ownerId(0), life(0) {
    configure(t);
}

Throwable::Throwable(Level* level, Mob* owner, int t) : super(level), ownerId(0), life(0) {
    configure(t);
    ownerId = owner->entityId;

    float yaw = owner->yRot;
    float px = owner->x - cosf(yaw * DEG) * 0.16f;
    float py = owner->y + owner->getHeadHeight() - 0.1f;
    float pz = owner->z - sinf(yaw * DEG) * 0.16f;
    setPos(px, py, pz);
    xOld = x; yOld = y; zOld = z;
    setRot(yaw, owner->xRot);
}

Throwable::Throwable(Level* level, float px, float py, float pz,
                     float yaw, float pitch, int t) : super(level), ownerId(0), life(0) {
    configure(t);

    float cy = cosf(yaw * DEG),   sy = sinf(yaw * DEG);
    float cp = cosf(pitch * DEG), sp = sinf(pitch * DEG);

    px -= cy * 0.16f;
    py -= 0.1f;
    pz -= sy * 0.16f;
    setPos(px, py, pz);
    xOld = x; yOld = y; zOld = z;

    shoot(-cp * sy, sp, cp * cy, 1.5f);
}

void Throwable::shoot(float dx, float dy, float dz, float power, float inaccuracy) {
    float dist = Mth::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist >= 0.001f) { dx /= dist; dy /= dist; dz /= dist; }
    else { dx = dy = dz = 0.0f; }

    dx += sharedRandom.nextGaussian() * 0.0075f * inaccuracy;
    dy += sharedRandom.nextGaussian() * 0.0075f * inaccuracy;
    dz += sharedRandom.nextGaussian() * 0.0075f * inaccuracy;

    xd = dx * power; yd = dy * power; zd = dz * power;
    float sd = Mth::sqrt(xd * xd + zd * zd);
    yRot = yRotO = atan2f(xd, zd) * RAD;
    xRot = xRotO = atan2f(yd, sd) * RAD;
}

void Throwable::onHit() {
    if (type == EntityTypes::IdThrownEgg && sharedRandom.nextInt(8) == 0) {
        int count = sharedRandom.nextInt(32) == 0 ? 4 : 1;
        for (int i = 0; i < count; i++) {
            Chicken* c = new Chicken(level);
            c->setAge(-24000);
            c->moveTo(x, y, z, yRot, 0.0f);
            level->addEntity(c);
        }
    }
    if (type == EntityTypes::IdEnderPearl && ownerId == 0 && level->player && level->player->isAlive()) {
        LocalPlayer* p = level->player;
        p->setPos(x, y + PLAYER_EYE + 0.05f, z);
        p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
        p->xd = p->yd = p->zd = 0.0f;
        p->fallDistance = 0.0f;
        if (!p->inventory->isCreative()) p->hurt(0, 5);
        level->playSound(x, y, z, "mob.endermen.portal", 1.0f, 1.0f);
    }
    if (type == EntityTypes::IdWitchPotion) {
        level->playSound(x, y, z, "random.glass", 1.0f, 1.0f);
        for (int i = 0; i < 10; i++) particlesSmoke(x + sharedRandom.nextFloat() - 0.5f, y + sharedRandom.nextFloat() * 0.5f, z + sharedRandom.nextFloat() - 0.5f);
    }
    if (type == EntityTypes::IdSmallFireball) particlesSmoke(x, y, z);
    else particlesThrowPoof(x, y, z, itemFlatIcon(itemId, 0));
    remove();
}

void Throwable::tick() {
    xOld = x; yOld = y; zOld = z;
    baseTick();

    if (type == EntityTypes::IdEyeSignal) {
        // floats towards the portal room for a couple of seconds, then drops
        x += xd; y += yd; z += zd;
        yd *= 0.85f;
        setPos(x, y, z);
        particlesSuspended(x, y, z);
        if (++life >= 50) {
            const bool keep = sharedRandom.nextInt(5) > 0;
            if (keep) spawnAtLocation(ITEM_EYE_OF_ENDER, 1);
            level->playSound(x, y, z, keep ? "mob.endermen.portal" : "mob.endereye.dead", 1.0f, 1.0f);
            particlesThrowPoof(x, y, z, itemFlatIcon(itemId, 0));
            remove();
        }
        return;
    }
    if (type == EntityTypes::IdSmallFireball) particlesSmoke(x, y + 0.15f, z);

    float nx = x + xd, ny = y + yd, nz = z + zd;
    BlockHit tileHit = worldClip(level->w, x, y, z, nx, ny, nz, false, true);
    if (tileHit.hit) {
        nx = tileHit.x + tileHit.clickX;
        ny = tileHit.y + tileHit.clickY;
        nz = tileHit.z + tileHit.clickZ;
    }
    float sxd = nx - x, syd = ny - y, szd = nz - z;
    float dist = Mth::sqrt(sxd * sxd + syd * syd + szd * szd);

    static EntityList candidates;
    level->getEntities(this, bb.expand(xd, yd, zd).grow(0.3f, 0.3f, 0.3f), candidates);
    if (dist > 1e-6f) {
        float ux = sxd / dist, uy = syd / dist, uz = szd / dist;
        Entity* hitEntity = 0; float nearest = 0.0f, t;
        for (size_t ei = 0; ei < candidates.size(); ei++) {
            Entity* e = candidates[ei];
            if (e->removed || e == (Entity*)level->player || !e->isPickable()) continue;

            if (e->entityId == ownerId && life < 5) continue;
            if (e->bb.grow(0.3f, 0.3f, 0.3f).clip(x, y, z, ux, uy, uz, dist, t) &&
                (!hitEntity || t < nearest)) { hitEntity = e; nearest = t; }
        }

        bool hitPlayer = false;
        if (ownerId != 0 && level->player && level->player->isAlive()) {
            LocalPlayer* p = level->player;
            float pf = p->y - PLAYER_EYE;
            AABB pbb(p->x - PLAYER_W * 0.5f, pf, p->z - PLAYER_W * 0.5f,
                     p->x + PLAYER_W * 0.5f, pf + PLAYER_H, p->z + PLAYER_W * 0.5f);
            if (pbb.grow(0.3f, 0.3f, 0.3f).clip(x, y, z, ux, uy, uz, dist, t) &&
                (!hitEntity || t < nearest)) { hitEntity = (Entity*)p; hitPlayer = true; }
        }
        if (hitEntity) {

            int dmg = (type == EntityTypes::IdSmallFireball) ? 5 : (type == EntityTypes::IdWitchPotion) ? 6 : 0;
            if (type == EntityTypes::IdSnowball && hitEntity->isEntityType(EntityTypes::IdBlaze)) dmg = 3;
            if (type == EntityTypes::IdSmallFireball && !hitEntity->isFireImmune()) hitEntity->setOnFire(5);
            if (hitPlayer) level->player->hurt(this, dmg);
            else           hitEntity->hurt(this, dmg);
            onHit();
            return;
        }
    }
    if (tileHit.hit) {
        if (type == EntityTypes::IdSmallFireball) {
            // set the block in front of the hit face alight
            const int f = (tileHit.face >= 0 && tileHit.face < 6) ? tileHit.face : F_TOP;
            const int fx = tileHit.x + kFaceNeighbor[f][0], fy = tileHit.y + kFaceNeighbor[f][1], fz = tileHit.z + kFaceNeighbor[f][2];
            if (worldBlock(level->w, fx, fy, fz) == BLOCK_AIR) firePlace(level->w, fx, fy, fz);
        }
        x = nx; y = ny; z = nz;
        onHit();
        return;
    }

    x += xd; y += yd; z += zd;
    float sd = Mth::sqrt(xd * xd + zd * zd);
    yRot = atan2f(xd, zd) * RAD;
    xRot = atan2f(yd, sd) * RAD;

    float inertia = 0.99f;
    if (isInWater()) {
        inertia = 0.80f;
        for (int i = 0; i < 4; i++) {
            float s = 0.25f;
            particlesBubble(x - xd * s, y - yd * s, z - zd * s, xd, yd, zd);
        }
    }
    if (type == EntityTypes::IdSmallFireball) inertia = 1.0f;
    xd *= inertia; yd *= inertia; zd *= inertia;
    if (type != EntityTypes::IdSmallFireball) yd -= 0.03f;
    setPos(x, y, z);

    if (++life >= 60 * TicksPerSecond) remove();
}
