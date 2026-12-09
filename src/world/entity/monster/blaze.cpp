#include "world/entity/monster/blaze.h"
#include "world/entity/entity_types.h"
#include "world/entity/throwable.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "client/renderer/particle.h"
#include <cmath>

Blaze::Blaze(Level* level)
:   Monster(level), charged(false), attackStep(0), heightOffsetTicks(0), hoverOffset(0.5f) {
    setSize(0.6f, 1.8f);
    entityRendererId = ER_BLAZE_RENDERER;
    fireImmune = true;
    runSpeed = 0.23f;
    attackDamage = 6;
    health = getMaxHealth();
}

int Blaze::getEntityTypeId() const { return EntityTypes::IdBlaze; }

void Blaze::aiStep() {
    if (--heightOffsetTicks <= 0) {
        heightOffsetTicks = 100;
        hoverOffset = 0.5f + (float)sharedRandom.nextGaussian() * 3.0f;
    }
    Entity* t = getTarget();
    if (t && t->y > y + getHeadHeight() + hoverOffset) yd += (0.3f - yd) * 0.3f;   // player y is eye height
    if (sharedRandom.nextInt(24) == 0)
        particlesLargeSmoke(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth, y + sharedRandom.nextFloat() * bbHeight,
                            z + (sharedRandom.nextFloat() - 0.5f) * bbWidth);
    if (!onGround && yd < 0.0f) yd *= 0.6f;   // floats down slowly
    Monster::aiStep();
}

void Blaze::checkHurtTarget(Entity* target, float d) {
    if (attackTime <= 0 && d < 2.0f && target->bb.y1 > bb.y0 && target->bb.y0 < bb.y1) {
        attackTime = 20;
        doHurtTarget(target);
        return;
    }
    if (d >= 30.0f) return;
    const float dx = target->x - x;
    const float dy = (target->bb.y0 + (target->bb.y1 - target->bb.y0) * 0.5f) - (y + bbHeight * 0.5f);
    const float dz = target->z - z;
    if (attackTime == 0) {
        ++attackStep;
        if (attackStep == 1)      { attackTime = 60; charged = true; }
        else if (attackStep <= 4) { attackTime = 6; }
        else                      { attackTime = 100; attackStep = 0; charged = false; }
        if (attackStep > 1) {
            const float spread = sqrtf(d) * 0.5f;
            Throwable* f = new Throwable(level, this, EntityTypes::IdSmallFireball);
            f->setPos(x, y + bbHeight * 0.5f + 0.5f, z);
            f->xOld = f->x; f->yOld = f->y; f->zOld = f->z;
            f->shoot(dx, dy, dz, 0.9f, spread * 6.0f);
            level->addEntity(f);
            level->playSound(this, "mob.ghast.fireball", 1.0f, 1.0f);
        }
    }
    yRot = atan2f(dz, dx) * 180.0f / 3.14159265f - 90.0f;
    holdGround = true;
}

void Blaze::dropDeathLoot() {
    const int n = sharedRandom.nextInt(2);
    for (int i = 0; i < n; i++) spawnAtLocation(ITEM_BLAZE_ROD, 1);
}
