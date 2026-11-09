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