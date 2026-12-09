#ifndef MCPSP_WORLD_ENTITY_BOSS_ENDER_DRAGON_H
#define MCPSP_WORLD_ENTITY_BOSS_ENDER_DRAGON_H

// The End's boss fight, after Java Edition 1.8: the Ender Dragon circles the
// island, dives at the player and is healed by the End Crystals that sit on
// the obsidian pillars. Killing it opens the exit portal in the middle.

#include "world/entity/mob.h"

// Saved in level.dat ("EndFlags").
extern int g_endFlags;
enum { END_FLAG_SETUP = 1, END_FLAG_DRAGON_KILLED = 2, END_FLAG_CREDITS_SEEN = 4,
       END_FLAG_ROUND_PILLARS = 8 };   // the pillars are the round, lower ones

// Called every tick while the player is in the End: places the crystals the
// first time and makes sure a living dragon is there until it is killed.
void endBossTick();

class EnderCrystal : public Entity {
public:
    EnderCrystal(Level* level);
    virtual void  tick();
    virtual int   getEntityTypeId() const;
    virtual bool  isPickable() { return !removed; }
    virtual bool  hurt(Entity* source, int damage);
    virtual float getShadowHeightOffs() { return 0.0f; }
    virtual float getBrightness(float) { return 1.0f; }
    virtual bool  shouldRenderAtSqrDistance(float d) { return d < 128.0f * 128.0f; }
    virtual void  addAdditonalSaveData(CompoundTag* ) {}
    virtual void  readAdditionalSaveData(CompoundTag* ) {}

    int innerRotation;
};

class EnderDragon : public Mob {
public:
    EnderDragon(Level* level);
    virtual int   getMaxHealth() { return 200; }
    virtual int   getEntityTypeId() const;
    virtual void  tick();
    virtual void  aiStep();
    virtual bool  hurt(Entity* source, int damage);
    virtual void  knockback(Entity*, int, float, float) {}
    virtual bool  removeWhenFarAway() { return false; }
    virtual bool  isPushable() { return false; }
    virtual void  causeFallDamage(float) {}
    virtual float getBrightness(float) { return 1.0f; }
    virtual bool  shouldRenderAtSqrDistance(float d) { return d < 160.0f * 160.0f; }
    virtual const char* getHurtSound()  { return "mob.enderdragon.hit"; }
    virtual const char* getDeathSound() { return "mob.enderdragon.end"; }
    virtual void  addAdditonalSaveData(CompoundTag* tag);
    virtual void  readAdditionalSaveData(CompoundTag* tag);

    // yaw and height a few ticks ago (Java getMovementOffsets), for the neck and tail
    void latencyPos(int step, float a, float out[2]) const;

    float animTime, oAnimTime;
    int   deathTicks;
    int   healingCrystalId;     // entity id of the crystal beaming at it, 0 if none
    float beamX, beamY, beamZ;  // that crystal's position, for the renderer

private:
    void  newTarget();
    void  updateCrystal();
    void  touchPlayer();
    void  deathStep();
    void  setDragonBB();
    void  headPos(float* hx, float* hy, float* hz) const;
    void  sound(const char* name, float volume, float pitch);

    float ring[64][2];
    int   ringIdx;
    float targetX, targetY, targetZ;
    bool  chasePlayer;
    bool  forceNewTarget;
    float randomYawVelocity;
    int   growlTime;
    // rests in the middle of the island now and then (0 flying, 1 coming in, 2 resting)
    int   perchState, perchTime, perchCooldown;
    float perchY;
    bool  startPerch();
};

#endif
