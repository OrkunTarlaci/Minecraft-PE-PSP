#ifndef MCPSP_WORLD_ITEM_FOOD_ITEM_H
#define MCPSP_WORLD_ITEM_FOOD_ITEM_H

#include "world/item/item.h"

class FoodItem : public Item {
public:

    static const int EAT_TICKS = 32;

    FoodItem(short id, int nutrition, bool isMeat, int icon, float sat = 0.6f)
        : Item(id), nutrition(nutrition), icon(icon), meat(isMeat), saturation(sat) {}
    virtual bool isFood() const { return true; }
    virtual int  getIcon(short data) const { return icon; }

    virtual void use(ItemInstance* item, Player* player, World* world);
    virtual int  getMaxUseDuration() const { return EAT_TICKS; }
    virtual void useTimeDepleted(ItemInstance* item, Player* player);
    virtual int  getUseAnimation() const { return 1; }
    int  getNutrition() const { return nutrition; }
    bool isMeat() const { return meat; }
    float getSaturation() const { return saturation; }
protected:
    int  nutrition;
    int  icon;
    bool meat;
    float saturation;
};

// Golden apple (data 0, gold nuggets) and enchanted golden apple (data 1,
// gold blocks): can be eaten on a full stomach and give status effects.
class GoldenAppleItem : public FoodItem {
public:
    GoldenAppleItem(short id, int icon) : FoodItem(id, 4, false, icon, 1.2f) {}
    virtual void use(ItemInstance* item, Player* player, World* world);
};

class BowlFoodItem : public FoodItem {
public:
    BowlFoodItem(short id, int nutrition, int icon, float sat = 0.6f) : FoodItem(id, nutrition, false, icon, sat) {
        maxStackSize = 1;
    }
    virtual void useTimeDepleted(ItemInstance* item, Player* player);
};

class SeedFoodItem : public FoodItem {
public:
    short plantTile;

    SeedFoodItem(short id, int nutrition, short plantTile, int icon, float sat = 0.6f)
        : FoodItem(id, nutrition, false, icon, sat), plantTile(plantTile) {}
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face, float, float, float);

    virtual bool placesTile() const { return true; }
    virtual short plantedTileId() const { return plantTile; }
};

#endif
