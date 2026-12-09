// Enchantments: storage on ItemInstance::ench, the enchanting table's offers
// (Java 1.8 rules: bookshelves raise the costs, 1-3 lapis and levels) and the
// experience curve.
#include "client/lang/lang.h"
#include "world/item/enchant.h"
#include "world/item/item.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include <stdio.h>
#include <string.h>

int enchLevel(const ItemInstance& it, int type) {
    for (int s = 0; s < 2; s++) {
        int e = (it.ench >> (s * 8)) & 0xFF;
        if ((e & 15) == type && type) return e >> 4;
    }
    return 0;
}

bool enchAdd(ItemInstance& it, int type, int level) {
    if (type <= 0 || type >= ENCH_COUNT || level <= 0) return false;
    if (level > 15) level = 15;
    for (int s = 0; s < 2; s++) {
        int e = (it.ench >> (s * 8)) & 0xFF;
        if (e == 0 || (e & 15) == type) {
            it.ench = (unsigned short)((it.ench & ~(0xFF << (s * 8))) | ((type | (level << 4)) << (s * 8)));
            return true;
        }
    }
    return false;
}

const char* enchName(int type) {
    switch (type) {
        case ENCH_PROTECTION:      return "Protection";
        case ENCH_FEATHER_FALLING: return "Feather Falling";
        case ENCH_SHARPNESS:       return "Sharpness";
        case ENCH_KNOCKBACK:       return "Knockback";
        case ENCH_FIRE_ASPECT:     return "Fire Aspect";
        case ENCH_EFFICIENCY:      return "Efficiency";
        case ENCH_UNBREAKING:      return "Unbreaking";
        case ENCH_POWER:           return "Power";
        case ENCH_PUNCH:           return "Punch";
        case ENCH_FLAME:           return "Flame";
        case ENCH_INFINITY:        return "Infinity";
        default:                   return "";
    }
}

const char* enchRoman(int level) {
    static const char* R[] = { "", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X" };
    return (level >= 0 && level <= 10) ? R[level] : "X";
}

void enchDescribe(const ItemInstance& it, char* buf, int size) {
    buf[0] = 0;
    int len = 0;
    for (int s = 0; s < 2; s++) {
        int e = (it.ench >> (s * 8)) & 0xFF;
        if (!e) continue;
        len += snprintf(buf + len, size - len, "%s%s %s", len ? ", " : "", langTr(enchName(e & 15)), enchRoman(e >> 4));
        if (len >= size) { buf[size - 1] = 0; return; }
    }
}

enum Kind { K_NONE, K_SWORD, K_TOOL, K_ARMOR, K_BOOTS, K_BOW };

static Kind kindOf(short id) {
    switch (id) {
        case ITEM_SWORD_WOOD: case ITEM_SWORD_STONE: case ITEM_SWORD_IRON:
        case ITEM_SWORD_GOLD: case ITEM_SWORD_DIAMOND:
            return K_SWORD;
        case ITEM_SHOVEL_WOOD: case ITEM_SHOVEL_STONE: case ITEM_SHOVEL_IRON:
        case ITEM_SHOVEL_GOLD: case ITEM_SHOVEL_DIAMOND:
        case ITEM_PICKAXE_WOOD: case ITEM_PICKAXE_STONE: case ITEM_PICKAXE_IRON:
        case ITEM_PICKAXE_GOLD: case ITEM_PICKAXE_DIAMOND:
        case ITEM_HATCHET_WOOD: case ITEM_HATCHET_STONE: case ITEM_HATCHET_IRON:
        case ITEM_HATCHET_GOLD: case ITEM_HATCHET_DIAMOND:
            return K_TOOL;
        case ITEM_BOW:
            return K_BOW;
        default:
            if (id >= ITEM_HELMET_CLOTH && id <= ITEM_BOOTS_GOLD)
                return ((id - ITEM_HELMET_CLOTH) % 4 == 3) ? K_BOOTS : K_ARMOR;
            return K_NONE;
    }
}

bool enchCanEnchant(const ItemInstance& it) {
    return !it.isNull() && it.ench == 0 && kindOf(it.id) != K_NONE;
}

struct Cand { int type, weight, max; };

static int candidates(Kind k, Cand* out) {
    int n = 0;
    switch (k) {
        case K_SWORD:
            out[n++] = { ENCH_SHARPNESS, 10, 5 };
            out[n++] = { ENCH_KNOCKBACK, 5, 2 };
            out[n++] = { ENCH_FIRE_ASPECT, 2, 2 };
            out[n++] = { ENCH_UNBREAKING, 5, 3 };
            break;
        case K_TOOL:
            out[n++] = { ENCH_EFFICIENCY, 10, 5 };
            out[n++] = { ENCH_UNBREAKING, 5, 3 };
            break;
        case K_BOOTS:
            out[n++] = { ENCH_FEATHER_FALLING, 5, 4 };
            // fall through: boots take armour enchantments too
        case K_ARMOR:
            out[n++] = { ENCH_PROTECTION, 10, 4 };
            out[n++] = { ENCH_UNBREAKING, 5, 3 };
            break;
        case K_BOW:
            out[n++] = { ENCH_POWER, 10, 5 };
            out[n++] = { ENCH_PUNCH, 2, 2 };
            out[n++] = { ENCH_FLAME, 2, 1 };
            out[n++] = { ENCH_INFINITY, 1, 1 };
            break;
        default: break;
    }
    return n;
}

struct Rng {
    unsigned int s;
    explicit Rng(unsigned int seed) : s(seed ? seed : 0x1234567u) {}
    unsigned int next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    int next(int n) { return n > 0 ? (int)(next() % (unsigned)n) : 0; }
};

static int levelFor(Rng& r, int cost, int max) {
    int lvl = 1 + (cost + r.next(cost / 4 + 1)) * max / 31;
    return lvl < 1 ? 1 : lvl > max ? max : lvl;
}

static int pick(Rng& r, const Cand* c, int n, int exclude) {
    int total = 0;
    for (int i = 0; i < n; i++) if (c[i].type != exclude) total += c[i].weight;
    if (total <= 0) return -1;
    int w = r.next(total);
    for (int i = 0; i < n; i++) {
        if (c[i].type == exclude) continue;
        if (w < c[i].weight) return i;
        w -= c[i].weight;
    }
    return -1;
}

// The first enchantment of an offer, and (rarely) a second one.
static void roll(unsigned int seed, int slot, int cost, Kind k, int* t1, int* l1, int* t2, int* l2) {
    Cand c[6];
    int n = candidates(k, c);
    *t1 = *l1 = *t2 = *l2 = 0;
    if (!n) return;
    Rng r(seed * 2654435761u + (unsigned)slot * 40503u + (unsigned)cost * 977u);
    r.next(); r.next();
    int i = pick(r, c, n, 0);
    if (i < 0) return;
    *t1 = c[i].type; *l1 = levelFor(r, cost, c[i].max);
    // Infinity and the other bow enchantments do not exclude each other here;
    // a second enchantment comes with chance about cost / 50
    if (r.next(50) <= cost) {
        int j = pick(r, c, n, *t1);
        if (j >= 0) { *t2 = c[j].type; *l2 = levelFor(r, cost / 2 + 1, c[j].max); }
    }
}

void enchRollOffers(unsigned int seed, int shelves, const ItemInstance& it, EnchOffer out[3]) {
    if (shelves > 15) shelves = 15;
    Rng r(seed ^ 0x5bd1e995u);
    r.next();
    int base = 1 + r.next(8) + shelves / 2 + r.next(shelves + 1);
    int c0 = base / 3;          if (c0 < 1) c0 = 1;
    int c1 = base * 2 / 3 + 1;
    int c2 = base > shelves * 2 ? base : shelves * 2;
    if (c1 <= c0) c1 = c0 + 1;
    if (c2 <= c1) c2 = c1 + 1;
    const int cost[3] = { c0, c1, c2 };
    Kind k = kindOf(it.id);
    for (int s = 0; s < 3; s++) {
        int t1, l1, t2, l2;
        roll(seed, s, cost[s], k, &t1, &l1, &t2, &l2);
        out[s].cost = cost[s];
        out[s].clueType = t1;
        out[s].clueLevel = l1;
    }
}

void enchApply(unsigned int seed, int slot, int cost, ItemInstance& it) {
    int t1, l1, t2, l2;
    roll(seed, slot, cost, kindOf(it.id), &t1, &l1, &t2, &l2);
    if (t1) enchAdd(it, t1, l1);
    if (t2) enchAdd(it, t2, l2);
}

static bool isShelf(World* w, int x, int y, int z) { return worldBlock(w, x, y, z) == BLOCK_BOOKSHELF; }

int enchBookshelves(World* w, int x, int y, int z) {
    int n = 0;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dz) continue;
            if (worldBlock(w, x + dx, y, z + dz) != BLOCK_AIR ||
                worldBlock(w, x + dx, y + 1, z + dz) != BLOCK_AIR) continue;
            n += isShelf(w, x + dx * 2, y, z + dz * 2);
            n += isShelf(w, x + dx * 2, y + 1, z + dz * 2);
            if (dx && dz) {
                n += isShelf(w, x + dx * 2, y, z + dz);
                n += isShelf(w, x + dx * 2, y + 1, z + dz);
                n += isShelf(w, x + dx, y, z + dz * 2);
                n += isShelf(w, x + dx, y + 1, z + dz * 2);
            }
        }
    return n > 15 ? 15 : n;
}

int xpNeededForLevel(int level) {
    if (level >= 30) return 9 * level - 158;
    if (level >= 15) return 5 * level - 38;
    return 2 * level + 7;
}
