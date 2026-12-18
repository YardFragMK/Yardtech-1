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
#include <type_traits>

// Yardtech Level (.ylv) dosya bicimi, surum 1.0.
//
// Kurallar:
//  - Tum sayilar little-endian; yapilar 1 bayt hizali (#pragma pack) ve sabit boyutludur.
//    Her yapinin boyutu static_assert ile kilitlidir: degisirse derleme durur.
//  - Dosya, bir baslik + "lump" adli bagimsiz veri bolumleri + sonda bir lump dizininden olusur.
//    Bilinmeyen lump'lar yok sayilir; bu sayede yeni ozellikler eski okuyuculari kirmadan eklenir.
//  - Koordinat uzayi: yazarlik uzayi (Z yukari, sag-el, GoldSrc birimi). Motor yukleme sirasinda
//    tek bir noktada (x, z, -y) donusumunu uygular; entity metni ve acilar bu yuzden eskisi gibi kalir.
//  - Disaridan gelen dosya guvenilmez sayilir: okuyucu (YLVFile.h) her aralik ve indeksi denetler.
namespace ylv {

    // Dort karakterli lump kimligi; dosyada little-endian saklanir.
    constexpr uint32_t MakeId(char a, char b, char c, char d) {
        return static_cast<uint32_t>(static_cast<uint8_t>(a))
            | (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 8)
            | (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 16)
            | (static_cast<uint32_t>(static_cast<uint8_t>(d)) << 24);
    }

    constexpr uint32_t kFileMagic = MakeId('Y', 'L', 'V', 'L');
    constexpr uint16_t kVersionMajor = 1;    // uyumsuz degisiklikte artar; okuyucu farkli ana surumu reddeder
    constexpr uint16_t kVersionMinor = 0;    // geriye uyumlu eklemelerde artar
    constexpr uint32_t kMaxLumpCount = 256;  // dizin boyutu icin makul ust sinir (bozuk dosyalara karsi)
    constexpr uint64_t kLumpAlignment = 16;  // her lump 16 bayt sinirina hizalanir
    constexpr uint32_t kNone = 0xFFFFFFFFu;  // "yok" indeksi (lightmap sayfasi, malzeme, kume...)

    // Lump kimlikleri. "Zorunlu" olanlar her dosyada bulunur (bos olabilir); digerleri istege baglidir.
    namespace LumpId {
        constexpr uint32_t Meta = MakeId('M', 'E', 'T', 'A');        // zorunlu: harita bilgisi
        constexpr uint32_t Entities = MakeId('E', 'N', 'T', 'S');    // zorunlu: entity metni (UTF-8, Quake bicimi)
        constexpr uint32_t Materials = MakeId('M', 'A', 'T', 'S');   // zorunlu: malzeme adlari
        constexpr uint32_t Models = MakeId('M', 'O', 'D', 'L');      // zorunlu: model 0 = dunya, sonrakiler "*N" brush modelleri
        constexpr uint32_t Chunks = MakeId('C', 'H', 'N', 'K');      // zorunlu: cizim parcalari
        constexpr uint32_t Batches = MakeId('B', 'A', 'T', 'C');     // zorunlu: (malzeme, lightmap) cizim gruplari
        constexpr uint32_t Vertices = MakeId('V', 'E', 'R', 'T');    // zorunlu: kose noktalari
        constexpr uint32_t Indices = MakeId('I', 'N', 'D', 'X');     // zorunlu: ucgen indeksleri (uint32)
        constexpr uint32_t Planes = MakeId('C', 'P', 'L', 'N');      // zorunlu: carpisma duzlemleri
        constexpr uint32_t Brushes = MakeId('C', 'B', 'R', 'S');     // zorunlu: carpisma brush'lari
        constexpr uint32_t BrushSides = MakeId('C', 'S', 'I', 'D');  // zorunlu: brush yuzleri
        constexpr uint32_t Bvh = MakeId('C', 'B', 'V', 'H');         // zorunlu: brush sinir hacmi agaci
        constexpr uint32_t Lightmaps = MakeId('L', 'M', 'A', 'P');   // istege bagli: lightmap sayfalari
        // Ayrilmis (surum 1'de tanimli DEGIL; yapilari kararlasinca eklenecek):
        constexpr uint32_t Terrain = MakeId('T', 'E', 'R', 'R');     // yukseklik haritasi arazisi
        constexpr uint32_t Clusters = MakeId('C', 'L', 'U', 'S');    // gorunurluk kumeleri
        constexpr uint32_t Portals = MakeId('P', 'O', 'R', 'T');     // kumeler arasi portallar
        constexpr uint32_t LightGrid = MakeId('L', 'G', 'R', 'D');   // dinamik nesneler icin isik izgarasi
    }

    // Lump sikistirma turleri.
    constexpr uint16_t kCompressionNone = 0;
    constexpr uint16_t kCompressionDeflate = 1;   // zlib/deflate; kanca (Codec) disaridan verilir

    // Brush "contents" bitleri (carpisma ve sivi hacimleri).
    constexpr uint32_t kContentsSolid = 1u << 0;        // katı: oyuncu, mermi, her sey durur
    constexpr uint32_t kContentsWater = 1u << 1;        // su hacmi (katı degil)
    constexpr uint32_t kContentsSlime = 1u << 2;        // asit/slime hacmi
    constexpr uint32_t kContentsLava = 1u << 3;         // lav hacmi
    constexpr uint32_t kContentsPlayerClip = 1u << 4;   // yalnizca oyuncuyu durdurur
    constexpr uint32_t kContentsMonsterClip = 1u << 5;  // yalnizca botlari durdurur
    constexpr uint32_t kContentsLadder = 1u << 6;       // merdiven hacmi
    constexpr uint32_t kContentsDetail = 1u << 7;       // ayrinti: gorunurluk/bolumlemeyi etkilemez

    // Malzeme bayraklari.
    constexpr uint32_t kMaterialSky = 1u << 0;          // gok yuzeyi: cizilmez, Skybox cizer
    constexpr uint32_t kMaterialMasked = 1u << 1;       // alfa testi ("{" dokulari)
    constexpr uint32_t kMaterialTranslucent = 1u << 2;  // saydam karisim
    constexpr uint32_t kMaterialNoDraw = 1u << 3;       // yalnizca carpisma, cizilmez
    constexpr uint32_t kMaterialNoLightmap = 1u << 4;   // lightmap almaz (sivilar vb.)
    constexpr uint32_t kMaterialLiquidShift = 8;        // bit 8..11: sivi turu (0 yok, 1 su, 2 asit, 3 lav, 4 kan)
    constexpr uint32_t kMaterialLiquidMask = 0xFu << kMaterialLiquidShift;

    constexpr uint32_t kBrushSideBevel = 1u << 0;       // derleyicinin ekledigi pah (bevel) duzlemi

    // Lightmap piksel bicimleri.
    constexpr uint32_t kLightmapRgb8 = 0;               // 3 bayt/piksel
    constexpr uint32_t kLightmapRgbe8 = 1;              // 4 bayt/piksel, paylasimli ustel (HDR)

    constexpr uint32_t kCoordSystemZUpRightHanded = 1;  // META::coordSystem degeri

#pragma pack(push, 1)

    // Dosya basligi (64 bayt).
    struct Header {
        uint32_t magic;             // kFileMagic
        uint16_t versionMajor;
        uint16_t versionMinor;
        uint32_t headerSize;        // sizeof(Header); ileride genisleyebilir
        uint32_t flags;             // simdilik 0
        uint64_t fileSize;          // dosyanin toplam bayt sayisi (kesik dosyayi yakalar)
        uint64_t directoryOffset;   // lump dizininin dosya icindeki konumu
        uint32_t lumpCount;
        uint32_t directoryCrc32;    // dizin baytlarinin CRC32'si
        uint8_t reserved[24];
    };

    // Lump dizin girdisi (40 bayt).
    struct LumpEntry {
        uint32_t id;
        uint16_t version;           // bu lump'in kendi bicim surumu
        uint16_t compression;       // kCompression*
        uint64_t offset;
        uint64_t storedSize;        // dosyada kapladigi bayt (sikistirilmis olabilir)
        uint64_t rawSize;           // acilmis bayt sayisi
        uint32_t crc32;             // ACILMIS verinin CRC32'si
        uint32_t reserved;
    };

    // META lump'i (surum 1): tam olarak 1 kayit.
    struct Meta {
        char mapName[64];
        char author[64];
        char compiler[32];          // ornek: "ylvc 0.1.0"
        uint64_t sourceHash;        // kaynak .ymp'nin ozeti (eskimis derlemeyi anlamak icin)
        uint64_t buildTimeUnix;
        float worldMins[3];         // dunya sinir kutusu (yazarlik uzayi)
        float worldMaxs[3];
        float chunkSize;            // cizim parcasi izgara boyu (birim)
        float metersPerUnit;        // 1 birim kac metre (GoldSrc: 0.0254)
        uint32_t coordSystem;       // kCoordSystemZUpRightHanded
        uint32_t featureFlags;      // ileride: arazi, lightmap, portal var mi
        uint32_t reserved[8];
    };

    // MATS lump'i: malzeme tablosu.
    struct Material {
        char name[64];              // ornek: "moon/regolith01" (motor VFS'te dokuyu bu adla arar)
        uint32_t flags;             // kMaterial*
        uint16_t width;             // doku boyutu (piksel); 0 = bilinmiyor
        uint16_t height;
        uint32_t reserved[2];
    };

    // MODL lump'i: model 0 dunyadir; digerleri entity'lerin "*N" brush modelleridir.
    struct Model {
        float mins[3];
        float maxs[3];
        float origin[3];            // donme/oteleme merkezi
        uint32_t firstChunk;
        uint32_t chunkCount;
        uint32_t firstBrush;
        uint32_t brushCount;
        uint32_t bvhRoot;           // BVH kok dugumunun indeksi (brushCount > 0 ise gecerli)
        uint32_t reserved[3];
    };

    // CHNK lump'i: dunyanin cizim parcasi. Tum kose noktalari parcanin origin'ine gore yerel tutulur;
    // boylece cok uzak koordinatlarda bile float hassasiyeti korunur.
    struct Chunk {
        float origin[3];
        float mins[3];              // dunya uzayinda sinir kutusu (gorus hacmi testi icin)
        float maxs[3];
        uint32_t firstVertex;
        uint32_t vertexCount;
        uint32_t firstIndex;
        uint32_t indexCount;
        uint32_t firstBatch;
        uint32_t batchCount;
        uint32_t cluster;           // gorunurluk kumesi; kNone = acik alan / kume yok
        uint32_t flags;
        uint32_t lodLevel;          // 0 = en ayrintili
        uint32_t reserved;
    };

    // BATC lump'i: bir parcanin tek malzeme + tek lightmap sayfasi kullanan ucgen grubu.
    struct Batch {
        uint32_t material;          // MATS indeksi
        uint32_t lightmapPage;      // LMAP sayfa indeksi; kNone = lightmap yok
        uint32_t firstIndex;        // INDX icinde mutlak konum
        uint32_t indexCount;        // 3'un kati
    };

    // VERT lump'i: OpenGL 2.1 sabit fonksiyonlu dizilerle (glVertexPointer vb.) dogrudan kullanilabilir.
    struct Vertex {
        float position[3];          // parcanin origin'ine gore
        int8_t normal[3];           // GL_BYTE, normalize: -127..127 -> -1..1
        int8_t normalPad;
        float uv[2];                // malzeme dokusu, TEXEL birimi (motor yuklenen doku boyutuna bolerek normallestirir)
        float lightUv[2];           // lightmap sayfasi (0..1)
        uint8_t color[4];           // kose rengi (ortam tikanmasi/boya); varsayilan 255,255,255,255
    };

    // CPLN lump'i: n . p = dist
    struct Plane {
        float normal[3];
        float dist;
    };

    // CBRS lump'i: Quake 3 tarzi carpisma brush'i (konveks hacim).
    struct Brush {
        uint32_t firstSide;
        uint32_t sideCount;
        uint32_t contents;          // kContents*
        uint32_t flags;
        float mins[3];
        float maxs[3];
    };

    // CSID lump'i: brush yuzu.
    struct BrushSide {
        uint32_t plane;             // CPLN indeksi; normal brush'in DISINA bakar
        uint32_t material;          // MATS indeksi ya da kNone
        uint32_t flags;             // kBrushSide*
    };

    // CBVH lump'i: brush'lar uzerinde sinir hacmi agaci. Yaprak: count > 0, leftFirst = ilk brush.
    // Ic dugum: count == 0, cocuklar leftFirst ve leftFirst + 1 (her zaman kendi indeksinden BUYUK).
    struct BvhNode {
        float mins[3];
        uint32_t leftFirst;
        float maxs[3];
        uint32_t count;
    };

    // LMAP lump'u basligi; ardindan pageCount * pageSize * pageSize * bytesPerPixel bayt gelir.
    struct LightmapHeader {
        uint32_t pageCount;
        uint32_t pageSize;          // kare sayfa kenari (piksel)
        uint32_t pixelFormat;       // kLightmap*
        uint32_t reserved;
    };

#pragma pack(pop)

    static_assert(sizeof(Header) == 64, "Header boyutu degisti");
    static_assert(sizeof(LumpEntry) == 40, "LumpEntry boyutu degisti");
    static_assert(sizeof(Meta) == 248, "Meta boyutu degisti");
    static_assert(sizeof(Material) == 80, "Material boyutu degisti");
    static_assert(sizeof(Model) == 68, "Model boyutu degisti");
    static_assert(sizeof(Chunk) == 76, "Chunk boyutu degisti");
    static_assert(sizeof(Batch) == 16, "Batch boyutu degisti");
    static_assert(sizeof(Vertex) == 36, "Vertex boyutu degisti");
    static_assert(sizeof(Plane) == 16, "Plane boyutu degisti");
    static_assert(sizeof(Brush) == 40, "Brush boyutu degisti");
    static_assert(sizeof(BrushSide) == 12, "BrushSide boyutu degisti");
    static_assert(sizeof(BvhNode) == 32, "BvhNode boyutu degisti");
    static_assert(sizeof(LightmapHeader) == 16, "LightmapHeader boyutu degisti");

    static_assert(std::is_trivially_copyable<Header>::value, "duz veri olmali");
    static_assert(std::is_trivially_copyable<Vertex>::value, "duz veri olmali");

}  // namespace ylv
