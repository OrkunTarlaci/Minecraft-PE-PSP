#ifndef MCPSP_WORLD_ENTITY_MONSTER_BLAZE_H
#define MCPSP_WORLD_ENTITY_MONSTER_BLAZE_H

#include "world/entity/monster/monster.h"

// Nether: floats, rises to its target's eye height and shoots bursts of three
// small fireballs. Immune to fire, drops Blaze Rods.
class Blaze : public Monster {
public:
    Blaze(Level* level);
    virtual int  getMaxHealth() { return 20; }
    virtual int  getEntityTypeId() const;
    virtual void aiStep();
    virtual void causeFallDamage(float) {}
    virtual void dropDeathLoot();
    virtual bool canSpawn() { return Mob::canSpawn(); }
    virtual float getBrightness(float) { return 1.0f; }

    virtual const char* getAmbientSound() { return "mob.blaze.breathe"; }
    virtual const char* getHurtSound()  { return "mob.blaze.hit"; }
    virtual const char* getDeathSound() { return "mob.blaze.death"; }

    bool charged;   // glowing, about to fire (renderer)

protected:
    virtual void checkHurtTarget(Entity* target, float d);

private:
    int attackStep;
    int heightOffsetTicks;
    float hoverOffset;
};

#endif
