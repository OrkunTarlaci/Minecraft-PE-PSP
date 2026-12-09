#include "client/achievement/achievements.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/entity/ai/goal.h"
#include "world/entity/ai/look_control.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/breed_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include <math.h>
#include <vector>

extern World g_world;

namespace {

// A sitting wolf holds still.
struct WolfSitGoal : Goal {
    Wolf* w;
    explicit WolfSitGoal(Wolf* w) : w(w) { setRequiredControlFlags(CONTROL_MOVE | CONTROL_JUMP); }
    bool canUse() { return w->tamed && w->sitting && !w->isInWater(); }
    void start() { w->getNavigation()->stop(); w->setTarget(0); }
};

// A tame wolf keeps near the player and catches up by teleporting when left
// far behind.
struct WolfFollowGoal : Goal {
    Wolf* w;
    int repath;
    explicit WolfFollowGoal(Wolf* w) : w(w), repath(0) { setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK); }
    Player* owner() { return (w->tamed && !w->sitting) ? (Player*)w->level->player : 0; }
    bool canUse() { Player* p = owner(); return p && w->distanceToSqr(p) > 10.0f * 10.0f * 0.36f; }
    bool canContinueToUse() { Player* p = owner(); return p && !w->getNavigation()->isDone() && w->distanceToSqr(p) > 2.0f * 2.0f; }
    void start() { repath = 0; }
    void stop() { w->getNavigation()->stop(); }
    void tick() {
        Player* p = owner();
        if (!p) return;
        w->getLookControl()->setLookAt(p, 10.0f, (float)w->getMaxHeadXRot());
        if (--repath > 0) return;
        repath = 10;
        if (w->getNavigation()->moveTo(p, 0.3f)) return;
        if (w->distanceToSqr(p) < 12.0f * 12.0f) return;
        // too far to walk: appear next to the player on solid ground
        const int px = (int)floorf(p->x), pz = (int)floorf(p->z), py = (int)floorf(p->bb.y0);
        for (int dx = -2; dx <= 2; dx++)
            for (int dz = -2; dz <= 2; dz++) {
                if ((dx >= -1 && dx <= 1) && (dz >= -1 && dz <= 1)) continue;
                const int x = px + dx, z = pz + dz;
                if (isSolidPhys(worldBlock(&g_world, x, py - 1, z)) &&
                    !isSolidPhys(worldBlock(&g_world, x, py, z)) &&
                    !isSolidPhys(worldBlock(&g_world, x, py + 1, z))) {
                    w->moveTo(x + 0.5f, (float)py, z + 0.5f, w->yRot, w->xRot);
                    w->getNavigation()->stop();
                    return;
                }
            }
    }
};

}

Wolf::Wolf(Level* level) : Animal(level), tamed(false), sitting(false), angry(false) {
    setSize(0.6f, 0.85f);
    heightOffset = 0.0f;
    runSpeed = 0.3f;
    entityRendererId = ER_WOLF_RENDERER;
    health = getMaxHealth();
    getNavigation()->setAvoidWater(true);

    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, new WolfSitGoal(this));
    goalSelector.addGoal(3, new MeleeAttackGoal(this, 0.35f, true));
    goalSelector.addGoal(4, new WolfFollowGoal(this));
    goalSelector.addGoal(5, new BreedGoal(this, 0.25f));
    goalSelector.addGoal(6, new RandomStrollGoal(this, 0.25f));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(8, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

int Wolf::getEntityTypeId() const { return EntityTypes::IdWolf; }

// Wolves keep to the woods: there must be tree trunks around the spot.
bool Wolf::canSpawn() {
    if (!Animal::canSpawn()) return false;
    const int bx = (int)floorf(x), by = (int)floorf(bb.y0), bz = (int)floorf(z);
    int logs = 0;
    for (int dx = -4; dx <= 4; dx += 2)
        for (int dz = -4; dz <= 4; dz += 2)
            for (int dy = 0; dy <= 4; dy += 2)
                if (isLog(worldBlock(&g_world, bx + dx, by + dy, bz + dz)) && ++logs >= 2) return true;
    return false;
}

Entity* Wolf::findAttackTarget() {
    if (sitting) return 0;
    Player* p = (Player*)level->player;
    if (tamed && p) {
        // whatever hurt the owner, or what the owner just hit
        Mob* hurter = p->getLastHurtByMob();
        if (hurter && hurter != this && hurter->isAlive() &&
            !(hurter->isEntityType(EntityTypes::IdWolf) && ((Wolf*)hurter)->tamed) &&
            !hurter->isEntityType(EntityTypes::IdCreeper))
            return hurter;
        if (p->lastAttackedId && p->tickCount - p->lastAttackedTick < 100) {
            Entity* e = level->getEntity(p->lastAttackedId);
            if (e && e != this && e->isAlive() && e->isMob() &&
                !(e->isEntityType(EntityTypes::IdWolf) && ((Wolf*)e)->tamed) &&
                !e->isEntityType(EntityTypes::IdCreeper))
                return e;
        }
        return 0;
    }
    if (angry && p && p->isAlive() && !p->inventory->isCreative()) return p;
    // a wild wolf now and then goes after a sheep
    if (sharedRandom.nextInt(400) != 0) return 0;
    static std::vector<Entity*> nearby;
    nearby.clear();
    level->getEntities(this, bb.grow(12.0f, 4.0f, 12.0f), nearby);
    for (size_t i = 0; i < nearby.size(); i++)
        if (nearby[i]->isEntityType(EntityTypes::IdSheep) && nearby[i]->isAlive()) return nearby[i];
    return 0;
}

const char* Wolf::getAmbientSound() {
    if (angry) return "mob.wolf.growl";
    if (sharedRandom.nextInt(3) == 0)
        return (tamed && health < 10) ? "mob.wolf.whine" : "mob.wolf.panting";
    return "mob.wolf.bark";
}

bool Wolf::doHurtTarget(Entity* target) {
    swing();
    return target->hurt(this, tamed ? 4 : 2);
}

bool Wolf::hurt(Entity* source, int damage) {
    sitting = false;
    Entity* owner = level->player;
    const bool ok = Mob::hurt(source, damage);   // no panic run, unlike other animals
    if (tamed && source && source == owner) {
        lastHurtByMobId = 0;   // a tame wolf never turns on its owner
    } else if (!tamed && source && source->isPlayer()) {
        angry = true;
        // the rest of the pack joins in
        static std::vector<Entity*> nearby;
        nearby.clear();
        level->getEntities(this, bb.grow(12.0f, 4.0f, 12.0f), nearby);
        for (size_t i = 0; i < nearby.size(); i++)
            if (nearby[i]->isEntityType(EntityTypes::IdWolf) && !((Wolf*)nearby[i])->tamed) {
                ((Wolf*)nearby[i])->angry = true;
                ((Wolf*)nearby[i])->setTarget(source);
            }
    }
    return ok;
}

bool Wolf::isFood(ItemInstance* it) {
    if (!it) return false;
    switch (it->id) {
        case ITEM_PORKCHOP_RAW: case ITEM_PORKCHOP_COOKED:
        case ITEM_BEEF_RAW: case ITEM_BEEF_COOKED:
        case ITEM_CHICKEN_RAW: case ITEM_CHICKEN_COOKED:
        case ITEM_MUTTON_RAW: case ITEM_MUTTON_COOKED:
            return true;
        default:
            return false;
    }
}

// only tame wolves that are standing breed
bool Wolf::canMate(Animal* other) {
    if (!tamed || sitting || !Animal::canMate(other)) return false;
    Wolf* w = (Wolf*)other;
    return w->tamed && !w->sitting;
}

Animal* Wolf::getBreedOffspring(Animal*) { Wolf* w = new Wolf(level); w->tamed = tamed; w->health = w->getMaxHealth(); return w; }

bool Wolf::playerInteract() {
    Player* p = (Player*)level->player;
    if (!p) return false;
    ItemInstance* sel = p->inventory->getSelected();
    if (!tamed) {
        if (angry || !sel || sel->isNull() || sel->id != ITEM_BONE) return false;
        if (!p->inventory->isCreative()) p->inventory->consumeSelected();
        if (sharedRandom.nextInt(3) == 0) {
            tamed = true; sitting = true; angry = false;
            achUnlock(ACH_TAME_WOLF);
            setTarget(0); getNavigation()->stop();
            health = getMaxHealth();
            setDespawnProtected();
            particlesHeartBurst(x, y - heightOffset, z, bbWidth, bbHeight);
        } else {
            for (int i = 0; i < 7; i++)
                particlesSmoke(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth,
                               y - heightOffset + 0.5f + sharedRandom.nextFloat() * bbHeight,
                               z + (sharedRandom.nextFloat() - 0.5f) * bbWidth);
        }
        return true;
    }
    if (sel && !sel->isNull() && isFood(sel) && health < getMaxHealth()) {
        if (!p->inventory->isCreative()) p->inventory->consumeSelected();
        heal(sel->id == ITEM_CHICKEN_RAW || sel->id == ITEM_CHICKEN_COOKED ? 4 : 8);
        particlesHeartBurst(x, y - heightOffset, z, bbWidth, bbHeight);
        return true;
    }
    // full health: meat puts a tame wolf in love mode (it stands up to find a mate)
    if (sel && !sel->isNull() && isFood(sel) && Animal::playerInteract()) {
        sitting = false;
        return true;
    }
    sitting = !sitting;
    setTarget(0);
    getNavigation()->stop();
    return true;
}

void Wolf::aiStep() {
    Animal::aiStep();
    if (angry && !getTarget() && sharedRandom.nextInt(600) == 0) angry = false;
}

float Wolf::tailAngle() {
    if (angry) return 1.5393804f;
    if (!tamed) return 0.62831855f;
    return (0.55f - (20 - health) * 0.02f) * 3.14159265f;
}

void Wolf::addAdditonalSaveData(CompoundTag* tag) {
    Animal::addAdditonalSaveData(tag);
    tag->putInt("Tamed", tamed ? 1 : 0);
    tag->putInt("Sitting", sitting ? 1 : 0);
    tag->putInt("Angry", angry ? 1 : 0);
}

void Wolf::readAdditionalSaveData(CompoundTag* tag) {
    Animal::readAdditionalSaveData(tag);
    tamed = tag->getInt("Tamed") != 0;
    sitting = tag->getInt("Sitting") != 0;
    angry = tag->getInt("Angry") != 0;
}
