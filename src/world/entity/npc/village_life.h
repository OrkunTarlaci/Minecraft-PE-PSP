#ifndef MCPSP_WORLD_ENTITY_NPC_VILLAGE_LIFE_H
#define MCPSP_WORLD_ENTITY_NPC_VILLAGE_LIFE_H

// The village generator runs on the chunk thread, so it only queues who lives
// where; the game loop creates the villagers and golems (villageLifeTick).
// VL_ANIMAL: profession holds the entity type id
// VL_CHEST: fills the chest at x,y,z with loot table `profession`
// (0 desert pyramid, 1 village blacksmith)
// VL_WILD: a wild animal laid down with a new chunk (profession = type id);
// it is put on the ground where it stands when the chunk is ready
enum { VL_VILLAGER = 0, VL_GOLEM = 1, VL_ANIMAL = 2, VL_CHEST = 3, VL_WILD = 4 };
void villageQueueSpawn(int kind, int profession, int x, int y, int z);
void villageQueueClear();
void villageLifeTick();

#endif
