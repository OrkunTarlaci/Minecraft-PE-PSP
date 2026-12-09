#ifndef MCPSP_WORLD_LEVELGEN_NETHER_FORTRESS_H
#define MCPSP_WORLD_LEVELGEN_NETHER_FORTRESS_H

// Nether fortresses: one in every 96 x 96 block region of the Nether, so one
// is never far from where a portal comes out. Each is a walled nether brick
// hall with a blaze spawner on a throne, and four long bridges on arches that
// run out through the netherrack. Blazes come only from fortresses.
enum { FORTRESS_REGION = 96, FORTRESS_DECK = 64, FORTRESS_ARM = 40, FORTRESS_HALF = 8 };

// Centre of the fortress nearest to (x, z).
void fortressNearest(long seed, int x, int z, int* cx, int* cz);
// Puts the fortress blocks of column (gx, gz) into col (bottom to top).
void fortressColumn(long seed, int gx, int gz, unsigned char* col);
// Inside a fortress (hall or bridges), for spawning.
bool fortressContains(long seed, int x, int y, int z);
// Once a tick in the Nether: brings blazes to the fortress the player is near.
void fortressTick();

#endif
