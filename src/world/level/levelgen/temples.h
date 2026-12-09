#ifndef MCPSP_WORLD_LEVELGEN_TEMPLES_H
#define MCPSP_WORLD_LEVELGEN_TEMPLES_H

class ChestTileEntity;

// Puts loot into a fresh chest (table 0 = desert pyramid, 1 = village
// blacksmith); salt picks the rolls.
void templeFillChest(ChestTileEntity* chest, unsigned int salt, int table);

// Test builds: kind 0 = pyramid, 1 = swamp hut, with its corner at (x, y, z).
struct World;
void templeDebugBuild(World* w, int kind, int x, int y, int z);
void villageDebugBuild(World* w, int x, int y, int z);

#endif
