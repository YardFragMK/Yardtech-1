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

#include "BSPMapRenderer.h"
#include "BSPReader.h"
#include "renderer/ShaderLibrary.h"
#include "renderer/ShaderProgram.h"
#include "renderer/DynamicLights.h"
#include "renderer/RenderStats.h"
#include <fstream>
#include <sstream>
#include <cctype>
#include <cstring>
#include <cfloat>
#include <cmath>
#include <algorithm>
#include "Engine.h"

BSPMapRenderer g_MapRenderer;

static GLuint CreateGLLightmapTexture(const uint8_t* rgb, int width, int height) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

namespace {
    std::string ToUpperCopy(std::string text) {
        for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return text;
    }

    // GoldSrc'ta sivi texture'lari '!' ile (Quake'te '*' ile) baslar.
    FaceLiquid ClassifyLiquid(const std::string& name) {
        if (name.empty() || (name[0] != '!' && name[0] != '*')) return FaceLiquid::None;

        const std::string upper = ToUpperCopy(name);
        if (upper.find("LAVA") != std::string::npos) return FaceLiquid::Lava;
        if (upper.find("SLIME") != std::string::npos || upper.find("ACID") != std::string::npos ||
            upper.find("TOXIC") != std::string::npos || upper.find("GOO") != std::string::npos) {
            return FaceLiquid::Acid;
        }
        if (upper.find("BLOOD") != std::string::npos) return FaceLiquid::Blood;
        return FaceLiquid::Water;
    }

    // Sivi turune gore dalga, kayma, saydamlik ve parlama degerleri.
    struct LiquidParams {
        float alpha;
        float speed;       // dalga ve kayma hizi carpani
        float warp;        // dalga genligi (doku koordinati biriminde)
        float glow;        // nabiz atan ek parlaklik
        float tint[3];
        bool translucent;
    };

    const LiquidParams& GetLiquidParams(FaceLiquid type) {
        static const LiquidParams water = { 0.72f, 1.00f, 0.025f, 0.00f, { 0.85f, 0.95f, 1.00f }, true };
        static const LiquidParams acid = { 0.88f, 0.70f, 0.030f, 0.15f, { 0.90f, 1.00f, 0.70f }, true };
        static const LiquidParams lava = { 1.00f, 0.35f, 0.045f, 0.35f, { 1.00f, 0.90f, 0.80f }, false };
        static const LiquidParams blood = { 0.92f, 0.45f, 0.020f, 0.05f, { 1.00f, 0.85f, 0.85f }, true };

        switch (type) {
        case FaceLiquid::Acid:  return acid;
        case FaceLiquid::Lava:  return lava;
        case FaceLiquid::Blood: return blood;
        default:                return water;
        }
    }
}

void BSPMapRenderer::Reset() {
    for (GLuint tex : m_textureIdByMiptex) {
        if (tex != 0) glDeleteTextures(1, &tex);
    }

    m_vertices.clear();
    m_edges.clear();
    m_surfedges.clear();
    m_faces.clear();
    m_texinfos.clear();
    m_models.clear();
    m_entityText.clear();
    m_bspDir.clear();
    m_textureIdByMiptex.clear();
    m_textureSizeByMiptex.clear();
    m_isMaskedByMiptex.clear();
    m_isSkyByMiptex.clear();
    m_liquidByMiptex.clear();
    m_lightingData.clear();
    m_wads.clear();
    m_renderFacesByModel.clear();
    m_worldCells.clear();
    m_modelAABBMins.clear();
    m_modelAABBMaxs.clear();
}

template<typename T>
static std::vector<T> ReadLump(std::ifstream& file, const BSPLump& lump) {
    std::vector<T> out(lump.length / sizeof(T));
    if (!out.empty()) {
        file.seekg(lump.offset, std::ios::beg);
        file.read(reinterpret_cast<char*>(out.data()), lump.length);
    }
    return out;
}

bool BSPMapRenderer::Load(const std::string& bspPath, const std::vector<std::string>& wadSearchDirs) {
    Reset();

    std::ifstream file(bspPath, std::ios::binary);
    if (!file) {
        return false;
    }

    size_t slash = bspPath.find_last_of("/\\");
    m_bspDir = (slash == std::string::npos) ? "" : bspPath.substr(0, slash + 1);

    BSPHeader header{};
    file.read(reinterpret_cast<char*>(&header), sizeof(BSPHeader));

    {
        const BSPLump& l = header.lumps[LUMP_ENTITIES_F];
        m_entityText.assign(static_cast<size_t>(l.length), '\0');
        file.seekg(l.offset, std::ios::beg);
        file.read(m_entityText.data(), l.length);
    }

    m_vertices = ReadLump<BSPVertex_t>(file, header.lumps[LUMP_VERTEXES]);
    m_edges = ReadLump<BSPEdge_t>(file, header.lumps[LUMP_EDGES]);
    m_surfedges = ReadLump<BSPSurfEdge_t>(file, header.lumps[LUMP_SURFEDGES]);
    m_faces = ReadLump<BSPFace_t>(file, header.lumps[LUMP_FACES]);
    m_texinfos = ReadLump<BSPTexInfo_t>(file, header.lumps[LUMP_TEXINFO]);
    m_models = ReadLump<BSPModel_t>(file, header.lumps[LUMP_MODELS]);

    std::vector<uint8_t> texLumpRaw;
    {
        const BSPLump& l = header.lumps[LUMP_TEXTURES];
        texLumpRaw.resize(l.length);
        if (l.length > 0) {
            file.seekg(l.offset, std::ios::beg);
            file.read(reinterpret_cast<char*>(texLumpRaw.data()), l.length);
        }
    }

    {
        const BSPLump& l = header.lumps[LUMP_LIGHTING];
        m_lightingData.resize(l.length);
        if (l.length > 0) {
            file.seekg(l.offset, std::ios::beg);
            file.read(reinterpret_cast<char*>(m_lightingData.data()), l.length);
        }
    }

    LoadExternalWads(wadSearchDirs);
    BuildTextures(texLumpRaw);

    m_modelAABBMins.resize(m_models.size());
    m_modelAABBMaxs.resize(m_models.size());
    for (size_t i = 0; i < m_models.size(); i++) {
        ConvertAABB(m_models[i].mins, m_models[i].maxs, m_modelAABBMins[i], m_modelAABBMaxs[i]);
    }

    BuildRenderFaces();
    return true;
}

std::string BSPMapRenderer::ExtractWorldspawnWadKey() const {
    size_t pos = m_entityText.find("\"wad\"");
    if (pos == std::string::npos) return "";
    pos = m_entityText.find('"', pos + 5);
    if (pos == std::string::npos) return "";
    size_t start = pos + 1;
    size_t end = m_entityText.find('"', start);
    if (end == std::string::npos) return "";
    return m_entityText.substr(start, end - start);
}

void BSPMapRenderer::LoadExternalWads(const std::vector<std::string>& wadSearchDirs) {
    std::string wadKey = ExtractWorldspawnWadKey();
    if (wadKey.empty()) return;

    std::stringstream ss(wadKey);
    std::string token;
    while (std::getline(ss, token, ';')) {
        if (token.empty()) continue;

        size_t slash = token.find_last_of("/\\");
        std::string filename = (slash == std::string::npos) ? token : token.substr(slash + 1);

        extern VirtualFileSystem vfs;

        std::string vfsWadPath = "map/" + filename;

        std::vector<uint8_t> wadBuffer = vfs.ReadFile(vfsWadPath);

        if (!wadBuffer.empty()) {
            WadFile wad;
            if (wad.LoadFromMemory(wadBuffer)) {
                m_wads.push_back(std::move(wad));
                continue; // Başarıyla yüklendiyse sonraki WAD dosyasına geç
            }
        }

        // Eğer map/ altında bulunamazsa engine standart arama yollarını da VFS üzerinde dene
        for (const auto& dir : wadSearchDirs) {
            std::string fallbackPath = dir + filename;
            std::vector<uint8_t> fallbackBuffer = vfs.ReadFile(fallbackPath);
            if (!fallbackBuffer.empty()) {
                WadFile wad;
                if (wad.LoadFromMemory(fallbackBuffer)) {
                    m_wads.push_back(std::move(wad));
                    break;
                }
            }
        }
    }
}


void BSPMapRenderer::BuildTextures(const std::vector<uint8_t>& texLumpRaw) {
    if (texLumpRaw.size() < sizeof(int32_t)) return;

    int32_t nummiptex = 0;
    std::memcpy(&nummiptex, texLumpRaw.data(), sizeof(int32_t));

    m_textureIdByMiptex.assign(nummiptex, 0);
    m_textureSizeByMiptex.assign(nummiptex, glm::ivec2(1, 1));
    m_isMaskedByMiptex.assign(nummiptex, false);
    m_isSkyByMiptex.assign(nummiptex, false);
    m_liquidByMiptex.assign(nummiptex, FaceLiquid::None);

    const int32_t* offsets = reinterpret_cast<const int32_t*>(texLumpRaw.data() + sizeof(int32_t));

    for (int i = 0; i < nummiptex; i++) {
        if (offsets[i] < 0) continue;
        const uint8_t* miptexPtr = texLumpRaw.data() + offsets[i];

        BSPMiptex_t mt{};
        std::memcpy(&mt, miptexPtr, sizeof(BSPMiptex_t));
        std::string name(mt.name);

        m_textureSizeByMiptex[i] = glm::ivec2(mt.width, mt.height);

        // Sky ve sivi sinifi texture ADINDAN belirlenir. TEX_SPECIAL bayragi bazi
        // BSP'lerde sky disindaki yuzeylere de (orn. sivilar) konuldugu icin guvenilmezdir.
        m_isSkyByMiptex[i] = (ToUpperCopy(name) == "SKY");
        m_liquidByMiptex[i] = ClassifyLiquid(name);

        if (mt.offsets[0] != 0) {
            const uint8_t* mip0 = miptexPtr + mt.offsets[0];
            size_t mip0Size = static_cast<size_t>(mt.width) * mt.height;
            size_t mip1Size = mip0Size / 4;
            size_t mip2Size = mip0Size / 16;
            size_t mip3Size = mip0Size / 64;
            const uint8_t* paletteCountPos = mip0 + mip0Size + mip1Size + mip2Size + mip3Size;
            const uint8_t* palette = paletteCountPos + sizeof(uint16_t);

            bool colorKey = !name.empty() && name[0] == '{';
            m_isMaskedByMiptex[i] = colorKey;
            auto rgba = DecodeIndexedToRGBA(mip0, mt.width, mt.height, palette, colorKey);
            m_textureIdByMiptex[i] = CreateGLTextureFromRGBA(rgba, mt.width, mt.height);
        }
        else {
            GLuint found = 0;
            bool foundMasked = false;
            for (const auto& wad : m_wads) {
                found = wad.GetTexture(name);
                if (found != 0) {
                    foundMasked = wad.IsMasked(name);
                    break;
                }
            }
            m_textureIdByMiptex[i] = found;
            m_isMaskedByMiptex[i] = foundMasked;
        }
    }
}

void BSPMapRenderer::ComputeFaceAABB(const BSPRenderFace& rf, glm::dvec3& outMins, glm::dvec3& outMaxs) {
    outMins = glm::dvec3(DBL_MAX);
    outMaxs = glm::dvec3(-DBL_MAX);
    for (const auto& p : rf.positions) {
        if (p.x < outMins.x) outMins.x = p.x;
        if (p.y < outMins.y) outMins.y = p.y;
        if (p.z < outMins.z) outMins.z = p.z;
        if (p.x > outMaxs.x) outMaxs.x = p.x;
        if (p.y > outMaxs.y) outMaxs.y = p.y;
        if (p.z > outMaxs.z) outMaxs.z = p.z;
    }
}

int BSPMapRenderer::GetOrCreateCell(const glm::vec3& faceCenter, std::unordered_map<long long, int>& cellIndexMap) {
    int cx = static_cast<int>(std::floor(faceCenter.x / GRID_CELL_SIZE));
    int cy = static_cast<int>(std::floor(faceCenter.y / GRID_CELL_SIZE));
    int cz = static_cast<int>(std::floor(faceCenter.z / GRID_CELL_SIZE));

    long long key =
        (static_cast<long long>(cx + 100000) << 42) ^
        (static_cast<long long>(cy + 100000) << 21) ^
        (static_cast<long long>(cz + 100000));

    auto it = cellIndexMap.find(key);
    if (it != cellIndexMap.end()) return it->second;

    WorldGridCell cell;
    cell.mins = glm::dvec3(cx * GRID_CELL_SIZE, cy * GRID_CELL_SIZE, cz * GRID_CELL_SIZE);
    cell.maxs = cell.mins + glm::dvec3(GRID_CELL_SIZE);

    m_worldCells.push_back(std::move(cell));
    int idx = static_cast<int>(m_worldCells.size()) - 1;
    cellIndexMap[key] = idx;
    return idx;
}

void BSPMapRenderer::BuildRenderFaces() {
    std::unordered_map<long long, int> cellIndexMap;
    bool lightingAvailable = !m_lightingData.empty();

    for (size_t m = 0; m < m_models.size(); m++) {
        const BSPModel_t& model = m_models[m];

        for (int32_t f = model.firstface; f < model.firstface + model.numfaces; f++) {
            const BSPFace_t& face = m_faces[f];
            if (face.texinfo < 0 || face.texinfo >= static_cast<int>(m_texinfos.size())) continue;
            const BSPTexInfo_t& ti = m_texinfos[face.texinfo];
            if (ti.miptex < 0 || ti.miptex >= static_cast<int>(m_textureIdByMiptex.size())) continue;

            GLuint glTex = m_textureIdByMiptex[ti.miptex];
            glm::ivec2 texSize = m_textureSizeByMiptex[ti.miptex];

            std::vector<glm::dvec3> rawPositions;
            std::vector<double> rawS, rawT;
            double minS = DBL_MAX, maxS = -DBL_MAX, minT = DBL_MAX, maxT = -DBL_MAX;

            for (int16_t e = 0; e < face.numedges; e++) {
                BSPSurfEdge_t se = m_surfedges[face.firstedge + e];
                uint16_t vertIndex = (se >= 0) ? m_edges[se].v[0] : m_edges[-se].v[1];
                const float* raw = m_vertices[vertIndex].point;

                double s = static_cast<double>(raw[0]) * ti.vecs[0][0]
                    + static_cast<double>(raw[1]) * ti.vecs[0][1]
                    + static_cast<double>(raw[2]) * ti.vecs[0][2]
                    + ti.vecs[0][3];
                double t = static_cast<double>(raw[0]) * ti.vecs[1][0]
                    + static_cast<double>(raw[1]) * ti.vecs[1][1]
                    + static_cast<double>(raw[2]) * ti.vecs[1][2]
                    + ti.vecs[1][3];

                rawPositions.push_back(glm::dvec3(ConvertCoord(raw)));
                rawS.push_back(s);
                rawT.push_back(t);

                if (s < minS) minS = s;
                if (s > maxS) maxS = s;
                if (t < minT) minT = t;
                if (t > maxT) maxT = t;
            }

            if (rawPositions.size() < 3) continue;

            BSPRenderFace rf;
            rf.glTexture = glTex;
            rf.positions = rawPositions;
            rf.isSky = m_isSkyByMiptex[ti.miptex];
            rf.liquid = m_liquidByMiptex[ti.miptex];
            rf.isMasked = (ti.miptex < static_cast<int>(m_isMaskedByMiptex.size()))
                && m_isMaskedByMiptex[ti.miptex];

            // Merkez ve kapsayici yaricap: dinamik isigin hangi yuzeylere ulastigini hizlica bulmak icin.
            glm::dvec3 center(0.0);
            for (const auto& p : rf.positions) center += p;
            center /= static_cast<double>(rf.positions.size());
            rf.center = center;
            for (const auto& p : rf.positions) {
                rf.radius = std::max<>(rf.radius, glm::length(p - center));
            }

            // Yuzey normali: ardisik kose capraz carpimlarinin toplami (cokgen icin saglam).
            // BSP on yuzleri saat yonunde siralidir; sag-el kurali bu yuzden yuzeyin
            // ICINE dogru bir vektor verir, on yuz normali bunun tersidir.
            glm::dvec3 sum(0.0);
            for (size_t vi = 0; vi < rf.positions.size(); vi++) {
                const glm::dvec3& a = rf.positions[vi];
                const glm::dvec3& b = rf.positions[(vi + 1) % rf.positions.size()];
                sum += glm::cross(a - center, b - center);
            }
            if (glm::length(sum) > 1e-9) rf.normal = -glm::normalize(sum);

            for (size_t vi = 0; vi < rawPositions.size(); vi++) {
                rf.texcoords.push_back(glm::vec2(
                    (rawS[vi] / texSize.x),
                    (rawT[vi] / texSize.y)
                ));
            }

            // Sivi yuzeyler lightmap'siz (tam parlak) cizilir; lightmap olusturmaya gerek yok.
            bool hasLight = lightingAvailable && glTex != 0 && face.styles[0] != 255 && face.lightofs >= 0
                && rf.liquid == FaceLiquid::None;
            if (hasLight) {
                int bminS = static_cast<int>(std::floor(minS / 16.0));
                int bmaxS = static_cast<int>(std::ceil(maxS / 16.0));
                int bminT = static_cast<int>(std::floor(minT / 16.0));
                int bmaxT = static_cast<int>(std::ceil(maxT / 16.0));

                double texMinS = bminS * 16.0;
                double texMinT = bminT * 16.0;
                int lightW = (bmaxS - bminS) + 1;
                int lightH = (bmaxT - bminT) + 1;

                size_t dataSize = static_cast<size_t>(lightW) * lightH * 3;
                if (lightW > 0 && lightH > 0 &&
                    static_cast<size_t>(face.lightofs) + dataSize <= m_lightingData.size())
                {
                    const uint8_t* lmData = m_lightingData.data() + face.lightofs;
                    rf.glLightmap = CreateGLLightmapTexture(lmData, lightW, lightH);

                    for (size_t vi = 0; vi < rawPositions.size(); vi++) {
                        double lu = ((rawS[vi] - texMinS + 8.0) / (lightW * 16.0));
                        double lv = ((rawT[vi] - texMinT + 8.0) / (lightH * 16.0));
                        rf.lightUVs.push_back(glm::vec2(lu, lv));
                    }
                }
            }

            if (m == 0) {
                glm::dvec3 faceMins, faceMaxs;
                ComputeFaceAABB(rf, faceMins, faceMaxs);

                int cellIdx = GetOrCreateCell(glm::vec3(rf.center), cellIndexMap);

                glm::dvec3& cellMins = m_worldCells[cellIdx].mins;
                glm::dvec3& cellMaxs = m_worldCells[cellIdx].maxs;
                if (faceMins.x < cellMins.x) cellMins.x = faceMins.x;
                if (faceMins.y < cellMins.y) cellMins.y = faceMins.y;
                if (faceMins.z < cellMins.z) cellMins.z = faceMins.z;
                if (faceMaxs.x > cellMaxs.x) cellMaxs.x = faceMaxs.x;
                if (faceMaxs.y > cellMaxs.y) cellMaxs.y = faceMaxs.y;
                if (faceMaxs.z > cellMaxs.z) cellMaxs.z = faceMaxs.z;

                m_worldCells[cellIdx].faces.push_back(std::move(rf));
            }
            else {
                m_renderFacesByModel[static_cast<int>(m)].push_back(std::move(rf));
            }
        }
    }
}

//=========================================================
// Cizim
//=========================================================
namespace {
    constexpr int MAX_SHADER_LIGHTS = DynamicLights::MAX_SHADER_LIGHTS;

    // Dunya (opak) gecisinin dinamik isik durumu. Isik yoksa ya da shader yuklenmediyse
    // shader == nullptr kalir ve cizim eski sabit-fonksiyonlu (FFP) yolla aynen surer.
    struct WorldPassState {
        ShaderProgram* shader = nullptr;
        std::vector<DynamicLights::Light> lights; // dunya uzayinda
        bool shaderBound = false;
    };

    void EnsureShaders() {
        static bool tried = false;
        if (tried) return;
        tried = true;

        // "water" shader'i PostProcess::Init'te yuklenir; burada yalnizca dunya shader'i.
        ShaderLibrary::Load("worldlit");
    }

    void BeginOpaquePass(WorldPassState& state, bool allowLights) {
        state = WorldPassState();
        if (!allowLights) return;

        EnsureShaders();
        if (!DynamicLights::IsEnabled()) return;

        ShaderProgram* shader = ShaderLibrary::Get("worldlit");
        if (shader == nullptr) return;

        const glm::dmat4 view = renderer.GetViewMatrix();
        const glm::vec3 eye = glm::vec3(glm::inverse(view)[3]);

        state.lights = DynamicLights::GetNearest(eye);
        if (state.lights.empty()) return;

        // Isik konumlari goz uzayina cevrilir: boylece shader, brush entity
        // donusumleri veya ters matris gerektirmeden dogrudan karsilastirma yapar.
        float positions[MAX_SHADER_LIGHTS * 4] = {};
        float colors[MAX_SHADER_LIGHTS * 4] = {};
        const int count = static_cast<int>(state.lights.size());

        for (int i = 0; i < count; i++) {
            const DynamicLights::Light& light = state.lights[i];
            const glm::dvec4 eyePos = view * glm::dvec4(glm::dvec3(light.position), 1.0);

            positions[i * 4 + 0] = static_cast<float>(eyePos.x);
            positions[i * 4 + 1] = static_cast<float>(eyePos.y);
            positions[i * 4 + 2] = static_cast<float>(eyePos.z);
            positions[i * 4 + 3] = light.radius;

            colors[i * 4 + 0] = light.color.r;
            colors[i * 4 + 1] = light.color.g;
            colors[i * 4 + 2] = light.color.b;
        }

        shader->Bind();
        shader->SetInt("uDiffuse", 0);
        shader->SetInt("uLightmap", 1);
        shader->SetInt("uLightCount", count);
        shader->SetVec4Array("uLightPos", positions, MAX_SHADER_LIGHTS);
        shader->SetVec4Array("uLightColor", colors, MAX_SHADER_LIGHTS);
        ShaderProgram::Unbind();

        state.shader = shader;
    }

    void EndOpaquePass(WorldPassState& state) {
        if (state.shaderBound) {
            ShaderProgram::Unbind();
            state.shaderBound = false;
        }
    }

    bool FaceTouchedByLights(const BSPRenderFace& rf, const WorldPassState& state) {
        for (const DynamicLights::Light& light : state.lights) {
            const glm::dvec3 d = rf.center - glm::dvec3(light.position);
            const double reach = static_cast<double>(light.radius) + rf.radius;
            if (glm::dot(d, d) < reach * reach) return true;
        }
        return false;
    }

    // Yuzeyin koselerini ucgen yelpazesi olarak gonderir.
    void EmitFaceGeometry(const BSPRenderFace& rf, bool withLightmapCoords) {
        RenderStats::FrameCounters& stats = RenderStats::Counters();
        stats.drawCalls++;                                              // yuz basina bir glBegin/glEnd cifti
        stats.triangles += static_cast<int>(rf.positions.size()) - 2;   // n kose -> n-2 ucgen
        glBegin(GL_TRIANGLE_FAN); // GL_POLYGON yerine GL_TRIANGLE_FAN
        for (size_t i = 0; i < rf.positions.size(); i++) {
            if (glMultiTexCoord2f_) {
                glMultiTexCoord2f_(GL_TEXTURE0, static_cast<float>(rf.texcoords[i].x), static_cast<float>(rf.texcoords[i].y));
                if (withLightmapCoords) {
                    glMultiTexCoord2f_(GL_TEXTURE1, static_cast<float>(rf.lightUVs[i].x), static_cast<float>(rf.lightUVs[i].y));
                }
            }
            else {
                glTexCoord2d(rf.texcoords[i].x, rf.texcoords[i].y);
            }
            glVertex3d(rf.positions[i].x, rf.positions[i].y, rf.positions[i].z);
        }
        glEnd();
    }

    void DrawOpaqueFace(const BSPRenderFace& rf, WorldPassState& state) {
        if (rf.positions.size() < 3) return;
        if (rf.isSky) return;

        RenderStats::FrameCounters& stats = RenderStats::Counters();
        stats.faces++;

        // Dinamik isik: yalnizca bir isigin ulastigi yuzeyler shader ile cizilir,
        // digerleri eskisi gibi FFP ile (gorunum ayni, maliyet yok).
        const bool useShader = (state.shader != nullptr) && FaceTouchedByLights(rf, state);
        if (useShader != state.shaderBound) {
            if (useShader) state.shader->Bind();
            else ShaderProgram::Unbind();
            state.shaderBound = useShader;
            stats.shaderSwitches++;
        }

        bool hasLightmap = (rf.glTexture != 0 && rf.glLightmap != 0 && glActiveTexture_ && glMultiTexCoord2f_);

        if (glActiveTexture_) {
            glActiveTexture_(GL_TEXTURE1);
            if (hasLightmap) {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, rf.glLightmap);
                stats.textureBinds++;
                glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
                glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
                glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_PREVIOUS);
                glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB, GL_TEXTURE);
                glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE, 2.0f);
            }
            else {
                glDisable(GL_TEXTURE_2D);
            }
            glActiveTexture_(GL_TEXTURE0);
        }

        if (rf.glTexture != 0) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, rf.glTexture);
            stats.textureBinds++;
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        }
        else {
            glDisable(GL_TEXTURE_2D);
            glColor4f(1.0f, 0.0f, 1.0f, 1.0f);
        }

        if (useShader) {
            state.shader->SetInt("uHasLightmap", hasLightmap ? 1 : 0);
            glNormal3d(rf.normal.x, rf.normal.y, rf.normal.z);
        }

        bool useAlphaTest = rf.isMasked && rf.glTexture != 0;
        if (useAlphaTest) {
            glEnable(GL_ALPHA_TEST);
            glAlphaFunc(GL_GREATER, 0.5f);

            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }

        EmitFaceGeometry(rf, hasLightmap);

        if (useAlphaTest) {
            glDisable(GL_ALPHA_TEST);
            glDisable(GL_BLEND);
        }

        if (rf.glTexture == 0) {
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        }
    }

    // Sivi yuzeyler opak geometriden SONRA cizilir. water shader'i yoksa yuzeyler
    // eskisi gibi duz (kaymasiz) cizilir.
    void DrawLiquidBatch(const std::vector<const BSPRenderFace*>& faces) {
        if (faces.empty()) return;

        EnsureShaders();
        ShaderProgram* water = ShaderLibrary::Get("water");
        const float time = static_cast<float>(SDL_GetTicks()) * 0.001f;

        if (glActiveTexture_) {
            glActiveTexture_(GL_TEXTURE1);
            glDisable(GL_TEXTURE_2D);
            glActiveTexture_(GL_TEXTURE0);
        }
        glEnable(GL_TEXTURE_2D);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glDisable(GL_ALPHA_TEST);

        if (water != nullptr) {
            water->Bind();
            water->SetInt("uTexture", 0);
            water->SetFloat("uTime", time);
        }

        FaceLiquid lastType = FaceLiquid::None;

        for (const BSPRenderFace* rf : faces) {
            if (rf->glTexture == 0 || rf->positions.size() < 3) continue;

            if (water != nullptr && rf->liquid != lastType) {
                const LiquidParams& params = GetLiquidParams(rf->liquid);

                water->SetFloat("uAlpha", params.alpha);
                water->SetFloat("uSpeed", params.speed);
                water->SetFloat("uWarp", params.warp);
                water->SetFloat("uGlow", params.glow);
                water->SetVec3("uTint", params.tint[0], params.tint[1], params.tint[2]);

                if (params.translucent) {
                    glEnable(GL_BLEND);
                    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                    glDepthMask(GL_FALSE); // saydam sivi derinlige yazmaz; alttaki geometri gorunur
                }
                else {
                    glDisable(GL_BLEND);
                    glDepthMask(GL_TRUE);
                }
                lastType = rf->liquid;
            }

            glBindTexture(GL_TEXTURE_2D, rf->glTexture);
            RenderStats::Counters().textureBinds++;
            RenderStats::Counters().liquidFaces++;
            EmitFaceGeometry(*rf, false);
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        if (water != nullptr) ShaderProgram::Unbind();
    }

    void ResetLightmapUnit() {
        if (glActiveTexture_) {
            glActiveTexture_(GL_TEXTURE1);
            glDisable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, 0);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            glActiveTexture_(GL_TEXTURE0);
        }
    }
}

void BSPMapRenderer::RenderWorld() const {
    WorldPassState state;
    BeginOpaquePass(state, true);

    std::vector<const BSPRenderFace*> liquids;
    RenderStats::Counters().cellsTotal += static_cast<int>(m_worldCells.size());

    glEnable(GL_TEXTURE_2D);
    for (const auto& cell : m_worldCells) {
        RenderStats::Counters().cellsVisible++;   // gorus hacmi kirpmasi yok: hepsi cizilir
        for (const auto& rf : cell.faces) {
            if (rf.liquid != FaceLiquid::None) liquids.push_back(&rf);
            else DrawOpaqueFace(rf, state);
        }
    }
    EndOpaquePass(state);

    DrawLiquidBatch(liquids);

    glDisable(GL_TEXTURE_2D);
    ResetLightmapUnit();
}

void BSPMapRenderer::RenderWorld(const Frustum& frustum) const {
    WorldPassState state;
    BeginOpaquePass(state, true);

    std::vector<const BSPRenderFace*> liquids;
    RenderStats::Counters().cellsTotal += static_cast<int>(m_worldCells.size());

    glEnable(GL_TEXTURE_2D);
    for (const auto& cell : m_worldCells) {
        if (!frustum.IntersectsAABB(glm::dvec3(cell.mins), glm::dvec3(cell.maxs))) continue;
        RenderStats::Counters().cellsVisible++;

        for (const auto& rf : cell.faces) {
            if (rf.liquid != FaceLiquid::None) liquids.push_back(&rf);
            else DrawOpaqueFace(rf, state);
        }
    }
    EndOpaquePass(state);

    DrawLiquidBatch(liquids);

    glDisable(GL_TEXTURE_2D);
    ResetLightmapUnit();
}

void BSPMapRenderer::RenderModel(int modelIndex) const {
    auto it = m_renderFacesByModel.find(modelIndex);
    if (it == m_renderFacesByModel.end()) return;

    // Brush entity yuzeyleri dinamik isik almaz (yerel koordinatlarda); sivilari ise
    // (func_water gibi) dunya ile ayni shader'dan gecer.
    WorldPassState state;
    BeginOpaquePass(state, false);

    std::vector<const BSPRenderFace*> liquids;

    glEnable(GL_TEXTURE_2D);
    for (const auto& rf : it->second) {
        if (rf.liquid != FaceLiquid::None) liquids.push_back(&rf);
        else DrawOpaqueFace(rf, state);
    }
    EndOpaquePass(state);

    DrawLiquidBatch(liquids);

    glDisable(GL_TEXTURE_2D);
    ResetLightmapUnit();
}

int BSPMapRenderer::ParseBrushModelIndex(const std::string& modelStr) {
    if (modelStr.empty() || modelStr[0] != '*') return -1;
    return std::atoi(modelStr.c_str() + 1);
}

glm::vec3 BSPMapRenderer::ParseOriginToEngineSpace(const std::string& originStr) {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    std::istringstream ss(originStr);
    ss >> x >> y >> z;
    float p[3] = { x, y, z };
    return ConvertCoord(p);
}

void BSPMapRenderer::RenderBrushEntities(const std::vector<Entity>& entities) const {
    for (const Entity& ent : entities) {
        const std::string* modelKey = ent.Get(EntityKeys::Model);
        if (!modelKey) continue;

        int modelIndex = ParseBrushModelIndex(*modelKey);
        if (modelIndex <= 0) continue;

        glm::vec3 origin(0.0f);
        if (const std::string* originKey = ent.Get(EntityKeys::Origin)) {
            origin = ParseOriginToEngineSpace(*originKey);
        }

        glPushMatrix();
        glTranslated(static_cast<double>(origin.x), static_cast<double>(origin.y), static_cast<double>(origin.z));
        RenderModel(modelIndex);
        glPopMatrix();
    }
}

void BSPMapRenderer::RenderBrushEntities(const std::vector<Entity>& entities, const Frustum& frustum) const {
    for (const Entity& ent : entities) {
        const std::string* modelKey = ent.Get(EntityKeys::Model);
        if (!modelKey) continue;

        int modelIndex = ParseBrushModelIndex(*modelKey);
        if (modelIndex <= 0) continue;
        if (modelIndex >= static_cast<int>(m_modelAABBMins.size())) continue;

        glm::vec3 origin(0.0f);
        if (const std::string* originKey = ent.Get(EntityKeys::Origin)) {
            origin = ParseOriginToEngineSpace(*originKey);
        }

        glm::vec3 worldMins = m_modelAABBMins[modelIndex] + origin;
        glm::vec3 worldMaxs = m_modelAABBMaxs[modelIndex] + origin;

        if (!frustum.IntersectsAABB(glm::dvec3(worldMins), glm::dvec3(worldMaxs))) continue;
        RenderStats::Counters().brushModelsDrawn++;

        glPushMatrix();
        glTranslated(static_cast<double>(origin.x), static_cast<double>(origin.y), static_cast<double>(origin.z));
        RenderModel(modelIndex);
        glPopMatrix();
    }
}

template<typename T>
static std::vector<T> ReadLumpFromMemory(const std::vector<uint8_t>& buffer, const BSPLump& lump) {
    std::vector<T> out(lump.length / sizeof(T));
    if (!out.empty() && (lump.offset + lump.length <= buffer.size())) {
        std::memcpy(out.data(), buffer.data() + lump.offset, lump.length);
    }
    return out;
}

bool BSPMapRenderer::LoadFromMemory(const std::vector<uint8_t>& bspData) {
    Reset();

    if (bspData.size() < sizeof(BSPHeader)) {
        return false;
    }

    // WAD arama klasörleri varsayılan olarak Engine standartlarına göre set edilir
    std::vector<std::string> wadSearchDirs = { "", "map/", "wads/", "textures/" };
    m_bspDir = ""; // Bellekten yüklendiği için spesifik bir dosya dizini yok

    BSPHeader header{};
    std::memcpy(&header, bspData.data(), sizeof(BSPHeader));

    {
        const BSPLump& l = header.lumps[LUMP_ENTITIES_F];
        if (l.offset + l.length > bspData.size()) return false;
        m_entityText.assign(reinterpret_cast<const char*>(bspData.data() + l.offset), static_cast<size_t>(l.length));
    }

    m_vertices = ReadLumpFromMemory<BSPVertex_t>(bspData, header.lumps[LUMP_VERTEXES]);
    m_edges = ReadLumpFromMemory<BSPEdge_t>(bspData, header.lumps[LUMP_EDGES]);
    m_surfedges = ReadLumpFromMemory<BSPSurfEdge_t>(bspData, header.lumps[LUMP_SURFEDGES]);
    m_faces = ReadLumpFromMemory<BSPFace_t>(bspData, header.lumps[LUMP_FACES]);
    m_texinfos = ReadLumpFromMemory<BSPTexInfo_t>(bspData, header.lumps[LUMP_TEXINFO]);
    m_models = ReadLumpFromMemory<BSPModel_t>(bspData, header.lumps[LUMP_MODELS]);

    std::vector<uint8_t> texLumpRaw;
    {
        const BSPLump& l = header.lumps[LUMP_TEXTURES];
        if (l.length > 0 && l.offset + l.length <= bspData.size()) {
            texLumpRaw.resize(l.length);
            std::memcpy(texLumpRaw.data(), bspData.data() + l.offset, l.length);
        }
    }

    {
        const BSPLump& l = header.lumps[LUMP_LIGHTING];
        if (l.length > 0 && l.offset + l.length <= bspData.size()) {
            m_lightingData.resize(l.length);
            std::memcpy(m_lightingData.data(), bspData.data() + l.offset, l.length);
        }
    }

    LoadExternalWads(wadSearchDirs);
    BuildTextures(texLumpRaw);

    m_modelAABBMins.resize(m_models.size());
    m_modelAABBMaxs.resize(m_models.size());
    for (size_t i = 0; i < m_models.size(); i++) {
        ConvertAABB(m_models[i].mins, m_models[i].maxs, m_modelAABBMins[i], m_modelAABBMaxs[i]);
    }

    BuildRenderFaces();
    return true;
}