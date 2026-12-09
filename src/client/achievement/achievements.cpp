#include "client/achievement/achievements.h"
#include "client/gui/hud.h"
#include "client/gamemode/gamemode.h"
#include "gpu/font.h"
#include "platform/path.h"
#include "platform/power.h"
#include "platform/time.h"
#include "platform/audio/sound.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include <cstdio>
#include <cstring>

extern Level g_level;

static const AchInfo kAch[ACH_COUNT] = {
    { "Taking Inventory",   "Open your inventory",                         ITEM_BOOK, 0 },
    { "Getting Wood",       "Punch a tree until a block of wood pops out", BLOCK_LOG, 0 },
    { "Benchmarking",       "Craft a workbench with four blocks of planks", BLOCK_CRAFTING_TABLE, 0 },
    { "Time to Mine!",      "Use planks and sticks to make a pickaxe",     ITEM_PICKAXE_WOOD, 0 },
    { "Hot Topic",          "Construct a furnace out of eight cobblestone", BLOCK_FURNACE, 0 },
    { "Acquire Hardware",   "Smelt an iron ingot",                          ITEM_IRON_INGOT, 0 },
    { "Time to Farm!",      "Use planks and sticks to make a hoe",          ITEM_HOE_WOOD, 0 },
    { "Bake Bread",         "Turn wheat into bread",                        ITEM_BREAD, 0 },
    { "The Lie",            "Wheat, sugar, milk and eggs!",                 ITEM_CAKE, 0 },
    { "Getting an Upgrade", "Construct a better pickaxe",                   ITEM_PICKAXE_STONE, 0 },
    { "Time to Strike!",    "Use planks and sticks to make a sword",        ITEM_SWORD_WOOD, 0 },
    { "Monster Hunter",     "Attack and destroy a monster",                 ITEM_SWORD_STONE, 0 },
    { "Cow Tipper",         "Harvest some leather",                         ITEM_LEATHER, 0 },
    { "Sniper Duel",        "Kill a skeleton with an arrow from more than 50 meters", ITEM_BOW, 0 },
    { "DIAMONDS!",          "Acquire diamonds with your iron tools",        ITEM_DIAMOND, 0 },
    { "We Need to Go Deeper", "Build, light and enter a Nether Portal",     BLOCK_OBSIDIAN, 0 },
    { "Into Fire",          "Relieve a Blaze of its rod",                   ITEM_BLAZE_ROD, 0 },
    { "Enchanter",          "Use a book, obsidian and diamonds to construct an enchantment table", BLOCK_ENCHANT_TABLE, 0 },
    { "Overkill",           "Deal nine hearts of damage in a single hit",   ITEM_SWORD_DIAMOND, 0 },
    { "Librarian",          "Build some bookshelves to improve your enchantment table", BLOCK_BOOKSHELF, 0 },
    { "Best Friend",        "Tame a wolf with a bone",                      ITEM_BONE, 0 },
    { "Trading Post",       "Trade with a villager",                        ITEM_EMERALD, 0 },
    { "Sweet Dreams",       "Sleep in a bed",                               ITEM_BED_ITEM, 0 },
    { "Repopulation",       "Breed two animals",                            ITEM_WHEAT, 0 },
    { "The End?",           "Enter an End Portal",                          BLOCK_END_STONE, 0 },
    { "The End.",           "Kill the Ender Dragon",                        ITEM_EYE_OF_ENDER, 0 },
};

static bool s_have[ACH_COUNT];
static bool s_loaded = false;

// toast queue
static int   s_toast[4];
static int   s_toastN = 0;
static float s_toastStart = -1.0f;
static const float TOAST_S = 5.0f;

const AchInfo& achInfo(int id) { return kAch[(id >= 0 && id < ACH_COUNT) ? id : 0]; }
bool achHas(int id) { if (!s_loaded) achLoad(); return id >= 0 && id < ACH_COUNT && s_have[id]; }

int achUnlockedCount() {
    if (!s_loaded) achLoad();
    int n = 0;
    for (int i = 0; i < ACH_COUNT; i++) n += s_have[i];
    return n;
}

static void achSave() {
    PowerHold hold;
    FILE* f = fopen(savePath("achievements.txt"), "w");
    if (!f) return;
    for (int i = 0; i < ACH_COUNT; i++)
        if (s_have[i]) fprintf(f, "%d %s\n", i, kAch[i].name);
    fclose(f);
}

void achLoad() {
    s_loaded = true;
    memset(s_have, 0, sizeof(s_have));
    FILE* f = fopen(savePath("achievements.txt"), "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        int id = -1;
        if (sscanf(line, "%d", &id) == 1 && id >= 0 && id < ACH_COUNT) s_have[id] = true;
    }
    fclose(f);
}

void achUnlock(int id) {
    if (!s_loaded) achLoad();
    if (id < 0 || id >= ACH_COUNT || s_have[id]) return;
    if (g_gameMode && g_gameMode->isCreative()) return;
    s_have[id] = true;
    achSave();
    if (s_toastN < 4) {
        if (s_toastN == 0) s_toastStart = gameSeconds();
        s_toast[s_toastN++] = id;
    }
    soundPlay("random.pop", 1.0f, 0.5f);
}

void achTick() {
    if (!s_loaded) achLoad();
    LocalPlayer* p = g_level.player;
    if (!p || (g_gameMode && g_gameMode->isCreative())) return;
    static int s_tick = 0;
    if (++s_tick % 10) return;
    Inventory* inv = p->inventory;
    for (int i = 0; i < inv->getContainerSize(); i++) {
        ItemInstance* it = inv->getItem(i);
        if (!it || it->isNull()) continue;
        switch (it->id) {
            case BLOCK_LOG: achUnlock(ACH_MINE_WOOD); break;
            case BLOCK_CRAFTING_TABLE:     achUnlock(ACH_BUILD_WORKBENCH); break;
            case ITEM_PICKAXE_WOOD:        achUnlock(ACH_BUILD_PICKAXE); break;
            case ITEM_PICKAXE_STONE: case ITEM_PICKAXE_IRON: case ITEM_PICKAXE_GOLD: case ITEM_PICKAXE_DIAMOND:
                achUnlock(ACH_BUILD_PICKAXE); achUnlock(ACH_BETTER_PICKAXE); break;
            case BLOCK_FURNACE:            achUnlock(ACH_BUILD_FURNACE); break;
            case ITEM_IRON_INGOT:          achUnlock(ACH_ACQUIRE_IRON); break;
            case ITEM_HOE_WOOD: case ITEM_HOE_STONE: case ITEM_HOE_IRON: case ITEM_HOE_GOLD: case ITEM_HOE_DIAMOND:
                achUnlock(ACH_BUILD_HOE); break;
            case ITEM_BREAD:               achUnlock(ACH_MAKE_BREAD); break;
            case ITEM_CAKE:                achUnlock(ACH_BAKE_CAKE); break;
            case ITEM_SWORD_WOOD: case ITEM_SWORD_STONE: case ITEM_SWORD_IRON: case ITEM_SWORD_GOLD: case ITEM_SWORD_DIAMOND:
                achUnlock(ACH_BUILD_SWORD); break;
            case ITEM_LEATHER:             achUnlock(ACH_KILL_COW); break;
            case ITEM_DIAMOND:             achUnlock(ACH_DIAMONDS); break;
            case ITEM_BLAZE_ROD:           achUnlock(ACH_BLAZE_ROD); break;
            case BLOCK_ENCHANT_TABLE:      achUnlock(ACH_ENCHANTMENTS); break;
            case BLOCK_BOOKSHELF:          achUnlock(ACH_BOOKCASE); break;
            default: break;
        }
    }
}

void achDrawToast(Font& font, bool haveFont) {
    if (s_toastN == 0) return;
    float age = gameSeconds() - s_toastStart;
    if (age > TOAST_S || age < 0.0f) {
        for (int i = 1; i < s_toastN; i++) s_toast[i - 1] = s_toast[i];
        s_toastN--;
        s_toastStart = gameSeconds();
        if (s_toastN == 0) return;
        age = 0.0f;
    }
    const AchInfo& a = kAch[s_toast[0]];
    // slide in from the top, hold, slide out
    float slide = 1.0f;
    if (age < 0.4f) slide = age / 0.4f;
    else if (age > TOAST_S - 0.4f) slide = (TOAST_S - age) / 0.4f;
    const float w = 200.0f, h = 40.0f;
    const float x = 480.0f - w - 4.0f, y = -h + (h + 4.0f) * slide;
    guiFill(x, y, w, h, 0xF0101010u);
    guiFill(x, y, w, 2.0f, 0xFF606060u);
    guiFill(x, y + h - 2.0f, w, 2.0f, 0xFF606060u);
    guiFill(x, y, 2.0f, h, 0xFF606060u);
    guiFill(x + w - 2.0f, y, 2.0f, h, 0xFF606060u);
    ItemInstance icon(a.iconId, 1, a.iconData);
    drawGuiItem(font, icon, x + 6.0f, y + 6.0f, 28.0f, 0xFFFFFFFFu, false);
    if (haveFont) {
        fontDrawTextShadow(&font, x + 40.0f, y + 6.0f, "Achievement get!", 0xFF20FFFFu, 1.0f);
        fontDrawTextShadow(&font, x + 40.0f, y + 22.0f, a.name, 0xFFFFFFFFu, 1.0f);
    }
}
