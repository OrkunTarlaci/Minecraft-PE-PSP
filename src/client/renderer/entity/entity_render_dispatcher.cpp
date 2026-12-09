#include "client/renderer/entity/entity_render_dispatcher.h"
#include "world/level/world.h"

extern World g_world;
#include "client/renderer/entity/entity_renderer.h"
#include "client/renderer/entity/painting_renderer.h"
#include "client/renderer/entity/arrow_renderer.h"
#include "client/renderer/entity/falling_tile_renderer.h"
#include "client/renderer/entity/primed_tnt_renderer.h"
#include "client/renderer/entity/minecart_renderer.h"
#include "client/renderer/entity/item_renderer.h"
#include "client/renderer/entity/throwable_renderer.h"
#include "client/renderer/entity/pig_renderer.h"
#include "client/renderer/entity/wolf_renderer.h"
#include "client/renderer/entity/cow_renderer.h"
#include "client/renderer/entity/chicken_renderer.h"
#include "client/renderer/entity/sheep_renderer.h"
#include "client/renderer/entity/humanoid_renderer.h"
#include "world/item/item.h"
#include "client/renderer/entity/creeper_renderer.h"
#include "client/renderer/entity/spider_renderer.h"
#include "client/renderer/entity/villager_renderer.h"
#include "client/renderer/entity/nether_mob_renderers.h"
#include "client/renderer/entity/extra_mob_renderers.h"
#include "client/renderer/entity/tripod_camera_renderer.h"
#include "client/renderer/entity/end_renderers.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity.h"
#include "world/entity/local_player.h"
#include "world/entity/tripod_camera.h"
#include "world/level/level.h"
#include <cstring>

EntityRenderDispatcher::EntityRenderDispatcher() {
    memset(_renderers, 0, sizeof(_renderers));
    assign(ER_PAINTING_RENDERER, new PaintingRenderer());
    assign(ER_TRIPODCAMERA_RENDERER, new TripodCameraRenderer());
    assign(ER_ARROW_RENDERER, new ArrowRenderer());
    assign(ER_FALLINGTILE_RENDERER, new FallingTileRenderer());
    assign(ER_TNT_RENDERER, new PrimedTntRenderer());
    assign(ER_MINECART_RENDERER, new MinecartRenderer());
    assign(ER_ITEM_RENDERER, new ItemRenderer());

    assign(ER_SNOWBALL_RENDERER, new ThrowableRenderer());
    assign(ER_THROWNEGG_RENDERER, new ThrowableRenderer());
    assign(ER_PIG_RENDERER, new PigRenderer());
    assign(ER_WOLF_RENDERER, new WolfRenderer());
    assign(ER_COW_RENDERER, new CowRenderer());
    assign(ER_CHICKEN_RENDERER, new ChickenRenderer());
    assign(ER_SHEEP_RENDERER, new SheepRenderer());

    assign(ER_ZOMBIE_RENDERER,    new HumanoidRenderer("data/images/mob/zombie.png"));
    assign(ER_SKELETON_RENDERER,  new HumanoidRenderer("data/images/mob/skeleton.png", true, true));
    assign(ER_PIGZOMBIE_RENDERER, new HumanoidRenderer("data/images/mob/pigzombie.png",
                                                       false, false, ITEM_SWORD_GOLD));
    assign(ER_CREEPER_RENDERER,   new CreeperRenderer());
    assign(ER_SPIDER_RENDERER,    new SpiderRenderer());
    assign(ER_VILLAGER_RENDERER,  new VillagerRenderer());
    assign(ER_IRONGOLEM_RENDERER, new IronGolemRenderer());
    assign(ER_BLAZE_RENDERER,     new BlazeRenderer());
    assign(ER_ENDERMAN_RENDERER,  new EndermanRenderer());
    assign(ER_SLIME_RENDERER,     new SlimeRenderer());
    assign(ER_MAGMACUBE_RENDERER, new MagmaCubeRenderer());
    assign(ER_WITHERSKELETON_RENDERER, new HumanoidRenderer("data/images/mob/wither_skeleton.png",
                                                            true, false, ITEM_SWORD_STONE, 1.2f));
    assign(ER_ZOMBIEVILLAGER_RENDERER, new ZombieVillagerRenderer());
    assign(ER_WITCH_RENDERER,     new WitchRenderer());
    assign(ER_SILVERFISH_RENDERER, new SilverfishRenderer());
    assign(ER_OCELOT_RENDERER,    new OcelotRenderer());
    assign(ER_SNOWGOLEM_RENDERER, new SnowGolemRenderer());
    assign(ER_HORSE_RENDERER,     new HorseRenderer());
    assign(ER_SQUID_RENDERER,     new SquidRenderer());
    assign(ER_FISH_RENDERER,      new FishRenderer());
    assign(ER_ENDERDRAGON_RENDERER,  new EnderDragonRenderer());
    assign(ER_ENDERCRYSTAL_RENDERER, new EnderCrystalRenderer());
    for (int i = 0; i < MAX_RENDERERS; i++)
        if (_renderers[i]) _renderers[i]->init(this);
}

void EntityRenderDispatcher::assign(EntityRendererId id, EntityRenderer* r) {
    if ((int)id >= 0 && (int)id < MAX_RENDERERS) _renderers[id] = r;
}

EntityRenderDispatcher* EntityRenderDispatcher::getInstance() {
    static EntityRenderDispatcher instance;
    return &instance;
}

EntityRenderer* EntityRenderDispatcher::getRenderer(Entity* entity) {
    EntityRendererId id = entity->entityRendererId;
    if (id == ER_QUERY_RENDERER) id = entity->queryEntityRenderer();
    if ((int)id < 0 || (int)id >= MAX_RENDERERS) return 0;
    return _renderers[id];
}

void EntityRenderDispatcher::render(Entity* e, float a) {
    float x = e->xOld + (e->x - e->xOld) * a;
    float y = e->yOld + (e->y - e->yOld) * a;
    float z = e->zOld + (e->z - e->zOld) * a;
    float r = e->yRotO + (e->yRot - e->yRotO) * a;
    EntityRenderer* renderer = getRenderer(e);
    if (renderer) {
        renderer->render(e, x, y, z, r, a);
        renderer->postRender(e, x, y, z, a);
    }
}

void EntityRenderDispatcher::renderAll(Level* level, float a) {
    if (!level) return;

    extern float g_viewDist;
    const float entDist = (g_viewDist <= 16.0f) ? 16.0f : 32.0f;
    float entDist2 = entDist * entDist;
    for (size_t i = 0; i < level->entities.size(); i++) {
        Entity* e = level->entities[i];
        if (!e || e->removed || e->invisible) continue;

        if (g_photoPending && e == g_photoCamera) continue;

        // the dragon flies over the void and is seen from far away
        const int tid = e->getEntityTypeId();
        const bool boss = tid == EntityTypes::IdEnderDragon;
        const float lim2 = boss ? 160.0f * 160.0f : tid == EntityTypes::IdEnderCrystal ? 96.0f * 96.0f : entDist2;
        if (!boss && !worldColumnDrawn(&g_world, e->x, e->z)) continue;
        if (level->player) {
            float dx = e->x - level->player->x, dy = e->y - level->player->y, dz = e->z - level->player->z;
            if (dx * dx + dy * dy + dz * dz > lim2) continue;
            if (!e->shouldRender(level->player->x, level->player->y, level->player->z)) continue;
        }
        render(e, a);
    }
}
