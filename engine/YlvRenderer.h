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
#include <set>
#include <string>
#include <vector>
#include <windows.h>
#include <GL/gl.h>
#include <glm/glm.hpp>
#include "IMapRenderer.h"
#include "WadFile.h"
#include "YLVFile.h"

// .ylv haritasinin gorsel tarafi (BSPMapRenderer'in karsiligi). Tum geometri tek bir kose tamponuna
// (VBO) ve tek bir indeks tamponuna (IBO) yuklenir; cizim, gorunen parcalarin (chunk) malzeme
// gruplari icin glDrawElements ile yapilir. Gruplar (lightmap sayfasi, malzeme) ciftine gore siralanir:
// doku degisimi ve cizim cagrisi sayisi, yuz sayisina degil gorunen parca ve malzeme sayisina baglidir.
//
// Doku kaynagi (malzeme adi M icin): once VFS'te "textures/M.tga"; bulunamazsa haritanin "wad"
// anahtarindaki WAD dosyalari (M, sonra yalnizca son yol bileseni). Hicbiri yoksa magenta cizilir.
//
// Lightmap: haritada LMAP lump'i varsa her sayfa bir GL dokusu olur ve ikinci doku biriminde dokuyla
// carpilir (x2 overbright, BSP30 yoluyla ayni). Cok dokulama desteklenmiyorsa ya da harita lightmap'siz
// derlendiyse yuzeyler tam parlak cizilir.
//
// Dosyadaki koordinatlar Z-yukaridir; yukleme sirasinda motor uzayina (x, z, -y) cevrilir.
// Cizim yalnizca ana iplikte, GL baglami hazirken yapilir. Nesne yok edilirken GL cagrisi
// yapilmaz; GL kaynaklarini Unload() siler.
class YlvRenderer : public IMapRenderer {
public:
    bool LoadFromMemory(const std::vector<uint8_t>& data) override;
    void RenderWorld(const Frustum& frustum) const override;
    void RenderBrushEntities(const std::vector<Entity>& entities, const Frustum& frustum) const override;

    // GL kaynaklarini (tamponlar, dokular) siler ve haritayi bosaltir.
    void Unload();

    bool IsLoaded() const { return m_loaded; }
    const std::string& GetLastError() const { return m_lastError; }

    // Konsola her malzemenin dokusunun durumunu yazar ("ylv_materials" komutu bunu cagirir).
    void DumpMaterials() const;

private:
    struct GpuMaterial {
        GLuint texture = 0;     // 0: doku bulunamadi (magenta cizilir)
        bool drawn = true;      // false: gok ya da nodraw (cizilmez)
        bool masked = false;    // alfa testi ("{" dokulari)
        int liquid = 0;         // 0 yok, 1 su, 2 asit, 3 lav, 4 kan
    };

    struct GpuBatch {
        uint32_t material = 0;
        uint32_t page = 0xFFFFFFFFu;    // lightmap sayfasi; 0xFFFFFFFF: lightmap'siz
        uint32_t firstIndex = 0;        // genel indeks dizisinde
        uint32_t indexCount = 0;
    };

    struct GpuChunk {
        glm::vec3 mins{ 0.0f };     // model-yerel, motor uzayi
        glm::vec3 maxs{ 0.0f };
        uint32_t firstBatch = 0;
        uint32_t batchCount = 0;
    };

    struct GpuModel {
        glm::vec3 mins{ 0.0f };
        glm::vec3 maxs{ 0.0f };
        uint32_t firstChunk = 0;
        uint32_t chunkCount = 0;
    };

    bool Fail(const std::string& message);
    void BuildMaterials(const std::vector<ylv::Material>& materials, const std::string& entityText, std::vector<glm::vec2>& textureSizes);
    void BuildLightmaps(const ylv::LightmapData& lightmaps);
    bool BuildGeometry(const ylv::LoadedMap& map, const std::vector<glm::vec2>& textureSizes);

    // failure: basarisizsa nedeni (hangi yollar denendi, dosya var mi, cozulebildi mi).
    bool LoadTgaTexture(const std::string& name, GLuint& texture, int& width, int& height, std::string& failure);
    int LoadWads(const std::string& entityText);     // yuklenen WAD sayisi

    void BeginArrays() const;
    void EndArrays() const;
    void DrawModel(const GpuModel& model, const Frustum* frustum, const glm::dvec3& offset, bool allowLights) const;

    std::vector<GpuMaterial> m_materials;
    std::vector<std::string> m_materialNames;
    std::vector<GpuBatch> m_batches;
    std::vector<GpuChunk> m_chunks;
    std::vector<GpuModel> m_models;
    std::vector<WadFile> m_wads;
    std::vector<GLuint> m_lightmapTextures;     // sayfa basina bir doku
    std::set<GLuint> m_textures;                // bu nesnenin sahip oldugu tum doku adlari (Unload'da bir kez silinir)

    GLuint m_vertexBuffer = 0;
    GLuint m_indexBuffer = 0;
    bool m_lightmapsUsable = false;             // sayfalar yuklendi ve cok dokulama (birim 1) var
    std::string m_lastError;
    bool m_loaded = false;
};