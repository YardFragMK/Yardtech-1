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

#include "YLVFile.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ylv {
    namespace {

        constexpr uint16_t kSupportedLumpVersion = 1;       // surum-1 dosyadaki tum lump'lar bu surumdedir
        constexpr float kPlaneNormalTolerance = 0.01f;      // duzlem normalinin birim uzunluktan en cok sapmasi
        constexpr uint32_t kMaxLightmapPageSize = 8192;     // piksel; bozuk basliklari yakalamak icin

        bool Fail(std::string& error, const std::string& message) {
            error = message;
            return false;
        }

        // offset + size, total icinde mi? (toplama tasmasi olmadan)
        bool FitsRange(uint64_t offset, uint64_t size, uint64_t total) {
            return offset <= total && size <= total - offset;
        }

        bool RangeOk(uint32_t first, uint32_t count, size_t total) {
            return static_cast<uint64_t>(first) + count <= total;
        }

        uint64_t AlignUp(uint64_t value, uint64_t alignment) {
            return (value + alignment - 1) / alignment * alignment;
        }

        // Dizi alanlari paketli yapilarda oldugu icin adres almadan, indeksle okunur.
        bool Finite3(const float(&values)[3]) {
            return std::isfinite(values[0]) && std::isfinite(values[1]) && std::isfinite(values[2]);
        }

        uint32_t BytesPerPixel(uint32_t pixelFormat) {
            if (pixelFormat == kLightmapRgb8) return 3;
            if (pixelFormat == kLightmapRgbe8) return 4;
            return 0;
        }

        void TerminateStrings(Meta& meta) {
            meta.mapName[sizeof(meta.mapName) - 1] = '\0';
            meta.author[sizeof(meta.author) - 1] = '\0';
            meta.compiler[sizeof(meta.compiler) - 1] = '\0';
        }

    }  // namespace

    uint32_t Crc32(const void* data, uint64_t size) {
        static const std::vector<uint32_t> table = [] {
            std::vector<uint32_t> t(256);
            for (uint32_t i = 0; i < 256; ++i) {
                uint32_t c = i;
                for (int bit = 0; bit < 8; ++bit) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
                t[i] = c;
            }
            return t;
            }();

        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        uint32_t crc = 0xFFFFFFFFu;
        for (uint64_t i = 0; i < size; ++i) crc = table[(crc ^ bytes[i]) & 0xFFu] ^ (crc >> 8);
        return crc ^ 0xFFFFFFFFu;
    }

    std::string IdToString(uint32_t id) {
        std::string text(4, '?');
        for (int i = 0; i < 4; ++i) {
            const char c = static_cast<char>((id >> (8 * i)) & 0xFFu);
            if (c >= 32 && c < 127) text[static_cast<size_t>(i)] = c;
        }
        return text;
    }

    //=============================================================================
    // File
    //=============================================================================
    File::Slot* File::FindSlot(uint32_t id) {
        for (Slot& slot : m_slots) {
            if (slot.entry.id == id) return &slot;
        }
        return nullptr;
    }

    const File::Slot* File::FindSlot(uint32_t id) const {
        for (const Slot& slot : m_slots) {
            if (slot.entry.id == id) return &slot;
        }
        return nullptr;
    }

    bool File::LoadFromMemory(std::vector<uint8_t> bytes, const LoadOptions& options, std::string& error) {
        m_bytes = std::move(bytes);
        m_slots.clear();
        m_options = options;
        m_header = Header{};

        const uint64_t total = m_bytes.size();
        if (total < sizeof(Header)) return Fail(error, "dosya cok kisa (baslik okunamadi)");

        std::memcpy(&m_header, m_bytes.data(), sizeof(Header));
        const Header header = m_header;   // paketli alanlari yerel kopyadan okumak adres alma sorununu onler

        if (header.magic != kFileMagic) return Fail(error, "bu bir .ylv dosyasi degil (sihirli sayi uyusmuyor)");
        if (header.versionMajor != kVersionMajor) {
            return Fail(error, "desteklenmeyen ana surum: " + std::to_string(header.versionMajor)
                + " (beklenen " + std::to_string(kVersionMajor) + ")");
        }
        if (header.headerSize < sizeof(Header) || header.headerSize > total) return Fail(error, "gecersiz baslik boyutu");
        if (header.fileSize != total) return Fail(error, "dosya boyutu baslikla uyusmuyor (dosya kesik ya da bozuk)");
        if (header.lumpCount > kMaxLumpCount) return Fail(error, "lump sayisi cok fazla");

        const uint64_t directoryBytes = static_cast<uint64_t>(header.lumpCount) * sizeof(LumpEntry);
        if (header.directoryOffset < header.headerSize || !FitsRange(header.directoryOffset, directoryBytes, total)) {
            return Fail(error, "lump dizini dosya disinda");
        }

        const uint8_t* directory = m_bytes.data() + header.directoryOffset;
        if (options.verifyCrc && Crc32(directory, directoryBytes) != header.directoryCrc32) {
            return Fail(error, "lump dizininin CRC'si yanlis (dosya bozuk)");
        }

        std::vector<std::pair<uint64_t, uint64_t>> ranges;   // [baslangic, bitis) dolu aralıklar, cakisma denetimi icin
        ranges.emplace_back(0, header.headerSize);
        if (directoryBytes > 0) ranges.emplace_back(header.directoryOffset, header.directoryOffset + directoryBytes);

        m_slots.reserve(header.lumpCount);
        for (uint32_t i = 0; i < header.lumpCount; ++i) {
            Slot slot;
            std::memcpy(&slot.entry, directory + static_cast<uint64_t>(i) * sizeof(LumpEntry), sizeof(LumpEntry));
            const LumpEntry entry = slot.entry;
            const std::string name = IdToString(entry.id);

            if (entry.compression != kCompressionNone && entry.compression != kCompressionDeflate) {
                return Fail(error, "bilinmeyen sikistirma turu: " + name);
            }
            if (entry.rawSize > options.maxLumpBytes) return Fail(error, "lump cok buyuk: " + name);
            if (entry.compression == kCompressionNone && entry.rawSize != entry.storedSize) {
                return Fail(error, "sikistirilmamis lump'in boyutlari uyusmuyor: " + name);
            }
            if (!FitsRange(entry.offset, entry.storedSize, total)) return Fail(error, "lump dosya disinda: " + name);
            if (entry.storedSize > 0 && entry.offset < header.headerSize) return Fail(error, "lump basligin icinde: " + name);

            for (const Slot& other : m_slots) {
                if (other.entry.id == entry.id) return Fail(error, "yinelenen lump: " + name);
            }

            if (entry.storedSize > 0) ranges.emplace_back(entry.offset, entry.offset + entry.storedSize);
            m_slots.push_back(std::move(slot));
        }

        std::sort(ranges.begin(), ranges.end());
        for (size_t i = 1; i < ranges.size(); ++i) {
            if (ranges[i].first < ranges[i - 1].second) return Fail(error, "lump'lar ya da dizin cakisiyor");
        }
        return true;
    }

    bool File::GetLump(uint32_t id, LumpView& out, std::string& error) {
        out = LumpView{};

        Slot* slot = FindSlot(id);
        if (slot == nullptr) return Fail(error, "lump yok: " + IdToString(id));

        const LumpEntry entry = slot->entry;
        out.version = entry.version;

        if (entry.compression == kCompressionNone) {
            const uint8_t* data = m_bytes.data() + entry.offset;
            if (m_options.verifyCrc && !slot->crcChecked) {
                if (Crc32(data, entry.storedSize) != entry.crc32) return Fail(error, "lump CRC'si yanlis: " + IdToString(id));
                slot->crcChecked = true;
            }
            out.data = data;
            out.size = entry.storedSize;
            return true;
        }

        if (!slot->decodedReady) {
            if (m_options.codec.decompress == nullptr) {
                return Fail(error, "lump sikistirilmis ama acma kancasi (codec) verilmemis: " + IdToString(id));
            }

            slot->decoded.assign(static_cast<size_t>(entry.rawSize), 0);   // rawSize, maxLumpBytes ile sinirlidir
            if (!m_options.codec.decompress(m_bytes.data() + entry.offset, entry.storedSize,
                slot->decoded.data(), entry.rawSize)) {
                slot->decoded.clear();
                return Fail(error, "lump acilamadi: " + IdToString(id));
            }
            if (m_options.verifyCrc && Crc32(slot->decoded.data(), slot->decoded.size()) != entry.crc32) {
                slot->decoded.clear();
                return Fail(error, "acilmis lump'in CRC'si yanlis: " + IdToString(id));
            }
            slot->decodedReady = true;
        }

        out.data = slot->decoded.data();
        out.size = slot->decoded.size();
        return true;
    }

    bool File::GetLumpChecked(uint32_t id, uint16_t expectedVersion, uint64_t elementSize, bool required,
        LumpView& view, bool& present, std::string& error) {

        present = HasLump(id);
        if (!present) {
            if (required) return Fail(error, "gerekli lump yok: " + IdToString(id));
            return true;
        }

        if (!GetLump(id, view, error)) return false;
        if (view.version != expectedVersion) {
            return Fail(error, "desteklenmeyen lump surumu: " + IdToString(id) + " v" + std::to_string(view.version));
        }
        if (elementSize > 0 && view.size % elementSize != 0) {
            return Fail(error, "lump boyutu kayit boyutunun kati degil: " + IdToString(id));
        }
        return true;
    }

    //=============================================================================
    // Writer
    //=============================================================================
    bool Writer::AddLump(uint32_t id, uint16_t version, const void* data, uint64_t size, bool compress, std::string& error) {
        for (const Pending& other : m_pending) {
            if (other.id == id) return Fail(error, "yinelenen lump: " + IdToString(id));
        }
        if (m_pending.size() >= kMaxLumpCount) return Fail(error, "cok fazla lump");

        Pending pending;
        pending.id = id;
        pending.version = version;
        pending.rawSize = size;
        pending.crc = Crc32(data, size);

        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        if (compress && size > 0) {
            if (m_codec.compress == nullptr) return Fail(error, "sikistirma istendi ama codec yok: " + IdToString(id));
            if (!m_codec.compress(bytes, size, pending.stored)) return Fail(error, "sikistirma basarisiz: " + IdToString(id));
            pending.compression = kCompressionDeflate;
        }
        else if (size > 0) {
            pending.stored.assign(bytes, bytes + size);
        }

        m_pending.push_back(std::move(pending));
        return true;
    }

    bool Writer::Build(std::vector<uint8_t>& out, std::string& error) const {
        (void)error;
        std::vector<LumpEntry> entries;
        entries.reserve(m_pending.size());

        out.assign(sizeof(Header), 0);   // baslik en sonda doldurulur

        for (const Pending& pending : m_pending) {
            const uint64_t offset = AlignUp(out.size(), kLumpAlignment);
            out.resize(static_cast<size_t>(offset), 0);
            out.insert(out.end(), pending.stored.begin(), pending.stored.end());

            LumpEntry entry{};
            entry.id = pending.id;
            entry.version = pending.version;
            entry.compression = pending.compression;
            entry.offset = offset;
            entry.storedSize = pending.stored.size();
            entry.rawSize = pending.rawSize;
            entry.crc32 = pending.crc;
            entries.push_back(entry);
        }

        const uint64_t directoryOffset = AlignUp(out.size(), kLumpAlignment);
        const uint64_t directoryBytes = static_cast<uint64_t>(entries.size()) * sizeof(LumpEntry);
        out.resize(static_cast<size_t>(directoryOffset + directoryBytes), 0);
        if (directoryBytes > 0) std::memcpy(out.data() + directoryOffset, entries.data(), static_cast<size_t>(directoryBytes));

        Header header{};
        header.magic = kFileMagic;
        header.versionMajor = kVersionMajor;
        header.versionMinor = kVersionMinor;
        header.headerSize = sizeof(Header);
        header.fileSize = out.size();
        header.directoryOffset = directoryOffset;
        header.lumpCount = static_cast<uint32_t>(entries.size());
        header.directoryCrc32 = Crc32(out.data() + directoryOffset, directoryBytes);
        std::memcpy(out.data(), &header, sizeof(Header));
        return true;
    }

    //=============================================================================
    // LoadedMap
    //=============================================================================
    bool ValidateMapData(const LoadedMap& map, std::string& error) {
        // --- Genel ---
        if (map.models.empty()) return Fail(error, "model 0 (dunya) yok");
        if (map.meta.coordSystem != kCoordSystemZUpRightHanded) return Fail(error, "desteklenmeyen koordinat sistemi");

        const size_t materialCount = map.materials.size();

        // --- Duzlemler ---
        for (size_t i = 0; i < map.planes.size(); ++i) {
            const Plane& plane = map.planes[i];
            const float length = std::sqrt(plane.normal[0] * plane.normal[0] + plane.normal[1] * plane.normal[1]
                + plane.normal[2] * plane.normal[2]);
            if (!Finite3(plane.normal) || !std::isfinite(plane.dist) || std::fabs(length - 1.0f) > kPlaneNormalTolerance) {
                return Fail(error, "gecersiz duzlem #" + std::to_string(i));
            }
        }

        // --- Brush'lar ---
        for (size_t i = 0; i < map.brushes.size(); ++i) {
            const Brush& brush = map.brushes[i];
            if (!RangeOk(brush.firstSide, brush.sideCount, map.brushSides.size())) {
                return Fail(error, "brush #" + std::to_string(i) + " yuz araligi disinda");
            }
            if (!Finite3(brush.mins) || !Finite3(brush.maxs)) return Fail(error, "brush #" + std::to_string(i) + " sinirlari gecersiz");
        }
        for (size_t i = 0; i < map.brushSides.size(); ++i) {
            const BrushSide& side = map.brushSides[i];
            if (side.plane >= map.planes.size()) return Fail(error, "brush yuzu #" + std::to_string(i) + " duzlemi gecersiz");
            if (side.material != kNone && side.material >= materialCount) {
                return Fail(error, "brush yuzu #" + std::to_string(i) + " malzemesi gecersiz");
            }
        }

        // --- BVH: cocuk indeksi her zaman ebeveynden buyuk olmali (dongu imkansiz) ---
        for (size_t i = 0; i < map.bvh.size(); ++i) {
            const BvhNode& node = map.bvh[i];
            if (!Finite3(node.mins) || !Finite3(node.maxs)) return Fail(error, "BVH dugumu #" + std::to_string(i) + " sinirlari gecersiz");

            if (node.count > 0) {
                if (!RangeOk(node.leftFirst, node.count, map.brushes.size())) {
                    return Fail(error, "BVH yapragi #" + std::to_string(i) + " brush araligi disinda");
                }
            }
            else if (node.leftFirst <= i || static_cast<uint64_t>(node.leftFirst) + 1 >= map.bvh.size()) {
                return Fail(error, "BVH ic dugumu #" + std::to_string(i) + " cocuklari gecersiz");
            }
        }

        // --- Modeller ---
        for (size_t i = 0; i < map.models.size(); ++i) {
            const Model& model = map.models[i];
            if (!RangeOk(model.firstChunk, model.chunkCount, map.chunks.size())) {
                return Fail(error, "model #" + std::to_string(i) + " parca araligi disinda");
            }
            if (!RangeOk(model.firstBrush, model.brushCount, map.brushes.size())) {
                return Fail(error, "model #" + std::to_string(i) + " brush araligi disinda");
            }
            if (model.brushCount > 0 && model.bvhRoot >= map.bvh.size()) {
                return Fail(error, "model #" + std::to_string(i) + " BVH koku gecersiz");
            }
        }

        // --- Cizim parcalari ---
        for (size_t i = 0; i < map.chunks.size(); ++i) {
            const Chunk& chunk = map.chunks[i];
            const std::string name = "parca #" + std::to_string(i);

            if (!RangeOk(chunk.firstVertex, chunk.vertexCount, map.vertices.size())) return Fail(error, name + " kose araligi disinda");
            if (!RangeOk(chunk.firstIndex, chunk.indexCount, map.indices.size())) return Fail(error, name + " indeks araligi disinda");
            if (!RangeOk(chunk.firstBatch, chunk.batchCount, map.batches.size())) return Fail(error, name + " grup araligi disinda");
            if (chunk.indexCount % 3 != 0) return Fail(error, name + " indeks sayisi 3'un kati degil");
            if (!Finite3(chunk.origin) || !Finite3(chunk.mins) || !Finite3(chunk.maxs)) return Fail(error, name + " sinirlari gecersiz");

            // Parcanin indeksleri yalnizca kendi kose araliginda kalmali (parca bazli yukleme/atma icin sart).
            const uint64_t vertexBegin = chunk.firstVertex;
            const uint64_t vertexEnd = vertexBegin + chunk.vertexCount;
            for (uint64_t k = 0; k < chunk.indexCount; ++k) {
                const uint32_t index = map.indices[static_cast<size_t>(chunk.firstIndex + k)];
                if (index < vertexBegin || index >= vertexEnd) return Fail(error, name + " indeksi kendi kose araligi disinda");
            }

            for (uint32_t b = 0; b < chunk.batchCount; ++b) {
                const Batch& batch = map.batches[chunk.firstBatch + b];
                const uint64_t chunkIndexBegin = chunk.firstIndex;
                const uint64_t chunkIndexEnd = chunkIndexBegin + chunk.indexCount;

                if (batch.indexCount % 3 != 0) return Fail(error, name + " grubunun indeks sayisi 3'un kati degil");
                if (batch.firstIndex < chunkIndexBegin || static_cast<uint64_t>(batch.firstIndex) + batch.indexCount > chunkIndexEnd) {
                    return Fail(error, name + " grubu parca indeks araligi disinda");
                }
                if (batch.material >= materialCount) return Fail(error, name + " grubunun malzemesi gecersiz");
                if (batch.lightmapPage != kNone && batch.lightmapPage >= map.lightmaps.pageCount) {
                    return Fail(error, name + " grubunun lightmap sayfasi gecersiz");
                }
            }
        }

        // --- Kose noktalari ---
        for (size_t i = 0; i < map.vertices.size(); ++i) {
            if (!Finite3(map.vertices[i].position)) return Fail(error, "kose #" + std::to_string(i) + " konumu gecersiz");
        }

        // --- Lightmap ---
        const LightmapData& lightmaps = map.lightmaps;
        if (lightmaps.pageCount > 0) {
            const uint32_t bytesPerPixel = BytesPerPixel(lightmaps.pixelFormat);
            if (bytesPerPixel == 0) return Fail(error, "bilinmeyen lightmap bicimi");
            if (lightmaps.pageSize == 0 || lightmaps.pageSize > kMaxLightmapPageSize) return Fail(error, "lightmap sayfa boyutu gecersiz");

            const uint64_t expected = static_cast<uint64_t>(lightmaps.pageCount) * lightmaps.pageSize * lightmaps.pageSize * bytesPerPixel;
            if (lightmaps.pixels.size() != expected) return Fail(error, "lightmap veri boyutu beklenenle uyusmuyor");
        }
        return true;
    }

    bool LoadMapData(File& file, LoadedMap& out, std::string& error) {
        out = LoadedMap{};

        std::vector<Meta> metas;
        if (!file.ReadArray(LumpId::Meta, kSupportedLumpVersion, true, metas, error)) return false;
        if (metas.size() != 1) return Fail(error, "META lump'i tam olarak 1 kayit icermeli");
        out.meta = metas[0];
        TerminateStrings(out.meta);

        LumpView entities;
        if (!file.GetLump(LumpId::Entities, entities, error)) return false;
        if (entities.version != kSupportedLumpVersion) return Fail(error, "desteklenmeyen lump surumu: ENTS");
        out.entities.assign(reinterpret_cast<const char*>(entities.data), static_cast<size_t>(entities.size));

        if (!file.ReadArray(LumpId::Materials, kSupportedLumpVersion, true, out.materials, error)) return false;
        if (!file.ReadArray(LumpId::Models, kSupportedLumpVersion, true, out.models, error)) return false;
        if (!file.ReadArray(LumpId::Chunks, kSupportedLumpVersion, true, out.chunks, error)) return false;
        if (!file.ReadArray(LumpId::Batches, kSupportedLumpVersion, true, out.batches, error)) return false;
        if (!file.ReadArray(LumpId::Vertices, kSupportedLumpVersion, true, out.vertices, error)) return false;
        if (!file.ReadArray(LumpId::Indices, kSupportedLumpVersion, true, out.indices, error)) return false;
        if (!file.ReadArray(LumpId::Planes, kSupportedLumpVersion, true, out.planes, error)) return false;
        if (!file.ReadArray(LumpId::Brushes, kSupportedLumpVersion, true, out.brushes, error)) return false;
        if (!file.ReadArray(LumpId::BrushSides, kSupportedLumpVersion, true, out.brushSides, error)) return false;
        if (!file.ReadArray(LumpId::Bvh, kSupportedLumpVersion, true, out.bvh, error)) return false;

        // Lightmap istege baglidir: LightmapHeader + piksel verisi.
        std::vector<uint8_t> lightmapBytes;
        if (!file.ReadArray(LumpId::Lightmaps, kSupportedLumpVersion, false, lightmapBytes, error)) return false;
        if (!lightmapBytes.empty()) {
            if (lightmapBytes.size() < sizeof(LightmapHeader)) return Fail(error, "LMAP lump'i basliktan kisa");

            LightmapHeader header;
            std::memcpy(&header, lightmapBytes.data(), sizeof(header));
            out.lightmaps.pageCount = header.pageCount;
            out.lightmaps.pageSize = header.pageSize;
            out.lightmaps.pixelFormat = header.pixelFormat;
            out.lightmaps.pixels.assign(lightmapBytes.begin() + sizeof(LightmapHeader), lightmapBytes.end());
        }

        return ValidateMapData(out, error);
    }

    bool SaveMapData(const LoadedMap& map, const Codec& codec, bool compressBulk, std::vector<uint8_t>& out, std::string& error) {
        if (!ValidateMapData(map, error)) return false;   // gecersiz haritayi diske yazma

        Writer writer(codec);
        const bool bulk = compressBulk && codec.compress != nullptr;

        Meta meta = map.meta;
        TerminateStrings(meta);

        if (!writer.AddLump(LumpId::Meta, kSupportedLumpVersion, &meta, sizeof(Meta), false, error)) return false;
        if (!writer.AddLump(LumpId::Entities, kSupportedLumpVersion, map.entities.data(), map.entities.size(), false, error)) return false;
        if (!writer.AddArray(LumpId::Materials, kSupportedLumpVersion, map.materials, false, error)) return false;
        if (!writer.AddArray(LumpId::Models, kSupportedLumpVersion, map.models, false, error)) return false;
        if (!writer.AddArray(LumpId::Chunks, kSupportedLumpVersion, map.chunks, false, error)) return false;
        if (!writer.AddArray(LumpId::Batches, kSupportedLumpVersion, map.batches, false, error)) return false;
        if (!writer.AddArray(LumpId::Vertices, kSupportedLumpVersion, map.vertices, bulk, error)) return false;
        if (!writer.AddArray(LumpId::Indices, kSupportedLumpVersion, map.indices, bulk, error)) return false;
        if (!writer.AddArray(LumpId::Planes, kSupportedLumpVersion, map.planes, false, error)) return false;
        if (!writer.AddArray(LumpId::Brushes, kSupportedLumpVersion, map.brushes, false, error)) return false;
        if (!writer.AddArray(LumpId::BrushSides, kSupportedLumpVersion, map.brushSides, false, error)) return false;
        if (!writer.AddArray(LumpId::Bvh, kSupportedLumpVersion, map.bvh, false, error)) return false;

        if (map.lightmaps.pageCount > 0) {
            LightmapHeader header{};
            header.pageCount = map.lightmaps.pageCount;
            header.pageSize = map.lightmaps.pageSize;
            header.pixelFormat = map.lightmaps.pixelFormat;

            std::vector<uint8_t> payload(sizeof(header) + map.lightmaps.pixels.size());
            std::memcpy(payload.data(), &header, sizeof(header));
            if (!map.lightmaps.pixels.empty()) {
                std::memcpy(payload.data() + sizeof(header), map.lightmaps.pixels.data(), map.lightmaps.pixels.size());
            }
            if (!writer.AddLump(LumpId::Lightmaps, kSupportedLumpVersion, payload.data(), payload.size(), bulk, error)) return false;
        }

        return writer.Build(out, error);
    }

}  // namespace ylv
