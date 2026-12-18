/*
Copyright (c) 2026 Melih Karabıyık

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "MapLoader.h"
#include "BSPMap.h"
#include "BSPMapRenderer.h"
#include "YlvMap.h"
#include "YlvRenderer.h"
#include "World.h"
#include "Logger.h"
#include "Skybox.h"
#include "renderer/RenderStats.h"
#include <SDL.h>

namespace {
    // Bir yuklemenin ne kadar surdugunu milisaniye olarak verir.
    double MillisecondsSince(uint64_t startCounter) {
        const uint64_t now = SDL_GetPerformanceCounter();
        return static_cast<double>(now - startCounter) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    }

    // .ylv harita nesneleri: BSP yolundaki g_Map / g_MapRenderer'in karsiliklari. Uygulama omru boyunca
    // yasarlar; World() / MapRenderer() etkin olani gosterir.
    YlvMap g_ylvMap;
    YlvRenderer g_ylvRenderer;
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

    SetActiveWorld(nullptr, nullptr);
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

    // BSP etkin harita olur; onceki bir .ylv haritasinin GL kaynaklari (tampon, doku) serbest birakilir.
    SetActiveWorld(nullptr, nullptr);
    g_ylvRenderer.Unload();

    g_Skybox.Load(g_Map.GetSkyName());
    RenderStats::RecordLoadTimes(mapName, collisionMs, renderMs);
    return true;
}

bool LoadYlvMapFromMemory(const std::vector<uint8_t>& ylvData, const std::string& mapName) {
    if (ylvData.empty()) {
        Logger::error("YLV verisi bos, harita yuklenemedi: " + mapName);
        return false;
    }

    const uint64_t collisionStart = SDL_GetPerformanceCounter();
    if (!g_ylvMap.LoadFromMemory(ylvData)) {
        Logger::error("YLV yuklenemedi (collision): " + mapName + ": " + g_ylvMap.GetLastError());
        return false;
    }
    const double collisionMs = MillisecondsSince(collisionStart);

    const uint64_t renderStart = SDL_GetPerformanceCounter();
    if (!g_ylvRenderer.LoadFromMemory(ylvData)) {
        Logger::error("YLV yuklenemedi (render): " + mapName + ": " + g_ylvRenderer.GetLastError());
        return false;
    }
    const double renderMs = MillisecondsSince(renderStart);

    // Her iki taraf da basariyla yuklendiyse etkin harita .ylv olur.
    SetActiveWorld(&g_ylvMap, &g_ylvRenderer);

    g_Skybox.Load(g_ylvMap.GetSkyName());
    RenderStats::RecordLoadTimes(mapName, collisionMs, renderMs);
    return true;
}
