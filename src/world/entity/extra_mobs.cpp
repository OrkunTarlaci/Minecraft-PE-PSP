#include "world/entity/extra_mobs.h"
#include "world/level/levelgen/mcpegen.h"
#include "world/level/levelgen/biome.h"
#include "client/achievement/achievements.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/item_entity.h"
#include "world/entity/local_player.h"
#include "world/entity/player.h"
#include "world/entity/throwable.h"
#include "world/entity/mob_factory.h"
#include "world/entity/mob_category.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/dimension.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/entity/ai/goal.h"
#include "world/entity/ai/look_control.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/goals/arrow_attack_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/ai/goals/nearest_attackable_target_goal.h"
#include "world/entity/ai/goals/panic_goal.h"
#include "world/entity/ai/goals/breed_goal.h"
#include "world/entity/ai/goals/tempt_goal.h"
#include "world/entity/ai/goals/follow_parent_goal.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include <math.h>
#include <vector>

extern World g_world;
extern Level g_level;

static const float RADDEG = 180.0f / 3.14159265f;

static float yawTo(Entity* from, float x, float z) {
    return atan2f(z - from->z, x - from->x) * RADDEG - 90.0f;
}

static float approachAngle(float from, float to, float maxStep) {
    float d = to - from;
    while (d < -180.0f) d += 360.0f;
    while (d >= 180.0f) d -= 360.0f;
    if (d > maxStep) d = maxStep;
    if (d < -maxStep) d = -maxStep;
    return from + d;
}

static bool playerTouches(Entity* e, float grow) {
    LocalPlayer* p = e->level->player;
    if (!p || !p->isAlive()) return false;
    return e->bb.grow(grow, 0.0f, grow).intersects(p->bb.x0, p->bb.y0, p->bb.z0, p->bb.x1, p->bb.y1, p->bb.z1);
}

static void dropItem(Entity* e, short id, short data) {
    ItemEntity* ie = new ItemEntity(e->level, e->x, e->y, e->z, ItemInstance(id, 1, data));
    ie->throwTime = 10;
    e->level->addEntity(ie);
}

// --- slime / magma cube ------------------------------------------------------

Slime::Slime(Level* level, bool magma)
:   Monster(level), size(1), magma(magma), squish(0), oSquish(0), jumpDelay(0), targetSquish(0) {
    entityRendererId = magma ? ER_MAGMACUBE_RENDERER : ER_SLIME_RENDERER;
    fireImmune = magma;
    const int r = sharedRandom.nextInt(3);
    setSlimeSize(1 << r);
    jumpDelay = sharedRandom.nextInt(20) + 10;
}

int Slime::getEntityTypeId() const { return magma ? EntityTypes::IdMagmaCube : EntityTypes::IdSlime; }

void Slime::setSlimeSize(int s) {
    size = s;
    Entity::setSize(0.51f * s, 0.51f * s);
    heightOffset = 0.0f;
    health = getMaxHealth();
    attackDamage = magma ? s + 2 : (s > 1 ? s : 0);
}

void Slime::jumpFromGround() {
    yd = magma ? 0.42f + size * 0.1f : 0.42f;
}

void Slime::updateAi() {
    checkDespawn();
    if (removed) return;
    xxa = yya = 0.0f;
    LocalPlayer* p = level->player;
    const bool chase = p && p->isAlive() && !p->inventory->isCreative() && distanceToSqr(p) < 16.0f * 16.0f;
    if (chase) yRot = approachAngle(yRot, yawTo(this, p->x, p->z), 10.0f);
    if (onGround && jumpDelay-- <= 0) {
        jumpDelay = sharedRandom.nextInt(20) + 10;
        if (chase) jumpDelay /= 3;
        if (magma) jumpDelay *= 3;
        jumping = true;
        if (!chase) yRot += (sharedRandom.nextFloat() - 0.5f) * 90.0f;
        yya = 1.0f;
        level->playSound(this, magma ? "mob.magmacube.jump" : (size > 1 ? "mob.slime.big" : "mob.slime.small"),
                         0.4f * size, ((sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f) * 0.8f);
    } else {
        jumping = false;
        if (onGround) yya = 0.0f;
        else yya = 1.0f;
    }
    applySwimUrge();
}

void Slime::aiStep() {
    oSquish = squish;
    const bool wasOnGround = onGround;
    Monster::aiStep();
    squish += (targetSquish - squish) * 0.5f;
    targetSquish *= 0.6f;
    if (onGround && !wasOnGround) {
        targetSquish = -0.5f;
        for (int i = 0; i < size * 4; i++) {
            const float a = sharedRandom.nextFloat() * 6.2831853f, r = sharedRandom.nextFloat() * 0.5f + 0.5f;
            const float px = x + sinf(a) * size * 0.5f * r, pz = z + cosf(a) * size * 0.5f * r;
            if (magma) particlesSmoke(px, bb.y0 + 0.1f, pz);
            else particlesSplash(px, bb.y0 + 0.1f, pz, 0, 0, 0);
        }
    } else if (!onGround && wasOnGround) {
        targetSquish = 1.0f;
    }
    if (attackDamage > 0 && attackTime <= 0 && playerTouches(this, 0.1f)) {
        LocalPlayer* p = level->player;
        if (!p->inventory->isCreative() && p->hurt(this, attackDamage)) {
            attackTime = 20;
            level->playSound(this, "mob.slime.attack", 1.0f, (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
        }
    }
}

void Slime::die(Entity* source) {
    Monster::die(source);
    if (size <= 1) return;
    const int n = 2 + sharedRandom.nextInt(3);
    for (int i = 0; i < n; i++) {
        Mob* m = MobFactory::createMob(getEntityTypeId(), level, 8);
        if (!m) break;
        Slime* s = (Slime*)m;
        s->setSlimeSize(size / 2);
        const float ox = ((i % 2) - 0.5f) * size / 4.0f, oz = ((i / 2) - 0.5f) * size / 4.0f;
        s->moveTo(x + ox, y + 0.5f, z + oz, sharedRandom.nextFloat() * 360.0f, 0.0f);
        level->addEntity(s);
    }
}

void Slime::dropDeathLoot() {
    if (magma) {
        if (size > 1 && sharedRandom.nextInt(4) < 2) spawnAtLocation(ITEM_MAGMA_CREAM, 1);
        return;
    }
    if (size == 1) {
        const int n = sharedRandom.nextInt(3);
        for (int i = 0; i < n; i++) spawnAtLocation(ITEM_SLIMEBALL, 1);
    }
}

// Slimes: low in the caves (below y 40), or in a swampy dark spot at night.
bool Slime::canSpawn() {
    if (magma) return Mob::canSpawn();
    if (y >= 40.0f) {
        // swamp surface at night
        if (g_dimension != DIM_OVERWORLD || y <= 50.0f || y >= 80.0f) return false;
        if (worldBiomeAt((int)floorf(x), (int)floorf(z)) != B_SWAMP) return false;
        if (sharedRandom.nextInt(2) != 0) return false;
        if (!isDarkEnoughToSpawn()) return false;
        return Mob::canSpawn();
    }
    if (sharedRandom.nextInt(3) != 0) return false;
    return Mob::canSpawn();
}

void Slime::addAdditonalSaveData(CompoundTag* tag) {
    Monster::addAdditonalSaveData(tag);
    tag->putInt("Size", size - 1);
}

void Slime::readAdditionalSaveData(CompoundTag* tag) {
    Monster::readAdditionalSaveData(tag);
    const int hp = health;
    setSlimeSize(tag->getInt("Size") + 1);
    if (hp > 0 && hp <= getMaxHealth()) health = hp;
}

// --- wither skeleton ---------------------------------------------------------

WitherSkeleton::WitherSkeleton(Level* level) : Monster(level) {
    setSize(0.72f, 2.4f);
    entityRendererId = ER_WITHERSKELETON_RENDERER;
    fireImmune = true;
    runSpeed = 0.25f;
    attackDamage = 8;
    health = getMaxHealth();
    goalSelector.addGoal(0, new FloatGoal(this));
    goalSelector.addGoal(2, new MeleeAttackGoal(this, 0.27f, false));
    goalSelector.addGoal(6, new RandomStrollGoal(this, 0.22f));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(7, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

int WitherSkeleton::getEntityTypeId() const { return EntityTypes::IdWitherSkeleton; }

bool WitherSkeleton::doHurtTarget(Entity* target) {
    swing();
    const bool hit = target->hurt(this, attackDamage);
    if (hit && sharedRandom.nextInt(3) == 0) target->setOnFire(2);   // stands in for withering
    return hit;
}

void WitherSkeleton::dropDeathLoot() {
    if (sharedRandom.nextInt(3) == 0) spawnAtLocation(ITEM_COAL, 1);
    const int bones = sharedRandom.nextInt(3);
    for (int i = 0; i < bones; i++) spawnAtLocation(ITEM_BONE, 1);
    if (sharedRandom.nextInt(40) == 0) spawnAtLocation(ITEM_SWORD_STONE, 1);
}

// --- zombie villager ---------------------------------------------------------

ZombieVillager::ZombieVillager(Level* level) : Zombie(level, ER_ZOMBIEVILLAGER_RENDERER) {}
int ZombieVillager::getEntityTypeId() const { return EntityTypes::IdZombieVillager; }

// --- witch -------------------------------------------------------------------

Witch::Witch(Level* level) : Monster(level), drinking(0) {
    setSize(0.6f, 1.95f);
    entityRendererId = ER_WITCH_RENDERER;
    runSpeed = 0.25f;
    attackDamage = 2;
    health = getMaxHealth();
    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, new ArrowAttackGoal(this, 0.25f, ArrowAttackGoal::ATTACK_ARROW, 60));
    goalSelector.addGoal(3, new RandomStrollGoal(this, 0.25f));
    goalSelector.addGoal(4, new LookAtPlayerGoal(this, 8.0f));
    goalSelector.addGoal(4, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

int Witch::getEntityTypeId() const { return EntityTypes::IdWitch; }

void Witch::aiStep() {
    if (drinking > 0) {
        if (--drinking == 0) {
            heal(8);
            level->playSound(this, "random.burp", 0.5f, 0.9f);
        }
    } else if (health < getMaxHealth() / 2 && sharedRandom.nextInt(80) == 0) {
        drinking = 32;
        level->playSound(this, "mob.witch.drink", 0.5f, 0.9f);
    }
    if (isOnFire() && drinking == 0 && sharedRandom.nextInt(10) == 0) { drinking = 20; onFire = 0; }
    Monster::aiStep();
}

void Witch::performRangedAttack(Entity* t, float) {
    if (drinking > 0) return;
    Throwable* s = new Throwable(level, this, EntityTypes::IdWitchPotion);
    const float dx = t->x - x, dz = t->z - z;
    const float headY = t->isMob() ? t->y + ((Mob*)t)->getHeadHeight() : (t->bb.y0 + t->bb.y1) * 0.5f;
    const float dy = (headY - 1.1f) - s->y;
    const float arc = sqrtf(dx * dx + dz * dz) * 0.2f;
    s->shoot(dx, dy + arc, dz, 0.75f, 8.0f);
    level->playSound(this, "mob.witch.throw", 1.0f, 0.8f + sharedRandom.nextFloat() * 0.4f);
    level->addEntity(s);
    swing();
}

void Witch::dropDeathLoot() {
    static const short LOOT[] = { ITEM_GLASS_BOTTLE, ITEM_GLOWSTONE_DUST, ITEM_GUNPOWDER, ITEM_REDSTONE,
                                  ITEM_SPIDER_EYE, ITEM_SUGAR, ITEM_STICK };
    const int rolls = 1 + sharedRandom.nextInt(3);
    for (int i = 0; i < rolls; i++) {
        const short id = LOOT[sharedRandom.nextInt(7)];
        const int n = 1 + sharedRandom.nextInt(3);
        for (int k = 0; k < n; k++) spawnAtLocation(id, 1);
    }
}

bool Witch::canSpawn() {
    if (sharedRandom.nextInt(3) != 0) return false;
    return Monster::canSpawn();
}

// --- silverfish --------------------------------------------------------------

Silverfish::Silverfish(Level* level) : Monster(level) {
    setSize(0.4f, 0.3f);
    heightOffset = 0.0f;
    entityRendererId = ER_SILVERFISH_RENDERER;
    runSpeed = 0.3f;
    attackDamage = 1;
    health = getMaxHealth();
    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, new MeleeAttackGoal(this, 0.3f, false));
    goalSelector.addGoal(5, new RandomStrollGoal(this, 0.25f));
    goalSelector2.addGoal(1, new HurtByTargetGoal(this, 16.0f));
    goalSelector2.addGoal(2, new NearestAttackableTargetGoal(this, 16.0f));
}

int Silverfish::getEntityTypeId() const { return EntityTypes::IdSilverfish; }

// --- ocelot / cat ------------------------------------------------------------

namespace {

struct CatSitGoal : Goal {
    Ocelot* c;
    explicit CatSitGoal(Ocelot* c) : c(c) { setRequiredControlFlags(CONTROL_MOVE | CONTROL_JUMP); }
    bool canUse() { return c->tamed && c->sitting && !c->isInWater(); }
    void start() { c->getNavigation()->stop(); }
};

// A tame cat keeps close to the player, hopping over when left behind.
struct CatFollowGoal : Goal {
    Ocelot* c;
    int repath;
    explicit CatFollowGoal(Ocelot* c) : c(c), repath(0) { setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK); }
    Entity* owner() { return (c->tamed && !c->sitting) ? (Entity*)c->level->player : 0; }
    bool canUse() { Entity* p = owner(); return p && c->distanceToSqr(p) > 25.0f; }
    bool canContinueToUse() { Entity* p = owner(); return p && !c->getNavigation()->isDone() && c->distanceToSqr(p) > 4.0f; }
    void start() { repath = 0; }
    void stop() { c->getNavigation()->stop(); }
    void tick() {
        Entity* p = owner();
        if (!p) return;
        c->getLookControl()->setLookAt(p, 10.0f, (float)c->getMaxHeadXRot());
        if (--repath > 0) return;
        repath = 10;
        if (c->getNavigation()->moveTo((Mob*)p, 0.3f)) return;
        if (c->distanceToSqr(p) < 12.0f * 12.0f) return;
        const int px = (int)floorf(p->x), pz = (int)floorf(p->z), py = (int)floorf(p->bb.y0);
        for (int dx = -2; dx <= 2; dx++)
            for (int dz = -2; dz <= 2; dz++) {
                if (dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1) continue;
                const int x = px + dx, z = pz + dz;
                if (isSolidPhys(worldBlock(&g_world, x, py - 1, z)) && !isSolidPhys(worldBlock(&g_world, x, py, z))) {
                    c->moveTo(x + 0.5f, (float)py, z + 0.5f, c->yRot, c->xRot);
                    c->getNavigation()->stop();
                    return;
                }
            }
    }
};

static const int CAT_FOODS[] = { ITEM_FISH_RAW };

}

Ocelot::Ocelot(Level* level, bool cat) : Animal(level), cat(cat), tamed(false), sitting(false),
    catType(sharedRandom.nextInt(11)) {
    setSize(0.6f, 0.7f);
    heightOffset = 0.0f;
    runSpeed = 0.3f;
    entityRendererId = ER_OCELOT_RENDERER;
    health = getMaxHealth();
    getNavigation()->setAvoidWater(true);
    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, new CatSitGoal(this));
    goalSelector.addGoal(3, new TemptGoal(this, 0.2f, CAT_FOODS, 1));
    goalSelector.addGoal(4, new CatFollowGoal(this));
    goalSelector.addGoal(5, new BreedGoal(this, 0.23f));
    goalSelector.addGoal(6, new RandomStrollGoal(this, 0.23f));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 10.0f));
    goalSelector.addGoal(8, new RandomLookAroundGoal(this));
}

int Ocelot::getEntityTypeId() const { return cat ? EntityTypes::IdCat : EntityTypes::IdOcelot; }

bool Ocelot::isFood(ItemInstance* it) { return tamed && it && (it->id == ITEM_FISH_RAW || it->id == ITEM_SALMON_RAW); }

Animal* Ocelot::getBreedOffspring(Animal* partner) {
    Ocelot* o = new Ocelot(level, cat);
    o->tamed = tamed;
    // a kitten takes after one of its parents
    if (partner && sharedRandom.nextInt(2)) o->catType = ((Ocelot*)partner)->catType;
    else o->catType = catType;
    return o;
}

bool Ocelot::playerInteract() {
    Player* p = (Player*)level->player;
    if (!p) return false;
    ItemInstance* sel = p->inventory->getSelected();
    const bool fish = sel && !sel->isNull() && (sel->id == ITEM_FISH_RAW || sel->id == ITEM_SALMON_RAW);
    if (!tamed) {
        if (!fish) return false;
        if (!p->inventory->isCreative()) p->inventory->consumeSelected();
        if (sharedRandom.nextInt(3) == 0) {
            tamed = true; sitting = true; cat = true;   // a tamed ocelot settles as a cat
            setDespawnProtected();
            getNavigation()->stop();
            health = getMaxHealth();
            particlesHeartBurst(x, y - heightOffset, z, bbWidth, bbHeight);
        } else {
            for (int i = 0; i < 7; i++)
                particlesSmoke(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth, y + 0.3f + sharedRandom.nextFloat() * bbHeight,
                               z + (sharedRandom.nextFloat() - 0.5f) * bbWidth);
        }
        return true;
    }
    if (fish && health < getMaxHealth()) {
        if (!p->inventory->isCreative()) p->inventory->consumeSelected();
        heal(4);
        particlesHeartBurst(x, y - heightOffset, z, bbWidth, bbHeight);
        return true;
    }
    if (fish && Animal::playerInteract()) return true;
    sitting = !sitting;
    getNavigation()->stop();
    return true;
}

void Ocelot::aiStep() {
    Animal::aiStep();
    // a wild ocelot runs from a player who comes too close without fish
    if (!tamed && !cat && level->player && sharedRandom.nextInt(10) == 0) {
        LocalPlayer* p = level->player;
        ItemInstance* sel = p->inventory->getSelected();
        const bool fish = sel && !sel->isNull() && sel->id == ITEM_FISH_RAW;
        if (!fish && distanceToSqr(p) < 36.0f && getNavigation()->isDone()) {
            const float dx = x - p->x, dz = z - p->z, d = sqrtf(dx * dx + dz * dz) + 0.01f;
            getNavigation()->moveTo(x + dx / d * 8.0f, y, z + dz / d * 8.0f, 0.4f);
        }
    }
}

bool Ocelot::hurt(Entity* source, int damage) {
    sitting = false;
    if (tamed && source && source == (Entity*)level->player) damage = damage > 1 ? 1 : damage;
    return Animal::hurt(source, damage);
}

void Ocelot::addAdditonalSaveData(CompoundTag* tag) {
    Animal::addAdditonalSaveData(tag);
    tag->putInt("Tamed", tamed ? 1 : 0);
    tag->putInt("Sitting", sitting ? 1 : 0);
    tag->putInt("Cat", cat ? 1 : 0);
    tag->putInt("CatType", catType + 1);
}

void Ocelot::readAdditionalSaveData(CompoundTag* tag) {
    Animal::readAdditionalSaveData(tag);
    tamed = tag->getInt("Tamed") != 0;
    sitting = tag->getInt("Sitting") != 0;
    cat = tag->getInt("Cat") != 0;
    if (tag->getInt("CatType") > 0) catType = (tag->getInt("CatType") - 1) % 11;
}

// --- snow golem --------------------------------------------------------------

SnowGolem::SnowGolem(Level* level) : PathfinderMob(level) {
    setSize(0.7f, 1.9f);
    heightOffset = 0.0f;
    runSpeed = 0.25f;
    entityRendererId = ER_SNOWGOLEM_RENDERER;
    health = getMaxHealth();
    goalSelector.addGoal(1, new ArrowAttackGoal(this, 0.25f, ArrowAttackGoal::ATTACK_SNOWBALL, 20));
    goalSelector.addGoal(2, new RandomStrollGoal(this, 0.2f));
    goalSelector.addGoal(3, new LookAtPlayerGoal(this, 6.0f));
    goalSelector.addGoal(4, new RandomLookAroundGoal(this));
    goalSelector2.addGoal(1, new NearestAttackableTargetGoal(this, 16.0f));
}

int SnowGolem::getEntityTypeId() const { return EntityTypes::IdSnowGolem; }

Entity* SnowGolem::findAttackTarget() {
    static std::vector<Entity*> nearby;
    nearby.clear();
    level->getEntities(this, bb.grow(12.0f, 4.0f, 12.0f), nearby);
    Entity* best = 0;
    float bestD = 0.0f;
    for (size_t i = 0; i < nearby.size(); i++) {
        Entity* e = nearby[i];
        if (!e->isMob() || !e->isAlive() || e->getCreatureBaseType() != EntityTypes::BaseEnemy) continue;
        if (e->isEntityType(EntityTypes::IdPigZombie) || e->isEntityType(EntityTypes::IdEnderman)) continue;
        const float d = distanceToSqr(e);
        if (!best || d < bestD) { best = e; bestD = d; }
    }
    return best;
}

void SnowGolem::aiStep() {
    PathfinderMob::aiStep();
    if (isInWater() && tickCount % 20 == 0) hurt(0, 1);
    if (g_dimension == DIM_NETHER && tickCount % 20 == 0) hurt(0, 1);
    // snow trail
    for (int i = 0; i < 4; i++) {
        const int bx = (int)floorf(x + ((i % 2) * 2 - 1) * 0.25f);
        const int by = (int)floorf(bb.y0 + 0.01f);
        const int bz = (int)floorf(z + ((i / 2) * 2 - 1) * 0.25f);
        if (worldBlock(&g_world, bx, by, bz) == BLOCK_AIR && isSolidPhys(worldBlock(&g_world, bx, by - 1, bz))) {
            worldSetBlockAndData(&g_world, bx, by, bz, BLOCK_TOPSNOW, 0);
            worldRebuildAroundNow(&g_world, bx, by, bz);
        }
    }
}

void SnowGolem::dropDeathLoot() {
    const int n = sharedRandom.nextInt(16);
    for (int i = 0; i < n; i++) spawnAtLocation(ITEM_SNOWBALL, 1);
}

bool snowGolemTrySummon(int x, int y, int z) {
    World* w = &g_world;
    const unsigned char top = worldBlock(w, x, y, z);
    if (top != BLOCK_PUMPKIN && top != BLOCK_PUMPKIN_LIT) return false;
    if (worldBlock(w, x, y - 1, z) != BLOCK_SNOW_BLOCK || worldBlock(w, x, y - 2, z) != BLOCK_SNOW_BLOCK) return false;
    for (int i = 0; i < 3; i++) {
        worldSetBlockAndData(w, x, y - i, z, BLOCK_AIR, 0);
        worldNotifyNeighborsChanged(w, x, y - i, z);
        worldRebuildAroundNow(w, x, y - i, z);
    }
    worldUpdateLights(w);
    SnowGolem* g = new SnowGolem(&g_level);
    g->moveTo(x + 0.5f, (float)(y - 2), z + 0.5f, 0.0f, 0.0f);
    g_level.addEntity(g);
    for (int i = 0; i < 24; i++)
        particlesSmoke(x + Entity::sharedRandom.nextFloat(), y - 2 + Entity::sharedRandom.nextFloat() * 3.0f,
                       z + Entity::sharedRandom.nextFloat());
    return true;
}

// --- horses ------------------------------------------------------------------

namespace {
static const int HORSE_FOODS[] = { ITEM_WHEAT, ITEM_APPLE, ITEM_SUGAR, ITEM_BREAD };

// While ridden the horse's own goals are off: the rider steers.
struct HorseStillGoal : Goal {
    Horse* h;
    explicit HorseStillGoal(Horse* h) : h(h) { setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK | CONTROL_JUMP); }
    bool canUse() { return h->rider != 0; }
    void start() { h->getNavigation()->stop(); }
};
}

Horse::Horse(Level* level, int kind)
:   Animal(level), kind(kind), variant(0), markings(0), tamed(false), saddled(false),
    temper(0), buckTimer(0), jumpCharge(0), maxHp(20), speedMul(1.0f), mouthOpen(0), rearing(0) {
    setSize(1.3f, 1.6f);
    heightOffset = 0.0f;
    runSpeed = 0.25f;
    entityRendererId = ER_HORSE_RENDERER;
    variant = sharedRandom.nextInt(7);
    markings = sharedRandom.nextInt(5);
    if (markings > 2) markings = 0;
    maxHp = 15 + sharedRandom.nextInt(8) + sharedRandom.nextInt(9);
    speedMul = 0.85f + sharedRandom.nextFloat() * 0.35f;
    if (kind != HORSE) { setSize(1.1f, 1.45f); speedMul *= 0.8f; }
    health = getMaxHealth();
    getNavigation()->setAvoidWater(true);
    goalSelector.addGoal(0, new HorseStillGoal(this));
    goalSelector.addGoal(1, new FloatGoal(this));
    goalSelector.addGoal(2, new PanicGoal(this, 0.35f));
    goalSelector.addGoal(3, new BreedGoal(this, 0.2f));
    goalSelector.addGoal(4, new TemptGoal(this, 0.25f, HORSE_FOODS, 2));
    goalSelector.addGoal(5, new FollowParentGoal(this, 0.25f));
    goalSelector.addGoal(6, new RandomStrollGoal(this, 0.18f));
    goalSelector.addGoal(7, new LookAtPlayerGoal(this, 6.0f));
    goalSelector.addGoal(8, new RandomLookAroundGoal(this));
}

int Horse::getEntityTypeId() const {
    return kind == DONKEY ? EntityTypes::IdDonkey : kind == MULE ? EntityTypes::IdMule : EntityTypes::IdHorse;
}

bool Horse::ridden() { return rider && rider == (Entity*)level->player; }

bool Horse::isFood(ItemInstance* it) {
    return it && kind != MULE && tamed && it->id == ITEM_APPLE;
}

Animal* Horse::getBreedOffspring(Animal* partner) {
    Horse* o = (Horse*)partner;
    int k = kind;
    if (o && o->kind != kind) k = MULE;
    Horse* h = new Horse(level, k);
    if (o && sharedRandom.nextInt(2)) { h->variant = o->variant; h->markings = o->markings; }
    else { h->variant = variant; h->markings = markings; }
    return h;
}

// horses and donkeys breed with each other (a mule); mules never breed
bool Horse::canMate(Animal* other) {
    if (other == this || kind == MULE || !isInLove() || !other->isInLove()) return false;
    const int t = other->getEntityTypeId();
    return t == EntityTypes::IdHorse || t == EntityTypes::IdDonkey;
}

int Horse::altMateType() const {
    return kind == HORSE ? EntityTypes::IdDonkey : kind == DONKEY ? EntityTypes::IdHorse : -1;
}

bool Horse::playerInteract() {
    LocalPlayer* p = level->player;
    if (!p || isBaby()) return false;
    ItemInstance* sel = p->inventory->getSelected();
    const bool has = sel && !sel->isNull();
    if (has && sel->id == ITEM_SADDLE && tamed && !saddled) {
        saddled = true;
        if (!p->inventory->isCreative()) p->inventory->consumeSelected();
        level->playSound(this, "mob.horse.leather", 0.5f, 1.0f);
        return true;
    }
    if (has && isFood(sel) && health >= getMaxHealth() && Animal::playerInteract()) return true;
    if (has && (sel->id == ITEM_WHEAT || sel->id == ITEM_APPLE || sel->id == ITEM_SUGAR || sel->id == ITEM_BREAD)) {
        if (health >= getMaxHealth() && tamed) return false;
        if (!p->inventory->isCreative()) p->inventory->consumeSelected();
        heal(sel->id == ITEM_SUGAR ? 1 : sel->id == ITEM_WHEAT ? 2 : 3);
        temper += 3;
        mouthOpen = 1.0f;
        level->playSound(this, "random.eat", 0.6f, 1.0f);
        particlesHeartBurst(x, y - heightOffset, z, bbWidth, bbHeight);
        return true;
    }
    if (rider) return false;
    p->ride(this);
    getNavigation()->stop();
    if (!tamed) buckTimer = 40 + sharedRandom.nextInt(40);
    return true;
}

bool Horse::canSpawn() {
    if (!Animal::canSpawn()) return false;
    const int bx = (int)floorf(x), by = (int)floorf(bb.y0), bz = (int)floorf(z);
    if (worldBlock(&g_world, bx, by - 1, bz) != BLOCK_GRASS) return false;
    // plains: open grass, no trees near
    for (int dx = -6; dx <= 6; dx += 3)
        for (int dz = -6; dz <= 6; dz += 3)
            for (int dy = 0; dy <= 5; dy += 2)
                if (isLog(worldBlock(&g_world, bx + dx, by + dy, bz + dz))) return false;
    return true;
}

void Horse::aiStep() {
    if (mouthOpen > 0.0f) mouthOpen -= 0.05f;
    if (rearing > 0) rearing--;
    if (rider && rider->removed) rider = 0;
    if (ridden() && !tamed && --buckTimer <= 0) {
        if (sharedRandom.nextInt(100) < temper) {
            tamed = true;
            setDespawnProtected();
            particlesHeartBurst(x, y - heightOffset, z, bbWidth, bbHeight);
        } else {
            temper += 5;
            rearing = 20;
            Entity* r = rider;
            r->ride(0);
            r->yd = 0.3f;
            level->playSound(this, kind == HORSE ? "mob.horse.angry" : "mob.donkey.angry", 0.8f, 1.0f);
            for (int i = 0; i < 7; i++)
                particlesSmoke(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth, y + 0.5f + sharedRandom.nextFloat() * bbHeight,
                               z + (sharedRandom.nextFloat() - 0.5f) * bbWidth);
        }
    }
    if (!rider && sharedRandom.nextInt(400) == 0) mouthOpen = 1.0f;   // grazing
    Animal::aiStep();
}

void Horse::travel(float xs, float yf) {
    if (!ridden() || !tamed || !saddled) {
        if (ridden()) { xs = 0; yf = 0; }
        Animal::travel(xs, yf);
        return;
    }
    Mob* r = (Mob*)rider;
    yRot = yRotO = r->yRot;
    yBodyRot = yHeadRot = yRot;
    xRot = r->xRot * 0.5f;
    xs = r->xxa * 0.5f;
    yf = r->yya;
    if (yf <= 0.0f) yf *= 0.25f;
    if (jumpCharge > 0 && onGround) {
        yd = (kind == HORSE ? 0.75f : 0.6f);
        jumpCharge = 0;
        level->playSound(this, "mob.horse.jump", 0.4f, 1.0f);
        if (yf > 0.0f) {
            const float a = yRot / RADDEG;
            xd += -sinf(a) * 0.4f;
            zd += cosf(a) * 0.4f;
        }
    }
    if (onGround) jumpCharge = 0;
    speed = 0.22f * speedMul;
    xxa = xs; yya = yf;
    Animal::travel(xs, yf);
}

// hooves: soft on grass and dirt, wood on wood, a gallop now and then when
// ridden fast (as Java plays them)
void Horse::playStepSound(int xt, int yt, int zt, int t) {
    if (t == BLOCK_TOPSNOW || isLiquidId((unsigned char)t)) { Animal::playStepSound(xt, yt, zt, t); return; }
    const bool wood = Tile::tiles[t & 0xFF]->soundType == SOUND_WOOD;
    const float sp = xd * xd + zd * zd;
    if (ridden() && sp > 0.02f && !wood) {
        level->playSound(this, "mob.horse.gallop", 0.15f, 1.0f);
        if (sharedRandom.nextInt(10) == 0) level->playSound(this, "mob.horse.breathe", 0.6f, 1.0f);
    } else {
        level->playSound(this, wood ? "mob.horse.wood" : "mob.horse.soft", 0.15f, 1.0f);
    }
}

void Horse::die(Entity* source) {
    if (rider) rider->ride(0);
    Animal::die(source);
}

void Horse::dropDeathLoot() {
    const int n = sharedRandom.nextInt(3);
    for (int i = 0; i < n; i++) spawnAtLocation(ITEM_LEATHER, 1);
    if (saddled) spawnAtLocation(ITEM_SADDLE, 1);
}

void Horse::addAdditonalSaveData(CompoundTag* tag) {
    Animal::addAdditonalSaveData(tag);
    tag->putInt("Kind", kind);
    tag->putInt("Variant", variant);
    tag->putInt("Markings", markings);
    tag->putInt("Tamed", tamed ? 1 : 0);
    tag->putInt("Saddled", saddled ? 1 : 0);
    tag->putInt("Temper", temper);
    tag->putInt("MaxHp", maxHp);
    tag->putInt("Speed", (int)(speedMul * 1000.0f));
}

void Horse::readAdditionalSaveData(CompoundTag* tag) {
    Animal::readAdditionalSaveData(tag);
    kind = tag->getInt("Kind");
    variant = tag->getInt("Variant") % 7;
    markings = tag->getInt("Markings") % 3;
    tamed = tag->getInt("Tamed") != 0;
    saddled = tag->getInt("Saddled") != 0;
    temper = tag->getInt("Temper");
    if (tag->getInt("MaxHp") > 0) maxHp = tag->getInt("MaxHp");
    if (tag->getInt("Speed") > 0) speedMul = tag->getInt("Speed") / 1000.0f;
}

// --- water mobs --------------------------------------------------------------

WaterMob::WaterMob(Level* level, int typeId)
:   Mob(level), typeId(typeId), tx(0), ty(0), tz(0), bodyPitch(0), oBodyPitch(0),
    tentacle(0), oTentacle(0), swimAnim(0), puff(0), puffTimer(0), variant(0), outOfWater(0) {
    if (typeId == EntityTypes::IdTropicalFish) {
        // Java's 22 common variants (shape, pattern, body dye, pattern dye);
        // 1 in 10 is a random mix. The clownfish (kob, orange/white) comes up most.
        static const unsigned char V[22][4] = {
            {1,1,1,7},{1,0,7,7},{1,0,7,11},{1,5,0,7},{0,1,11,7},{0,0,1,0},{0,5,6,3},{1,3,10,4},
            {1,5,0,14},{0,5,0,4},{1,2,0,7},{1,5,0,1},{0,3,9,6},{0,4,5,3},{1,4,14,0},{0,2,7,14},
            {1,3,14,0},{1,0,0,4},{0,0,14,0},{0,1,7,0},{0,3,9,4},{1,0,4,4} };
        Random& r = sharedRandom;
        int sh, pt, bc, pc;
        if (r.nextInt(10) == 0) { sh = r.nextInt(2); pt = r.nextInt(6); bc = r.nextInt(16); pc = r.nextInt(16); }
        else {
            const int k = r.nextInt(4) == 0 ? 5 : r.nextInt(22);
            sh = V[k][0]; pt = V[k][1]; bc = V[k][2]; pc = V[k][3];
        }
        variant = sh | (pt << 8) | (bc << 16) | (pc << 24);
    }
    switch (typeId) {
        case EntityTypes::IdSquid:      setSize(0.8f, 0.8f); entityRendererId = ER_SQUID_RENDERER; break;
        case EntityTypes::IdDolphin:    setSize(0.9f, 0.6f); entityRendererId = ER_FISH_RENDERER; break;
        case EntityTypes::IdPufferfish: setSize(0.7f, 0.7f); entityRendererId = ER_FISH_RENDERER; break;
        case EntityTypes::IdSalmon:     setSize(0.7f, 0.4f); entityRendererId = ER_FISH_RENDERER; break;
        default:                        setSize(0.5f, 0.3f); entityRendererId = ER_FISH_RENDERER; break;
    }
    heightOffset = 0.0f;
    health = getMaxHealth();
}

int WaterMob::getCreatureBaseType() const { return EntityTypes::BaseWaterCreature; }

int WaterMob::getMaxHealth() {
    switch (typeId) {
        case EntityTypes::IdSquid: return 10;
        case EntityTypes::IdDolphin: return 10;
        default: return 3;
    }
}

// Entity::isInWater shrinks the box by 0.4 top and bottom, which turns a fish
// (0.3-0.4 tall) inside out: resting on the sea floor at a whole block height
// it never counted as wet and slowly suffocated. Shrink by a share instead.
bool WaterMob::isInWater() {
    const float s = (bb.y1 - bb.y0) * 0.3f;
    return level->isInWater(this, bb.grow(0.0f, -s, 0.0f));
}

bool WaterMob::canSpawn() {
    const int bx = (int)floorf(x), by = (int)floorf(y), bz = (int)floorf(z);
    return isWaterId(worldBlock(&g_world, bx, by, bz)) && isWaterId(worldBlock(&g_world, bx, by + 1, bz));
}

void WaterMob::updateAi() {
    checkDespawn();
    if (removed) return;
    xxa = yya = 0.0f;
    if (!isInWater()) return;
    LocalPlayer* p = level->player;
    // fish shy away from a player close by; dolphins come to look
    if (p && typeId != EntityTypes::IdSquid && distanceToSqr(p) < 16.0f) {
        float dx = x - p->x, dy = y - (p->y - 0.8f), dz = z - p->z;
        if (typeId == EntityTypes::IdDolphin) { dx = -dx; dy = -dy * 0.3f; dz = -dz; }
        const float d = sqrtf(dx * dx + dy * dy + dz * dz) + 0.01f;
        tx = dx / d; ty = dy / d * 0.5f; tz = dz / d;
    } else if (sharedRandom.nextInt(50) == 0 || horizontalCollision || (tx == 0 && tz == 0)) {
        const float a = sharedRandom.nextFloat() * 6.2831853f;
        tx = cosf(a); tz = sinf(a);
        ty = (sharedRandom.nextFloat() - 0.5f) * 0.4f;
        // keep under the surface
        if (!isWaterId(worldBlock(&g_world, (int)floorf(x), (int)floorf(y + 1.0f), (int)floorf(z)))) ty = -0.2f;
    }
    if (typeId == EntityTypes::IdPufferfish) {
        const bool near = p && distanceToSqr(p) < 9.0f;
        if (near) puffTimer = 60;
        if (puffTimer > 0) { puffTimer--; if (puff < 2 && tickCount % 10 == 0) puff++; }
        else if (puff > 0 && tickCount % 20 == 0) puff--;
    }
}

// Fish and squid breathe water: the shared "head under water" air counter
// must not drown them (they suffocate on land instead, see aiStep).
void WaterMob::baseTick() {
    airSupply = TOTAL_AIR_SUPPLY;
    Mob::baseTick();
    airSupply = TOTAL_AIR_SUPPLY;
}

void WaterMob::aiStep() {
    oTentacle = tentacle;
    oBodyPitch = bodyPitch;
    swimAnim += 0.3f;
    if (isInWater()) {
        outOfWater = 0;
        float sp = typeId == EntityTypes::IdDolphin ? 0.06f : typeId == EntityTypes::IdSquid ? 0.025f : 0.035f;
        if (typeId == EntityTypes::IdSquid) {
            // pulses: push with the tentacles, glide, repeat
            tentacle += 0.15f;
            if (sinf(tentacle) > 0.6f) sp *= 3.0f; else sp *= 0.3f;
        }
        // stay under the surface (dolphins may come up for air): if the water
        // above the fish's back is open air, steer down
        float wantY = ty;
        if (typeId != EntityTypes::IdDolphin &&
            !isWaterId(worldBlock(&g_world, (int)floorf(x), (int)floorf(y + bbHeight + 0.45f), (int)floorf(z)))) {
            if (wantY > -0.3f) wantY = -0.3f;
            if (ty > 0.0f) ty = -ty;
        }
        xd += (tx * sp - xd) * 0.2f;
        yd += (wantY * sp - yd) * 0.2f;
        zd += (tz * sp - zd) * 0.2f;
        if (tx != 0 || tz != 0) yRot = approachAngle(yRot, atan2f(tz, tx) * RADDEG - 90.0f, 8.0f);
        const float h = sqrtf(xd * xd + zd * zd);
        bodyPitch += (-atan2f(yd, h) * RADDEG - bodyPitch) * 0.1f;
    } else {
        // flop about on land
        if (onGround && outOfWater > -1000 && sharedRandom.nextInt(10) == 0) {   // (test stands hold still)
            yd = 0.3f;
            xd += (sharedRandom.nextFloat() - 0.5f) * 0.2f;
            zd += (sharedRandom.nextFloat() - 0.5f) * 0.2f;
        }
        if (++outOfWater > 300 && tickCount % 20 == 0) hurt(0, 1);
        bodyPitch *= 0.9f;
    }
    yBodyRot = yHeadRot = yRot;
    if (typeId == EntityTypes::IdPufferfish && puff > 0 && attackTime <= 0 && playerTouches(this, 0.2f)) {
        LocalPlayer* pl = level->player;
        if (!pl->inventory->isCreative() && pl->hurt(this, puff + 1)) attackTime = 20;
    }
    if (attackTime > 0) attackTime--;
    Mob::aiStep();
}

void WaterMob::travel(float xs, float yf) {
    if (isInWater()) {
        move(xd, yd, zd);
        xd *= 0.9f; yd *= 0.9f; zd *= 0.9f;
        return;
    }
    Mob::travel(xs, yf);
}

bool WaterMob::hurt(Entity* source, int damage) {
    const bool ok = Mob::hurt(source, damage);
    if (ok && source && isInWater()) {
        // dart away
        const float dx = x - source->x, dz = z - source->z, d = sqrtf(dx * dx + dz * dz) + 0.01f;
        tx = dx / d; tz = dz / d; ty = 0.1f;
        if (typeId == EntityTypes::IdSquid)
            for (int i = 0; i < 12; i++)
                particlesLargeSmoke(x + (sharedRandom.nextFloat() - 0.5f), y + sharedRandom.nextFloat() * 0.6f,
                                    z + (sharedRandom.nextFloat() - 0.5f));
        if (typeId == EntityTypes::IdPufferfish) { puff = 2; puffTimer = 80; }
    }
    return ok;
}

void WaterMob::dropDeathLoot() {
    switch (typeId) {
        case EntityTypes::IdSquid: {
            const int n = 1 + sharedRandom.nextInt(3);
            for (int i = 0; i < n; i++) dropItem(this, ITEM_BONEMEAL, 0);   // ink sacs
            break;
        }
        case EntityTypes::IdDolphin:
            if (sharedRandom.nextInt(2)) spawnAtLocation(onFire > 0 ? ITEM_FISH_COOKED : ITEM_FISH_RAW, 1);
            break;
        case EntityTypes::IdSalmon:
            spawnAtLocation(onFire > 0 ? ITEM_SALMON_COOKED : ITEM_SALMON_RAW, 1);
            if (sharedRandom.nextInt(20) == 0) spawnAtLocation(ITEM_BONE, 1);
            break;
        case EntityTypes::IdPufferfish:
            spawnAtLocation(ITEM_PUFFERFISH, 1);
            if (sharedRandom.nextInt(20) == 0) spawnAtLocation(ITEM_BONE, 1);
            break;
        case EntityTypes::IdTropicalFish:
            spawnAtLocation(ITEM_CLOWNFISH, 1);
            if (sharedRandom.nextInt(20) == 0) spawnAtLocation(ITEM_BONE, 1);
            break;
        default:
            spawnAtLocation(onFire > 0 ? ITEM_FISH_COOKED : ITEM_FISH_RAW, 1);
            if (sharedRandom.nextInt(20) == 0) spawnAtLocation(ITEM_BONE, 1);
            break;
    }
}

void WaterMob::addAdditonalSaveData(CompoundTag* tag) {
    Mob::addAdditonalSaveData(tag);
    tag->putInt("WaterType", typeId);
    tag->putInt("Variant", variant);
}

void WaterMob::readAdditionalSaveData(CompoundTag* tag) {
    Mob::readAdditionalSaveData(tag);
    if (tag->getInt("WaterType") > 0) typeId = tag->getInt("WaterType");
    if (tag->getInt("Variant") != 0) variant = tag->getInt("Variant");
}

namespace ExtraMobs {

static int s_waterTick = 0;

void spawnWaterMobs(Level* level) {
    LocalPlayer* p = level->player;
    if (!p || g_dimension != DIM_OVERWORLD) return;
    if (++s_waterTick < 20) return;
    s_waterTick = 0;
    int squid = 0, fish = 0;
    for (size_t i = 0; i < level->entities.size(); i++) {
        Entity* e = level->entities[i];
        if (!e || e->removed) continue;
        const int t = e->getEntityTypeId();
        if (t == EntityTypes::IdSquid) squid++;
        else if (t == EntityTypes::IdCod || t == EntityTypes::IdSalmon || t == EntityTypes::IdPufferfish ||
                 t == EntityTypes::IdTropicalFish ||
                 t == EntityTypes::IdDolphin) fish++;
    }
    Random& r = Entity::sharedRandom;
    const int px = (int)floorf(p->x), pz = (int)floorf(p->z);
    for (int attempt = 0; attempt < 4; attempt++) {
        const int x = px + r.nextInt(64) - 32, z = pz + r.nextInt(64) - 32;
        const float dx = x - p->x, dz = z - p->z;
        if (dx * dx + dz * dz < 10.0f * 10.0f) continue;
        if (!level->hasChunksAt(x - 2, 0, z - 2, x + 2, 0, z + 2)) continue;
        // find the water surface in this column and how deep it is
        int top = -1;
        for (int y = 100; y > 30; y--)
            if (isWaterId(worldBlock(&g_world, x, y, z))) { top = y; break; }
        if (top < 0) continue;
        int depth = 0;
        while (depth < 12 && isWaterId(worldBlock(&g_world, x, top - depth, z))) depth++;
        if (depth < 3) continue;
        int type;
        int n;
        const int roll = r.nextInt(20);
        // fish are far more common than squid (Java: squid are a small share of water mobs)
        if (roll < 2) { if (squid >= 3) continue; type = EntityTypes::IdSquid; n = 1 + r.nextInt(2); }
        else {
            if (fish >= 24) continue;
            if (roll < 10)      { type = EntityTypes::IdCod; n = 3 + r.nextInt(4); }
            else if (roll < 14) { type = EntityTypes::IdSalmon; n = 2 + r.nextInt(3); }
            else if (roll < 18) { type = EntityTypes::IdTropicalFish; n = 2 + r.nextInt(4); }
            else if (roll < 19) { type = EntityTypes::IdPufferfish; n = 1; }
            else                { if (depth < 5) continue; type = EntityTypes::IdDolphin; n = 1 + r.nextInt(2); }
        }
        for (int i = 0; i < n; i++) {
            Mob* m = MobFactory::createMob(type, level);
            if (!m) return;
            const float sy = (float)(top - 1 - r.nextInt(depth - 2)) - 0.2f;   // never in the surface block
            m->moveTo(x + 0.5f + (r.nextFloat() - 0.5f) * 2.0f, sy, z + 0.5f + (r.nextFloat() - 0.5f) * 2.0f,
                      r.nextFloat() * 360.0f, 0.0f);
            if (!m->canSpawn()) { delete m; continue; }
            level->addEntity(m);
        }
        return;
    }
}

void stoneBroken(int x, int y, int z) {
    LocalPlayer* p = g_level.player;
    if (!p || p->inventory->isCreative() || g_dimension != DIM_OVERWORLD) return;
    if (y > 40 || Entity::sharedRandom.nextInt(120) != 0) return;
    Mob* m = MobFactory::createMob(EntityTypes::IdSilverfish, &g_level);
    if (!m) return;
    m->moveTo(x + 0.5f, (float)y, z + 0.5f, Entity::sharedRandom.nextFloat() * 360.0f, 0.0f);
    g_level.addEntity(m);
    for (int i = 0; i < 8; i++)
        particlesSmoke(x + Entity::sharedRandom.nextFloat(), y + Entity::sharedRandom.nextFloat(), z + Entity::sharedRandom.nextFloat());
}

}

// squid / fish / pufferfish / dolphin voices
const char* WaterMob::getAmbientSound() {
    if (typeId == EntityTypes::IdSquid)   return "mob.squid.idle";
    if (typeId == EntityTypes::IdDolphin) return "mob.dolphin.idle";
    return outOfWater ? (typeId == EntityTypes::IdPufferfish ? "mob.puffer.blowout" : "mob.fish.flop") : (char*)0;
}
const char* WaterMob::getHurtSound() {
    if (typeId == EntityTypes::IdSquid)      return "mob.squid.hurt";
    if (typeId == EntityTypes::IdDolphin)    return "mob.dolphin.hurt";
    if (typeId == EntityTypes::IdPufferfish) return "mob.puffer.hurt";
    return "mob.fish.hurt";
}
const char* WaterMob::getDeathSound() {
    if (typeId == EntityTypes::IdSquid)      return "mob.squid.death";
    if (typeId == EntityTypes::IdDolphin)    return "mob.dolphin.death";
    if (typeId == EntityTypes::IdPufferfish) return "mob.puffer.death";
    return "mob.fish.hurt";
}
