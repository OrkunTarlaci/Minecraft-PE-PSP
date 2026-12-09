#ifndef MCPSP_CLIENT_ENTITY_END_RENDERERS_H
#define MCPSP_CLIENT_ENTITY_END_RENDERERS_H
#include "client/renderer/entity/entity_renderer.h"
class EnderDragonRenderer : public EntityRenderer {
public:
    EnderDragonRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
class EnderCrystalRenderer : public EntityRenderer {
public:
    EnderCrystalRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
#endif
