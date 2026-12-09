#ifndef MCPSP_WORLD_ENTITY_MONSTER_ENDERMAN_H
#define MCPSP_WORLD_ENTITY_MONSTER_ENDERMAN_H

#include "world/entity/monster/monster.h"

class CompoundTag;

// Tall, neutral until hurt or stared at, teleports away from projectiles and
// water. Lives in the End and wanders the Overworld at night.
class Enderman : public Monster {
public:
    Enderman(Level* level);
    virtual int  getMaxHealth() { return 40; }
    virtual int  getEntityTypeId() const;
    virtual void aiStep();
    virtual bool hurt(Entity* source, int damage);
    virtual void dropDeathLoot();
    virtual bool canSpawn();

    virtual const char* getAmbientSound() { return "mob.endermen.idle"; }
    virtual const char* getHurtSound()  { return "mob.endermen.hit"; }
    virtual const char* getDeathSound() { return "mob.endermen.death"; }

    bool isAngry() const { return angerTime > 0; }
    bool teleportRandom();
    bool teleportTowards(Entity* e);

protected:
    virtual Entity* findAttackTarget();
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    bool teleportTo(float tx, float ty, float tz);
    bool playerStaring();
    int angerTime;
};

#endif
