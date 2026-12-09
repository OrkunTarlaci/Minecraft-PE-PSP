// Enchanting table: pick a tool, weapon, armour piece or bow from the
// inventory on the left, then one of the three offers on the right. An offer
// costs 1-3 lapis lazuli and 1-3 levels and needs its listed level; the
// bookshelves around the table decide how strong the offers are.
#include "client/lang/lang.h"
#include <pspctrl.h>
#include <pspgu.h>
#include <cstdio>
#include <vector>

#include "client/player/player.h"
#include "client/gui/screens/screen.h"
#include "client/gui/hud.h"
#include "client/gamemode/gamemode.h"
#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#include "platform/audio/sound.h"
#include "world/item/item.h"
#include "world/item/enchant.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/local_player.h"

extern Level g_level;
extern World g_world;

bool g_enchOpen = false;
static int s_tx, s_ty, s_tz;
static int s_shelves = 0;
static std::vector<int> s_list;
static int s_cursor = 0;
static int s_offer = 0;
static int s_focus = 0;   // 0 item list, 1 offers

static bool creative() { return g_gameMode && g_gameMode->isCreative(); }

static void updateItems() {
    s_list.clear();
    Inventory* inv = g_level.player->inventory;
    if (creative()) {
        // the creative inventory has no grid: offer the hotbar instead
        for (int i = 0; i < Inventory::HOTBAR; i++) {
            ItemInstance* it = inv->getLinked(i);
            if (it && enchCanEnchant(*it)) s_list.push_back(-1 - i);
        }
    } else {
        for (int i = inv->firstGridSlot(); i < inv->getContainerSize(); ++i) {
            ItemInstance* it = inv->getItem(i);
            if (it && enchCanEnchant(*it)) s_list.push_back(i);
        }
    }
    if (s_cursor >= (int)s_list.size()) s_cursor = (int)s_list.size() - 1;
    if (s_cursor < 0) s_cursor = 0;
    if (s_list.empty()) s_focus = 0;
}

static ItemInstance* listItem(int i) {
    if (i < 0 || i >= (int)s_list.size()) return nullptr;
    int slot = s_list[i];
    Inventory* inv = g_level.player->inventory;
    return slot < 0 ? inv->getLinked(-1 - slot) : inv->getItem(slot);
}

static int lapisCount() {
    Inventory* inv = g_level.player->inventory;
    int n = 0;
    for (int i = inv->firstGridSlot(); i < inv->getContainerSize(); ++i) {
        ItemInstance* it = inv->getItem(i);
        if (it && !it->isNull() && it->id == ITEM_BONEMEAL && it->data == 4) n += it->count;
    }
    return n;
}

static bool affordable(const EnchOffer& o, int slot) {
    if (creative()) return true;
    Player* p = g_level.player;
    return p->xpLevel >= o.cost && p->xpLevel >= slot + 1 && lapisCount() >= slot + 1;
}

static bool tableGone() {
    if (worldBlock(&g_world, s_tx, s_ty, s_tz) != BLOCK_ENCHANT_TABLE) return true;
    float dx = g_level.player->x - (s_tx + 0.5f), dy = g_level.player->y - (s_ty + 0.5f),
          dz = g_level.player->z - (s_tz + 0.5f);
    return dx * dx + dy * dy + dz * dz > 64.0f;
}

void enchantOpen(int x, int y, int z) {
    s_tx = x; s_ty = y; s_tz = z;
    s_shelves = enchBookshelves(&g_world, x, y, z);
    s_cursor = 0; s_offer = 0; s_focus = 0;
    updateItems();
    g_enchOpen = true;
    soundPlay("random.click", 1.0f, 1.0f);
}

bool enchantFocusIsOffers() { return s_focus == 1; }

static void doEnchant() {
    ItemInstance* it = listItem(s_cursor);
    if (!it || !enchCanEnchant(*it)) return;
    Player* p = g_level.player;
    EnchOffer offers[3];
    enchRollOffers(p->enchSeed, s_shelves, *it, offers);
    const EnchOffer& o = offers[s_offer];
    if (!o.clueType || !affordable(o, s_offer)) {
        soundPlay("random.click", 1.0f, 0.5f);
        return;
    }
    enchApply(p->enchSeed, s_offer, o.cost, *it);
    if (!creative()) {
        p->xpLevel -= s_offer + 1;
        if (p->xpLevel < 0) p->xpLevel = 0;
        p->inventory->removeResource(ItemInstance(ITEM_BONEMEAL, (short)(s_offer + 1), 4), true);
    }
    p->enchSeed = p->enchSeed * 1664525u + 1013904223u + (unsigned int)rand();
    g_level.playSound(p, "random.pop", 0.9f, 0.5f);
    char msg[80], desc[64];
    enchDescribe(*it, desc, sizeof(desc));
    snprintf(msg, sizeof(msg), "%s %s", langTr("Enchanted:"), desc);
    hudChatMessage(msg);
    s_focus = 0;
    updateItems();
}

#ifdef AUTOSTART_WORLD
void enchantTestApply(int item, int offer) {
    if (!g_enchOpen) return;
    s_cursor = item; s_offer = offer; s_focus = 1;
    updateItems();
    doEnchant();
    s_focus = 1;
}
#endif

struct EnchantScreen : ContainerScreen {
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

void EnchantScreen::handleInput(MenuState& s, unsigned int pressed, unsigned int held) {
    (void)s; (void)held;
    if (!g_level.player || tableGone()) { g_enchOpen = false; return; }
    const int cols = 3;
    const int n = (int)s_list.size();
    int before = s_focus * 1000 + s_cursor + s_offer * 100;

    if (s_focus == 0) {
        if ((pressed & PSP_CTRL_LEFT) && s_cursor % cols > 0) s_cursor--;
        if (pressed & PSP_CTRL_RIGHT) {
            if (s_cursor % cols < cols - 1 && s_cursor + 1 < n) s_cursor++;
            else if (n > 0) s_focus = 1;
        }
        if ((pressed & PSP_CTRL_UP)   && s_cursor >= cols)    s_cursor -= cols;
        if ((pressed & PSP_CTRL_DOWN) && s_cursor + cols < n) s_cursor += cols;
        if ((pressed & PSP_CTRL_CROSS) && n > 0) s_focus = 1;
    } else {
        if ((pressed & PSP_CTRL_UP) && s_offer > 0) s_offer--;
        if ((pressed & PSP_CTRL_DOWN) && s_offer < 2) s_offer++;
        if (pressed & PSP_CTRL_LEFT) s_focus = 0;
        if (pressed & PSP_CTRL_CROSS) { doEnchant(); return; }
    }
    if (before != s_focus * 1000 + s_cursor + s_offer * 100)
        soundPlay("random.click", 1.0f, 1.0f);

    if (pressed & PSP_CTRL_CIRCLE) {
        if (s_focus == 1) s_focus = 0;
        else g_enchOpen = false;
        soundPlay("random.click", 1.0f, 1.0f);
    }
}

void EnchantScreen::renderContent(MenuState& s) {
    Font& font = s.font; bool haveFont = s.haveFont;
    if (!g_level.player) return;
    sceGuDisable(GU_DEPTH_TEST);
    drawHeaderTitle(s, "Enchant");

    const float paneX = 12.0f, paneY = 32.0f, ItemSize = 32.0f;
    const int cols = 3;
    const float paneW = cols * ItemSize, paneH = 3 * ItemSize;
    drawNinePatch(s, GA_SS_PANE_X, GA_SS_PANE_Y, 8, 8, 2, paneX - 2, paneY - 2, paneW + 4, paneH + 4);

    const int n = (int)s_list.size();
    int firstRow = s_cursor / cols - 1; if (firstRow < 0) firstRow = 0;
    sceGuScissor((int)G(paneX), (int)G(paneY), (int)G(paneW), (int)G(paneH));
    for (int i = 0; i < n; ++i) {
        int row = i / cols - firstRow;
        if (row < 0 || row > 2) continue;
        float cx = paneX + (i % cols) * ItemSize, cy = paneY + row * ItemSize;
        if (s.haveGui) {
            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, G(cx), G(cy), G(ItemSize), G(ItemSize), GA_SLOT_BG, WHITE);
        }
        ItemInstance* it = listItem(i);
        if (it && !it->isNull()) drawGuiItem(font, *it, G(cx + 8), G(cy + 8), G(16), WHITE, haveFont);
    }
    sceGuScissor(0, 0, 480, 272);
    if (s.haveGui && n > 0) {
        float cx = paneX + (s_cursor % cols) * ItemSize;
        float cy = paneY + (s_cursor / cols - firstRow) * ItemSize;
        textureBind(&s.guiAtlas);
        spriteDraw(&s.guiAtlas, G(cx - 2), G(cy - 2), G(ItemSize + 4), G(ItemSize + 5), GA_SEL_FRAME,
                   s_focus == 0 ? WHITE : 0xFF808080u);
    }
    if (n == 0 && haveFont) {
        fontDrawTextShadow(&font, G(paneX), G(paneY + 36), "Nothing to", 0xFFB0B0B0u, UI_SCALE * 0.75f);
        fontDrawTextShadow(&font, G(paneX), G(paneY + 46), "enchant", 0xFFB0B0B0u, UI_SCALE * 0.75f);
    }

    // offers
    const float ox = 118.0f, oy = 32.0f, ow = 112.0f, oh = 20.0f, ogap = 4.0f;
    ItemInstance* cur = listItem(s_cursor);
    EnchOffer offers[3] = {};
    if (cur) enchRollOffers(g_level.player->enchSeed, s_shelves, *cur, offers);
    for (int i = 0; i < 3; i++) {
        float ry = oy + i * (oh + ogap);
        drawNinePatch(s, GA_SS_PANE_X, GA_SS_PANE_Y, 8, 8, 2, ox, ry, ow, oh);
        if (!cur || !offers[i].clueType) continue;
        const bool ok = affordable(offers[i], i);
        if (haveFont) {
            char clue[40];
            snprintf(clue, sizeof(clue), "%s %s?", langTr(enchName(offers[i].clueType)), enchRoman(offers[i].clueLevel));
            fontDrawTextShadow(&font, G(ox + 4), G(ry + 3), clue, ok ? 0xFFFFFFFFu : 0xFF707070u, UI_SCALE * 0.6f);
            char cost[24];
            snprintf(cost, sizeof(cost), "%d lapis  Lv %d", i + 1, offers[i].cost);
            fontDrawTextShadow(&font, G(ox + 4), G(ry + 11), cost, ok ? 0xFF20FF80u : 0xFF4040C0u, UI_SCALE * 0.6f);
        }
    }
    if (s.haveGui && s_focus == 1) {
        float ry = oy + s_offer * (oh + ogap);
        textureBind(&s.guiAtlas);
        guiFill(G(ox - 1), G(ry - 1), G(ow + 2), G(1), 0xFFFFFFFFu);
        guiFill(G(ox - 1), G(ry + oh), G(ow + 2), G(1), 0xFFFFFFFFu);
        guiFill(G(ox - 1), G(ry - 1), G(1), G(oh + 2), 0xFFFFFFFFu);
        guiFill(G(ox + ow), G(ry - 1), G(1), G(oh + 2), 0xFFFFFFFFu);
    }

    if (haveFont) {
        char info[64];
        snprintf(info, sizeof(info), "Level %d   Lapis %d   Shelves %d",
                 g_level.player->xpLevel, lapisCount(), s_shelves);
        fontDrawTextShadow(&font, G(ox), G(oy + 3 * (oh + ogap) + 2), info, 0xFFE0E0E0u, UI_SCALE * 0.5f);
    }
    sceGuEnable(GU_DEPTH_TEST);
}

static EnchantScreen s_enchantScreen;
Screen& enchantScreen() { return s_enchantScreen; }
