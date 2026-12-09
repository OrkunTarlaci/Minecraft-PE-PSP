
#ifndef MCPSP_WORLD_ENTITY_PLAYER_H
#define MCPSP_WORLD_ENTITY_PLAYER_H

#include "world/entity/mob.h"
#include "world/item/item_instance.h"

class Inventory;

class Player : public Mob {
public:
    Player(Level* level);
    virtual ~Player();

    virtual float getHeadHeight() { return 0.12f; }

    void drop(ItemInstance* item);
    void drop(ItemInstance* item, bool randomly);

    void attack(Entity* target);

    Inventory* inventory;

    static const int NUM_ARMOR = 4;
    ItemInstance armor[NUM_ARMOR];

    ItemInstance* getArmor(int slot);
    void setArmor(int slot, const ItemInstance* item);
    virtual int getArmorValue();
    void hurtArmor(int dmg);

    float bob, oBob, tilt, oTilt;

    float xCloak, yCloak, zCloak, xCloakO, yCloakO, zCloakO;

    float xBob, yBob, xBobO, yBobO;

    ItemInstance item;
    int useItemDuration;

    bool isUsingItem() const        { return !item.isNull(); }
    ItemInstance* getUseItem()      { return &item; }
    int  getUseItemDuration() const { return useItemDuration; }

    int  getTicksUsingItem() const;
    void startUsingItem(const ItemInstance& used, int duration);
    void stopUsingItem();
    void releaseUsingItem();
    void completeUsingItem();

    void spawnEatParticles(const ItemInstance* used, int count);

    virtual bool isPlayer() { return true; }

    virtual float getRidingHeight() { return heightOffset - 0.5f; }

    virtual float getBaseSpeed() { return 0.1f; }
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 20; }

    int score;
    int getScore() const { return score; }
    virtual void awardKillScore(Entity* victim, int amount);

    // experience: whole levels plus progress (0..1) toward the next one
    int   xpLevel;
    float xpProgress;
    unsigned int enchSeed;   // picks the enchanting table's offers
    int   lastAttackedId = 0, lastAttackedTick = 0;   // for tame wolves
    // Sprinting (Java/PE): double-tap forward. 30% faster on the ground,
    // a longer sprint-jump, extra knockback on the first hit; costs hunger.
    bool  sprinting = false;
    virtual float getWalkingSpeedModifier() { return sprinting ? 1.3f : 1.0f; }
    void giveXp(int points);

    enum { BED_OK = 0, BED_NOT_POSSIBLE_HERE = 1, BED_NOT_POSSIBLE_NOW = 2,
           BED_TOO_FAR_AWAY = 3, BED_OTHER_PROBLEM = 4, BED_NOT_SAFE = 5 };
    static const int SLEEP_DURATION = 100;
    bool  sleeping;
    short sleepCounter;
    int   bedX, bedY, bedZ;

    int   respawnX, respawnY, respawnZ;
    bool hasRespawnPosition() const { return respawnY >= 0; }
    void setRespawnPosition(int x, int y, int z) { respawnX = x; respawnY = y; respawnZ = z; }

    bool isSleeping() const { return sleeping; }
    bool isSleepingLongEnough() const { return sleeping && sleepCounter >= SLEEP_DURATION; }
    int  startSleepInBed(int x, int y, int z);
    void stopSleepInBed(bool forcefulWakeUp, bool saveRespawnPoint);
    void sleepTick();
    bool checkBed();

    virtual bool hurt(Entity* source, int dmg);

    virtual void causeFallDamage(float dist);

    virtual void travel(float xs, float yf);

    // hunger, the way today's Minecraft keeps it (FoodData)
    int   foodLevel = 20, lastFoodLevel = 20;
    float foodSaturation = 5.0f, foodExhaustion = 0.0f;
    int   foodTimer = 0;
    float healCarry = 0.0f;
    // the few status effects food can give (ticks left, amplifier)
    int   poisonTicks = 0, poisonAmp = 0;
    int   hungerTicks = 0, hungerAmp = 0;
    int   nauseaTicks = 0;
    // golden apples: regeneration, absorption (extra hearts), resistance, fire resistance
    int   regenTicks = 0, regenAmp = 0;
    int   absorbHp = 0, absorbTicks = 0;
    int   resistTicks = 0, fireResTicks = 0;
    virtual void actuallyHurt(int dmg);
    void  causeFoodExhaustion(float amount);
    bool  canEat(bool always) const { return always || foodLevel < 20; }
    void  eat(int nutrition, float saturationModifier);
    void  foodTick();
    void  resetFood();

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
};

struct World;
extern const int BED_HEAD_OFF[4][2];
bool bedFindStandUpPosition(World* w, int x, int y, int z, int dir, int* ox, int* oy, int* oz);

#endif
