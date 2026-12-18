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


// .ylv okuyucu/yazici kendi kendine testi.
// Derleme (Linux/MSYS): g++ -std=c++17 -g -Wall -Wextra -Wpedantic -fsanitize=address,undefined
//                           -I../Y1-Shared ylv_selftest.cpp ../Y1-Shared/YLVFile.cpp -o ylv_selftest
// Visual Studio: yeni bir konsol projesi; YLVFile.cpp ve bu dosya eklenir.
#define _CRT_SECURE_NO_WARNINGS
#include "YLVFile.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

using namespace ylv;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(condition)                                                              \
    do {                                                                              \
        ++g_checks;                                                                   \
        if (!(condition)) {                                                           \
            std::printf("  BASARISIZ %s:%d  %s\n", __FILE__, __LINE__, #condition);   \
            ++g_failures;                                                             \
        }                                                                             \
    } while (0)

//--------------------------------------------------------------------------------------------------
// Test sikistirma kancasi: basit RLE (sayi, deger) cifleri. Gercek motor miniz kullanir.
//--------------------------------------------------------------------------------------------------
static bool RleCompress(const uint8_t* source, uint64_t sourceSize, std::vector<uint8_t>& output) {
    output.clear();
    uint64_t i = 0;
    while (i < sourceSize) {
        uint8_t run = 1;
        while (i + run < sourceSize && source[i + run] == source[i] && run < 255) ++run;
        output.push_back(run);
        output.push_back(source[i]);
        i += run;
    }
    return true;
}

static bool RleDecompress(const uint8_t* source, uint64_t sourceSize, uint8_t* destination, uint64_t destinationSize) {
    uint64_t written = 0;
    for (uint64_t i = 0; i + 1 < sourceSize; i += 2) {
        const uint8_t run = source[i];
        if (written + run > destinationSize) return false;   // tasmayi reddet
        std::memset(destination + written, source[i + 1], run);
        written += run;
    }
    return written == destinationSize;
}

static Codec TestCodec() {
    Codec codec;
    codec.compress = RleCompress;
    codec.decompress = RleDecompress;
    return codec;
}

//--------------------------------------------------------------------------------------------------
// Ornek harita: tek parca, tek kare yuzey, 1 kup brush.
//--------------------------------------------------------------------------------------------------
static LoadedMap BuildSampleMap() {
    LoadedMap map;

    std::strcpy(map.meta.mapName, "selftest");
    std::strcpy(map.meta.author, "test");
    std::strcpy(map.meta.compiler, "ylv_selftest");
    map.meta.coordSystem = kCoordSystemZUpRightHanded;
    map.meta.chunkSize = 1024.0f;
    map.meta.metersPerUnit = 0.0254f;
    for (int i = 0; i < 3; ++i) { map.meta.worldMins[i] = -16.0f; map.meta.worldMaxs[i] = 16.0f; }

    map.entities = "{\n\"classname\" \"worldspawn\"\n}\n";

    Material regolith{};
    std::strcpy(regolith.name, "moon/regolith");
    Material rock{};
    std::strcpy(rock.name, "moon/rock");
    map.materials = { regolith, rock };

    Model world{};
    for (int i = 0; i < 3; ++i) { world.mins[i] = -16.0f; world.maxs[i] = 16.0f; }
    world.firstChunk = 0; world.chunkCount = 1;
    world.firstBrush = 0; world.brushCount = 1;
    world.bvhRoot = 0;
    map.models = { world };

    Chunk chunk{};
    for (int i = 0; i < 3; ++i) { chunk.mins[i] = -16.0f; chunk.maxs[i] = 16.0f; }
    chunk.firstVertex = 0; chunk.vertexCount = 4;
    chunk.firstIndex = 0; chunk.indexCount = 6;
    chunk.firstBatch = 0; chunk.batchCount = 1;
    chunk.cluster = kNone;
    map.chunks = { chunk };

    Batch batch{};
    batch.material = 0;
    batch.lightmapPage = kNone;
    batch.firstIndex = 0;
    batch.indexCount = 6;
    map.batches = { batch };

    const float corners[4][2] = { { -16, -16 }, { 16, -16 }, { 16, 16 }, { -16, 16 } };
    for (const auto& corner : corners) {
        Vertex vertex{};
        vertex.position[0] = corner[0];
        vertex.position[1] = corner[1];
        vertex.normal[2] = 127;
        vertex.color[0] = vertex.color[1] = vertex.color[2] = vertex.color[3] = 255;
        map.vertices.push_back(vertex);
    }
    map.indices = { 0, 1, 2, 0, 2, 3 };

    const float normals[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for (const auto& normal : normals) {
        Plane plane{};
        plane.normal[0] = normal[0]; plane.normal[1] = normal[1]; plane.normal[2] = normal[2];
        plane.dist = 16.0f;
        map.planes.push_back(plane);

        BrushSide side{};
        side.plane = static_cast<uint32_t>(map.planes.size() - 1);
        side.material = 1;
        map.brushSides.push_back(side);
    }

    Brush brush{};
    brush.firstSide = 0; brush.sideCount = 6; brush.contents = kContentsSolid;
    for (int i = 0; i < 3; ++i) { brush.mins[i] = -16.0f; brush.maxs[i] = 16.0f; }
    map.brushes = { brush };

    BvhNode leaf{};
    for (int i = 0; i < 3; ++i) { leaf.mins[i] = -16.0f; leaf.maxs[i] = 16.0f; }
    leaf.leftFirst = 0; leaf.count = 1;
    map.bvh = { leaf };

    return map;
}

static std::vector<uint8_t> SaveSample(bool compress) {
    std::vector<uint8_t> bytes;
    std::string error;
    const bool saved = SaveMapData(BuildSampleMap(), TestCodec(), compress, bytes, error);
    if (!saved) std::printf("  ornek harita yazilamadi: %s\n", error.c_str());
    return bytes;
}

static bool TryLoad(const std::vector<uint8_t>& bytes, const LoadOptions& options, std::string& error) {
    File file;
    if (!file.LoadFromMemory(bytes, options, error)) return false;

    LoadedMap loaded;
    return LoadMapData(file, loaded, error);
}

// Dizin girdisini degistirir ve dizin CRC'sini yeniden hesaplar (yalnizca test icin).
static void PatchEntry(std::vector<uint8_t>& bytes, size_t entryIndex, const std::function<void(LumpEntry&)>& mutate) {
    Header header;
    std::memcpy(&header, bytes.data(), sizeof(header));

    const size_t entryOffset = static_cast<size_t>(header.directoryOffset) + entryIndex * sizeof(LumpEntry);
    LumpEntry entry;
    std::memcpy(&entry, bytes.data() + entryOffset, sizeof(entry));
    mutate(entry);
    std::memcpy(bytes.data() + entryOffset, &entry, sizeof(entry));

    header.directoryCrc32 = Crc32(bytes.data() + header.directoryOffset, static_cast<uint64_t>(header.lumpCount) * sizeof(LumpEntry));
    std::memcpy(bytes.data(), &header, sizeof(header));
}

//--------------------------------------------------------------------------------------------------
// Testler
//--------------------------------------------------------------------------------------------------
static void TestRoundTrip() {
    std::printf("[1] gidis-donus\n");
    const std::vector<uint8_t> bytes = SaveSample(false);
    CHECK(!bytes.empty());

    LoadOptions options;
    File file;
    std::string error;
    CHECK(file.LoadFromMemory(bytes, options, error));

    LoadedMap loaded;
    CHECK(LoadMapData(file, loaded, error));

    const LoadedMap original = BuildSampleMap();
    CHECK(loaded.entities == original.entities);
    CHECK(loaded.materials.size() == 2 && std::strcmp(loaded.materials[1].name, "moon/rock") == 0);
    CHECK(loaded.vertices.size() == 4 && loaded.indices == original.indices);
    CHECK(loaded.planes.size() == 6 && loaded.brushSides.size() == 6 && loaded.brushes.size() == 1 && loaded.bvh.size() == 1);
    CHECK(std::memcmp(loaded.vertices.data(), original.vertices.data(), original.vertices.size() * sizeof(Vertex)) == 0);
    CHECK(std::strcmp(loaded.meta.mapName, "selftest") == 0);

    // Her lump 16 bayta hizali olmali.
    Header header;
    std::memcpy(&header, bytes.data(), sizeof(header));
    for (uint32_t i = 0; i < header.lumpCount; ++i) {
        LumpEntry entry;
        std::memcpy(&entry, bytes.data() + header.directoryOffset + i * sizeof(LumpEntry), sizeof(entry));
        CHECK(entry.offset % kLumpAlignment == 0);
    }
    CHECK(header.directoryOffset % kLumpAlignment == 0);
}

static void TestCompression() {
    std::printf("[2] sikistirma kancasi\n");
    const std::vector<uint8_t> bytes = SaveSample(true);
    CHECK(!bytes.empty());

    std::string error;
    LoadOptions withCodec;
    withCodec.codec = TestCodec();
    CHECK(TryLoad(bytes, withCodec, error));

    LoadOptions withoutCodec;   // kanca yok: sikistirilmis lump reddedilmeli
    CHECK(!TryLoad(bytes, withoutCodec, error));
    CHECK(error.find("codec") != std::string::npos);

    // Bozuk sikistirilmis veri: acma basarisiz olmali (cokme yok).
    std::vector<uint8_t> damaged = bytes;
    Header header;
    std::memcpy(&header, damaged.data(), sizeof(header));
    for (uint32_t i = 0; i < header.lumpCount; ++i) {
        LumpEntry entry;
        std::memcpy(&entry, damaged.data() + header.directoryOffset + i * sizeof(LumpEntry), sizeof(entry));
        if (entry.compression == kCompressionDeflate && entry.storedSize >= 2) {
            damaged[static_cast<size_t>(entry.offset)] = 0xFF;   // ilk calisma uzunlugunu degistir
            break;
        }
    }
    CHECK(!TryLoad(damaged, withCodec, error));
}

static void TestHeaderRejections() {
    std::printf("[3] baslik reddi\n");
    const std::vector<uint8_t> good = SaveSample(false);
    std::string error;
    LoadOptions options;

    std::vector<uint8_t> badMagic = good;
    badMagic[0] ^= 0xFF;
    CHECK(!TryLoad(badMagic, options, error));

    std::vector<uint8_t> badMajor = good;
    Header header;
    std::memcpy(&header, badMajor.data(), sizeof(header));
    header.versionMajor = 2;
    std::memcpy(badMajor.data(), &header, sizeof(header));
    CHECK(!TryLoad(badMajor, options, error));
    CHECK(error.find("ana surum") != std::string::npos);

    // Daha yeni KUCUK surum kabul edilmeli (geriye uyumlu eklemeler).
    std::vector<uint8_t> newerMinor = good;
    std::memcpy(&header, newerMinor.data(), sizeof(header));
    header.versionMinor = 9;
    std::memcpy(newerMinor.data(), &header, sizeof(header));
    CHECK(TryLoad(newerMinor, options, error));

    CHECK(!TryLoad({}, options, error));
}

static void TestTruncation() {
    std::printf("[4] her kesme noktasinda reddetme\n");
    const std::vector<uint8_t> good = SaveSample(false);
    LoadOptions options;
    std::string error;

    int accepted = 0;
    for (size_t length = 0; length < good.size(); ++length) {
        std::vector<uint8_t> cut(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length));
        if (TryLoad(cut, options, error)) ++accepted;
    }
    CHECK(accepted == 0);   // fileSize denetimi, kesik hicbir dosyayi kabul etmemeli
}

static void TestDirectoryAttacks() {
    std::printf("[5] dizin saldirilari\n");
    const std::vector<uint8_t> good = SaveSample(false);
    LoadOptions options;
    std::string error;

    // Yazilis sirasi: META(0) ENTS(1) MATS(2) MODL(3) CHNK(4) BATC(5) VERT(6) INDX(7) ...
    std::vector<uint8_t> duplicate = good;
    PatchEntry(duplicate, 1, [](LumpEntry& e) { e.id = LumpId::Meta; });
    CHECK(!TryLoad(duplicate, options, error));
    CHECK(error.find("yinelenen") != std::string::npos);

    std::vector<uint8_t> overlap = good;
    Header header;
    std::memcpy(&header, good.data(), sizeof(header));
    LumpEntry vertEntry;
    std::memcpy(&vertEntry, good.data() + header.directoryOffset + 6 * sizeof(LumpEntry), sizeof(vertEntry));
    PatchEntry(overlap, 7, [&](LumpEntry& e) { e.offset = vertEntry.offset; });
    CHECK(!TryLoad(overlap, options, error));
    CHECK(error.find("cakisiyor") != std::string::npos);

    std::vector<uint8_t> beyondEnd = good;
    PatchEntry(beyondEnd, 6, [&](LumpEntry& e) { e.offset = good.size() - 1; e.storedSize = 100; e.rawSize = 100; });
    CHECK(!TryLoad(beyondEnd, options, error));

    std::vector<uint8_t> hugeRaw = good;
    PatchEntry(hugeRaw, 6, [](LumpEntry& e) { e.compression = kCompressionDeflate; e.rawSize = 1ull << 40; });
    CHECK(!TryLoad(hugeRaw, options, error));

    std::vector<uint8_t> overflowOffset = good;
    PatchEntry(overflowOffset, 6, [](LumpEntry& e) { e.offset = ~0ull - 8; e.storedSize = 64; e.rawSize = 64; });
    CHECK(!TryLoad(overflowOffset, options, error));   // toplama tasmasi yakalanmali

    std::vector<uint8_t> unknownCompression = good;
    PatchEntry(unknownCompression, 6, [](LumpEntry& e) { e.compression = 77; });
    CHECK(!TryLoad(unknownCompression, options, error));

    // Dizin CRC'sini bozmadan degistirmek mumkun degil: CRC denetimi yakalamali.
    std::vector<uint8_t> crcBroken = good;
    crcBroken[static_cast<size_t>(header.directoryOffset) + 4] ^= 0x01;
    CHECK(!TryLoad(crcBroken, options, error));

    // Lump verisi bozulursa lump CRC'si yakalamali; verifyCrc kapaliysa yuklenebilir olmali.
    std::vector<uint8_t> dataBroken = good;
    dataBroken[static_cast<size_t>(vertEntry.offset) + 3] ^= 0x40;
    CHECK(!TryLoad(dataBroken, options, error));
    LoadOptions noCrc;
    noCrc.verifyCrc = false;
    CHECK(TryLoad(dataBroken, noCrc, error));
}

static void TestValidation() {
    std::printf("[6] capraz basvuru denetimi\n");
    std::string error;

    auto expectInvalid = [&](const char* label, const std::function<void(LoadedMap&)>& breakIt) {
        LoadedMap map = BuildSampleMap();
        CHECK(ValidateMapData(map, error));
        breakIt(map);
        const bool valid = ValidateMapData(map, error);
        if (valid) std::printf("  gecersiz sayilmasi gerekirdi: %s\n", label);
        CHECK(!valid);

        std::vector<uint8_t> bytes;
        CHECK(!SaveMapData(map, Codec(), false, bytes, error));   // gecersiz harita asla yazilmamali
        };

    expectInvalid("indeks kose araligi disinda", [](LoadedMap& m) { m.indices[4] = 99; });
    expectInvalid("indeks parca disinda", [](LoadedMap& m) { m.chunks[0].vertexCount = 3; });
    expectInvalid("grup parca disinda", [](LoadedMap& m) { m.batches[0].indexCount = 9; });
    expectInvalid("grup indeksi 3'un kati degil", [](LoadedMap& m) { m.batches[0].indexCount = 4; });
    expectInvalid("malzeme gecersiz", [](LoadedMap& m) { m.batches[0].material = 5; });
    expectInvalid("lightmap sayfasi gecersiz", [](LoadedMap& m) { m.batches[0].lightmapPage = 0; });
    expectInvalid("brush yuzu duzlemi gecersiz", [](LoadedMap& m) { m.brushSides[2].plane = 77; });
    expectInvalid("brush yuz araligi gecersiz", [](LoadedMap& m) { m.brushes[0].sideCount = 99; });
    expectInvalid("duzlem NaN", [](LoadedMap& m) { m.planes[0].dist = std::nanf(""); });
    expectInvalid("duzlem normali birim degil", [](LoadedMap& m) { m.planes[1].normal[0] = 3.0f; });
    expectInvalid("bvh yapragi brush disinda", [](LoadedMap& m) { m.bvh[0].count = 5; });
    expectInvalid("bvh koku gecersiz", [](LoadedMap& m) { m.models[0].bvhRoot = 4; });
    expectInvalid("model parca araligi disinda", [](LoadedMap& m) { m.models[0].chunkCount = 2; });
    expectInvalid("model yok", [](LoadedMap& m) { m.models.clear(); });
    expectInvalid("kose NaN", [](LoadedMap& m) { m.vertices[2].position[1] = std::nanf(""); });
    expectInvalid("koordinat sistemi", [](LoadedMap& m) { m.meta.coordSystem = 9; });

    // BVH dongusu: ic dugumun cocugu kendinden kucuk/esit olamaz.
    expectInvalid("bvh dongusu", [](LoadedMap& m) {
        BvhNode inner{};
        inner.leftFirst = 0;    // kendisini gosteriyor
        inner.count = 0;
        m.bvh.push_back(inner);
        m.models[0].bvhRoot = 1;
        });

    // Gecerli lightmap.
    LoadedMap lit = BuildSampleMap();
    lit.lightmaps.pageCount = 1;
    lit.lightmaps.pageSize = 4;
    lit.lightmaps.pixelFormat = kLightmapRgb8;
    lit.lightmaps.pixels.assign(4 * 4 * 3, 128);
    lit.batches[0].lightmapPage = 0;
    CHECK(ValidateMapData(lit, error));

    std::vector<uint8_t> bytes;
    CHECK(SaveMapData(lit, TestCodec(), true, bytes, error));
    LoadOptions options;
    options.codec = TestCodec();
    File file;
    LoadedMap loaded;
    CHECK(file.LoadFromMemory(bytes, options, error));
    CHECK(LoadMapData(file, loaded, error));
    CHECK(loaded.lightmaps.pixels == lit.lightmaps.pixels && loaded.batches[0].lightmapPage == 0);

    lit.lightmaps.pixels.pop_back();   // boyut uyusmazligi
    CHECK(!ValidateMapData(lit, error));
}

static void TestFuzz() {
    std::printf("[7] rastgele bozma (cokme olmamali; ASAN/UBSAN ile calistirin)\n");
    const std::vector<uint8_t> good = SaveSample(true);

    uint64_t state = 0x9E3779B97F4A7C15ull;
    auto next = [&state]() {
        state ^= state << 13; state ^= state >> 7; state ^= state << 17;
        return state;
        };

    int loadedAnyway = 0;
    const int iterations = 4000;
    for (int i = 0; i < iterations; ++i) {
        std::vector<uint8_t> bytes = good;
        const int flips = 1 + static_cast<int>(next() % 4);
        for (int f = 0; f < flips; ++f) bytes[next() % bytes.size()] ^= static_cast<uint8_t>(1u << (next() % 8));

        LoadOptions options;
        options.codec = TestCodec();
        options.verifyCrc = (i % 2 == 0);   // CRC kapaliyken ayristirma daha derine iner
        options.maxLumpBytes = 1ull << 24;

        std::string error;
        if (TryLoad(bytes, options, error)) ++loadedAnyway;
    }
    std::printf("  %d bozuk dosyadan %d tanesi yine de yuklendi (hepsi dogrulamadan gecti)\n", iterations, loadedAnyway);
    CHECK(true);   // buraya cokmeden ulasmak testin kendisidir
}

int main() {
    TestRoundTrip();
    TestCompression();
    TestHeaderRejections();
    TestTruncation();
    TestDirectoryAttacks();
    TestValidation();
    TestFuzz();

    std::printf("\n%d denetim, %d basarisiz\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
