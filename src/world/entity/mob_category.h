
#ifndef MCPSP_WORLD_ENTITY_MOB_CATEGORY_H
#define MCPSP_WORLD_ENTITY_MOB_CATEGORY_H

#include "world/entity/entity_types.h"

namespace MobCategory {
    struct Category { int baseType; int maxPerLevel; bool friendly; bool water; };

    static const Category monster  = { EntityTypes::BaseEnemy,         20, false, false };
    static const Category creature = { EntityTypes::BaseCreature,      30, true,  false };
    static const Category water    = { EntityTypes::BaseWaterCreature, 10, true,  true  };

    static const int MAX_MONSTERS_EGG   = 32;
    static const int MAX_ANIMALS_BREED  = 45;   // above the natural cap (30)
    static const int MAX_ANIMALS_EGG    = 50;

    static const int MAX_CHICKENS_BREED = 16;
    static const int MAX_CHICKENS_EGG   = 20;

    inline int baseTypeOf(int mobType) {
        switch (mobType) {
            case EntityTypes::IdChicken:
            case EntityTypes::IdCow:
            case EntityTypes::IdPig:
            case EntityTypes::IdSheep:
            case EntityTypes::IdWolf:
            case EntityTypes::IdOcelot:
            case EntityTypes::IdCat:
            case EntityTypes::IdHorse:
            case EntityTypes::IdDonkey:
            case EntityTypes::IdMule:      return EntityTypes::BaseCreature;
            case EntityTypes::IdSquid:
            case EntityTypes::IdCod:
            case EntityTypes::IdSalmon:
            case EntityTypes::IdPufferfish:
            case EntityTypes::IdTropicalFish:
            case EntityTypes::IdDolphin:   return EntityTypes::BaseWaterCreature;
            case EntityTypes::IdZombie:
            case EntityTypes::IdCreeper:
            case EntityTypes::IdSkeleton:
            case EntityTypes::IdSpider:
            case EntityTypes::IdBlaze:
            case EntityTypes::IdEnderman:
            case EntityTypes::IdPigZombie:
            case EntityTypes::IdSlime:
            case EntityTypes::IdMagmaCube:
            case EntityTypes::IdWitherSkeleton:
            case EntityTypes::IdZombieVillager:
            case EntityTypes::IdWitch:
            case EntityTypes::IdSilverfish: return EntityTypes::BaseEnemy;
        }
        return 0;
    }
}

namespace MobCap {
    const int OK              = 0;
    const int TOO_MANY_ANIMALS = 1;
    const int TOO_MANY_CHICKENS = 2;
    const int TOO_MANY_ENEMIES  = 3;
    const int PEACEFUL          = 4;
    const int NO_ROOM           = 5;
}

#endif
