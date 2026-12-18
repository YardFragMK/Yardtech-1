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

#include "RenderStats.h"
#include "../ConVarRegistry.h"
#include "../console/Console.h"
#include "../Level.h"
#include "../Engine.h"
#include <SDL.h>
#include <windows.h>
#include <GL/gl.h>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

    // --- Olcum ayarlari ---
    constexpr int kDefaultSampleFrames = 120;   // parametresiz "r_stats" kac kare olcer (yaklasik 1-2 sn)
    constexpr int kMinSampleFrames = 10;        // bundan az karenin ortalamasi anlamsiz olur
    constexpr int kMaxSampleFrames = 5000;      // komut yanlislikla cok uzun sure olcum yapmasin

    RenderStats::FrameCounters g_counters;      // bu karenin sayaclari

    // Olcum suresince biriken toplamlar (ortalama icin kare sayisina bolunur).
    struct Sums {
        double frameMs = 0.0;
        double worldMs = 0.0;
        double worstFrameMs = 0.0;
        double worstWorldMs = 0.0;
        double drawCalls = 0.0;
        double triangles = 0.0;
        double faces = 0.0;
        double liquidFaces = 0.0;
        double textureBinds = 0.0;
        double shaderSwitches = 0.0;
        double cellsTotal = 0.0;
        double cellsVisible = 0.0;
        double brushModels = 0.0;
    };

    bool g_measuring = false;
    bool g_finishMode = false;     // true: dunya gecisinin sonunda glFinish; GPU'nun bitis suresi de olculur
    int g_framesWanted = 0;
    int g_framesDone = 0;
    Sums g_sums;

    uint64_t g_worldStartCounter = 0;
    double g_worldMsThisFrame = 0.0;

    double MillisecondsSince(uint64_t startCounter) {
        const uint64_t now = SDL_GetPerformanceCounter();
        return static_cast<double>(now - startCounter) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    }

    void PrintReport() {
        const double frames = (g_framesDone > 0) ? static_cast<double>(g_framesDone) : 1.0;
        const double averageFrameMs = g_sums.frameMs / frames;
        const double averageDrawCalls = g_sums.drawCalls / frames;
        const double averageTriangles = g_sums.triangles / frames;
        char line[320];

        const char* gpu = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        std::snprintf(line, sizeof(line), "r_stats: %d kare | harita %s | GPU %s | retro mod %s | glFinish %s",
            g_framesDone, GetCurrentLevelName().c_str(), gpu != nullptr ? gpu : "?",
            renderer.IsRetroMode() ? "ACIK" : "kapali", g_finishMode ? "evet" : "hayir");
        Console::Log(line);

        std::snprintf(line, sizeof(line), "r_stats: kare ort %.2f ms (%.0f FPS), en kotu %.2f ms | dunya gecisi ort %.3f ms, en kotu %.3f ms",
            averageFrameMs, averageFrameMs > 0.0 ? 1000.0 / averageFrameMs : 0.0, g_sums.worstFrameMs,
            g_sums.worldMs / frames, g_sums.worstWorldMs);
        Console::Log(line);

        std::snprintf(line, sizeof(line), "r_stats: cizim cagrisi ort %.0f | ucgen ort %.0f (cagri basina %.1f) | yuz ort %.0f (sivi %.0f)",
            averageDrawCalls, averageTriangles, averageDrawCalls > 0.0 ? averageTriangles / averageDrawCalls : 0.0,
            g_sums.faces / frames, g_sums.liquidFaces / frames);
        Console::Log(line);

        std::snprintf(line, sizeof(line), "r_stats: doku baglama ort %.0f | shader gecisi ort %.1f | hucre gorunen/toplam ort %.1f / %.1f | brush model ort %.1f",
            g_sums.textureBinds / frames, g_sums.shaderSwitches / frames,
            g_sums.cellsVisible / frames, g_sums.cellsTotal / frames, g_sums.brushModels / frames);
        Console::Log(line);

        // Kamera konumu ve bakis yonu (motor uzayi): ayni noktada onceki/sonraki olcumu karsilastirmak icin.
        const glm::dmat4 cameraToWorld = glm::inverse(renderer.GetViewMatrix());
        std::snprintf(line, sizeof(line), "r_stats: kamera (%.1f %.1f %.1f) bakis (%.2f %.2f %.2f)",
            cameraToWorld[3].x, cameraToWorld[3].y, cameraToWorld[3].z,
            -cameraToWorld[2].x, -cameraToWorld[2].y, -cameraToWorld[2].z);
        Console::Log(line);
    }

    // "r_stats [kare] [finish]" : sayi kare sayisidir, "finish" glFinish modunu acar.
    void StartMeasuring(int argc, const char* const* argv) {
        if (g_measuring) {
            Console::Log("r_stats: olcum zaten suruyor.");
            return;
        }

        int frames = kDefaultSampleFrames;
        g_finishMode = false;
        for (int i = 1; i < argc; ++i) {
            if (std::string(argv[i]) == "finish") g_finishMode = true;
            else frames = std::atoi(argv[i]);
        }
        if (frames < kMinSampleFrames) frames = kMinSampleFrames;
        if (frames > kMaxSampleFrames) frames = kMaxSampleFrames;

        g_sums = Sums();
        g_framesWanted = frames;
        g_framesDone = 0;
        g_measuring = true;
        Console::Log("r_stats: " + std::to_string(frames) + " kare olculecek (konsol aciksa kareler sayilmaz; konsolu kapatin).");
    }
}

RenderStats::FrameCounters& RenderStats::Counters() {
    return g_counters;
}

void RenderStats::RegisterCommands() {
    static bool registered = false;
    if (registered) return;
    registered = true;

    ConVarRegistry::RegisterCommand("r_stats", [](int argc, const char* const* argv) { StartMeasuring(argc, argv); },
        "Cizim istatistigi olcer: r_stats [kare] [finish]", CVAR_NONE);
}

void RenderStats::BeginFrame() {
    g_counters = FrameCounters();
    g_worldMsThisFrame = 0.0;
}

void RenderStats::WorldPassBegin() {
    g_worldStartCounter = SDL_GetPerformanceCounter();
}

void RenderStats::WorldPassEnd() {
    // finish modunda GPU'nun isi bitirmesi beklenir: sure CPU + GPU toplamini gosterir.
    if (g_measuring && g_finishMode) glFinish();
    g_worldMsThisFrame = MillisecondsSince(g_worldStartCounter);
}

void RenderStats::EndFrame(float frameSeconds) {
    if (!g_measuring) return;
    if (Console::IsOpen()) return;   // konsol cizimi olcumu bozar: bu kareler sayilmaz

    const double frameMs = static_cast<double>(frameSeconds) * 1000.0;
    g_sums.frameMs += frameMs;
    g_sums.worldMs += g_worldMsThisFrame;
    if (frameMs > g_sums.worstFrameMs) g_sums.worstFrameMs = frameMs;
    if (g_worldMsThisFrame > g_sums.worstWorldMs) g_sums.worstWorldMs = g_worldMsThisFrame;

    g_sums.drawCalls += g_counters.drawCalls;
    g_sums.triangles += g_counters.triangles;
    g_sums.faces += g_counters.faces;
    g_sums.liquidFaces += g_counters.liquidFaces;
    g_sums.textureBinds += g_counters.textureBinds;
    g_sums.shaderSwitches += g_counters.shaderSwitches;
    g_sums.cellsTotal += g_counters.cellsTotal;
    g_sums.cellsVisible += g_counters.cellsVisible;
    g_sums.brushModels += g_counters.brushModelsDrawn;

    if (++g_framesDone >= g_framesWanted) {
        PrintReport();
        g_measuring = false;
    }
}

void RenderStats::RecordLoadTimes(const std::string& mapName, double collisionMs, double renderMs) {
    char line[200];
    std::snprintf(line, sizeof(line), "Harita yuklendi: %s | collision %.1f ms, render (doku+lightmap+yuzler) %.1f ms",
        mapName.c_str(), collisionMs, renderMs);
    Console::Log(line);
}