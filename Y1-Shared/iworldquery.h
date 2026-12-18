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
#include <glm/glm.hpp>

// BSPMap.h icindeki TraceResult tanimi buraya tasinir; BSPMap.h bu basligi
// include eder.
struct TraceResult {
    bool startSolid = false;
    bool allSolid = true;
    bool inOpen = false;
    bool inWater = false;
    float fraction = 1.0f;
    glm::vec3 endPos{ 0.0f };
    glm::vec3 planeNormal{ 0.0f, 1.0f, 0.0f };
};

#define WORLD_QUERY_INTERFACE_VERSION "WorldQuery002"

// Yuklu haritaya collision ve entity sorgulari. Exe (ve dedicated exe) kendi
// BSPMap'ini bu arayuzle sarip DLL'lere verir. Entity verisi std::map yerine
// duz C erisimiyle sunulur; donen pointer'lar harita degisene kadar gecerlidir.
class IWorldQuery {
public:
    virtual bool IsLoaded() const = 0;
    virtual const char* GetMapName() const = 0;

    virtual TraceResult TraceLine(const glm::vec3& start, const glm::vec3& end, int hullIndex) const = 0;
    virtual glm::vec3 SlideMove(const glm::vec3& start, const glm::vec3& end, int hullIndex) const = 0;
    virtual bool IsPointSolid(const glm::vec3& position, int hullIndex) const = 0;

    virtual int GetEntityCount() const = 0;
    // Anahtar yoksa nullptr doner.
    virtual const char* GetEntityKeyValue(int entityIndex, const char* key) const = 0;

    // Bir brush modelinin (entity'lerin "*N" modelleri) motor uzayindaki sinir kutusu.
    // Bilinmiyorsa false doner.
    virtual bool GetBrushModelBounds(int modelIndex, glm::vec3* outMins, glm::vec3* outMaxs) const {
        (void)modelIndex; (void)outMins; (void)outMaxs;
        return false;
    }
};