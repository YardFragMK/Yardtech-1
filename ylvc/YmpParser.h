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
#include <utility>
#include <vector>
#include <glm/glm.hpp>

// .ymp (Yardtech Map) kaynak harita ayristirici. Metni, derleyicinin kullandigi duz bir
// SourceMap yapisina cevirir. Gramer ve kurallar icin YLV_Spesifikasyon.md bolum 10.
//
// Hata politikasi: gramer ve zorunlu alan hatalari ayristirmayi durdurur (satir numarali
// mesaj); bilinmeyen blok/anahtarlar ve henuz desteklenmeyen ozellikler (arazi, sektor)
// uyari olarak SourceMap::warnings listesine yazilir.
namespace ymp {

    // Brush "contents" turu (.ymp'deki sozcuklerle bire bir).
    enum class Contents {
        Solid, Water, Slime, Lava, Clip, PlayerClip, MonsterClip, Ladder, Sector, Portal
    };

    struct SourceFace {
        glm::dvec3 normal{ 0.0, 0.0, 1.0 };   // birim uzunlukta, brush'in DISINA bakar
        double dist = 0.0;                     // n . p = dist
        std::string material;
        glm::dvec3 uAxis{ 1.0, 0.0, 0.0 };     // doku ekseni (dunya birimi)
        double uOffset = 0.0;                  // texel
        glm::dvec3 vAxis{ 0.0, -1.0, 0.0 };
        double vOffset = 0.0;
        double scaleU = 1.0;                   // doku olcegi: s = dot(p, u) / scaleU + uOffset
        double scaleV = 1.0;
        double lightmapScale = 1.0;            // luxel yogunlugu carpani
        int line = 0;
    };

    struct SourceBrush {
        int id = -1;                           // editorun verdigi kararli kimlik (hata mesajlari icin)
        std::string name;
        Contents contents = Contents::Solid;
        bool detail = false;                   // gorunurluk/bolumlemeyi etkilemez
        bool nodraw = false;                   // yalnizca carpisma, cizilmez
        std::vector<SourceFace> faces;
        std::vector<std::string> connects;     // portal brush'i: baglanan iki sektor adi
        int line = 0;
    };

    struct SourceEntity {
        std::vector<std::pair<std::string, std::string>> pairs;   // sirali "anahtar" "deger" ciftleri
        std::vector<SourceBrush> brushes;
        int terrainBlocks = 0;                 // M3'e kadar derlenmeyen arazi bloklari
        int line = 0;

        // Ilk eslesen anahtarin degeri; yoksa nullptr.
        const std::string* Get(const std::string& key) const;
    };

    struct SourceSettings {
        std::string sky;
        std::string texturePath = "textures";
        double chunkSize = 1024.0;             // cizim parcasi izgara boyu (birim)
        double luxel = 16.0;                   // lightmap yogunlugu (birim/luxel), M2'de kullanilir
        int lightmapPageSize = 1024;           // lightmap atlas sayfasi kenari (piksel)

        // Gunes ve ortam isigi (lightmap pisirme): "sun { ... }" blogu varsa sunEnabled.
        bool sunEnabled = false;
        glm::dvec3 sunAngles{ 0.0 };           // pitch yaw roll (derece); pitch pozitif = isik asagi dogru gider (Quake aci duzeni)
        glm::dvec3 sunColor{ 255.0 };          // 0..255
        double sunIntensity = 1.0;             // 1.0 = dik gelen isik dokunun kendi rengini verir
        glm::dvec3 ambient{ 0.0 };             // 0..255
    };

    struct SourceMap {
        int version = 0;
        std::string name;
        std::string author;
        SourceSettings settings;
        std::vector<SourceEntity> entities;    // entity 0 = worldspawn
        std::vector<std::string> warnings;
    };

    // text: dosyanin icerigi (UTF-8). Basarisizsa false ve error "satir N: ..." bicimindedir.
    bool ParseSourceMap(const std::string& text, SourceMap& out, std::string& error);

    // 64 bit FNV-1a ozeti (META::sourceHash icin: eskimis derlemeyi anlamaya yarar).
    unsigned long long HashText(const std::string& text);

}  // namespace ymp
