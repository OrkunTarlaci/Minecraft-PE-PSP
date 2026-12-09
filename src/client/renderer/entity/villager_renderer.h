#ifndef MCPSP_CLIENT_ENTITY_VILLAGER_RENDERER_H
#define MCPSP_CLIENT_ENTITY_VILLAGER_RENDERER_H
#include "client/renderer/entity/entity_renderer.h"
class VillagerRenderer : public EntityRenderer {
public:
    VillagerRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
class IronGolemRenderer : public EntityRenderer {
public:
    IronGolemRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
#endif
