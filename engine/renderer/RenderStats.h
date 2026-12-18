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

#pragma once
#include <string>

// Cizim istatistikleri. "r_stats [kare] [finish]" komutu, istenen kare sayisi boyunca olcum
// yapar ve ozet yazar. Sayaclar her karenin basinda sifirlanir; cizim kodu Counters() ile arttirir.
namespace RenderStats {

    struct FrameCounters {
        int drawCalls = 0;        // glBegin/glEnd cifti sayisi (su an yuz basina bir tane)
        int triangles = 0;        // cizilen ucgen sayisi
        int faces = 0;            // cizilen opak ve maskeli yuz
        int liquidFaces = 0;      // cizilen sivi yuzu
        int textureBinds = 0;     // glBindTexture cagrisi sayisi
        int shaderSwitches = 0;   // shader acma/kapama sayisi
        int cellsTotal = 0;       // dunya izgarasindaki toplam hucre
        int cellsVisible = 0;     // gorus hacmini gecen hucre
        int brushModelsDrawn = 0; // cizilen brush entity modeli
    };

    FrameCounters& Counters();

    void RegisterCommands();                 // "r_stats" komutunu kaydeder (bir kez)
    void BeginFrame();                       // her karenin basinda: sayaclari sifirla
    void WorldPassBegin();                   // dunya cizim gecisinin basinda
    void WorldPassEnd();                     // dunya cizim gecisinin sonunda
    void EndFrame(float frameSeconds);       // kare bittikten sonra: olcum aciksa biriktir

    // Harita yukleme surelerini (ms) kaydeder ve konsola yazar.
    void RecordLoadTimes(const std::string& mapName, double collisionMs, double renderMs);
}