#include "world/entity/npc/iron_golem.h"
#include "world/entity/entity_types.h"
#include "world/entity/monster/monster.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include <vector>

extern World g_world;

IronGolem::IronGolem(Level* level)
:   PathfinderMob(level), playerCreated(false), attackAnim(0), hasHome(false), homeX(0), homeZ(0) {
    setSize(1.4f, 2.7f);
    heightOffset = 0.0f;
    runSpeed = 0.25f;
    entityRendererId = ER_IRONGOLEM_RENDERER;
    health = getMaxHealth();
    getNavigation()->setAvoidWater(true);

    goalSelector.addGoal(0, new FloatGoal(this));
    goalSelector.addGoal(1, new MeleeAttackGoal(this, 0.25f, true));
    goalSelector.addGoal(6, new RandomStrollGoal(this, 0.16f));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 6.0f));
    goalSelector.addGoal(8, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

int IronGolem::getEntityTypeId() const { return EntityTypes::IdIronGolem; }

// The nearest monster in reach (creepers are left alone, as in Java Edition).
Entity* IronGolem::findAttackTarget() {
    static std::vector<Entity*> nearby;
    nearby.clear();
    level->getEntities(this, bb.grow(16.0f, 4.0f, 16.0f), nearby);
    Entity* best = 0;
    float bestD = 0.0f;
    for (size_t i = 0; i < nearby.size(); i++) {
        Entity* e = nearby[i];
        if (!e->isMob() || !e->isAlive() || e->getCreatureBaseType() != EntityTypes::BaseEnemy) continue;
        if (e->isEntityType(EntityTypes::IdCreeper)) continue;
        if (e->isEntityType(EntityTypes::IdPigZombie)) continue;   // neutral unless angered
        const float d = distanceToSqr(e);
        if (!best || d < bestD) { best = e; bestD = d; }
    }
    return best;
}

void IronGolem::playStepSound(int, int, int, int) { level->playSound(this, "mob.irongolem.walk", 1.0f, 1.0f); }

bool IronGolem::doHurtTarget(Entity* target) {
    swing();
    attackAnim = 10;
    const int dmg = 7 + sharedRandom.nextInt(15);
    const bool hit = target->hurt(this, dmg);
    if (hit) target->yd += 0.4f;   // the famous toss
    level->playSound(this, "mob.irongolem.throw", 1.0f, 1.0f);
    return hit;
}

void IronGolem::aiStep() {
    PathfinderMob::aiStep();
    if (attackAnim > 0) attackAnim--;
    if (!hasHome) setHome((int)x, (int)z);
}

float IronGolem::getWalkTargetValue(int tx, int, int tz) {
    if (!hasHome) return 0.0f;
    const float dx = (float)(tx - homeX), dz = (float)(tz - homeZ);
    const float d2 = dx * dx + dz * dz;
    return d2 < 24.0f * 24.0f ? 1.0f : -d2 / 256.0f;
}

void IronGolem::dropDeathLoot() {
    const int iron = 3 + sharedRandom.nextInt(3);
    for (int i = 0; i < iron; i++) spawnAtLocation(ITEM_IRON_INGOT, 1);
    const int roses = sharedRandom.nextInt(3);
    for (int i = 0; i < roses; i++) spawnAtLocation(BLOCK_ROSE, 1);
}

void IronGolem::addAdditonalSaveData(CompoundTag* tag) {
    PathfinderMob::addAdditonalSaveData(tag);
    tag->putInt("PlayerCreated", playerCreated ? 1 : 0);
    tag->putInt("HomeSet", hasHome ? 1 : 0);
    tag->putInt("HomeX", homeX); tag->putInt("HomeZ", homeZ);
}

void IronGolem::readAdditionalSaveData(CompoundTag* tag) {
    PathfinderMob::readAdditionalSaveData(tag);
    playerCreated = tag->getInt("PlayerCreated") != 0;
    hasHome = tag->getInt("HomeSet") != 0;
    homeX = tag->getInt("HomeX"); homeZ = tag->getInt("HomeZ");
}

// Pumpkin at (x,y,z) on an iron block, with two iron arms either side of the
// block below it (along x or z) and one more iron block underneath that.
bool ironGolemTrySummon(int x, int y, int z) {
    World* w = &g_world;
    const unsigned char top = worldBlock(w, x, y, z);
    if (top != BLOCK_PUMPKIN && top != BLOCK_PUMPKIN_LIT) return false;
    if (worldBlock(w, x, y - 1, z) != BLOCK_IRON_BLOCK || worldBlock(w, x, y - 2, z) != BLOCK_IRON_BLOCK)
        return false;
    for (int axis = 0; axis < 2; axis++) {
        const int ax = axis == 0 ? 1 : 0, az = axis == 0 ? 0 : 1;
        if (worldBlock(w, x + ax, y - 1, z + az) != BLOCK_IRON_BLOCK) continue;
        if (worldBlock(w, x - ax, y - 1, z - az) != BLOCK_IRON_BLOCK) continue;
        const int clear[5][3] = { {x, y, z}, {x, y - 1, z}, {x, y - 2, z},
                                  {x + ax, y - 1, z + az}, {x - ax, y - 1, z - az} };
        for (int i = 0; i < 5; i++) {
            worldSetBlockAndData(w, clear[i][0], clear[i][1], clear[i][2], BLOCK_AIR, 0);
            worldNotifyNeighborsChanged(w, clear[i][0], clear[i][1], clear[i][2]);
            worldRebuildAroundNow(w, clear[i][0], clear[i][1], clear[i][2]);
        }
        worldUpdateLights(w);
        IronGolem* g = new IronGolem(&g_level);
        g->playerCreated = true;
        g->moveTo(x + 0.5f, (float)(y - 2), z + 0.5f, 0.0f, 0.0f);
        g_level.addEntity(g);
        for (int i = 0; i < 24; i++)
            particlesSmoke(x + Entity::sharedRandom.nextFloat(), y - 2 + Entity::sharedRandom.nextFloat() * 3.0f,
                           z + Entity::sharedRandom.nextFloat());
        return true;
    }
    return false;
}
