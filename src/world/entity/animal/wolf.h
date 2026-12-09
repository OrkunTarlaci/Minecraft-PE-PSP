#ifndef MCPSP_WORLD_ENTITY_ANIMAL_WOLF_H
#define MCPSP_WORLD_ENTITY_ANIMAL_WOLF_H

#include "world/entity/animal/animal.h"

class CompoundTag;

// Pale wolf. Wild ones roam forests in packs, hunt sheep now and then and
// bite back when hurt. A bone may tame one (1 in 3): a tame wolf follows the
// player, sits or stands on use, and goes for whatever hurts or is hit by
// its owner. Meat heals a tame wolf.
class Wolf : public Animal {
public:
    Wolf(Level* level);

    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return tamed ? 20 : 8; }
    virtual bool useNewAi() { return true; }
    virtual bool canSpawn();
    virtual Entity* findAttackTarget();
    virtual bool doHurtTarget(Entity* target);
    virtual bool hurt(Entity* source, int damage);
    virtual bool playerInteract();
    virtual bool isFood(ItemInstance* item);
    virtual Animal* getBreedOffspring(Animal* partner);
    virtual bool canMate(Animal* other);
    virtual void aiStep();
    virtual int  getDeathLoot() { return 0; }

    virtual const char* getAmbientSound();
    virtual const char* getHurtSound()    { return "mob.wolf.hurt"; }
    virtual const char* getDeathSound()   { return "mob.wolf.death"; }
    virtual float getVoicePitch() { return 1.5f; }

    bool tamed, sitting, angry;
    // tail lift for the renderer (radians)
    float tailAngle();

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
};

#endif
