#pragma once
#include "ICollisionWorld.h"
#include "IMapRenderer.h"

// Motorun etkin haritasi: carpisma ve gorsel taraflari. Varsayilan BSP30'dur (g_Map ve
// g_MapRenderer); baska bir harita bicimi yuklenince SetActiveWorld ile degistirilir.
ICollisionWorld& World();
IMapRenderer& MapRenderer();

// Etkin harita ciftini degistirir. nullptr, BSP30 varsayilanina dondurur. Verilen nesneler
// uygulama omru boyunca yasamalidir (sahiplik alinmaz).
void SetActiveWorld(ICollisionWorld* world, IMapRenderer* renderer);