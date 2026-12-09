#ifndef MCPSP_WORLD_ENTITY_NPC_VILLAGER_H
#define MCPSP_WORLD_ENTITY_NPC_VILLAGER_H

#include "world/entity/path_finder_mob.h"

class CompoundTag;

// One offer of a villager, as in Java 1.3-1.7 (MerchantRecipe): give
// costA (and costB), get the result. An offer locks after maxUses trades.
struct MerchantRecipe {
    short aId, aCount, bId, bCount;
    short outId, outCount;
    unsigned char enchant;      // 0, or the seed (1..255) of the enchantment the result gets
    unsigned char uses, maxUses;
    bool locked() const { return uses >= maxUses; }
};

// Villagers live in the generated villages. Each one has a profession (its
// robe colour and its trades) and a home it wanders around. Trading follows
// the first system Java had: a villager starts with one offer, using its
// newest offer adds another, and offers lock after some trades until the
// villager refreshes them.
class Villager : public PathfinderMob {
public:
    enum { FARMER, LIBRARIAN, PRIEST, SMITH, BUTCHER, NITWIT, PROFESSIONS };

    Villager(Level* level);
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 20; }
    virtual bool useNewAi() { return true; }
    virtual bool removeWhenFarAway() { return false; }
    virtual bool playerInteract();
    virtual float getWalkTargetValue(int x, int y, int z);
    virtual void aiStep();
    virtual void die(Entity* source);
    virtual const char* getAmbientSound() { return "mob.villager.idle"; }
    virtual const char* getHurtSound()    { return "mob.villager.hit"; }
    virtual const char* getDeathSound()   { return "mob.villager.death"; }

    void setProfession(int p) { profession = (p >= 0 && p < PROFESSIONS) ? p : FARMER; }
    void setHome(int x, int y, int z) { homeX = x; homeY = y; homeZ = z; hasHome = true; }

    // Text for the HUD: what this villager buys and sells.
    void describeTrades(char* out, int n);
    static const char* professionName(int p);

    int profession;

    static const int MAX_RECIPES = 16;
    MerchantRecipe recipes[MAX_RECIPES];
    int  recipeCount;
    int  resetTimer;        // ticks until the villager restocks after its newest offer was used
    bool pendingRefresh;
    bool trading;           // the trade screen is open on this villager
    void ensureRecipes();
    void addRecipes(int count);
    void useRecipe(int i);

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

private:
    bool hasHome;
    int  homeX, homeY, homeZ;
};

#endif
