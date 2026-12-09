#include "world/entity/entity_factory.h"
#include "world/entity/entity.h"
#include "world/entity/entity_types.h"
#include "world/entity/painting.h"
#include "world/entity/arrow.h"
#include "world/entity/falling_tile.h"
#include "world/entity/primed_tnt.h"
#include "world/entity/item_entity.h"
#include "world/entity/throwable.h"
#include "world/entity/minecart.h"
#include "world/entity/tripod_camera.h"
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
#include "world/entity/extra_mobs.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/monster/enderman.h"
#include "world/entity/local_player.h"
#include "world/entity/boss/ender_dragon.h"
#include "nbt/compound_tag.h"

namespace EntityFactory {

Entity* createEntity(int typeId, Level* level) {
    switch (typeId) {
        case EntityTypes::IdPig:      return new Pig(level);
        case EntityTypes::IdCow:      return new Cow(level);
        case EntityTypes::IdChicken:  return new Chicken(level);
        case EntityTypes::IdSheep:    return new Sheep(level);
        case EntityTypes::IdZombie:   return new Zombie(level);
        case EntityTypes::IdSkeleton: return new Skeleton(level);
        case EntityTypes::IdCreeper:  return new Creeper(level);
        case EntityTypes::IdSpider:   return new Spider(level);
        case EntityTypes::IdPigZombie:return new PigZombie(level);
        case EntityTypes::IdVillager: return new Villager(level);
        case EntityTypes::IdIronGolem:return new IronGolem(level);
        case EntityTypes::IdBlaze:    return new Blaze(level);
        case EntityTypes::IdWolf:     return new Wolf(level);
        case EntityTypes::IdSlime: return new Slime(level);
        case EntityTypes::IdMagmaCube: return new Slime(level, true);
        case EntityTypes::IdWitherSkeleton: return new WitherSkeleton(level);
        case EntityTypes::IdZombieVillager: return new ZombieVillager(level);
        case EntityTypes::IdWitch: return new Witch(level);
        case EntityTypes::IdSilverfish: return new Silverfish(level);
        case EntityTypes::IdOcelot: return new Ocelot(level);
        case EntityTypes::IdCat: return new Ocelot(level, true);
        case EntityTypes::IdSnowGolem: return new SnowGolem(level);
        case EntityTypes::IdHorse: return new Horse(level, Horse::HORSE);
        case EntityTypes::IdDonkey: return new Horse(level, Horse::DONKEY);
        case EntityTypes::IdMule: return new Horse(level, Horse::MULE);
        case EntityTypes::IdSquid: return new WaterMob(level, EntityTypes::IdSquid);
        case EntityTypes::IdCod: return new WaterMob(level, EntityTypes::IdCod);
        case EntityTypes::IdTropicalFish: return new WaterMob(level, EntityTypes::IdTropicalFish);
        case EntityTypes::IdSalmon: return new WaterMob(level, EntityTypes::IdSalmon);
        case EntityTypes::IdPufferfish: return new WaterMob(level, EntityTypes::IdPufferfish);
        case EntityTypes::IdDolphin: return new WaterMob(level, EntityTypes::IdDolphin);
        case EntityTypes::IdEnderman: return new Enderman(level);
        case EntityTypes::IdEnderDragon: return new EnderDragon(level);
        case EntityTypes::IdEnderCrystal: return new EnderCrystal(level);
        case EntityTypes::IdPainting: return new Painting(level);
        case EntityTypes::IdArrow:    return new Arrow(level);
        case EntityTypes::IdFallingTile: return new FallingTile(level);
        case EntityTypes::IdPrimedTnt: return new PrimedTnt(level);
        case EntityTypes::IdItemEntity:  return new ItemEntity(level);
        case EntityTypes::IdMinecart:    return new Minecart(level);
        case EntityTypes::IdTripodCamera: return new TripodCamera(level);
        case EntityTypes::IdSnowball:    return new Throwable(level, EntityTypes::IdSnowball);
        case EntityTypes::IdThrownEgg:   return new Throwable(level, EntityTypes::IdThrownEgg);
    }
    return 0;
}

Entity* loadEntity(CompoundTag* tag, Level* level) {
    if (!tag || !tag->contains("id")) return 0;
    int id = tag->getInt("id");
    Entity* e = createEntity(id, level);
    if (!e) return 0;

    if (!e->load(tag)) { delete e; return 0; }
    return e;
}

}

#define FITS(T) static_assert(sizeof(T) <= Entity::ENTITY_SLOT, #T " outgrew ENTITY_SLOT")
FITS(LocalPlayer); FITS(Chicken); FITS(Cow); FITS(Pig); FITS(Sheep);
FITS(Zombie); FITS(Skeleton); FITS(Creeper); FITS(Spider); FITS(PigZombie);
FITS(ItemEntity); FITS(Arrow); FITS(Minecart); FITS(PrimedTnt);
FITS(Painting); FITS(FallingTile); FITS(TripodCamera);
#undef FITS
