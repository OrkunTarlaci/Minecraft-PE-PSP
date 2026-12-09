
#include "world/item/food_item.h"
#include "world/entity/player.h"
#include "world/level/level.h"
#include "client/gamemode/gamemode.h"
#include <stdlib.h>

extern Level g_level;

void FoodItem::use(ItemInstance* item, Player* player, World*) {
    if (g_gameMode && g_gameMode->isCreative()) return;
    if (!player->canEat(false)) return;
    player->startUsingItem(*item, getMaxUseDuration());
}

void GoldenAppleItem::use(ItemInstance* item, Player* player, World*) {
    if (g_gameMode && g_gameMode->isCreative()) return;
    player->startUsingItem(*item, getMaxUseDuration());
}

void FoodItem::useTimeDepleted(ItemInstance* item, Player* player) {
    const short data = item->data;
    --item->count;
    player->eat(nutrition, saturation);
    const int r = rand() % 100;
    switch (id) {
        case ITEM_PUFFERFISH:     // Hunger III 15 s, Poison II 60 s, Nausea 15 s
            player->hungerTicks = 300; player->hungerAmp = 2;
            player->poisonTicks = 1200; player->poisonAmp = 1;
            player->nauseaTicks = 300;
            break;
        case ITEM_CHICKEN_RAW:    // Hunger I 30 s, 30% of the time
            if (r < 30) { player->hungerTicks = 600; player->hungerAmp = 0; }
            break;
        case ITEM_APPLE_GOLD:
            if (data == 1) {      // Regeneration II 20 s, Absorption IV 2 min, Resistance + Fire Resistance 5 min
                player->regenTicks = 400; player->regenAmp = 1;
                player->absorbHp = 16; player->absorbTicks = 2400;
                player->resistTicks = 6000; player->fireResTicks = 6000;
            } else {              // Regeneration II 5 s, Absorption I 2 min
                player->regenTicks = 100; player->regenAmp = 1;
                if (player->absorbHp < 4) player->absorbHp = 4;
                player->absorbTicks = 2400;
            }
            break;
        case ITEM_SPIDER_EYE:     // Poison I 4 s
            player->poisonTicks = 80; player->poisonAmp = 0;
            break;
        default: break;
    }
    g_level.playSound(player, "random.burp", 0.5f, (rand() / (float)RAND_MAX) * 0.1f + 0.9f);
}

void BowlFoodItem::useTimeDepleted(ItemInstance* item, Player* player) {
    FoodItem::useTimeDepleted(item, player);
    *item = ItemInstance(ITEM_BOWL, 1, 0);
}
