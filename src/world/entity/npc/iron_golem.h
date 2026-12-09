#ifndef MCPSP_WORLD_ENTITY_NPC_IRON_GOLEM_H
#define MCPSP_WORLD_ENTITY_NPC_IRON_GOLEM_H

#include "world/entity/path_finder_mob.h"

class CompoundTag;

// Big, slow and strong: guards villages (one stands at every well) and goes
// after any monster that comes close. Players can build one: a T of four iron
// blocks with a pumpkin on top.
class IronGolem : public PathfinderMob {
public:
    IronGolem(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 100; }
    virtual bool useNewAi() { return true; }
    virtual bool removeWhenFarAway() { return false; }
    virtual Entity* findAttackTarget();
    virtual bool doHurtTarget(Entity* target);
    virtual void knockback(Entity* source, int damage, float xdir, float zdir) {}
    virtual void causeFallDamage(float) {}
    virtual void dropDeathLoot();
    virtual void aiStep();
    virtual float getWalkTargetValue(int x, int y, int z);

    virtual const char* getHurtSound()  { return "mob.irongolem.hit"; }
    virtual const char* getDeathSound() { return "mob.irongolem.death"; }
    virtual void playStepSound(int xt, int yt, int zt, int t);
    virtual float getSoundVolume() { return 1.0f; }

    void setHome(int x, int z) { homeX = x; homeZ = z; hasHome = true; }
    bool playerCreated;

    int attackAnim;   // ticks left of the arm swing (renderer)

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    bool hasHome;
    int  homeX, homeZ;
};

// Called after a pumpkin is placed: builds a golem from an iron-block T below.
bool ironGolemTrySummon(int x, int y, int z);

#endif
