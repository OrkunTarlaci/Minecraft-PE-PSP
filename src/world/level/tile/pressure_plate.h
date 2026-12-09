#ifndef MCPSP_WORLD_LEVEL_TILE_PRESSURE_PLATE_H
#define MCPSP_WORLD_LEVEL_TILE_PRESSURE_PLATE_H

struct World;

// Something stands on the plate at x,y,z this tick: press it (first time)
// or keep it held down.
void pressurePlateStep(World* w, int x, int y, int z);

// Once a tick: lets go of plates nothing has stood on for half a second.
void pressurePlateTick(World* w);

#endif
