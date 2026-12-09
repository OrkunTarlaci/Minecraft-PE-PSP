#ifndef MCPSP_WORLD_ENTITY_EXTRA_MOBS_H
#define MCPSP_WORLD_ENTITY_EXTRA_MOBS_H

// The newer mobs: slimes and magma cubes, wither skeletons, zombie villagers,
// witches, silverfish, ocelots and cats, the snow golem, horses (with donkeys
// and mules) and the water mobs (squid, cod, salmon, pufferfish, dolphin).

#include "world/entity/monster/monster.h"
#include "world/entity/monster/zombie.h"
#include "world/entity/animal/animal.h"
#include "world/entity/path_finder_mob.h"
#include <stdlib.h>

class CompoundTag;

// Bounces at the player and splits in two to four smaller ones on death.
// Slimes live in the deep caves and in swamps at night; magma cubes are the
// Nether's version (fire-proof, harder, jump higher).
class Slime : public Monster {
public:
    Slime(Level* level, bool magma = false);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return size * size; }
    virtual int  getArmorValue() { return magma ? size * 3 : 0; }
    virtual void updateAi();
    virtual void aiStep();
    virtual void die(Entity* source);
    virtual void dropDeathLoot();
    virtual bool canSpawn();
    virtual void causeFallDamage(float) {}
    virtual void jumpFromGround();
    virtual const char* getHurtSound()  { return magma ? (size > 1 ? "mob.magmacube.big" : "mob.magmacube.small")
                                                        : (size > 1 ? "mob.slime.big" : "mob.slime.small"); }
    virtual const char* getDeathSound() { return getHurtSound(); }
    virtual float getSoundVolume() { return 0.4f * size; }

    void setSlimeSize(int s);
    int  size;
    bool magma;
    float squish, oSquish;   // renderer

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
private:
    int jumpDelay;
    float targetSquish;
};

// Fortress guard: tall, black, a stone sword that hits hard.
class WitherSkeleton : public Monster {
public:
    WitherSkeleton(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 20; }
    virtual bool useNewAi() { return true; }
    virtual bool canSpawn() { return Mob::canSpawn(); }
    virtual bool doHurtTarget(Entity* target);
    virtual void dropDeathLoot();
    virtual const char* getAmbientSound() { return "mob.skeleton"; }
    virtual const char* getHurtSound()    { return "mob.skeletonhurt"; }
    virtual const char* getDeathSound()   { return "mob.skeletonhurt"; }
    virtual float getVoicePitch() { return 0.7f; }
};

// A zombie in villager clothes: one in twenty zombies, and every villager a
// zombie kills.
class ZombieVillager : public Zombie {
public:
    ZombieVillager(Level* level);
    virtual int getEntityTypeId() const;
};

// Throws harming potions from a distance and drinks a healing one when hurt.
// Lives in swamp huts; now and then walks the night elsewhere.
class Witch : public Monster {
public:
    Witch(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 26; }
    virtual bool useNewAi() { return true; }
    virtual void aiStep();
    virtual void performRangedAttack(Entity* target, float uncertainty);
    virtual void dropDeathLoot();
    virtual bool canSpawn();
    virtual const char* getAmbientSound() { return "mob.witch.idle"; }
    virtual const char* getHurtSound()    { return "mob.witch.hurt"; }
    virtual const char* getDeathSound()   { return "mob.witch.death"; }
    int drinking;   // ticks left of drinking (renderer holds the bottle up)
};

// Small, fast and weak; hides in the stone deep down and comes out when it
// is broken.
class Silverfish : public Monster {
public:
    Silverfish(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 8; }
    virtual bool useNewAi() { return true; }
    virtual bool canSpawn() { return Mob::canSpawn(); }
    virtual void dropDeathLoot() {}
    virtual const char* getAmbientSound() { return "mob.silverfish.say"; }
    virtual const char* getHurtSound()    { return "mob.silverfish.hit"; }
    virtual const char* getDeathSound()   { return "mob.silverfish.kill"; }
};

// Ocelots are shy jungle cats; cats live in villages and can be tamed with
// raw fish. A tame cat follows, sits on use, and creepers keep away from it.
class Ocelot : public Animal {
public:
    Ocelot(Level* level, bool cat = false);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 10; }
    virtual bool useNewAi() { return true; }
    virtual bool isFood(ItemInstance* item);
    virtual Animal* getBreedOffspring(Animal* partner);
    virtual bool playerInteract();
    virtual void aiStep();
    virtual bool hurt(Entity* source, int damage);
    virtual void causeFallDamage(float) {}
    virtual int  getDeathLoot() { return 0; }
    virtual const char* getAmbientSound() {
        if (!cat && !tamed) return (char*)0;
        return (tamed && (rand() & 3) == 0) ? "mob.cat.purreow" : "mob.cat.meow"; }
    virtual const char* getHurtSound()  { return "mob.cat.hitt"; }
    virtual const char* getDeathSound() { return "mob.cat.hitt"; }
    virtual float getSoundVolume() { return 0.4f; }

    bool cat, tamed, sitting;
    int  catType;   // 0..10: tabby, tuxedo, red, siamese, british shorthair, calico, persian, ragdoll, white, jellie, black

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
};

// Two snow blocks with a pumpkin on top: throws snowballs at monsters and
// leaves a trail of snow.
class SnowGolem : public PathfinderMob {
public:
    SnowGolem(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 4; }
    virtual bool useNewAi() { return true; }
    virtual bool removeWhenFarAway() { return false; }
    virtual Entity* findAttackTarget();
    virtual void aiStep();
    virtual void dropDeathLoot();
    virtual const char* getHurtSound()  { return "step.cloth"; }
    virtual const char* getDeathSound() { return "step.cloth"; }
};
// Called after a pumpkin is placed: builds a snow golem from two snow blocks.
bool snowGolemTrySummon(int x, int y, int z);

// Horses, donkeys and mules. Mount one with an empty hand: a wild one bucks
// the rider off until it has been ridden enough to trust them. A tame one
// with a saddle can be steered; jump makes it leap.
class Horse : public Animal {
public:
    enum { HORSE, DONKEY, MULE };
    Horse(Level* level, int kind = HORSE);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return maxHp; }
    virtual bool useNewAi() { return true; }
    virtual bool isFood(ItemInstance* item);
    virtual Animal* getBreedOffspring(Animal* partner);
    virtual bool playerInteract();
    virtual bool canSpawn();
    virtual bool canMate(Animal* other);
    virtual int  altMateType() const;
    virtual void aiStep();
    virtual void travel(float xs, float yf);
    virtual float getRideHeight() { return bbHeight * 0.62f; }
    virtual void causeFallDamage(float d) { Animal::causeFallDamage(d - 3.0f); }
    virtual void dropDeathLoot();
    virtual const char* getAmbientSound() { return kind == HORSE ? "mob.horse.idle" : "mob.donkey.idle"; }
    virtual const char* getHurtSound()    { return kind == HORSE ? "mob.horse.hit" : "mob.donkey.hit"; }
    virtual const char* getDeathSound()   { return kind == HORSE ? "mob.horse.death" : "mob.donkey.death"; }
    virtual void playStepSound(int xt, int yt, int zt, int t);
    virtual float getSoundVolume() { return 0.8f; }
    virtual void die(Entity* source);

    void requestJump() { if (onGround && jumpCharge == 0) jumpCharge = 1; }
    bool ridden();

    int  kind, variant, markings;
    bool tamed, saddled;
    int  temper, buckTimer, jumpCharge, maxHp;
    float speedMul;
    float mouthOpen;   // renderer: grazing/rearing poses
    int   rearing;

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
};

// Squid, cod, salmon, pufferfish and dolphin: they swim about in water, flop
// on land and drop their loot.
class WaterMob : public Mob {
public:
    WaterMob(Level* level, int typeId);
    virtual int  getEntityTypeId() const { return typeId; }
    virtual int  getCreatureBaseType() const;
    virtual int  getMaxHealth();
    virtual bool canSpawn();
    virtual void updateAi();
    virtual void baseTick();
    virtual void aiStep();
    virtual void travel(float xs, float yf);
    virtual void dropDeathLoot();
    virtual bool hurt(Entity* source, int damage);
    virtual bool isPushable() { return false; }
    virtual bool isInWater();
    virtual const char* getAmbientSound();
    virtual const char* getHurtSound();
    virtual const char* getDeathSound();

    int typeId;
    float tx, ty, tz;     // swim direction
    float bodyPitch, oBodyPitch, tentacle, oTentacle, swimAnim;
    int puff, puffTimer;  // pufferfish
    int variant;          // tropical fish: shape | pattern << 8 | base << 16 | pattern colour << 24
    int outOfWater;

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
};

namespace ExtraMobs {
    // Spawns squid and fish in the water around the player now and then.
    void spawnWaterMobs(Level* level);
    // Breaking stone deep down may set a silverfish free.
    void stoneBroken(int x, int y, int z);
}

#endif
