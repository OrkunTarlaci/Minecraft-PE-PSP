#include "world/entity/mob_factory.h"
#include "client/achievement/achievements.h"
#include "world/entity/npc/villager.h"
#include "world/entity/entity_types.h"
#include "world/entity/player.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/entity/ai/goals/float_goal.h"
#include "world/entity/ai/goal.h"
#include "world/entity/ai/goals/panic_goal.h"
#include "world/entity/ai/goals/random_stroll_goal.h"
#include "world/entity/ai/goals/look_at_player_goal.h"
#include "world/entity/ai/goals/random_look_around_goal.h"
#include "client/gui/hud.h"
#include "nbt/compound_tag.h"
#include <cstdio>
#include <math.h>

// Java 1.7 EntityVillager: what villagers buy (items for one emerald) and
// sell (a positive price is emeralds for one item, a negative one is items
// for one emerald), each as a min..max range.
struct PriceRange { short id; signed char lo, hi; };
static const PriceRange kBuy[] = {
    { ITEM_COAL, 16, 24 }, { ITEM_IRON_INGOT, 8, 10 }, { ITEM_GOLD_INGOT, 8, 10 },
    { ITEM_DIAMOND, 4, 6 }, { ITEM_PAPER, 24, 36 }, { ITEM_BOOK, 11, 13 },
    { ITEM_ENDER_PEARL, 3, 4 }, { ITEM_EYE_OF_ENDER, 2, 3 }, { ITEM_PORKCHOP_RAW, 14, 18 },
    { ITEM_BEEF_RAW, 14, 18 }, { ITEM_CHICKEN_RAW, 14, 18 }, { ITEM_FISH_COOKED, 9, 13 },
    { ITEM_SEEDS_WHEAT, 34, 48 }, { ITEM_SEEDS_MELON, 30, 38 }, { ITEM_SEEDS_PUMPKIN, 30, 38 },
    { ITEM_WHEAT, 18, 22 }, { BLOCK_WOOL, 14, 22 },
};
static const PriceRange kSell[] = {
    { ITEM_FLINT_AND_STEEL, 3, 4 }, { ITEM_SHEARS, 3, 4 }, { ITEM_SWORD_IRON, 7, 11 },
    { ITEM_SWORD_DIAMOND, 12, 14 }, { ITEM_HATCHET_IRON, 6, 8 }, { ITEM_HATCHET_DIAMOND, 9, 12 },
    { ITEM_PICKAXE_IRON, 7, 9 }, { ITEM_PICKAXE_DIAMOND, 10, 12 }, { ITEM_SHOVEL_IRON, 4, 6 },
    { ITEM_SHOVEL_DIAMOND, 7, 8 }, { ITEM_HOE_IRON, 4, 6 }, { ITEM_HOE_DIAMOND, 7, 8 },
    { ITEM_BOOTS_IRON, 4, 6 }, { ITEM_BOOTS_DIAMOND, 7, 8 }, { ITEM_HELMET_IRON, 4, 6 },
    { ITEM_HELMET_DIAMOND, 7, 8 }, { ITEM_CHESTPLATE_IRON, 10, 14 }, { ITEM_CHESTPLATE_DIAMOND, 16, 19 },
    { ITEM_LEGGINGS_IRON, 8, 10 }, { ITEM_LEGGINGS_DIAMOND, 11, 14 }, { ITEM_BOOTS_CHAIN, 5, 7 },
    { ITEM_HELMET_CHAIN, 5, 7 }, { ITEM_CHESTPLATE_CHAIN, 11, 15 }, { ITEM_LEGGINGS_CHAIN, 9, 11 },
    { ITEM_BREAD, -4, -2 }, { ITEM_MELON, -8, -4 }, { ITEM_APPLE, -8, -4 },
    { BLOCK_GLASS, -5, -3 }, { BLOCK_BOOKSHELF, 3, 4 }, { ITEM_CHESTPLATE_CLOTH, 4, 5 },
    { ITEM_BOOTS_CLOTH, 2, 4 }, { ITEM_HELMET_CLOTH, 2, 4 }, { ITEM_LEGGINGS_CLOTH, 2, 4 },
    { ITEM_SADDLE, 6, 8 }, { ITEM_REDSTONE, -4, -1 }, { ITEM_COMPASS, 10, 12 },
    { ITEM_GLOWSTONE_DUST, -3, -1 }, { ITEM_PORKCHOP_COOKED, -7, -5 }, { ITEM_BEEF_COOKED, -8, -6 },
    { ITEM_CHICKEN_COOKED, -8, -6 }, { ITEM_EYE_OF_ENDER, 7, 11 }, { ITEM_ARROW, -12, -8 },
};

static const PriceRange* findRange(const PriceRange* t, int n, short id) {
    for (int i = 0; i < n; i++) if (t[i].id == id) return &t[i];
    return 0;
}
static int rollRange(const PriceRange* r) {
    if (!r) return 1;
    return r->lo >= r->hi ? r->lo : r->lo + (int)(Entity::sharedRandom.nextInt(r->hi - r->lo));
}

namespace {
struct Candidates {
    MerchantRecipe list[48];
    int n = 0;
    float bonus = 0.0f;
    float chance(float p) const { float f = p + bonus; return f > 0.9f ? 0.9f - (f - 0.9f) : f; }
    bool roll(float p) { return Entity::sharedRandom.nextFloat() < chance(p); }
    void push(const MerchantRecipe& r) { if (n < 48) list[n++] = r; }
    // the villager buys `id` for one emerald
    void buy(short id, float p) {
        if (!roll(p)) return;
        MerchantRecipe r = {};
        r.aId = id; r.aCount = (short)rollRange(findRange(kBuy, sizeof(kBuy) / sizeof(kBuy[0]), id));
        r.outId = ITEM_EMERALD; r.outCount = 1;
        push(r);
    }
    // the villager sells `id`
    void sell(short id, float p) {
        if (!roll(p)) return;
        MerchantRecipe r = {};
        const int price = rollRange(findRange(kSell, sizeof(kSell) / sizeof(kSell[0]), id));
        if (price < 0) { r.aId = ITEM_EMERALD; r.aCount = 1; r.outId = id; r.outCount = (short)-price; }
        else           { r.aId = ITEM_EMERALD; r.aCount = (short)(price < 1 ? 1 : price); r.outId = id; r.outCount = 1; }
        push(r);
    }
    // the priest enchants a tool or armour piece for a few emeralds
    void enchant(short id, float p) {
        if (!roll(p)) return;
        MerchantRecipe r = {};
        r.aId = id; r.aCount = 1;
        r.bId = ITEM_EMERALD; r.bCount = (short)(2 + Entity::sharedRandom.nextInt(3));
        // the enchantment is settled now, so the offer can show it
        r.outId = id; r.outCount = 1; r.enchant = (unsigned char)(1 + Entity::sharedRandom.nextInt(255));
        push(r);
    }
};
}

static bool sameIds(const MerchantRecipe& a, const MerchantRecipe& b) {
    return a.aId == b.aId && a.bId == b.bId && a.outId == b.outId;
}

void Villager::ensureRecipes() {
    if (recipeCount == 0 && profession != NITWIT) addRecipes(1);
}

void Villager::addRecipes(int count) {
    Candidates c;
    c.bonus = recipeCount > 0 ? sqrtf((float)recipeCount) * 0.2f : 0.0f;
    switch (profession) {
    case FARMER:
        c.buy(ITEM_WHEAT, 0.9f); c.buy(BLOCK_WOOL, 0.5f); c.buy(ITEM_CHICKEN_RAW, 0.5f);
        c.buy(ITEM_FISH_COOKED, 0.4f);
        c.sell(ITEM_BREAD, 0.9f); c.sell(ITEM_MELON, 0.3f); c.sell(ITEM_APPLE, 0.3f);
        c.sell(ITEM_SHEARS, 0.3f); c.sell(ITEM_FLINT_AND_STEEL, 0.3f); c.sell(ITEM_CHICKEN_COOKED, 0.3f);
        c.sell(ITEM_ARROW, 0.5f);
        if (Entity::sharedRandom.nextFloat() < c.chance(0.5f)) {
            MerchantRecipe r = {};
            r.aId = BLOCK_GRAVEL; r.aCount = 10; r.bId = ITEM_EMERALD; r.bCount = 1;
            r.outId = ITEM_FLINT; r.outCount = (short)(4 + Entity::sharedRandom.nextInt(2));
            c.push(r);
        }
        break;
    case LIBRARIAN:
        c.buy(ITEM_PAPER, 0.8f); c.buy(ITEM_BOOK, 0.8f);
        c.sell(BLOCK_BOOKSHELF, 0.8f); c.sell(BLOCK_GLASS, 0.2f); c.sell(ITEM_COMPASS, 0.2f);
        break;
    case PRIEST:
        c.sell(ITEM_EYE_OF_ENDER, 0.3f); c.sell(ITEM_REDSTONE, 0.4f); c.sell(ITEM_GLOWSTONE_DUST, 0.3f);
        {
            static const short kEnch[] = { ITEM_SWORD_IRON, ITEM_SWORD_DIAMOND, ITEM_CHESTPLATE_IRON,
                                           ITEM_CHESTPLATE_DIAMOND, ITEM_HATCHET_IRON, ITEM_HATCHET_DIAMOND,
                                           ITEM_PICKAXE_IRON, ITEM_PICKAXE_DIAMOND };
            for (unsigned i = 0; i < sizeof(kEnch) / sizeof(kEnch[0]); i++) c.enchant(kEnch[i], 0.05f);
        }
        break;
    case SMITH:
        c.buy(ITEM_COAL, 0.7f); c.buy(ITEM_IRON_INGOT, 0.5f); c.buy(ITEM_GOLD_INGOT, 0.5f); c.buy(ITEM_DIAMOND, 0.5f);
        c.sell(ITEM_SWORD_IRON, 0.5f); c.sell(ITEM_SWORD_DIAMOND, 0.5f); c.sell(ITEM_HATCHET_IRON, 0.3f);
        c.sell(ITEM_HATCHET_DIAMOND, 0.3f); c.sell(ITEM_PICKAXE_IRON, 0.5f); c.sell(ITEM_PICKAXE_DIAMOND, 0.5f);
        c.sell(ITEM_SHOVEL_IRON, 0.2f); c.sell(ITEM_SHOVEL_DIAMOND, 0.2f); c.sell(ITEM_HOE_IRON, 0.2f);
        c.sell(ITEM_HOE_DIAMOND, 0.2f); c.sell(ITEM_BOOTS_IRON, 0.2f); c.sell(ITEM_BOOTS_DIAMOND, 0.2f);
        c.sell(ITEM_HELMET_IRON, 0.2f); c.sell(ITEM_HELMET_DIAMOND, 0.2f); c.sell(ITEM_CHESTPLATE_IRON, 0.2f);
        c.sell(ITEM_CHESTPLATE_DIAMOND, 0.2f); c.sell(ITEM_LEGGINGS_IRON, 0.2f); c.sell(ITEM_LEGGINGS_DIAMOND, 0.2f);
        c.sell(ITEM_BOOTS_CHAIN, 0.1f); c.sell(ITEM_HELMET_CHAIN, 0.1f); c.sell(ITEM_CHESTPLATE_CHAIN, 0.1f);
        c.sell(ITEM_LEGGINGS_CHAIN, 0.1f);
        break;
    case BUTCHER:
        c.buy(ITEM_COAL, 0.7f); c.buy(ITEM_PORKCHOP_RAW, 0.5f); c.buy(ITEM_BEEF_RAW, 0.5f);
        c.sell(ITEM_SADDLE, 0.1f); c.sell(ITEM_CHESTPLATE_CLOTH, 0.3f); c.sell(ITEM_BOOTS_CLOTH, 0.3f);
        c.sell(ITEM_HELMET_CLOTH, 0.3f); c.sell(ITEM_LEGGINGS_CLOTH, 0.3f); c.sell(ITEM_PORKCHOP_COOKED, 0.3f);
        c.sell(ITEM_BEEF_COOKED, 0.3f);
        break;
    default: return;
    }
    if (c.n == 0) {   // never leave a villager with nothing: it buys gold
        MerchantRecipe r = {};
        r.aId = ITEM_GOLD_INGOT; r.aCount = (short)rollRange(findRange(kBuy, sizeof(kBuy) / sizeof(kBuy[0]), ITEM_GOLD_INGOT));
        r.outId = ITEM_EMERALD; r.outCount = 1;
        c.push(r);
    }
    for (int i = c.n - 1; i > 0; i--) {   // Collections.shuffle
        int j = Entity::sharedRandom.nextInt(i + 1);
        MerchantRecipe t = c.list[i]; c.list[i] = c.list[j]; c.list[j] = t;
    }
    for (int i = 0; i < count && i < c.n; i++) {
        MerchantRecipe r = c.list[i];
        r.uses = 0; r.maxUses = 7;
        bool dup = false;
        for (int k = 0; k < recipeCount; k++) if (sameIds(recipes[k], r)) { dup = true; break; }
        if (dup) continue;
        if (recipeCount < MAX_RECIPES) recipes[recipeCount++] = r;
    }
}

// EntityVillager.useRecipe: using the newest offer makes the villager think
// for two seconds, then it reopens locked offers and comes up with a new one
void Villager::useRecipe(int i) {
    if (i < 0 || i >= recipeCount) return;
    recipes[i].uses++;
    lookTime = 40;
    level->playSound(this, "mob.villager.yes", 1.0f, 1.0f);
    if (i == recipeCount - 1) { resetTimer = 40; pendingRefresh = true; }
}

// Villagers run from zombies (and zombie villagers) within 8 blocks: they
// pick a spot away from the nearest one and hurry there, faster when it is
// close, as in Java's AvoidEntityGoal.
namespace {
struct AvoidZombieGoal : Goal {
    Villager* v;
    int threatId, repath;
    explicit AvoidZombieGoal(Villager* v) : v(v), threatId(0), repath(0) {
        setRequiredControlFlags(CONTROL_MOVE);
    }
    Entity* nearest() {
        static EntityList near;
        AABB box = v->bb.grow(8.0f, 3.0f, 8.0f);
        Entity* best = 0; float bestD = 0.0f;
        static const int TYPES[2] = { EntityTypes::IdZombie, EntityTypes::IdZombieVillager };
        for (int t = 0; t < 2; t++) {
            v->level->getEntitiesOfType(TYPES[t], box, near);
            for (unsigned int i = 0; i < near.size(); i++) {
                Entity* e = near[i];
                if (!e || !e->isAlive()) continue;
                const float d = v->distanceToSqr(e);
                if (d < 64.0f && (!best || d < bestD)) { best = e; bestD = d; }
            }
        }
        return best;
    }
    Entity* threat() {
        Entity* e = threatId ? v->level->getEntity(threatId) : 0;
        return (e && e->isAlive()) ? e : 0;
    }
    bool flee() {
        Entity* z = threat();
        if (!z) return false;
        float dx = v->x - z->x, dz = v->z - z->z;
        float d = sqrtf(dx * dx + dz * dz);
        if (d < 0.01f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
        // try straight away first, then a little to either side
        static const float TURN[3] = { 0.0f, 0.6f, -0.6f };
        for (int i = 0; i < 3; i++) {
            const float c = cosf(TURN[i]), s = sinf(TURN[i]);
            const float fx = (dx * c - dz * s) / d, fz = (dx * s + dz * c) / d;
            const float speed = d < 4.0f ? 0.4f : 0.32f;
            if (v->getNavigation()->moveTo(v->x + fx * 10.0f, v->y, v->z + fz * 10.0f, speed)) return true;
        }
        return false;
    }
    bool canUse() {
        Entity* z = nearest();
        if (!z) return false;
        threatId = z->entityId;
        return flee();
    }
    bool canContinueToUse() {
        Entity* z = threat();
        return z && v->distanceToSqr(z) < 12.0f * 12.0f;
    }
    void start() { repath = 10; }
    void stop() { threatId = 0; v->getNavigation()->stop(); }
    void tick() {
        if (--repath > 0 && !v->getNavigation()->isDone()) return;
        repath = 10;
        flee();
    }
};
}

Villager::Villager(Level* level)
:   PathfinderMob(level), profession(FARMER), recipeCount(0), resetTimer(0), pendingRefresh(false),
    trading(false), hasHome(false), homeX(0), homeY(0), homeZ(0) {
    setSize(0.6f, 1.8f);
    heightOffset = 0.0f;
    runSpeed = 0.2f;
    entityRendererId = ER_VILLAGER_RENDERER;
    health = getMaxHealth();
    getNavigation()->setAvoidWater(true);

    goalSelector.addGoal(0, new FloatGoal(this));
    goalSelector.addGoal(1, new AvoidZombieGoal(this));
    goalSelector.addGoal(2, new PanicGoal(this, 0.35f));
    goalSelector.addGoal(5, new RandomStrollGoal(this, 0.2f));
    goalSelector.addGoal(6, new LookAtPlayerGoal(this, 8.0f, 0.05f));
    goalSelector.addGoal(7, new RandomLookAroundGoal(this));
}

int Villager::getEntityTypeId() const { return EntityTypes::IdVillager; }

const char* Villager::professionName(int p) {
    static const char* const kNames[PROFESSIONS] = { "Farmer", "Librarian", "Priest", "Smith", "Butcher", "Nitwit" };
    return kNames[(p >= 0 && p < PROFESSIONS) ? p : 0];
}

void Villager::die(Entity* source) {
    PathfinderMob::die(source);
    if (!source || !source->isMob()) return;
    const int t = source->getEntityTypeId();
    if (t != EntityTypes::IdZombie && t != EntityTypes::IdZombieVillager) return;
    Mob* zv = MobFactory::createMob(EntityTypes::IdZombieVillager, level, 8);
    if (!zv) return;
    zv->moveTo(x, y - heightOffset, this->z, yRot, xRot);
    level->addEntity(zv);
    remove();
}

void Villager::aiStep() {
    PathfinderMob::aiStep();
    if (!hasHome) { setHome((int)x, (int)(y - heightOffset), (int)z); }
    if (!trading && resetTimer > 0 && --resetTimer <= 0 && pendingRefresh) {
        if (recipeCount > 1)
            for (int i = 0; i < recipeCount; i++)
                if (recipes[i].locked()) {
                    int more = recipes[i].maxUses + Entity::sharedRandom.nextInt(6) + Entity::sharedRandom.nextInt(6) + 2;
                    recipes[i].maxUses = (unsigned char)(more > 250 ? 250 : more);
                }
        addRecipes(1);
        pendingRefresh = false;
        heal(4);   // Java gives a few seconds of Regeneration here
    }
    if (trading) { xd = 0.0f; zd = 0.0f; lookTime = 2; }
}

// Strolls prefer spots near home, so villagers stay in their village.
float Villager::getWalkTargetValue(int tx, int, int tz) {
    if (!hasHome) return 0.0f;
    const float dx = (float)(tx - homeX), dz = (float)(tz - homeZ);
    const float d2 = dx * dx + dz * dz;
    return d2 < 16.0f * 16.0f ? 1.0f : -d2 / 256.0f;
}

void Villager::describeTrades(char* out, int n) {
    std::snprintf(out, n, "%s", professionName(profession));
}

bool Villager::playerInteract() {
    Player* p = (Player*)g_level.player;
    if (!p || health <= 0) return false;
    if (profession == NITWIT) {
        level->playSound(this, "mob.villager.no", 1.0f, 1.0f);
        return true;
    }
    extern void tradeOpen(Villager* v);
    tradeOpen(this);
    return true;
}

void Villager::addAdditonalSaveData(CompoundTag* tag) {
    PathfinderMob::addAdditonalSaveData(tag);
    tag->putInt("Profession", profession);
    tag->putInt("HomeSet", hasHome ? 1 : 0);
    tag->putInt("HomeX", homeX); tag->putInt("HomeY", homeY); tag->putInt("HomeZ", homeZ);
    tag->putInt("Offers", recipeCount);
    for (int i = 0; i < recipeCount; i++) {
        const MerchantRecipe& r = recipes[i];
        char k[12];
        std::snprintf(k, sizeof(k), "OfA%d", i); tag->putInt(k, (r.aId << 16) | (r.aCount & 0xFFFF));
        std::snprintf(k, sizeof(k), "OfB%d", i); tag->putInt(k, (r.bId << 16) | (r.bCount & 0xFFFF));
        std::snprintf(k, sizeof(k), "OfO%d", i); tag->putInt(k, (r.outId << 16) | ((r.outCount & 0xFF) << 8) | r.enchant);
        std::snprintf(k, sizeof(k), "OfU%d", i); tag->putInt(k, (r.uses << 8) | r.maxUses);
    }
    tag->putInt("OfReset", resetTimer);
    tag->putInt("OfPending", pendingRefresh ? 1 : 0);
}

void Villager::readAdditionalSaveData(CompoundTag* tag) {
    PathfinderMob::readAdditionalSaveData(tag);
    setProfession(tag->getInt("Profession"));
    hasHome = tag->getInt("HomeSet") != 0;
    homeX = tag->getInt("HomeX"); homeY = tag->getInt("HomeY"); homeZ = tag->getInt("HomeZ");
    recipeCount = 0;
    if (tag->contains("Offers")) {
        int n = tag->getInt("Offers");
        if (n > MAX_RECIPES) n = MAX_RECIPES;
        for (int i = 0; i < n; i++) {
            MerchantRecipe r = {};
            char k[12];
            std::snprintf(k, sizeof(k), "OfA%d", i); int a = tag->getInt(k);
            std::snprintf(k, sizeof(k), "OfB%d", i); int b = tag->getInt(k);
            std::snprintf(k, sizeof(k), "OfO%d", i); int o = tag->getInt(k);
            std::snprintf(k, sizeof(k), "OfU%d", i); int u = tag->getInt(k);
            r.aId = (short)(a >> 16); r.aCount = (short)(a & 0xFFFF);
            r.bId = (short)(b >> 16); r.bCount = (short)(b & 0xFFFF);
            r.outId = (short)(o >> 16); r.outCount = (short)((o >> 8) & 0xFF); r.enchant = (unsigned char)(o & 0xFF);
            r.uses = (unsigned char)(u >> 8); r.maxUses = (unsigned char)(u & 0xFF);
            if (r.aId && r.outId) recipes[recipeCount++] = r;
        }
        resetTimer = tag->getInt("OfReset");
        pendingRefresh = tag->getInt("OfPending") != 0;
    }
}
