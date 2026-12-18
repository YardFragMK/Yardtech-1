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
#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "Geometry.h"
#include "YLVCollision.h"
#include "YLVFile.h"

// Lightmap pisirici (M2): her yuz cokgeni icin luxel izgarasi kurar, nokta isiklar + gunes + ortam
// isigini golgeli (carpisma BVH'si ile isin atilarak) hesaplar, sonuclari atlas sayfalarina paketler.
//
// Isik modeli (spesifikasyon K15), ciktidaki deger 8 bit RGB, "1.0" = kLightmapOne:
//   nokta isik : rgb * (siddet * 0.4 / mesafe)^2 * cos(a)      (mesafe = siddet*0.4 iken parlaklik 1.0)
//   gunes      : rgb * siddet * cos(a)                          (golge isini gunese dogru)
//   ortam      : sabit rgb
// Cizim tarafi lightmap'i x2 ile carpar (overbright): saklanan 128 = dokunun kendi rengi.
namespace ylvc {

constexpr double kLightmapOne = 128.0;                  // 8 bit degerde "1.0" parlaklik
constexpr uint32_t kMaxLightmapDimension = 128;         // bir yuzun her eksendeki en cok luxel sayisi
constexpr uint32_t kLightmapGutter = 1;                 // her dikdortgenin etrafindaki kenar boslugu (texel, kenar kopyasi)
constexpr double kSampleNormalOffset = 0.5;             // ornek noktasini yuzeyden disari iten mesafe (birim)
constexpr double kPointLightFullBrightFactor = 0.4;     // nokta isik: parlaklik 1.0 olan uzaklik = siddet * bu deger (birim)
constexpr double kMinLightDistance = 1.0;               // nokta isikta paydanin alt siniri (birim): sifira bolmeyi onler
constexpr double kNegligibleLight = 1.0 / 512.0;        // bundan kucuk katki (8 bitte 0.25) icin golge isini atilmaz
constexpr double kSunRayLength = 1.0e6;                 // gunes golge isininin uzunlugu (birim): tum dunyadan buyuk

struct PointLight {
    glm::dvec3 position{ 0.0 };     // dunya konumu (yazarlik uzayi)
    glm::dvec3 color{ 1.0 };        // 0..1
    double intensity = 300.0;
};

struct SunLight {
    bool enabled = false;
    glm::dvec3 towardSun{ 0.0, 0.0, 1.0 };   // gunese dogru birim yon
    glm::dvec3 color{ 1.0 };                 // 0..1
    double intensity = 1.0;
};

struct LightSetup {
    std::vector<PointLight> points;
    SunLight sun;
    glm::dvec3 ambient{ 0.0 };               // 0..1

    bool Any() const { return !points.empty() || sun.enabled || ambient.x > 0.0 || ambient.y > 0.0 || ambient.z > 0.0; }
};

// Bir yuz cokgeni (model-yerel koordinatlar). Dunya konumu = yerel + modelOffset.
struct LightmapInput {
    bool enabled = false;                    // false: lightmap yok (gok, sivi vb.)
    Winding winding;
    glm::dvec3 normal{ 0.0, 0.0, 1.0 };      // disa bakan birim normal
    glm::dvec3 modelOffset{ 0.0 };
    double densityScale = 1.0;               // yuz basina yogunluk carpani (lm); luxel boyu = ayar / carpan
};

// Pisirilmis bir yuzun atlastaki yeri ve luxel izgarasi.
struct LightmapMapping {
    bool valid = false;
    uint32_t page = 0;
    glm::dvec3 right{ 1.0, 0.0, 0.0 };       // yuz duzlemindeki s ekseni
    glm::dvec3 up{ 0.0, 1.0, 0.0 };          // yuz duzlemindeki t ekseni
    double gridMinS = 0.0;
    double gridMinT = 0.0;
    double luxel = 16.0;                     // bu yuzun luxel boyu (birim); cok buyuk yuzlerde ayardan buyuktur
    double texelX = 0.0;                     // ic bolgenin sayfadaki sol-ust texel'i (kenar boslugu haric)
    double texelY = 0.0;
    uint32_t width = 0;                      // ic bolge, luxel
    uint32_t height = 0;
};

struct BakeSettings {
    double luxel = 16.0;                     // varsayilan luxel boyu (birim)
    uint32_t pageSize = 1024;                // EN BUYUK kare sayfa kenari (piksel); tum yuzler daha kucuk bir sayfaya sigiyorsa o secilir
    uint32_t threads = 0;                    // isik hesabi is parcacigi sayisi; 0 = islemci cekirdek sayisi
};

struct BakeStats {
    uint32_t litPolygons = 0;
    uint32_t cappedFaces = 0;                // luxel sayisi sinirini asip daha seyrek orneklenen yuzler
    uint32_t pages = 0;
    uint64_t luxels = 0;
    uint64_t rays = 0;
};

// mappings, inputs ile ayni siradadir (enabled olmayanlar icin valid = false).
// collision: golge isinlari icin DUNYA modeli (0) izlenir; brush entity'ler golge dusurmez.
bool BakeLightmaps(const std::vector<LightmapInput>& inputs, const LightSetup& lights, const ylv::Collision& collision,
    const BakeSettings& settings, std::vector<LightmapMapping>& mappings, ylv::LightmapData& out, BakeStats& stats,
    std::string& error);

// Model-yerel bir noktanin lightmap sayfasindaki 0..1 koordinati.
glm::vec2 LightmapUv(const LightmapMapping& mapping, const glm::dvec3& localPoint, uint32_t pageSize);

}  // namespace ylvc
