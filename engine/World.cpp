#include "World.h"
#include "BSPMap.h"
#include "BSPMapRenderer.h"

namespace {
    ICollisionWorld* g_activeWorld = nullptr;      // nullptr: BSP30 varsayilani
    IMapRenderer* g_activeRenderer = nullptr;
}

ICollisionWorld& World() {
    return g_activeWorld != nullptr ? *g_activeWorld : static_cast<ICollisionWorld&>(g_Map);
}

IMapRenderer& MapRenderer() {
    return g_activeRenderer != nullptr ? *g_activeRenderer : static_cast<IMapRenderer&>(g_MapRenderer);
}

void SetActiveWorld(ICollisionWorld* world, IMapRenderer* renderer) {
    g_activeWorld = world;
    g_activeRenderer = renderer;
}