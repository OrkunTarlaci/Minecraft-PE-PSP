#ifndef MCPSP_CLIENT_ENTITY_EXTRA_MOB_RENDERERS_H
#define MCPSP_CLIENT_ENTITY_EXTRA_MOB_RENDERERS_H

#include "client/renderer/entity/entity_renderer.h"

// Models for the mobs in world/entity/extra_mobs.h (Java Edition layouts).
#define EXTRA_RENDERER(Name)                                                        \
    class Name : public EntityRenderer {                                            \
    public:                                                                         \
        Name();                                                                     \
        virtual void render(Entity* entity, float x, float y, float z, float rot, float a); \
    };

EXTRA_RENDERER(SlimeRenderer)
EXTRA_RENDERER(MagmaCubeRenderer)
EXTRA_RENDERER(ZombieVillagerRenderer)
EXTRA_RENDERER(WitchRenderer)
EXTRA_RENDERER(SilverfishRenderer)
EXTRA_RENDERER(OcelotRenderer)
EXTRA_RENDERER(SnowGolemRenderer)
EXTRA_RENDERER(HorseRenderer)
EXTRA_RENDERER(SquidRenderer)
EXTRA_RENDERER(FishRenderer)

#undef EXTRA_RENDERER

#endif
