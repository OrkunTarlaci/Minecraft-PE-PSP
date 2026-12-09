// Villager trading, the way Java had it before villager levels (1.3 - 1.7):
// one offer at a time, paged with left / right; an offer gives its result for
// one or two stacks of payment, and locks (red cross) after enough trades.
#include "client/lang/lang.h"
#include <pspctrl.h>
#include <pspgu.h>
#include <cstdio>
#include <cstdlib>

#include "client/player/player.h"
#include "client/gui/screens/screen.h"
#include "client/gui/hud.h"
#include "client/gamemode/gamemode.h"
#include "client/achievement/achievements.h"
#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#include "platform/audio/sound.h"
#include "world/item/item.h"
#include "world/item/enchant.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/entity/npc/villager.h"
#include "world/inventory/inventory.h"

extern Level g_level;

bool g_tradeOpen = false;
static Villager* s_v = nullptr;
static int s_page = 0;

static bool creative() { return g_gameMode && g_gameMode->isCreative(); }

static bool isGear(short id) { return id >= 256 && Item::items[id] && Item::items[id]->maxDamage > 0; }

// how many of `id` the player carries (tools: any wear, but not enchanted ones)
static int carried(short id) {
    Inventory* inv = g_level.player->inventory;
    int n = 0;
    for (int i = inv->firstGridSlot(); i < inv->getContainerSize(); ++i) {
        ItemInstance* it = inv->getItem(i);
        if (!it || it->isNull() || it->id != id) continue;
        if (isGear(id)) { if (!it->ench) n += it->count; }
        else if (it->data == 0) n += it->count;
    }
    return n;
}

static void take(short id, int count) {
    Inventory* inv = g_level.player->inventory;
    if (!isGear(id)) { inv->removeResource(ItemInstance(id, (short)count, 0), true); return; }
    for (int i = inv->firstGridSlot(); i < inv->getContainerSize() && count > 0; ++i) {
        ItemInstance* it = inv->getItem(i);
        if (!it || it->isNull() || it->id != id || it->ench) continue;
        it->count--; count--;
        if (it->count <= 0) inv->clearSlot(i);
    }
}

static bool villagerGone() {
    if (!s_v || s_v->removed || s_v->health <= 0) return true;
    const float dx = g_level.player->x - s_v->x, dy = g_level.player->y - s_v->y, dz = g_level.player->z - s_v->z;
    return dx * dx + dy * dy + dz * dz > 64.0f;
}

static void closeTrade() {
    if (s_v) s_v->trading = false;
    s_v = nullptr;
    g_tradeOpen = false;
}

void tradeOpen(Villager* v) {
    if (!v) return;
    v->ensureRecipes();
    if (v->recipeCount == 0) return;
    s_v = v;
    v->trading = true;
    s_page = v->recipeCount - 1;   // show the newest offer first
    g_tradeOpen = true;
    soundPlay("random.click", 1.0f, 1.0f);
    g_level.playSound(v, "mob.villager.haggle", 1.0f, 1.0f);
}

// What the offer gives, enchantment included: rolled from the offer's own
// seed, so the screen shows exactly what the trade hands over.
static ItemInstance offerResult(const MerchantRecipe& r) {
    ItemInstance out(r.outId, r.outCount, 0);
    if (r.enchant) enchApply((unsigned int)r.enchant * 2654435761u + 7u, 2, 5 + r.enchant % 15, out);
    return out;
}

static bool affordable(const MerchantRecipe& r) {
    if (creative()) return true;
    if (carried(r.aId) < r.aCount) return false;
    if (r.bId && carried(r.bId) < r.bCount) return false;
    return true;
}

static void doTrade() {
    if (!s_v || s_page < 0 || s_page >= s_v->recipeCount) return;
    MerchantRecipe& r = s_v->recipes[s_page];
    if (r.locked() || !affordable(r)) {
        g_level.playSound(s_v, "mob.villager.no", 1.0f, 1.0f);
        return;
    }
    Player* p = g_level.player;
    if (!creative()) {
        take(r.aId, r.aCount);
        if (r.bId) take(r.bId, r.bCount);
    }
    ItemInstance out = offerResult(r);
    const short outId = out.id;
    if (!p->inventory->add(out)) s_v->spawnAtLocation(outId, out.count);
    else p->inventory->ensureHotbar(outId, 0);
    achUnlock(ACH_TRADE);
    const int before = s_v->recipeCount;
    s_v->useRecipe(s_page);
    (void)before;
}

struct TradeScreen : ContainerScreen {
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

void TradeScreen::handleInput(MenuState& s, unsigned int pressed, unsigned int held) {
    (void)s; (void)held;
    if (!g_level.player || villagerGone()) { closeTrade(); return; }
    const int n = s_v->recipeCount;
    if (s_page >= n) s_page = n - 1;
    if (s_page < 0) s_page = 0;
    const int before = s_page;
    if ((pressed & PSP_CTRL_LEFT) && s_page > 0) s_page--;
    if ((pressed & PSP_CTRL_RIGHT) && s_page < n - 1) s_page++;
    if (before != s_page) soundPlay("random.click", 1.0f, 1.0f);
    if (pressed & PSP_CTRL_CROSS) { doTrade(); return; }
    if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) {
        closeTrade();
        soundPlay("random.click", 1.0f, 1.0f);
    }
}

static void slot(MenuState& s, float x, float y, float size) {
    if (!s.haveGui) return;
    textureBind(&s.guiAtlas);
    spriteDraw(&s.guiAtlas, G(x), G(y), G(size), G(size), GA_SLOT_BG, WHITE);
}

static void item(MenuState& s, short id, int count, float x, float y, float size, bool shiny) {
    if (!id) return;
    ItemInstance it(id, (short)count, 0);
    if (shiny) it.ench = 1;
    drawGuiItem(s.font, it, G(x + size * 0.25f), G(y + size * 0.25f), G(size * 0.5f), WHITE, s.haveFont);
}

void TradeScreen::renderContent(MenuState& s) {
    if (!g_level.player || !s_v) return;
    Font& font = s.font; const bool haveFont = s.haveFont;
    sceGuDisable(GU_DEPTH_TEST);
    drawHeaderTitle(s, langTr(Villager::professionName(s_v->profession)));

    const int n = s_v->recipeCount;
    if (s_page >= n) s_page = n - 1;
    if (s_page < 0) { sceGuEnable(GU_DEPTH_TEST); return; }
    const MerchantRecipe& r = s_v->recipes[s_page];

    // the offer: [payment] [+ payment] -> [result]
    const float S = 32.0f, y = 50.0f;
    const float xA = 34.0f, xB = 78.0f, xOut = 166.0f;
    drawNinePatch(s, GA_SS_PANE_X, GA_SS_PANE_Y, 8, 8, 2, 20.0f, 40.0f, 200.0f, 52.0f);
    slot(s, xA, y, S);
    slot(s, xB, y, S);
    slot(s, xOut, y, S);
    item(s, r.aId, r.aCount, xA, y, S, false);
    if (r.bId) item(s, r.bId, r.bCount, xB, y, S, false);
    const ItemInstance res = offerResult(r);
    drawGuiItem(s.font, res, G(xOut + S * 0.25f), G(y + S * 0.25f), G(S * 0.5f), WHITE, s.haveFont);
    // the enchantments of the result, under the offer
    if (res.ench && haveFont) {
        char ench[96];
        enchDescribe(res, ench, sizeof(ench));
        const float sc = UI_SCALE * 0.55f;
        const float tw = fontTextWidth(&font, ench) * sc;
        fontDrawTextShadow(&font, G(120.0f) - tw * 0.5f, G(84.0f), ench, 0xFFFF9FC8u, sc);
    }

    const bool ok = affordable(r);
    if (haveFont) {
        // arrow between payment and result
        fontDrawTextShadow(&font, G(124.0f), G(y + 10.0f), "->", r.locked() ? 0xFF4040C0u : 0xFFFFFFFFu, UI_SCALE);
        char pg[24];
        snprintf(pg, sizeof(pg), "%s %d / %d %s", s_page > 0 ? "<" : " ", s_page + 1, n, s_page < n - 1 ? ">" : " ");
        float tw = fontTextWidth(&font, pg) * UI_SCALE * 0.75f;
        fontDrawTextShadow(&font, G(120.0f) - tw * 0.5f, G(98.0f), pg, 0xFFE0E0E0u, UI_SCALE * 0.75f);
        const char* status = r.locked() ? langTr("This trade is locked for now")
                            : ok ? langTr("Press X to trade") : langTr("Not enough items");
        unsigned int col = r.locked() ? 0xFF4040E0u : ok ? 0xFF20FF80u : 0xFF8080A0u;
        tw = fontTextWidth(&font, status) * UI_SCALE * 0.6f;
        fontDrawTextShadow(&font, G(120.0f) - tw * 0.5f, G(110.0f), status, col, UI_SCALE * 0.6f);
        if (!creative()) {
            char have[48];
            if (r.bId) snprintf(have, sizeof(have), "%s: %d + %d", langTr("You have"), carried(r.aId), carried(r.bId));
            else       snprintf(have, sizeof(have), "%s: %d", langTr("You have"), carried(r.aId));
            tw = fontTextWidth(&font, have) * UI_SCALE * 0.55f;
            fontDrawTextShadow(&font, G(120.0f) - tw * 0.5f, G(120.0f), have, 0xFFB0B0B0u, UI_SCALE * 0.55f);
        }
    }
    if (r.locked() && s.haveGui) {
        // a red cross over the result, like the locked-offer marker in Java
        for (int i = 0; i < 20; i++) {
            guiFill(G(xOut + 6 + i), G(y + 6 + i), G(2), G(2), 0xFF2020E0u);
            guiFill(G(xOut + 6 + i), G(y + 26 - i), G(2), G(2), 0xFF2020E0u);
        }
    }
    sceGuEnable(GU_DEPTH_TEST);
}

static TradeScreen s_tradeScreen;
Screen& tradeScreen() { return s_tradeScreen; }
