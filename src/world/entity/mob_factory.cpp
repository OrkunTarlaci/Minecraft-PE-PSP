#include "world/entity/mob_factory.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob.h"
#include "world/entity/entity.h"
#include "world/entity/animal/pig.h"
#include "world/entity/animal/cow.h"
#include "world/entity/animal/chicken.h"
#include "world/entity/animal/sheep.h"
#include "world/entity/monster/zombie.h"
#include "world/entity/monster/skeleton.h"
#include "world/entity/monster/creeper.h"
#include "world/entity/monster/spider.h"
#include "world/entity/monster/pig_zombie.h"
#include "world/entity/npc/villager.h"
#include "world/entity/npc/iron_golem.h"
#include "world/entity/monster/blaze.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/monster/enderman.h"
#include "world/entity/extra_mobs.h"
#include <cstdlib>

namespace MobFactory {

static const int MOB_SLOT_RESERVE = 24;

Mob* createMob(int mobType, Level* level, int slotReserve) {
    if (slotReserve < 0) slotReserve = MOB_SLOT_RESERVE;
    if (slotReserve > 0 && Entity::freeSlots() <= slotReserve) return 0;
    Mob* r = 0;
    switch (mobType) {
        case EntityTypes::IdPig:      r = new Pig(level); break;
        case EntityTypes::IdCow:      r = new Cow(level); break;
        case EntityTypes::IdChicken:  r = new Chicken(level); break;
        case EntityTypes::IdSheep:    r = new Sheep(level); break;
        case EntityTypes::IdZombie:   r = new Zombie(level); break;
        case EntityTypes::IdSkeleton: r = new Skeleton(level); break;
        case EntityTypes::IdCreeper:  r = new Creeper(level); break;
        case EntityTypes::IdSpider:   r = new Spider(level); break;
        case EntityTypes::IdPigZombie:r = new PigZombie(level); break;
        case EntityTypes::IdVillager: r = new Villager(level); ((Villager*)r)->setProfession(Entity::sharedRandom.nextInt(Villager::PROFESSIONS)); break;
        case EntityTypes::IdIronGolem:r = new IronGolem(level); break;
        case EntityTypes::IdBlaze:    r = new Blaze(level); break;
        case EntityTypes::IdWolf:     r = new Wolf(level); break;
        case EntityTypes::IdEnderman: r = new Enderman(level); break;
        case EntityTypes::IdSlime: r = new Slime(level); break;
        case EntityTypes::IdMagmaCube: r = new Slime(level, true); break;
        case EntityTypes::IdWitherSkeleton: r = new WitherSkeleton(level); break;
        case EntityTypes::IdZombieVillager: r = new ZombieVillager(level); break;
        case EntityTypes::IdWitch: r = new Witch(level); break;
        case EntityTypes::IdSilverfish: r = new Silverfish(level); break;
        case EntityTypes::IdOcelot: r = new Ocelot(level); break;
        case EntityTypes::IdCat: r = new Ocelot(level, true); break;
        case EntityTypes::IdSnowGolem: r = new SnowGolem(level); break;
        case EntityTypes::IdHorse: r = new Horse(level, Horse::HORSE); break;
        case EntityTypes::IdDonkey: r = new Horse(level, Horse::DONKEY); break;
        case EntityTypes::IdMule: r = new Horse(level, Horse::MULE); break;
        case EntityTypes::IdSquid: r = new WaterMob(level, EntityTypes::IdSquid); break;
        case EntityTypes::IdCod: r = new WaterMob(level, EntityTypes::IdCod); break;
        case EntityTypes::IdTropicalFish: r = new WaterMob(level, EntityTypes::IdTropicalFish); break;
        case EntityTypes::IdSalmon: r = new WaterMob(level, EntityTypes::IdSalmon); break;
        case EntityTypes::IdPufferfish: r = new WaterMob(level, EntityTypes::IdPufferfish); break;
        case EntityTypes::IdDolphin: r = new WaterMob(level, EntityTypes::IdDolphin); break;
    }
    return r;
}

}
