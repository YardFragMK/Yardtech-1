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
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>
#include "YLVFormat.h"

// .ylv dosyasini okuma/yazma ve guvenli yukleme.
//
// Katmanlar:
//   ylv::File     : kapsayici okuyucu. Baslik, dizin ve lump araliklarini denetler (kesik/bozuk dosya,
//                   cakisan aralik, yinelenen kimlik, CRC). Grafik ya da dosya sistemi bilmez.
//   ylv::Writer   : kapsayici yazici (derleyici ve testler icin).
//   ylv::LoadedMap: tum surum-1 lump'lari duz vektorler olarak tutan bellek ici harita.
//   LoadMapData / ValidateMapData / SaveMapData: lump <-> LoadedMap donusumu ve capraz basvuru denetimi.
//
// Y1-Shared kurali geregi burada degistirilebilir global durum YOKTUR; sikistirma kancalari
// (miniz ya da baska) cagiran tarafindan LoadOptions/Writer ile verilir.
namespace ylv {

    // Sikistirma kancalari. Hicbiri verilmezse sikistirilmis lump'lar reddedilir.
    struct Codec {
        bool (*decompress)(const uint8_t* source, uint64_t sourceSize, uint8_t* destination, uint64_t destinationSize) = nullptr;
        bool (*compress)(const uint8_t* source, uint64_t sourceSize, std::vector<uint8_t>& output) = nullptr;
    };

    struct LoadOptions {
        bool verifyCrc = true;                  // lump CRC'lerini dogrula (kapatmak yalnizca hiz icindir)
        uint64_t maxLumpBytes = 1ull << 30;     // acilmis bir lump'in kabul edilen ust siniri (1 GiB)
        Codec codec;
    };

    uint32_t Crc32(const void* data, uint64_t size);
    std::string IdToString(uint32_t id);

    struct LumpView {
        const uint8_t* data = nullptr;          // File yasadigi surece gecerli
        uint64_t size = 0;
        uint16_t version = 0;
    };

    class File {
    public:
        // Dosya baytlarinin sahipligini alir. Basarisizsa error doldurulur.
        bool LoadFromMemory(std::vector<uint8_t> bytes, const LoadOptions& options, std::string& error);

        uint16_t VersionMinor() const { return m_header.versionMinor; }
        bool HasLump(uint32_t id) const { return FindSlot(id) != nullptr; }

        // Lump icerigi (gerekirse acilir ve CRC'si dogrulanir).
        bool GetLump(uint32_t id, LumpView& out, std::string& error);

        // Lump'i T dizisi olarak kopyalar. required = false ise eksik lump hata degil, bos dizidir.
        template <class T>
        bool ReadArray(uint32_t id, uint16_t expectedVersion, bool required, std::vector<T>& out, std::string& error);

    private:
        struct Slot {
            LumpEntry entry{};
            std::vector<uint8_t> decoded;       // sikistirilmis lump'larin acilmis hali
            bool decodedReady = false;
            bool crcChecked = false;
        };

        Slot* FindSlot(uint32_t id);
        const Slot* FindSlot(uint32_t id) const;
        bool GetLumpChecked(uint32_t id, uint16_t expectedVersion, uint64_t elementSize, bool required,
            LumpView& view, bool& present, std::string& error);

        std::vector<uint8_t> m_bytes;
        std::vector<Slot> m_slots;
        LoadOptions m_options;
        Header m_header{};
    };

    template <class T>
    bool File::ReadArray(uint32_t id, uint16_t expectedVersion, bool required, std::vector<T>& out, std::string& error) {
        static_assert(std::is_trivially_copyable<T>::value, "ReadArray yalnizca duz veri tipleri icindir");
        out.clear();

        LumpView view;
        bool present = false;
        if (!GetLumpChecked(id, expectedVersion, sizeof(T), required, view, present, error)) return false;
        if (!present) return true;

        out.resize(static_cast<size_t>(view.size / sizeof(T)));
        if (view.size > 0) std::memcpy(out.data(), view.data, static_cast<size_t>(view.size));
        return true;
    }

    class Writer {
    public:
        explicit Writer(const Codec& codec = Codec()) : m_codec(codec) {}

        bool AddLump(uint32_t id, uint16_t version, const void* data, uint64_t size, bool compress, std::string& error);

        template <class T>
        bool AddArray(uint32_t id, uint16_t version, const std::vector<T>& values, bool compress, std::string& error) {
            static_assert(std::is_trivially_copyable<T>::value, "AddArray yalnizca duz veri tipleri icindir");
            return AddLump(id, version, values.data(), static_cast<uint64_t>(values.size()) * sizeof(T), compress, error);
        }

        // Tum lump'lari tek bir dosya tamponuna yazar (baslik + hizali lump'lar + dizin).
        bool Build(std::vector<uint8_t>& out, std::string& error) const;

    private:
        struct Pending {
            uint32_t id = 0;
            uint16_t version = 0;
            uint16_t compression = kCompressionNone;
            std::vector<uint8_t> stored;
            uint64_t rawSize = 0;
            uint32_t crc = 0;
        };

        Codec m_codec;
        std::vector<Pending> m_pending;
    };

    // ---------------------------------------------------------------------------------------------
    // Bellek ici harita
    // ---------------------------------------------------------------------------------------------
    struct LightmapData {
        uint32_t pageCount = 0;
        uint32_t pageSize = 0;
        uint32_t pixelFormat = kLightmapRgb8;
        std::vector<uint8_t> pixels;            // pageCount * pageSize * pageSize * bytesPerPixel
    };

    struct LoadedMap {
        Meta meta{};
        std::string entities;
        std::vector<Material> materials;
        std::vector<Model> models;
        std::vector<Chunk> chunks;
        std::vector<Batch> batches;
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
        std::vector<Plane> planes;
        std::vector<Brush> brushes;
        std::vector<BrushSide> brushSides;
        std::vector<BvhNode> bvh;
        LightmapData lightmaps;
    };

    // Lump'lari okur ve ValidateMapData ile capraz basvurulari denetler.
    bool LoadMapData(File& file, LoadedMap& out, std::string& error);

    // Tum aralik/indeks/sonlu-sayi kurallarini denetler. Yazmadan once ve okuduktan sonra cagrilir.
    bool ValidateMapData(const LoadedMap& map, std::string& error);

    // Gecerli bir haritayi .ylv baytlarina cevirir. compressBulk: kose/indeks/lightmap lump'larini sikistir.
    bool SaveMapData(const LoadedMap& map, const Codec& codec, bool compressBulk, std::vector<uint8_t>& out, std::string& error);

}  // namespace ylv
