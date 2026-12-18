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
#include <glm/glm.hpp>
#include "BSPFormat.h"
#include "ICollisionWorld.h"

// Yalnizca collision ve entity verisiyle ilgilenen, hicbir grafik API'sine
// (OpenGL, Direct3D vb.) bagimliligi olmayan BSP30 okuyucu. ICollisionWorld'un BSP30
// gerceklestirmesidir; hem sunucunun yetkili fizik simulasyonunda hem istemcinin
// tahmininde kullanilir. Gorsel verilerle (texture, lightmap, gorunum) ilgili her sey
// ayri bir sinifta (istemci tarafinda) yasar.
class BSPMap : public ICollisionWorld {
public:
    bool Load(const std::string& bspPath);
    bool LoadFromMemory(const std::vector<uint8_t>& bspData) override;

    // hullIndex 0: nokta hull'u (dugum + yaprak agacindan kurulur), 1..3: clipnode hull'lari.
    TraceResult TraceLine(const glm::vec3& start, const glm::vec3& end, int hullIndex = 1) const override;
    glm::vec3 SlideMove(const glm::vec3& start, const glm::vec3& end, int hullIndex = 1) const override;
    bool IsPointSolid(const glm::vec3& enginePos, int hullIndex) const override;

    // Noktanin worldspawn icindeki sivi hacminde olup olmadigini dondurur
    // (LiquidKind). Brush entity'ler (func_water vb.) dahil degildir.
    int GetLiquidAt(const glm::vec3& enginePos) const override;

    const std::vector<Entity>& GetEntities() const override { return m_entities; }
    const std::string& GetSkyName() const override { return m_skyName; }

    static glm::vec3 ParseOriginToEngineSpace(const std::string& originStr);

    // Brush modelinin motor uzayindaki sinir kutusu (tetikleyici hacimleri icin).
    bool GetModelBounds(int index, glm::vec3* outMins, glm::vec3* outMaxs) const override;

private:
    std::vector<BSPModel_t> m_models;
    std::vector<Entity> m_entities;
    std::vector<BSPPlane_t> m_planes;
    std::vector<BSPClipNode_t> m_clipnodes;
    std::vector<BSPClipNode_t> m_hull0Nodes; // nokta hull'u: dugumlerden, yaprak icerikleriyle kurulur
    std::string m_skyName;

    static glm::vec3 ConvertCoord(const float p[3]) {
        return glm::vec3(p[0], p[2], -p[1]);
    }
    static glm::vec3 ConvertToEngine(const glm::vec3& bsp) {
        return glm::vec3(bsp.x, bsp.z, -bsp.y);
    }
    static glm::vec3 ConvertToBSP(const glm::vec3& engineSpace) {
        return glm::vec3(engineSpace.x, -engineSpace.z, engineSpace.y);
    }

    static int ParseBrushModelIndex(const std::string& modelStr);

    int HullPointContents(const std::vector<BSPClipNode_t>& nodes, int num, const glm::vec3& p) const;
    bool RecursiveHullCheck(const std::vector<BSPClipNode_t>& nodes, int rootNode, int num, float p1f, float p2f,
        const glm::vec3& p1, const glm::vec3& p2, TraceResult& trace) const;
    TraceResult TraceHull(const std::vector<BSPClipNode_t>& nodes, int headnode,
        const glm::vec3& start, const glm::vec3& end) const;

    void Reset();
};

extern BSPMap g_Map;