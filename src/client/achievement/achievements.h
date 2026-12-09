#ifndef MCPSP_CLIENT_ACHIEVEMENTS_H
#define MCPSP_CLIENT_ACHIEVEMENTS_H

// Achievements, kept for the whole memory stick (not per world) in
// achievements.txt. Unlocked only in survival. A toast slides in at the top
// right when one is earned; the pause menu lists them all.
enum AchId {
    ACH_OPEN_INVENTORY, ACH_MINE_WOOD, ACH_BUILD_WORKBENCH, ACH_BUILD_PICKAXE,
    ACH_BUILD_FURNACE, ACH_ACQUIRE_IRON, ACH_BUILD_HOE, ACH_MAKE_BREAD,
    ACH_BAKE_CAKE, ACH_BETTER_PICKAXE, ACH_BUILD_SWORD, ACH_KILL_ENEMY,
    ACH_KILL_COW, ACH_SNIPE_SKELETON, ACH_DIAMONDS, ACH_PORTAL,
    ACH_BLAZE_ROD, ACH_ENCHANTMENTS, ACH_OVERKILL, ACH_BOOKCASE,
    ACH_TAME_WOLF, ACH_TRADE, ACH_SLEEP, ACH_BREED,
    ACH_THE_END, ACH_KILL_DRAGON,
    ACH_COUNT
};

struct AchInfo {
    const char* name;
    const char* desc;
    short iconId;          // item or block shown for it
    unsigned char iconData;
};

const AchInfo& achInfo(int id);
bool achHas(int id);
int  achUnlockedCount();
void achUnlock(int id);
void achLoad();
// once a tick: watches the inventory for items that count
void achTick();

class Font;
// toast, drawn over the HUD
void achDrawToast(Font& font, bool haveFont);

#endif
