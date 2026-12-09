#ifndef MCPSP_CLIENT_ENTITY_NETHER_MOB_RENDERERS_H
#define MCPSP_CLIENT_ENTITY_NETHER_MOB_RENDERERS_H
#include "client/renderer/entity/entity_renderer.h"
class BlazeRenderer : public EntityRenderer {
public:
    BlazeRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
class EndermanRenderer : public EntityRenderer {
public:
    EndermanRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
#endif
