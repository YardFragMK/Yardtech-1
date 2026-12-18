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

#include "YlvRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <sstream>

#include "Engine.h"
#include "GLExtensions.h"
#include "TGALoader.h"
#include "ConVarRegistry.h"
#include "VFSypak.h"
#include "YLVFile.h"
#include "console/Console.h"
#include "renderer/DynamicLights.h"
#include "renderer/RenderStats.h"
#include "renderer/ShaderLibrary.h"
#include "renderer/ShaderProgram.h"

namespace {

    //==========================================================================
    // VBO destegi: GLExtensions'a dokunmadan bu dosyada yuklenir (OpenGL 1.5 cekirdek islevleri).
    //==========================================================================
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW 0x88E4
#endif

    typedef void (APIENTRY* GenBuffersFn)(GLsizei count, GLuint* buffers);
    typedef void (APIENTRY* BindBufferFn)(GLenum target, GLuint buffer);
    typedef void (APIENTRY* BufferDataFn)(GLenum target, ptrdiff_t size, const void* data, GLenum usage);
    typedef void (APIENTRY* DeleteBuffersFn)(GLsizei count, const GLuint* buffers);
    typedef void (APIENTRY* ClientActiveTextureFn)(GLenum texture);

    GenBuffersFn g_glGenBuffers = nullptr;
    BindBufferFn g_glBindBuffer = nullptr;
    BufferDataFn g_glBufferData = nullptr;
    DeleteBuffersFn g_glDeleteBuffers = nullptr;
    ClientActiveTextureFn g_glClientActiveTexture = nullptr;   // lightmap (ikinci doku birimi) icin gerekir

    YlvRenderer* g_activeRenderer = nullptr;   // "ylv_materials" komutunun gosterdigi nesne

    // Bazi suruculer basarisizlikta 0 yerine 1, 2, 3 veya -1 dondurur.
    template <typename T>
    bool LoadProc(T& target, const char* name) {
        const uintptr_t address = reinterpret_cast<uintptr_t>(wglGetProcAddress(name));
        if (address <= 3 || address == static_cast<uintptr_t>(-1)) {
            target = nullptr;
            return false;
        }
        target = reinterpret_cast<T>(address);
        return true;
    }

    bool LoadBufferFunctions() {
        static bool tried = false;
        static bool available = false;
        if (tried) return available;
        tried = true;

        bool ok = true;
        ok &= LoadProc(g_glGenBuffers, "glGenBuffers");
        ok &= LoadProc(g_glBindBuffer, "glBindBuffer");
        ok &= LoadProc(g_glBufferData, "glBufferData");
        ok &= LoadProc(g_glDeleteBuffers, "glDeleteBuffers");
        LoadProc(g_glClientActiveTexture, "glClientActiveTexture");
        available = ok;
        return available;
    }

    //==========================================================================
    // Sabitler
    //==========================================================================
    constexpr int kMaxMissingTextureLogs = 16;          // yuklemede eksik doku icin en cok kac uyari satiri yazilir
    constexpr float kDefaultTextureSize = 64.0f;        // doku bulunamazsa UV'yi bolen boyut (texel)
    constexpr int kInt8NormalMax = 127;                 // int8 normalin en buyuk degeri
    constexpr uint32_t kLiquidTypeBits = 0x7;           // malzeme bayragindaki sivi turu alani: 3 bit (0 yok, 1 su, 2 asit, 3 lav, 4 kan)
    constexpr uint32_t kNoLightmapPage = 0xFFFFFFFFu;   // dosyadaki ylv::kNone ile ayni deger
    constexpr float kLightmapOverbright = 2.0f;         // lightmap carpani: saklanan 128 = dokunun kendi rengi

    // Sivi malzemelerin gorunumu (BSPMapRenderer'daki degerlerle ayni).
    struct LiquidParams {
        float alpha;
        float speed;        // dalga ve kayma hizi carpani
        float warp;         // dalga genligi (doku koordinati biriminde)
        float glow;         // nabiz atan ek parlaklik
        float tint[3];
        bool translucent;
    };

    const LiquidParams& LiquidParamsFor(int liquid) {
        static const LiquidParams water = { 0.72f, 1.00f, 0.025f, 0.00f, { 0.85f, 0.95f, 1.00f }, true };
        static const LiquidParams acid = { 0.88f, 0.70f, 0.030f, 0.15f, { 0.90f, 1.00f, 0.70f }, true };
        static const LiquidParams lava = { 1.00f, 0.35f, 0.045f, 0.35f, { 1.00f, 0.90f, 0.80f }, false };
        static const LiquidParams blood = { 0.92f, 0.45f, 0.020f, 0.05f, { 1.00f, 0.85f, 0.85f }, true };

        switch (liquid) {
        case 2: return acid;
        case 3: return lava;
        case 4: return blood;
        default: return water;
        }
    }

    // Ekran karti icin kose bicimi: 32 bayt (dosyadaki 36 baytlik kosenin cizime yeten kismi).
    struct GpuVertex {
        float position[3];
        int8_t normal[3];
        int8_t pad;
        float uv[2];
        float lightUv[2];
    };
    static_assert(sizeof(GpuVertex) == 32, "GpuVertex 32 bayt olmali");

    struct DrawItem {
        uint32_t material = 0;
        uint32_t page = kNoLightmapPage;
        uint32_t batch = 0;
        bool lit = false;       // bir dinamik isik bu parcaya ulasiyor: worldlit shader'i ile cizilir
    };

    // Siralama: shader durumu, lightmap sayfasi, malzeme. Sayfa kNone en sona gider.
    bool DrawItemLess(const DrawItem& a, const DrawItem& b) {
        if (a.lit != b.lit) return a.lit < b.lit;
        if (a.page != b.page) return a.page < b.page;
        if (a.material != b.material) return a.material < b.material;
        return a.batch < b.batch;
    }

    // Yazarlik uzayi (Z yukari) -> motor uzayi (Y yukari).
    glm::vec3 ToEngine(double x, double y, double z) {
        return glm::vec3(static_cast<float>(x), static_cast<float>(z), static_cast<float>(-y));
    }

    std::string MaterialName(const ylv::Material& material) {
        size_t length = 0;
        while (length < sizeof(material.name) && material.name[length] != '\0') ++length;
        return std::string(material.name, length);
    }

    std::string BaseName(const std::string& name) {
        const size_t slash = name.find_last_of("/\\");
        return (slash == std::string::npos) ? name : name.substr(slash + 1);
    }

    //==========================================================================
    // Dinamik isik: worldlit shader'i (BSP yoluyla ayni uniform duzeni)
    //==========================================================================
    struct LightState {
        ShaderProgram* shader = nullptr;    // nullptr: isik yok, FFP ile cizilir
        std::vector<DynamicLights::Light> lights;
    };

    LightState BeginLights() {
        LightState state;

        static bool tried = false;
        if (!tried) {
            tried = true;
            if (ShaderLibrary::Get("worldlit") == nullptr) ShaderLibrary::Load("worldlit");
        }
        if (!DynamicLights::IsEnabled()) return state;

        ShaderProgram* shader = ShaderLibrary::Get("worldlit");
        if (shader == nullptr) return state;

        const glm::dmat4 view = renderer.GetViewMatrix();
        const glm::vec3 eye = glm::vec3(glm::inverse(view)[3]);

        state.lights = DynamicLights::GetNearest(eye);
        if (state.lights.empty()) return state;

        // Isik konumlari goz uzayina cevrilir: shader brush entity donusumu ya da ters matris gerektirmez.
        constexpr int kMax = DynamicLights::MAX_SHADER_LIGHTS;
        float positions[kMax * 4] = {};
        float colors[kMax * 4] = {};
        const int count = static_cast<int>(std::min<size_t>(state.lights.size(), kMax));

        for (int i = 0; i < count; ++i) {
            const DynamicLights::Light& light = state.lights[static_cast<size_t>(i)];
            const glm::dvec4 eyePosition = view * glm::dvec4(glm::dvec3(light.position), 1.0);

            positions[i * 4 + 0] = static_cast<float>(eyePosition.x);
            positions[i * 4 + 1] = static_cast<float>(eyePosition.y);
            positions[i * 4 + 2] = static_cast<float>(eyePosition.z);
            positions[i * 4 + 3] = light.radius;

            colors[i * 4 + 0] = light.color.r;
            colors[i * 4 + 1] = light.color.g;
            colors[i * 4 + 2] = light.color.b;
        }

        shader->Bind();
        shader->SetInt("uDiffuse", 0);
        shader->SetInt("uLightmap", 1);
        shader->SetInt("uHasLightmap", 0);      // parti basina (sayfa degisince) yeniden ayarlanir
        shader->SetInt("uLightCount", count);
        shader->SetVec4Array("uLightPos", positions, kMax);
        shader->SetVec4Array("uLightColor", colors, kMax);
        ShaderProgram::Unbind();

        state.shader = shader;
        return state;
    }

    // Isik kuresi parca sinir kutusuna degiyor mu?
    bool ChunkTouchedByLights(const glm::vec3& mins, const glm::vec3& maxs, const std::vector<DynamicLights::Light>& lights) {
        for (const DynamicLights::Light& light : lights) {
            const glm::vec3 closest = glm::clamp(light.position, mins, maxs);
            const glm::vec3 delta = light.position - closest;
            if (glm::dot(delta, delta) < light.radius * light.radius) return true;
        }
        return false;
    }

}  // namespace

//==========================================================================
// Yukleme
//==========================================================================
bool YlvRenderer::Fail(const std::string& message) {
    Unload();
    m_lastError = message;
    return false;
}

void YlvRenderer::Unload() {
    for (GLuint texture : m_textures) {
        if (texture != 0) glDeleteTextures(1, &texture);
    }
    m_textures.clear();
    m_lightmapTextures.clear();
    m_lightmapsUsable = false;

    if (g_glDeleteBuffers != nullptr) {
        if (m_vertexBuffer != 0) g_glDeleteBuffers(1, &m_vertexBuffer);
        if (m_indexBuffer != 0) g_glDeleteBuffers(1, &m_indexBuffer);
    }
    m_vertexBuffer = 0;
    m_indexBuffer = 0;

    m_materials.clear();
    m_materialNames.clear();
    m_batches.clear();
    m_chunks.clear();
    m_models.clear();
    m_wads.clear();
    m_loaded = false;
}

bool YlvRenderer::LoadTgaTexture(const std::string& name, GLuint& texture, int& width, int& height, std::string& failure) {
    // Malzeme adi hem tam yol ("moon/metal01") hem yalnizca son bilesen ("metal01") olarak denenir.
    std::vector<std::string> candidates;
    candidates.push_back("textures/" + name + ".tga");
    const std::string baseName = BaseName(name);
    if (baseName != name) candidates.push_back("textures/" + baseName + ".tga");

    failure.clear();
    auto addFailure = [&failure](const std::string& text) {
        if (!failure.empty()) failure += "; ";
        failure += text;
        };

    for (const std::string& path : candidates) {
        if (!vfs.Exists(path)) {
            addFailure(path + " yok");
            continue;
        }

        const std::vector<uint8_t> bytes = vfs.ReadFile(path);
        std::vector<uint8_t> pixels;
        int w = 0, h = 0;
        if (bytes.empty() || !LoadTGAFromMemory(bytes, pixels, w, h) || w <= 0 || h <= 0) {
            addFailure(path + " var ama TGA olarak cozulemedi (24/32 bit TGA olmali)");
            continue;
        }

        texture = CreateGLTextureFromRGBA(pixels, w, h);
        if (texture == 0) {
            addFailure(path + " icin GL dokusu olusturulamadi");
            continue;
        }

        m_textures.insert(texture);
        width = w;
        height = h;
        failure.clear();
        return true;
    }
    return false;
}

// Haritanin "wad" anahtarindaki WAD'lari yukler (BSP yoluyla ayni mantik). Anahtar yoksa ya da hicbiri
// yuklenemezse map/ ve wads/ altindaki tum WAD'lar denenir. Not: WadFile, icindeki butun dokulari yukleme
// aninda cozer; bu yuzden yalnizca TGA'da bulunamayan malzeme varsa cagrilir.
int YlvRenderer::LoadWads(const std::string& entityText) {
    auto loadFile = [this](const std::string& path) -> bool {
        const std::vector<uint8_t> buffer = vfs.ReadFile(path);
        if (buffer.empty()) return false;

        WadFile wad;
        if (!wad.LoadFromMemory(buffer)) {
            Console::Log("WARNING-> YLV: WAD cozulemedi: " + path);
            return false;
        }
        m_wads.push_back(std::move(wad));
        Console::Log("YLV: WAD yuklendi: " + path);
        return true;
        };

    // 1) worldspawn'daki "wad" anahtari (noktali virgulle ayrilmis liste).
    std::string wadList;
    size_t position = entityText.find("\"wad\"");
    if (position != std::string::npos) {
        position = entityText.find('"', position + 5);
        const size_t end = (position == std::string::npos) ? std::string::npos : entityText.find('"', position + 1);
        if (end != std::string::npos) wadList = entityText.substr(position + 1, end - position - 1);
    }
    if (wadList.empty()) Console::Log("YLV: worldspawn'da \"wad\" anahtari yok");

    static const char* const kDirectories[] = { "map/", "wads/", "textures/", "" };
    std::stringstream list(wadList);
    std::string token;
    while (std::getline(list, token, ';')) {
        if (token.empty()) continue;
        const std::string filename = BaseName(token);

        bool found = false;
        for (const char* directory : kDirectories) {
            if (loadFile(std::string(directory) + filename)) { found = true; break; }
        }
        if (!found) Console::Log("WARNING-> YLV: WAD bulunamadi: " + filename + " (map/, wads/, textures/ ve kok denendi)");
    }

    // 2) Yedek: hicbir WAD yuklenemediyse map/ ve wads/ altindaki tum WAD'lar.
    if (m_wads.empty()) {
        Console::Log("YLV: map/ ve wads/ altindaki WAD dosyalari deneniyor");
        static const char* const kScanDirectories[] = { "map/", "wads/" };
        for (const char* directory : kScanDirectories) {
            std::vector<std::string> files = vfs.ListFiles(directory, ".wad");
            if (files.empty()) files = vfs.ListFiles(directory, "wad");
            for (const std::string& file : files) {
                if (!loadFile(file)) loadFile(std::string(directory) + file);
            }
        }
    }
    return static_cast<int>(m_wads.size());
}

void YlvRenderer::BuildMaterials(const std::vector<ylv::Material>& materials, const std::string& entityText,
    std::vector<glm::vec2>& textureSizes) {

    m_materials.assign(materials.size(), GpuMaterial());
    m_materialNames.assign(materials.size(), std::string());
    textureSizes.assign(materials.size(), glm::vec2(kDefaultTextureSize));

    std::vector<size_t> unresolved;
    std::vector<std::string> failures(materials.size());
    int fromTga = 0;

    for (size_t i = 0; i < materials.size(); ++i) {
        const uint32_t flags = materials[i].flags;
        GpuMaterial& material = m_materials[i];
        m_materialNames[i] = MaterialName(materials[i]);

        material.drawn = (flags & (ylv::kMaterialSky | ylv::kMaterialNoDraw)) == 0;
        material.masked = (flags & ylv::kMaterialMasked) != 0;
        material.liquid = static_cast<int>((flags >> ylv::kMaterialLiquidShift) & kLiquidTypeBits);
        if (!material.drawn) continue;

        int width = 0, height = 0;
        if (LoadTgaTexture(m_materialNames[i], material.texture, width, height, failures[i])) {
            textureSizes[i] = glm::vec2(static_cast<float>(width), static_cast<float>(height));
            ++fromTga;
        }
        else {
            unresolved.push_back(i);
        }
    }

    int fromWad = 0;
    int missing = 0;

    if (!unresolved.empty()) {
        // TGA'da bulunamayanlar: haritanin WAD'lari.
        const int wadCount = LoadWads(entityText);

        for (size_t i : unresolved) {
            const std::string& name = m_materialNames[i];
            const std::string baseName = BaseName(name);
            GpuMaterial& material = m_materials[i];

            for (const WadFile& wad : m_wads) {
                int width = 0, height = 0;
                std::string found = name;
                GLuint texture = wad.GetTexture(name, &width, &height);
                if (texture == 0 && baseName != name) {
                    found = baseName;
                    texture = wad.GetTexture(baseName, &width, &height);
                }
                if (texture == 0) continue;

                material.texture = texture;
                if (wad.IsMasked(found)) material.masked = true;
                if (width > 0 && height > 0) textureSizes[i] = glm::vec2(static_cast<float>(width), static_cast<float>(height));
                m_textures.insert(texture);
                ++fromWad;
                break;
            }

            if (material.texture == 0) {
                ++missing;
                if (missing <= kMaxMissingTextureLogs) {
                    Console::Log("WARNING-> YLV: doku bulunamadi: \"" + name + "\" | TGA: " + failures[i]
                        + " | WAD: " + std::to_string(wadCount) + " dosya yuklu, hicbirinde bu ad yok");
                }
            }
        }
        if (missing > kMaxMissingTextureLogs) {
            Console::Log("WARNING-> YLV: ayrica " + std::to_string(missing - kMaxMissingTextureLogs) + " eksik doku daha (magenta cizilecek)");
        }
    }

    Console::Log("YLV doku: " + std::to_string(fromTga) + " TGA'dan, " + std::to_string(fromWad) + " WAD'dan, "
        + std::to_string(missing) + " eksik (ayrinti icin konsolda: ylv_materials)");
}

// Lightmap sayfalarini GL dokularina yukler. Cok dokulama yoksa ya da bicim taninmiyorsa sayfalar kullanilmaz
// (yuzeyler tam parlak cizilir).
void YlvRenderer::BuildLightmaps(const ylv::LightmapData& lightmaps) {
    m_lightmapsUsable = false;
    if (lightmaps.pageCount == 0) return;

    if (glActiveTexture_ == nullptr || g_glClientActiveTexture == nullptr) {
        Console::Log("WARNING-> YLV: cok dokulama desteklenmiyor, lightmap kullanilmayacak (yuzeyler tam parlak)");
        return;
    }

    const size_t pageBytes = static_cast<size_t>(lightmaps.pageSize) * lightmaps.pageSize * 3;
    if (lightmaps.pixelFormat != ylv::kLightmapRgb8 || lightmaps.pixels.size() < pageBytes * lightmaps.pageCount) {
        Console::Log("WARNING-> YLV: lightmap bicimi taninmiyor, lightmap kullanilmayacak");
        return;
    }

    glActiveTexture_(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (uint32_t page = 0; page < lightmaps.pageCount; ++page) {
        GLuint texture = 0;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, static_cast<GLsizei>(lightmaps.pageSize), static_cast<GLsizei>(lightmaps.pageSize), 0,
            GL_RGB, GL_UNSIGNED_BYTE, lightmaps.pixels.data() + static_cast<size_t>(page) * pageBytes);

        m_lightmapTextures.push_back(texture);
        m_textures.insert(texture);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_lightmapsUsable = true;
}

bool YlvRenderer::BuildGeometry(const ylv::LoadedMap& map, const std::vector<glm::vec2>& textureSizes) {
    // Koseler: parca-yerel konum + parca origin'i (cift duyarlikla) -> motor uzayinda mutlak konum.
    std::vector<GpuVertex> vertices(map.vertices.size());
    for (const ylv::Chunk& chunk : map.chunks) {
        for (uint32_t i = 0; i < chunk.vertexCount; ++i) {
            const size_t index = static_cast<size_t>(chunk.firstVertex) + i;
            if (index >= vertices.size()) return false;

            const ylv::Vertex& source = map.vertices[index];
            GpuVertex& target = vertices[index];

            const glm::vec3 position = ToEngine(
                static_cast<double>(chunk.origin[0]) + source.position[0],
                static_cast<double>(chunk.origin[1]) + source.position[1],
                static_cast<double>(chunk.origin[2]) + source.position[2]);
            target.position[0] = position.x;
            target.position[1] = position.y;
            target.position[2] = position.z;

            // Normal de ayni eksen degisiminden gecer: (x, y, z) -> (x, z, -y). -128 olamaz (derleyici +-127 yazar), yine de guvenli.
            const int ny = source.normal[1];
            target.normal[0] = source.normal[0];
            target.normal[1] = source.normal[2];
            target.normal[2] = static_cast<int8_t>(ny == -128 ? kInt8NormalMax : -ny);
            target.pad = 0;

            target.uv[0] = source.uv[0];
            target.uv[1] = source.uv[1];
            target.lightUv[0] = source.lightUv[0];
            target.lightUv[1] = source.lightUv[1];
        }
    }

    // UV'ler dosyada texel birimindedir: doku boyutuna bolunerek normallestirilir. Her kose tek bir
    // grubun malzemesine aittir; yine de ayni kose iki kez bolunmesin diye isaretlenir.
    std::vector<uint8_t> normalized(vertices.size(), 0);
    for (const ylv::Batch& batch : map.batches) {
        if (batch.material >= textureSizes.size()) return false;
        const glm::vec2 size = textureSizes[batch.material];

        for (uint32_t i = 0; i < batch.indexCount; ++i) {
            const size_t indexPosition = static_cast<size_t>(batch.firstIndex) + i;
            if (indexPosition >= map.indices.size()) return false;

            const uint32_t vertex = map.indices[indexPosition];
            if (vertex >= vertices.size() || normalized[vertex]) continue;
            vertices[vertex].uv[0] /= size.x;
            vertices[vertex].uv[1] /= size.y;
            normalized[vertex] = 1;
        }
    }

    // Gruplar, parcalar, modeller (motor uzayinda sinir kutulariyla).
    m_batches.reserve(map.batches.size());
    for (const ylv::Batch& batch : map.batches) {
        GpuBatch gpu;
        gpu.material = batch.material;
        gpu.page = (m_lightmapsUsable && batch.lightmapPage < m_lightmapTextures.size()) ? batch.lightmapPage : kNoLightmapPage;
        gpu.firstIndex = batch.firstIndex;
        gpu.indexCount = batch.indexCount;
        m_batches.push_back(gpu);
    }

    m_chunks.reserve(map.chunks.size());
    for (const ylv::Chunk& chunk : map.chunks) {
        GpuChunk gpu;
        gpu.mins = ToEngine(chunk.mins[0], chunk.maxs[1], chunk.mins[2]);   // y ekseni isaret degistirdigi icin min/max yer degistirir
        gpu.maxs = ToEngine(chunk.maxs[0], chunk.mins[1], chunk.maxs[2]);
        gpu.firstBatch = chunk.firstBatch;
        gpu.batchCount = chunk.batchCount;
        m_chunks.push_back(gpu);
    }

    m_models.reserve(map.models.size());
    for (const ylv::Model& model : map.models) {
        GpuModel gpu;
        gpu.mins = ToEngine(model.mins[0], model.maxs[1], model.mins[2]);
        gpu.maxs = ToEngine(model.maxs[0], model.mins[1], model.maxs[2]);
        gpu.firstChunk = model.firstChunk;
        gpu.chunkCount = model.chunkCount;
        m_models.push_back(gpu);
    }

    // GPU'ya yukleme.
    if (!vertices.empty() && !map.indices.empty()) {
        g_glGenBuffers(1, &m_vertexBuffer);
        g_glBindBuffer(GL_ARRAY_BUFFER, m_vertexBuffer);
        g_glBufferData(GL_ARRAY_BUFFER, static_cast<ptrdiff_t>(vertices.size() * sizeof(GpuVertex)), vertices.data(), GL_STATIC_DRAW);

        g_glGenBuffers(1, &m_indexBuffer);
        g_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_indexBuffer);
        g_glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<ptrdiff_t>(map.indices.size() * sizeof(uint32_t)), map.indices.data(), GL_STATIC_DRAW);

        g_glBindBuffer(GL_ARRAY_BUFFER, 0);
        g_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
    return true;
}

bool YlvRenderer::LoadFromMemory(const std::vector<uint8_t>& data) {
    Unload();
    m_lastError.clear();

    g_activeRenderer = this;
    static bool commandRegistered = false;
    if (!commandRegistered) {
        commandRegistered = true;
        ConVarRegistry::RegisterCommand("ylv_materials", [](int, const char* const*) {
            if (g_activeRenderer != nullptr) g_activeRenderer->DumpMaterials();
            }, "YLV haritasinin malzeme ve doku durumunu listeler", CVAR_NONE);
    }

    if (!LoadBufferFunctions()) return Fail("VBO destegi yok (OpenGL 1.5 gerekir)");

    ylv::LoadOptions options;
    ylv::File file;
    std::string error;
    if (!file.LoadFromMemory(data, options, error)) return Fail(error);

    ylv::LoadedMap map;
    if (!ylv::LoadMapData(file, map, error)) return Fail(error);

    std::vector<glm::vec2> textureSizes;
    BuildMaterials(map.materials, map.entities, textureSizes);
    BuildLightmaps(map.lightmaps);

    if (!BuildGeometry(map, textureSizes)) return Fail("harita geometrisi tutarsiz (indeks araligi)");

    m_loaded = true;
    Console::Log("YLV render: " + std::to_string(map.chunks.size()) + " parca, " + std::to_string(map.batches.size()) + " grup, "
        + std::to_string(map.vertices.size()) + " kose, " + std::to_string(map.indices.size() / 3) + " ucgen, "
        + std::to_string(map.materials.size()) + " malzeme, " + std::to_string(m_lightmapTextures.size()) + " lightmap sayfasi"
        + (m_lightmapsUsable ? "" : " (lightmap kullanilmiyor: yuzeyler tam parlak)"));
    return true;
}

//==========================================================================
// Cizim
//==========================================================================
void YlvRenderer::BeginArrays() const {
    g_glBindBuffer(GL_ARRAY_BUFFER, m_vertexBuffer);
    g_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_indexBuffer);

    // Tampon bagliyken pointer parametresi tampon icindeki bayt kaymasidir.
    auto offsetOf = [](size_t offset) { return reinterpret_cast<const void*>(static_cast<uintptr_t>(offset)); };

    if (g_glClientActiveTexture != nullptr) g_glClientActiveTexture(GL_TEXTURE0);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(GpuVertex), offsetOf(offsetof(GpuVertex, position)));
    glNormalPointer(GL_BYTE, sizeof(GpuVertex), offsetOf(offsetof(GpuVertex, normal)));
    glTexCoordPointer(2, GL_FLOAT, sizeof(GpuVertex), offsetOf(offsetof(GpuVertex, uv)));

    // Ikinci doku birimi: lightmap koordinatlari ve dokuyla x2 carpma (BSP yoluyla ayni birlestirme ayari).
    if (m_lightmapsUsable) {
        g_glClientActiveTexture(GL_TEXTURE1);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, sizeof(GpuVertex), offsetOf(offsetof(GpuVertex, lightUv)));
        g_glClientActiveTexture(GL_TEXTURE0);

        glActiveTexture_(GL_TEXTURE1);
        glDisable(GL_TEXTURE_2D);       // sayfa secilince acilir
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
        glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_PREVIOUS);
        glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_TEXTURE);
        glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE, kLightmapOverbright);
        glActiveTexture_(GL_TEXTURE0);
    }
    else if (glActiveTexture_) {
        glActiveTexture_(GL_TEXTURE1);
        glDisable(GL_TEXTURE_2D);
        glActiveTexture_(GL_TEXTURE0);
    }

    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void YlvRenderer::EndArrays() const {
    if (m_lightmapsUsable) {
        g_glClientActiveTexture(GL_TEXTURE1);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        g_glClientActiveTexture(GL_TEXTURE0);

        glActiveTexture_(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glActiveTexture_(GL_TEXTURE0);
    }

    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    g_glBindBuffer(GL_ARRAY_BUFFER, 0);
    g_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void YlvRenderer::DrawModel(const GpuModel& model, const Frustum* frustum, const glm::dvec3& offset, bool allowLights) const {
    RenderStats::FrameCounters& stats = RenderStats::Counters();

    LightState lights;
    if (allowLights) lights = BeginLights();

    // Bu karenin cizim listeleri (tek cizim ipligi: tekrar kullanilir, bellek ayirma tekrarlanmaz).
    static std::vector<DrawItem> opaque, masked, liquids;
    opaque.clear();
    masked.clear();
    liquids.clear();

    stats.cellsTotal += static_cast<int>(model.chunkCount);

    for (uint32_t c = 0; c < model.chunkCount; ++c) {
        const size_t chunkIndex = static_cast<size_t>(model.firstChunk) + c;
        if (chunkIndex >= m_chunks.size()) break;
        const GpuChunk& chunk = m_chunks[chunkIndex];

        if (frustum != nullptr && !frustum->IntersectsAABB(glm::dvec3(chunk.mins) + offset, glm::dvec3(chunk.maxs) + offset)) continue;
        ++stats.cellsVisible;

        const bool lit = (lights.shader != nullptr) && ChunkTouchedByLights(chunk.mins, chunk.maxs, lights.lights);

        for (uint32_t b = 0; b < chunk.batchCount; ++b) {
            const size_t batchIndex = static_cast<size_t>(chunk.firstBatch) + b;
            if (batchIndex >= m_batches.size()) break;

            const GpuBatch& batch = m_batches[batchIndex];
            if (batch.material >= m_materials.size() || batch.indexCount == 0) continue;
            const GpuMaterial& material = m_materials[batch.material];
            if (!material.drawn) continue;

            DrawItem item;
            item.material = batch.material;
            item.page = batch.page;
            item.batch = static_cast<uint32_t>(batchIndex);
            item.lit = lit;

            if (material.liquid != 0) liquids.push_back(item);
            else if (material.masked) masked.push_back(item);
            else opaque.push_back(item);
        }
    }

    std::sort(opaque.begin(), opaque.end(), DrawItemLess);
    std::sort(masked.begin(), masked.end(), DrawItemLess);
    std::sort(liquids.begin(), liquids.end(), DrawItemLess);

    // Bir malzemeyi baglar: dokusu yoksa magenta.
    auto bindMaterial = [&](uint32_t materialIndex) {
        const GpuMaterial& material = m_materials[materialIndex];
        if (material.texture == 0) {
            glDisable(GL_TEXTURE_2D);
            glColor4f(1.0f, 0.0f, 1.0f, 1.0f);
        }
        else {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, material.texture);
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            ++stats.textureBinds;
        }
        };

    // Ikinci doku birimine lightmap sayfasini baglar (kNone: birimi kapatir). Etkin birim hep 0'a doner.
    auto selectPage = [&](uint32_t page) {
        if (!m_lightmapsUsable) return;
        glActiveTexture_(GL_TEXTURE1);
        if (page == kNoLightmapPage) {
            glDisable(GL_TEXTURE_2D);
        }
        else {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, m_lightmapTextures[page]);
            ++stats.textureBinds;
        }
        glActiveTexture_(GL_TEXTURE0);
        };

    auto drawBatch = [&](const DrawItem& item) {
        const GpuBatch& batch = m_batches[item.batch];
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indexCount), GL_UNSIGNED_INT,
            reinterpret_cast<const void*>(static_cast<uintptr_t>(batch.firstIndex) * sizeof(uint32_t)));
        ++stats.drawCalls;
        stats.triangles += static_cast<int>(batch.indexCount / 3);
        };

    // Opak ve maskeli gruplar: (shader, sayfa, malzeme) sirali; doku ve sayfa yalnizca degisince baglanir.
    auto drawList = [&](const std::vector<DrawItem>& items, bool alphaTest) {
        if (items.empty()) return;

        if (alphaTest) {
            glEnable(GL_ALPHA_TEST);
            glAlphaFunc(GL_GREATER, 0.5f);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }

        bool shaderOn = false;
        bool havePage = false;
        uint32_t currentPage = kNoLightmapPage;
        bool haveMaterial = false;
        uint32_t currentMaterial = 0;

        for (const DrawItem& item : items) {
            bool pageChanged = !havePage || item.page != currentPage;

            if (item.lit != shaderOn) {
                if (item.lit) lights.shader->Bind();
                else ShaderProgram::Unbind();
                shaderOn = item.lit;
                ++stats.shaderSwitches;
                pageChanged = true;                 // shader yeniden baglandi: lightmap uniform'u tekrar yazilmali
            }

            if (pageChanged) {
                selectPage(item.page);
                currentPage = item.page;
                havePage = true;
                if (shaderOn) lights.shader->SetInt("uHasLightmap", (item.page != kNoLightmapPage) ? 1 : 0);
            }

            if (!haveMaterial || item.material != currentMaterial) {
                bindMaterial(item.material);
                currentMaterial = item.material;
                haveMaterial = true;
            }
            drawBatch(item);
        }

        if (shaderOn) ShaderProgram::Unbind();
        if (alphaTest) {
            glDisable(GL_ALPHA_TEST);
            glDisable(GL_BLEND);
        }
        };

    drawList(opaque, false);
    drawList(masked, true);

    // Sivilar opak geometriden sonra, water shader'i ile; lightmap almazlar. Shader yoksa duz (kaymasiz) cizilir.
    if (!liquids.empty()) {
        static bool waterTried = false;
        if (!waterTried) {
            waterTried = true;
            if (ShaderLibrary::Get("water") == nullptr) ShaderLibrary::Load("water");
        }
        ShaderProgram* water = ShaderLibrary::Get("water");
        const float time = static_cast<float>(SDL_GetTicks()) * 0.001f;

        selectPage(kNoLightmapPage);
        glDisable(GL_ALPHA_TEST);
        if (water != nullptr) {
            water->Bind();
            water->SetInt("uTexture", 0);
            water->SetFloat("uTime", time);
        }

        int currentLiquid = 0;
        bool haveMaterial = false;
        uint32_t currentMaterial = 0;

        for (const DrawItem& item : liquids) {
            const GpuMaterial& material = m_materials[item.material];

            if (water != nullptr && material.liquid != currentLiquid) {
                const LiquidParams& params = LiquidParamsFor(material.liquid);
                water->SetFloat("uAlpha", params.alpha);
                water->SetFloat("uSpeed", params.speed);
                water->SetFloat("uWarp", params.warp);
                water->SetFloat("uGlow", params.glow);
                water->SetVec3("uTint", params.tint[0], params.tint[1], params.tint[2]);

                if (params.translucent) {
                    glEnable(GL_BLEND);
                    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                    glDepthMask(GL_FALSE);      // saydam sivi derinlige yazmaz; alttaki geometri gorunur
                }
                else {
                    glDisable(GL_BLEND);
                    glDepthMask(GL_TRUE);
                }
                currentLiquid = material.liquid;
            }

            if (!haveMaterial || item.material != currentMaterial) {
                bindMaterial(item.material);
                currentMaterial = item.material;
                haveMaterial = true;
            }
            drawBatch(item);
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        if (water != nullptr) ShaderProgram::Unbind();
    }
}

void YlvRenderer::RenderWorld(const Frustum& frustum) const {
    if (!m_loaded || m_vertexBuffer == 0 || m_models.empty()) return;

    BeginArrays();
    DrawModel(m_models[0], &frustum, glm::dvec3(0.0), true);
    EndArrays();
}

void YlvRenderer::RenderBrushEntities(const std::vector<Entity>& entities, const Frustum& frustum) const {
    if (!m_loaded || m_vertexBuffer == 0) return;

    bool arraysActive = false;
    for (const Entity& entity : entities) {
        const std::string* modelKey = entity.Get(EntityKeys::Model);
        if (modelKey == nullptr || modelKey->size() < 2 || (*modelKey)[0] != '*') continue;

        const long modelIndex = std::strtol(modelKey->c_str() + 1, nullptr, 10);
        if (modelIndex <= 0 || modelIndex >= static_cast<long>(m_models.size())) continue;
        const GpuModel& model = m_models[static_cast<size_t>(modelIndex)];
        if (model.chunkCount == 0) continue;

        // Entity origin'i dosyadaki yazarlik uzayinda yazilidir: motor uzayina cevrilip modele eklenir.
        glm::dvec3 origin(0.0);
        if (const std::string* originKey = entity.Get(EntityKeys::Origin)) {
            double x = 0.0, y = 0.0, z = 0.0;
            std::istringstream stream(*originKey);
            stream >> x >> y >> z;
            origin = glm::dvec3(x, z, -y);
        }

        if (!frustum.IntersectsAABB(glm::dvec3(model.mins) + origin, glm::dvec3(model.maxs) + origin)) continue;

        if (!arraysActive) {
            BeginArrays();
            arraysActive = true;
        }
        ++RenderStats::Counters().brushModelsDrawn;

        glPushMatrix();
        glTranslated(origin.x, origin.y, origin.z);
        DrawModel(model, nullptr, origin, false);   // brush entity'ler dinamik isik almaz (BSP yoluyla ayni)
        glPopMatrix();
    }
    if (arraysActive) EndArrays();
}

void YlvRenderer::DumpMaterials() const {
    if (!m_loaded) {
        Console::Log("YLV: yuklu harita yok");
        return;
    }

    Console::Log("YLV malzemeler (" + std::to_string(m_materials.size()) + "), lightmap sayfasi: " + std::to_string(m_lightmapTextures.size())
        + (m_lightmapsUsable ? "" : " (kullanilmiyor)") + ":");
    for (size_t i = 0; i < m_materials.size(); ++i) {
        const GpuMaterial& material = m_materials[i];

        std::string line = "  [" + std::to_string(i) + "] " + m_materialNames[i] + " : ";
        if (!material.drawn) line += "cizilmez (sky/nodraw)";
        else if (material.texture == 0) line += "DOKU YOK (magenta)";
        else line += "doku #" + std::to_string(material.texture);

        if (material.masked) line += " maskeli";
        if (material.liquid != 0) line += " sivi";
        Console::Log(line);
    }
}