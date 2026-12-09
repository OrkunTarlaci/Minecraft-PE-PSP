#ifndef MCPSP_WORLD_ITEM_ENCHANT_H
#define MCPSP_WORLD_ITEM_ENCHANT_H

#include "world/item/item_instance.h"

struct World;

// Enchantments an item can carry (ItemInstance::ench holds up to two).
enum {
    ENCH_NONE = 0,
    ENCH_PROTECTION, ENCH_FEATHER_FALLING,
    ENCH_SHARPNESS, ENCH_KNOCKBACK, ENCH_FIRE_ASPECT,
    ENCH_EFFICIENCY, ENCH_UNBREAKING,
    ENCH_POWER, ENCH_PUNCH, ENCH_FLAME, ENCH_INFINITY,
    ENCH_COUNT
};

int  enchLevel(const ItemInstance& it, int type);
bool enchAdd(ItemInstance& it, int type, int level);
const char* enchName(int type);
const char* enchRoman(int level);
// "Sharpness II, Unbreaking I" (empty when the item has none)
void enchDescribe(const ItemInstance& it, char* buf, int size);
// true for tools, weapons, armour and bows that carry no enchantment yet
bool enchCanEnchant(const ItemInstance& it);

// Bookshelves around an enchanting table (0..15), counted the Java way.
int  enchBookshelves(World* w, int x, int y, int z);

// The table's three offers for this item. cost[i] is the level the player
// needs; clueType / clueLevel is the first enchantment the offer will give.
struct EnchOffer { int cost; int clueType; int clueLevel; };
void enchRollOffers(unsigned int seed, int shelves, const ItemInstance& it, EnchOffer out[3]);
// Puts offer `slot` on the item (same roll as enchRollOffers).
void enchApply(unsigned int seed, int slot, int cost, ItemInstance& it);

// Experience: points needed to go from `level` to the next one (Java curve).
int  xpNeededForLevel(int level);

#endif
