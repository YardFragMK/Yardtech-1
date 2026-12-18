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
#include <vector>
#include <unordered_map>
#include <glm/glm.hpp>
#include <windows.h>
#include <GL/gl.h>
#include "BSPFormat.h"
#include "WadFile.h"
#include "EntityParser.h"
#include "Frustum.h"
#include "IMapRenderer.h"
#include "GLExtensions.h"

// Sivi yuzey turu, texture adindan cikarilir ('!' veya '*' ile baslayan adlar).
enum class FaceLiquid : uint8_t {
    None = 0,
    Water,
    Acid,   // adinda slime, acid, toxic veya goo gecenler
    Lava,   // adinda lava gecenler
    Blood   // adinda blood gecenler
};

struct BSPRenderFace {
    std::vector<glm::dvec3> positions;
    std::vector<glm::dvec2> texcoords;
    std::vector<glm::dvec2> lightUVs;
    GLuint glTexture = 0;
    GLuint glLightmap = 0;
    bool isMasked = false;
    bool isSky = false;
    FaceLiquid liquid = FaceLiquid::None;

    // Dinamik isik icin: yuzeyin on yuz normali, merkezi ve merkezden en uzak kose mesafesi.
    glm::dvec3 normal{ 0.0, 1.0, 0.0 };
    glm::dvec3 center{ 0.0 };
    double radius = 0.0;
};

struct WorldGridCell {
    glm::dvec3 mins{ 0.0f };
    glm::dvec3 maxs{ 0.0f };
    std::vector<BSPRenderFace> faces;
};

// Bir .bsp dosyasinin gorsel tarafini (texture, lightmap, gorunurluk gridi,
// cizim) yonetir. Collision/entity verisi bu sinifin ilgi alani disindadir --
// onun icin BSPMap (Y1-Shared) kullanilir. Istemci, ayni .bsp dosyasini hem
// BSPMap::Load hem BSPMapRenderer::Load ile ayri ayri acar; bu kucuk bir
// dosya-okuma tekrari pahasina, sunucunun hicbir grafik API'sine bagimli
// olmamasini saglar.
class BSPMapRenderer : public IMapRenderer {
public:
    bool Load(const std::string& bspPath, const std::vector<std::string>& wadSearchDirs = { "", "wads/", "textures/" });
    bool LoadFromMemory(const std::vector<uint8_t>& bspData) override;

    void RenderWorld(const Frustum& frustum) const override;
    void RenderWorld() const;
    void RenderModel(int modelIndex) const;
    void RenderBrushEntities(const std::vector<Entity>& entities, const Frustum& frustum) const override;
    void RenderBrushEntities(const std::vector<Entity>& entities) const;

private:
    std::vector<BSPVertex_t> m_vertices;
    std::vector<BSPEdge_t> m_edges;
    std::vector<BSPSurfEdge_t> m_surfedges;
    std::vector<BSPFace_t> m_faces;
    std::vector<BSPTexInfo_t> m_texinfos;
    std::vector<BSPModel_t> m_models;
    std::string m_entityText;
    std::string m_bspDir;

    std::vector<GLuint> m_textureIdByMiptex;
    std::vector<glm::ivec2> m_textureSizeByMiptex;
    std::vector<bool> m_isMaskedByMiptex;
    std::vector<bool> m_isSkyByMiptex;
    std::vector<FaceLiquid> m_liquidByMiptex;
    std::vector<uint8_t> m_lightingData;
    std::vector<WadFile> m_wads;

    std::unordered_map<int, std::vector<BSPRenderFace>> m_renderFacesByModel;
    std::vector<WorldGridCell> m_worldCells;
    static constexpr float GRID_CELL_SIZE = 512.0f;

    std::vector<glm::vec3> m_modelAABBMins;
    std::vector<glm::vec3> m_modelAABBMaxs;

    static glm::vec3 ConvertCoord(const float p[3]) {
        return glm::vec3(p[0], p[2], -p[1]);
    }
    static void ConvertAABB(const float bspMins[3], const float bspMaxs[3],
        glm::vec3& outMins, glm::vec3& outMaxs) {
        outMins = glm::vec3(bspMins[0], bspMins[2], -bspMaxs[1]);
        outMaxs = glm::vec3(bspMaxs[0], bspMaxs[2], -bspMins[1]);
    }
    static int ParseBrushModelIndex(const std::string& modelStr);
    static glm::vec3 ParseOriginToEngineSpace(const std::string& originStr);

    void BuildTextures(const std::vector<uint8_t>& textureLumpRaw);
    void BuildRenderFaces();
    std::string ExtractWorldspawnWadKey() const;
    void LoadExternalWads(const std::vector<std::string>& wadSearchDirs);

    static void ComputeFaceAABB(const BSPRenderFace& rf, glm::dvec3& outMins, glm::dvec3& outMaxs);
    int GetOrCreateCell(const glm::vec3& faceCenter, std::unordered_map<long long, int>& cellIndexMap);

    void Reset();
};

extern BSPMapRenderer g_MapRenderer;