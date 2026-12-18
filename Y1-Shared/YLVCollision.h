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
#include "YLVFile.h"

// .ylv carpisma sorgulari: Quake 3 tarzi brush izleme (eksen hizali kutu taramasi) ve nokta
// icerigi. Grafik API'si ve harita yukleme bilmez; LoadedMap'in carpisma lump'larindan
// (CPLN/CBRS/CSID/CBVH/MODL) kendi kopyasini kurar, bu yuzden LoadedMap sonra silinebilir.
//
// Koordinatlar YAZARLIK uzayindadir (Z yukari). Motor uzayina (Y yukari) cevirme YlvMap'tedir.
namespace ylv {

    // Izleme sonucu. fraction < 1 ise bir yuzeye carpilmistir.
    struct BoxTraceResult {
        float fraction = 1.0f;          // 0..1: hareketin ne kadari yapilabildi (1: engelsiz)
        bool startSolid = false;        // baslangic kutusu bir brush'in icinde
        bool allSolid = false;          // baslangic VE bitis kutusu ayni brush'in icinde (hareket mumkun degil)
        glm::vec3 normal{ 0.0f, 0.0f, 1.0f };   // carpilan yuzeyin normali (yalnizca fraction < 1 iken anlamli)
        uint32_t contents = 0;          // carpilan brush'in kContents* bitleri
        int brush = -1;                 // carpilan brush'in genel indeksi (-1: yok)
    };

    class Collision {
    public:
        // Carpisma verisini kopyalar. Basarisizsa false ve error dolu (ornegin BVH cok derin).
        bool Build(const LoadedMap& map, std::string& error);
        void Clear();

        uint32_t ModelCount() const { return static_cast<uint32_t>(m_models.size()); }
        const Model& GetModel(uint32_t index) const { return m_models[index]; }

        // start/end: kutunun MERKEZ konumlari; mins/maxs: kutunun merkeze gore yari boyutlari
        // (mins negatif). contentsMask ile eslesen brush'lar engeller. modelOffset: modelin dunya
        // konumu; izleme model-yerel koordinatlarda yapilir (dunya - modelOffset). Dunya modeli icin 0.
        BoxTraceResult TraceBox(uint32_t modelIndex, const glm::vec3& start, const glm::vec3& end,
            const glm::vec3& mins, const glm::vec3& maxs, uint32_t contentsMask,
            const glm::vec3& modelOffset = glm::vec3(0.0f)) const;

        // Noktayi iceren brush'larin kContents* bitlerinin birlesimi (hicbiri yoksa 0).
        uint32_t PointContents(uint32_t modelIndex, const glm::vec3& point,
            const glm::vec3& modelOffset = glm::vec3(0.0f)) const;

    private:
        struct StoredPlane {
            glm::vec3 normal;
            float dist;
        };

        template <typename Visitor>
        void QueryBvh(const Model& model, const glm::vec3& queryMin, const glm::vec3& queryMax, Visitor&& visit) const;

        void TraceThroughBrush(const Brush& brush, int brushIndex, const glm::vec3& start, const glm::vec3& end,
            const glm::vec3& mins, const glm::vec3& maxs, BoxTraceResult& result) const;

        std::vector<StoredPlane> m_planes;
        std::vector<uint32_t> m_sidePlane;      // BrushSide::plane (yalnizca duzlem indeksi gerekir)
        std::vector<Brush> m_brushes;
        std::vector<BvhNode> m_bvh;
        std::vector<Model> m_models;
    };

    // Duzlem kutuya gore genisletildikten sonra, yuzeyin bu kadar onunde kalan nokta "disarida" sayilir
    // ve carpisma kesri bu kadar geri cekilir: oyuncunun duvara gomulmesini engeller (birim).
    constexpr float kSurfaceClipEpsilon = 0.125f;

    // BVH gezintisinde yigin derinligi siniri; daha derin agaclar yuklemede reddedilir.
    constexpr int kMaxBvhDepth = 96;

}  // namespace ylv
