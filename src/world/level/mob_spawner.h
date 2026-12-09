
#ifndef MCPSP_WORLD_LEVEL_MOB_SPAWNER_H
#define MCPSP_WORLD_LEVEL_MOB_SPAWNER_H

class Level;

namespace MobSpawner {
    void tick(Level* level, bool spawnEnemies, bool spawnFriendlies);
    void populateInitial(Level* level);
    // a chunk was just generated: it gets its starting animals (Java does this
    // while populating chunks, which is where most animals come from)
    void chunkGenerated(int cx, int cz);
}

#endif
