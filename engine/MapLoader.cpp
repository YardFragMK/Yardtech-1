#include "MapLoader.h"
#include "BSPMap.h"
#include "BSPMapRenderer.h"
#include "Logger.h"
#include "Skybox.h"
#include "World.h"
#include "renderer/RenderStats.h"
#include <SDL.h>

namespace {
    // Bir yuklemenin ne kadar surdugunu milisaniye olarak verir.
    double MillisecondsSince(uint64_t startCounter) {
        const uint64_t now = SDL_GetPerformanceCounter();
        return static_cast<double>(now - startCounter) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    }
}

bool LoadMap(const std::string& bspPath) {
    std::string fullPath = "nvs1/map/" + bspPath + ".bsp";

    if (!g_Map.Load(fullPath)) {
        Logger::error("BSP yuklenemedi (collision): " + bspPath);
        return false;
    }
    if (!g_MapRenderer.Load(fullPath, { "", "map/", "wads/", "textures/" })) {
        Logger::error("BSP yuklenemedi (render): " + bspPath);
        return false;
    }

    SetActiveWorld(nullptr, nullptr);   // BSP30 varsayilanina don (ileride baska bicimler buradan secilir)
    g_Skybox.Load(g_Map.GetSkyName());
    return true;
}

bool LoadMapFromMemory(const std::vector<uint8_t>& bspData, const std::string& mapName) {
    if (bspData.empty()) {
        Logger::error("BSP verisi bos, harita yuklenemedi: " + mapName);
        return false;
    }

    const uint64_t collisionStart = SDL_GetPerformanceCounter();
    if (!g_Map.LoadFromMemory(bspData)) {
        Logger::error("BSP yuklenemedi (collision memory): " + mapName);
        return false;
    }
    const double collisionMs = MillisecondsSince(collisionStart);

    const uint64_t renderStart = SDL_GetPerformanceCounter();
    if (!g_MapRenderer.LoadFromMemory(bspData)) {
        Logger::error("BSP yuklenemedi (render memory): " + mapName);
        return false;
    }
    const double renderMs = MillisecondsSince(renderStart);

    SetActiveWorld(nullptr, nullptr);   // BSP30 varsayilanina don (ileride baska bicimler buradan secilir)
    g_Skybox.Load(g_Map.GetSkyName());
    RenderStats::RecordLoadTimes(mapName, collisionMs, renderMs);
    return true;
}