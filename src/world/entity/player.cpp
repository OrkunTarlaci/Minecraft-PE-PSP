#include "client/renderer/particle.h"
#include "client/achievement/achievements.h"
#include "world/item/enchant.h"
#include "world/entity/mob_category.h"
#include "util/mth.h"
#include <math.h>
#include <stdlib.h>
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/entity/entity_types.h"
#include "world/entity/item_entity.h"
#include "world/level/level.h"
#include "world/difficulty.h"
#include "client/gamemode/gamemode.h"
#include "client/renderer/particle.h"
#include "client/gui/hud.h"
#include "world/item/item.h"
#include "util/mth.h"
#include <cmath>
#include <stdlib.h>

Player::Player(Level* level)
    : Mob(level), inventory(new Inventory(true)),
      bob(0), oBob(0), tilt(0), oTilt(0),
      xCloak(0), yCloak(0), zCloak(0), xCloakO(0), yCloakO(0), zCloakO(0),
      xBob(0), yBob(0), xBobO(0), yBobO(0),
      useItemDuration(0),
      score(0), sleeping(false), sleepCounter(0), bedX(0), bedY(0), bedZ(0),
      respawnX(0), respawnY(-1), respawnZ(0),
      xpLevel(0), xpProgress(0.0f), enchSeed((unsigned int)rand() * 2654435761u + 1u) {}

Player::~Player() { delete inventory; }

int  Player::getEntityTypeId() const { return EntityTypes::IdLocalPlayer; }

bool Player::hurt(Entity* source, int dmg) {
    if (g_gameMode && g_gameMode->isCreative()) return false;

    if (isSleeping()) stopSleepInBed(true, true);

    if (source && (source->getCreatureBaseType() == EntityTypes::BaseEnemy ||
                   source->isEntityType(EntityTypes::IdArrow))) {
        int diff = level->getDifficulty();
        if      (diff == Difficulty::PEACEFUL) dmg = 0;
        else if (diff == Difficulty::EASY)     dmg = dmg / 3 + 1;
        else if (diff == Difficulty::HARD)     dmg = dmg * 3 / 2;

    }
    if (dmg == 0) return false;
    // Protection: 4% less damage per level over all armour, at most 80%
    int prot = 0;
    for (int i = 0; i < NUM_ARMOR; i++)
        if (!armor[i].isNull()) prot += enchLevel(armor[i], ENCH_PROTECTION);
    if (prot > 0) {
        int red = prot * 4; if (red > 80) red = 80;
        int scaled = dmg * (100 - red);
        dmg = scaled / 100 + ((rand() % 100) < (scaled % 100) ? 1 : 0);
        if (dmg <= 0) return false;
    }
    // Resistance I: 20% less damage
    if (resistTicks > 0) {
        int scaled = dmg * 80;
        dmg = scaled / 100 + ((rand() % 100) < (scaled % 100) ? 1 : 0);
        if (dmg <= 0) return false;
    }
    const bool took = Mob::hurt(source, dmg);
    if (took && source) causeFoodExhaustion(0.1f);
    return took;
}

// absorption hearts soak up damage (after armour) before health does
void Player::actuallyHurt(int dmg) {
    if (absorbHp <= 0) { Mob::actuallyHurt(dmg); return; }
    const int before = health;
    Mob::actuallyHurt(dmg);
    int lost = before - health;
    if (lost <= 0) return;
    const int soak = lost < absorbHp ? lost : absorbHp;
    absorbHp -= soak;
    health += soak;
    if (absorbHp <= 0) absorbTicks = 0;
}

void Player::causeFoodExhaustion(float amount) {
    if (g_gameMode && g_gameMode->isCreative()) return;
    foodExhaustion += amount;
    if (foodExhaustion > 40.0f) foodExhaustion = 40.0f;
}

void Player::eat(int nutrition, float saturationModifier) {
    foodLevel += nutrition;
    if (foodLevel > 20) foodLevel = 20;
    foodSaturation += nutrition * saturationModifier * 2.0f;
    if (foodSaturation > (float)foodLevel) foodSaturation = (float)foodLevel;
}

void Player::resetFood() {
    foodLevel = lastFoodLevel = 20;
    foodSaturation = 5.0f; foodExhaustion = 0.0f; foodTimer = 0; healCarry = 0.0f;
    poisonTicks = hungerTicks = nauseaTicks = 0;
    regenTicks = absorbHp = absorbTicks = resistTicks = fireResTicks = 0; fireImmune = false;
}

// FoodData.tick plus the effects (Java 1.11 and later)
void Player::foodTick() {
    if (health <= 0) return;
    if (g_gameMode && g_gameMode->isCreative()) {
        poisonTicks = hungerTicks = nauseaTicks = 0;
        regenTicks = absorbHp = absorbTicks = resistTicks = fireResTicks = 0; fireImmune = false;
        return;
    }
    const int diff = level->getDifficulty();

    if (hungerTicks > 0) { hungerTicks--; causeFoodExhaustion(0.005f * (hungerAmp + 1)); }
    if (nauseaTicks > 0) nauseaTicks--;
    if (regenTicks > 0) {
        const int iv = 50 >> regenAmp;
        if ((iv <= 0 || regenTicks % iv == 0) && health < getMaxHealth()) heal(1);
        regenTicks--;
    }
    if (absorbTicks > 0 && --absorbTicks == 0) absorbHp = 0;
    if (resistTicks > 0) resistTicks--;
    if (fireResTicks > 0) { fireResTicks--; fireImmune = true; if (onFire > 0) onFire = 0; }
    else fireImmune = false;
    if (poisonTicks > 0) {
        const int iv = 25 >> poisonAmp;
        if ((iv <= 0 || poisonTicks % iv == 0) && health > 1) {
            health--; hurtTime = hurtDuration = 10;
            level->playSound(this, "random.hurt", 1.0f, 1.0f);
        }
        poisonTicks--;
    }

    lastFoodLevel = foodLevel;
    if (foodExhaustion > 4.0f) {
        foodExhaustion -= 4.0f;
        if (foodSaturation > 0.0f) { foodSaturation -= 1.0f; if (foodSaturation < 0.0f) foodSaturation = 0.0f; }
        else if (diff != Difficulty::PEACEFUL) { if (foodLevel > 0) foodLevel--; }
    }

    const bool needHeal = health < getMaxHealth();
    if (foodSaturation > 0.0f && foodLevel >= 20 && needHeal) {
        if (++foodTimer >= 10) {
            float f = foodSaturation < 6.0f ? foodSaturation : 6.0f;
            healCarry += f / 6.0f;
            int h = (int)healCarry;
            if (h > 0) { heal(h); healCarry -= h; }
            causeFoodExhaustion(f);
            foodTimer = 0;
        }
    } else if (foodLevel >= 18 && needHeal) {
        if (++foodTimer >= 80) { heal(1); causeFoodExhaustion(6.0f); foodTimer = 0; }
    } else if (foodLevel <= 0) {
        if (++foodTimer >= 80) {
            if (health > 10 || diff == Difficulty::HARD || (health > 1 && diff == Difficulty::NORMAL))
                Mob::hurt(0, 1);
            foodTimer = 0;
        }
    } else {
        foodTimer = 0;
    }

    // peaceful: health and hunger both come back by themselves
    if (diff == Difficulty::PEACEFUL) {
        if (needHeal && tickCount % 20 == 0) heal(1);
        if (foodLevel < 20 && tickCount % 10 == 0) foodLevel++;
    }
}

void Player::awardKillScore(Entity* victim, int amount) {
    score += amount;
    if (!victim || !victim->isMob() || victim->isBaby()) return;
    const int t = victim->getEntityTypeId();
    const int base = MobCategory::baseTypeOf(t);
    if (base == EntityTypes::BaseEnemy) achUnlock(ACH_KILL_ENEMY);
    int xp = (t == EntityTypes::IdBlaze) ? 10
           : (base == EntityTypes::BaseEnemy) ? 5
           : (base == EntityTypes::BaseCreature) ? 1 + rand() % 3 : 0;
    giveXp(xp);
}

void Player::giveXp(int points) {
    if (points <= 0) return;
    const int before = xpLevel;
    float p = xpProgress * xpNeededForLevel(xpLevel) + points;
    while (p >= xpNeededForLevel(xpLevel)) { p -= xpNeededForLevel(xpLevel); xpLevel++; }
    xpProgress = p / xpNeededForLevel(xpLevel);
    float r = rand() / (float)RAND_MAX;
    if (xpLevel > before && xpLevel % 5 == 0) level->playSound(this, "random.pop", 0.8f, 0.5f);
    else level->playSound(this, "random.pop", 0.35f, 1.6f + r * 0.4f);
}

void Player::travel(float xs, float yf) {
    if (!flying) { Mob::travel(xs, yf); return; }

    const float yd0 = yd, fly0 = flyingSpeed;
    flyingSpeed = sprinting ? 0.1f : 0.05f;   // creative flight sprints twice as fast
    Mob::travel(xs, yf);
    yd = yd0 * 0.6f;
    flyingSpeed = fly0;
}

void Player::causeFallDamage(float dist) {
    int dmg = (int)ceilf(dist - 3.0f);
    if (dmg <= 0) return;
    // Feather Falling: 12% less fall damage per level, at most 80%
    if (int ff = enchLevel(armor[3], ENCH_FEATHER_FALLING)) {
        int red = ff * 12; if (red > 80) red = 80;
        dmg = (dmg * (100 - red) + 50) / 100;
        if (dmg <= 0) return;
    }
    level->playSound(this, dmg > 4 ? "damage.fallbig" : "damage.fallsmall", 0.75f, 1.0f);
    int xt = Mth::floor(x), yt = Mth::floor(y - 0.2f - heightOffset), zt = Mth::floor(z);
    int t = level->getTile(xt, yt, zt);
    if (t > 0) level->playLandSound(this, xt, yt, zt, t);
    hurt(0, dmg);
}

void Player::drop(ItemInstance* item) { drop(item, false); }

void Player::drop(ItemInstance* item, bool randomly) {
    if (item == 0) return;
    if (item->isNull()) { delete item; return; }

    ItemEntity* thrown = new ItemEntity(level, x, y - 0.3f + getHeadHeight(), z, *item);
    delete item;
    thrown->throwTime = 20 * 2;

    if (randomly) {
        float pow = sharedRandom.nextFloat() * 0.5f;
        float dir = sharedRandom.nextFloat() * Mth::PI * 2.0f;
        thrown->xd = -sinf(dir) * pow;
        thrown->zd =  cosf(dir) * pow;
        thrown->yd = 0.2f;
    }
    level->addEntity(thrown);
}

void Player::addAdditonalSaveData(CompoundTag* ) {}
void Player::readAdditionalSaveData(CompoundTag* ) {}

#include "world/level/world.h"
#include "world/level/chunk/chunk.h"

const int BED_HEAD_OFF[4][2] = { { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 0 } };

bool bedFindStandUpPosition(World* w, int x, int y, int z, int dir, int* ox, int* oy, int* oz) {
    for (int step = 0; step <= 1; step++) {
        int bx = x - BED_HEAD_OFF[dir][0] * step;
        int bz = z - BED_HEAD_OFF[dir][1] * step;
        for (int xi = bx - 1; xi <= bx + 1; xi++)
            for (int zi = bz - 1; zi <= bz + 1; zi++)
                if (isSolidPhys(worldBlock(w, xi, y - 1, zi)) &&
                    worldBlock(w, xi, y, zi) == BLOCK_AIR &&
                    worldBlock(w, xi, y + 1, zi) == BLOCK_AIR) {
                    *ox = xi; *oy = y; *oz = zi;
                    return true;
                }
    }
    return false;
}

bool Player::checkBed() {
    return level->getTile(bedX, bedY, bedZ) == BLOCK_BED;
}

int Player::startSleepInBed(int bx, int by, int bz) {
    if (isSleeping() || !isAlive()) return BED_OTHER_PROBLEM;
    if (Mth::abs(x - (bx + 0.5f)) > 3.0f ||
        Mth::abs((y - heightOffset) - by) > 4.0f ||
        Mth::abs(z - (bz + 0.5f)) > 3.0f) return BED_TOO_FAR_AWAY;
    if (worldIsDay()) return BED_NOT_POSSIBLE_NOW;

    {
        static EntityList monsters;
        AABB region(bx + 0.5f - 8.0f, by + 0.5f - 5.0f, bz + 0.5f - 8.0f,
                    bx + 0.5f + 8.0f, by + 0.5f + 5.0f, bz + 0.5f + 8.0f);
        if (level->getEntitiesOfClass(EntityTypes::BaseEnemy, region, monsters))
            return BED_NOT_SAFE;
    }
    int data = level->getData(bx, by, bz);
    int dir = data & 3;
    float xo2 = 0.5f, zo2 = 0.5f;
    switch (dir) {
        case 0: zo2 = 0.9f; break;
        case 1: xo2 = 0.1f; break;
        case 2: zo2 = 0.1f; break;
        case 3: xo2 = 0.9f; break;
    }

    setPos(bx + xo2, by + 0.5625f + heightOffset, bz + zo2);

    sleeping = true;
    sleepCounter = 0;
    bedX = bx; bedY = by; bedZ = bz;
    xd = yd = zd = 0.0f;
    return BED_OK;
}

void Player::stopSleepInBed(bool forcefulWakeUp, bool ) {
    if (!isSleeping()) return;
    World* w = level->w;
    if (level->getTile(bedX, bedY, bedZ) == BLOCK_BED) {

        worldSetData(w, bedX, bedY, bedZ, (unsigned char)(level->getData(bedX, bedY, bedZ) & ~4));
        int dir = level->getData(bedX, bedY, bedZ) & 3;
        int sx, sy, sz;
        if (!bedFindStandUpPosition(w, bedX, bedY, bedZ, dir, &sx, &sy, &sz)) {
            sx = bedX; sy = bedY + 1; sz = bedZ;
        }
        setPos(sx + 0.5f, sy + 0.1f + heightOffset, sz + 0.5f);

        setRespawnPosition(sx, sy, sz);
    }
    sleeping = false;
    sleepCounter = forcefulWakeUp ? 0 : SLEEP_DURATION;

    if (!forcefulWakeUp) health = getMaxHealth();
}

void Player::sleepTick() {
    if (sleeping) {
        sleepCounter++;
        if (sleepCounter > SLEEP_DURATION) sleepCounter = SLEEP_DURATION;
        if (!checkBed()) { stopSleepInBed(true, false); return; }
        if (isSleepingLongEnough()) {
            World* w = level->w;
            long nt = w->dayTime + TICKS_PER_DAY;
            w->dayTime = nt - (nt % TICKS_PER_DAY);
            stopSleepInBed(false, true);
            return;
        }
        if (worldIsDay()) stopSleepInBed(false, true);
    } else if (sleepCounter > 0) {
        sleepCounter++;
        if (sleepCounter >= SLEEP_DURATION + 10) sleepCounter = 0;
    }
}

#include "world/item/armor_item.h"

ItemInstance* Player::getArmor(int slot) {
    if (slot < 0 || slot >= NUM_ARMOR) return nullptr;
    if (armor[slot].isNull()) return nullptr;
    return &armor[slot];
}

void Player::attack(Entity* target) {
    int dmg = inventory->getAttackDamage(target);
    if (dmg <= 0) return;
    ItemInstance* sel = inventory->getSelected();
    const bool armed = sel && !sel->isNull();
    // Sharpness: +1.25 damage per level
    if (armed) if (int sh = enchLevel(*sel, ENCH_SHARPNESS)) dmg += (sh * 5 + 2) / 4;
    lastAttackedId = target->entityId; lastAttackedTick = tickCount;
    causeFoodExhaustion(0.1f);
    // Critical hit (Java 1.8): falling after a jump, not on a ladder, in
    // water or riding -> up to half the damage again (+2), with crit sparks.
    const bool crit = fallDistance > 0.0f && !onGround && !onLadder() && !isInWater() &&
                      !riding && target->isMob();
    if (crit) {
        dmg += rand() % (dmg / 2 + 2);
        for (int i = 0; i < 16; i++) {
            float ox = ((rand() & 255) / 255.0f - 0.5f) * target->bbWidth;
            float oy = (rand() & 255) / 255.0f * target->bbHeight;
            float oz = ((rand() & 255) / 255.0f - 0.5f) * target->bbWidth;
            particlesCrit(target->x + ox, target->bb.y0 + oy, target->z + oz,
                          ((rand() & 255) / 255.0f - 0.5f) * 0.6f, 0.2f + (rand() & 255) / 1275.0f,
                          ((rand() & 255) / 255.0f - 0.5f) * 0.6f);
        }
    }
    if (dmg >= 18 && target->isMob()) achUnlock(ACH_OVERKILL);
    bool took = target->hurt(this, dmg);
    if (took && sprinting && target->isMob()) {
        // sprint hit: one extra knockback level, and the sprint ends
        float s = sinf(yRot * Mth::PI / 180.0f), c = cosf(yRot * Mth::PI / 180.0f);
        target->xd += -s * 0.5f;
        target->zd +=  c * 0.5f;
        target->yd += 0.1f;
        xd *= 0.6f; zd *= 0.6f;
        sprinting = false;
    }
    if (took && armed && target->isMob()) {
        if (int kb = enchLevel(*sel, ENCH_KNOCKBACK)) {
            float s = sinf(yRot * Mth::PI / 180.0f), c = cosf(yRot * Mth::PI / 180.0f);
            target->xd += -s * kb * 0.5f;
            target->zd +=  c * kb * 0.5f;
            target->yd += 0.1f;
        }
        if (int fa = enchLevel(*sel, ENCH_FIRE_ASPECT))
            if (!target->isFireImmune()) target->setOnFire(fa * 4);
    }

    if (sel && !sel->isNull() && sel->getItem() && target->isMob() &&
        !(g_gameMode && g_gameMode->isCreative()))
        sel->getItem()->hurtEnemy(sel, (Mob*)target, this);
}

int Player::getTicksUsingItem() const {
    if (!isUsingItem()) return 0;
    Item* used = item.getItem();
    return used ? used->getMaxUseDuration() - useItemDuration : 0;
}

void Player::startUsingItem(const ItemInstance& used, int duration) {

    if (item.matches(&used) && item.count == used.count) return;
    item = used;
    useItemDuration = duration;
}

void Player::stopUsingItem() {
    item.setNull();
    useItemDuration = 0;

}

void Player::releaseUsingItem() {
    if (!item.isNull()) {
        Item* used = item.getItem();
        if (used) used->releaseUsing(&item, this, useItemDuration);
    }
    stopUsingItem();
}

void Player::completeUsingItem() {
    if (item.isNull()) return;
    spawnEatParticles(&item, 10);

    ItemInstance* selected = inventory->getSelected();
    bool sameStack = selected && item.matches(selected);
    Item* used = item.getItem();
    if (used) used->useTimeDepleted(&item, this);
    if (sameStack) {

        if (item.isNull())                        inventory->consumeSelected();
        else if (item.id != selected->id)         inventory->replaceSelected(item.id, (unsigned char)item.data);
        else                                      *selected = item;
    }
    stopUsingItem();
}

void Player::spawnEatParticles(const ItemInstance* used, int count) {
    if (!used || used->isNull()) return;
    Item* usedItem = used->getItem();
    int anim = usedItem ? usedItem->getUseAnimation() : 0;
    if (anim == 2) {
        level->playSound(this, "random.drink", 0.5f, (rand() / (float)RAND_MAX) * 0.1f + 0.9f);
        return;
    }
    if (anim != 1) return;
    int iconCell = itemFlatIcon(used->id, (unsigned char)used->data);

    particlesEat(x, y + getHeadHeight(), z, yRot, xRot, iconCell, count);

    float r1 = rand() / (float)RAND_MAX, r2 = rand() / (float)RAND_MAX;
    level->playSound(this, "random.eat", 0.5f + 0.5f * (rand() % 2), (r1 - r2) * 0.2f + 1.0f);
}

void Player::setArmor(int slot, const ItemInstance* item) {
    if (slot < 0 || slot >= NUM_ARMOR) return;
    if (!item) armor[slot].setNull();
    else       armor[slot] = *item;
}

static bool isArmorItem(const ItemInstance& it) {
    if (it.isNull()) return false;
    Item* item = it.getItem();
    return item && item->isArmor();
}

int Player::getArmorValue() {
    int val = 0;
    for (int i = 0; i < NUM_ARMOR; i++)
        if (isArmorItem(armor[i]))
            val += ((ArmorItem*)armor[i].getItem())->getDefense();
    return val;
}

void Player::hurtArmor(int dmg) {
    dmg = dmg / 4; if (dmg < 1) dmg = 1;
    for (int i = 0; i < NUM_ARMOR; i++) {
        if (!isArmorItem(armor[i])) continue;
        armor[i].hurt(dmg);
        if (armor[i].count == 0) armor[i].setNull();
    }
}
