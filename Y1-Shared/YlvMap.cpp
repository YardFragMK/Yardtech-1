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

#include "YlvMap.h"

#include <cmath>
#include <cstdlib>
#include <set>

namespace {

    // Motor uzayi (Y yukari) <-> yazarlik uzayi (Z yukari): BSPMap::ConvertToBSP / ConvertToEngine ile ayni.
    glm::vec3 ToAuthoring(const glm::vec3& engine) { return glm::vec3(engine.x, -engine.z, engine.y); }
    glm::vec3 ToEngine(const glm::vec3& authoring) { return glm::vec3(authoring.x, authoring.z, -authoring.y); }

    // Oyuncu kutulari (yazarlik uzayi, merkeze gore yari boyutlar). GoldSrc hull 1/2/3 ile ayni.
    constexpr float kHullStandHalfXY = 16.0f;     // ayakta: yatay yari boyut (birim)
    constexpr float kHullStandHalfZ = 36.0f;      // ayakta: dikey yari boyut (birim)
    constexpr float kHullLargeHalf = 32.0f;       // buyuk (hull 2): her eksende yari boyut (birim)
    constexpr float kHullCrouchHalfZ = 18.0f;     // comelme: dikey yari boyut (birim)

    struct HullBox {
        glm::vec3 mins;
        glm::vec3 maxs;
        uint32_t mask;      // hangi brush icerikleri bu kutuyu durdurur
    };

    HullBox HullForIndex(int hullIndex) {
        const uint32_t pointMask = ylv::kContentsSolid;                                  // nokta (mermi, isin): yalnizca katı
        const uint32_t playerMask = ylv::kContentsSolid | ylv::kContentsPlayerClip;      // oyuncu kutulari: katı + oyuncu clip

        switch (hullIndex) {
        case 0: return { glm::vec3(0.0f), glm::vec3(0.0f), pointMask };
        case 2: return { glm::vec3(-kHullLargeHalf), glm::vec3(kHullLargeHalf), playerMask };
        case 3: return { glm::vec3(-kHullStandHalfXY, -kHullStandHalfXY, -kHullCrouchHalfZ), glm::vec3(kHullStandHalfXY, kHullStandHalfXY, kHullCrouchHalfZ), playerMask };
        default: return { glm::vec3(-kHullStandHalfXY, -kHullStandHalfXY, -kHullStandHalfZ), glm::vec3(kHullStandHalfXY, kHullStandHalfXY, kHullStandHalfZ), playerMask };
        }
    }

    // Izlemeye katilmayan brush entity siniflari (BSP30 yoluyla ayni kural).
    bool IsNonSolidBrushClass(const std::string& classname) {
        return classname == "func_illusionary" || classname.rfind("trigger_", 0) == 0;
    }

    glm::vec3 ClipVelocity(const glm::vec3& in, const glm::vec3& normal, float overbounce) {
        const float backoff = glm::dot(in, normal) * overbounce;
        const glm::vec3 out = in - normal * backoff;
        if (glm::length(out) < 0.001f) return glm::vec3(0.0f);
        return out;
    }

}  // namespace

void YlvMap::Reset() {
    m_collision.Clear();
    m_entities.clear();
    m_solidModels.clear();
    m_skyName.clear();
    m_loaded = false;
}

bool YlvMap::Fail(const std::string& message) {
    Reset();
    m_lastError = message;
    return false;
}

bool YlvMap::LoadFromMemory(const std::vector<uint8_t>& data) {
    Reset();
    m_lastError.clear();

    ylv::LoadOptions options;
    options.codec = m_codec;

    std::string error;
    ylv::File file;
    if (!file.LoadFromMemory(data, options, error)) return Fail(error);

    ylv::LoadedMap map;
    if (!ylv::LoadMapData(file, map, error)) return Fail(error);
    if (!m_collision.Build(map, error)) return Fail(error);

    m_entities = ParseEntities(map.entities);

    std::set<uint32_t> seenModels;
    for (const Entity& entity : m_entities) {
        if (entity.Is(EntityClassnames::Worldspawn)) {
            if (const std::string* sky = entity.Get("skyname")) m_skyName = *sky;
            continue;
        }

        // "model" "*N": brush entity. Dunya modeli (0) degil, dosyada var olan ve tekrarlanmayan modeller.
        const std::string* modelKey = entity.Get(EntityKeys::Model);
        if (modelKey == nullptr || modelKey->size() < 2 || (*modelKey)[0] != '*') continue;
        const long modelIndex = std::strtol(modelKey->c_str() + 1, nullptr, 10);
        if (modelIndex <= 0 || modelIndex >= static_cast<long>(m_collision.ModelCount())) continue;
        if (!seenModels.insert(static_cast<uint32_t>(modelIndex)).second) continue;

        const std::string* classname = entity.Get(EntityKeys::Classname);
        if (classname != nullptr && IsNonSolidBrushClass(*classname)) continue;

        const ylv::Model& model = m_collision.GetModel(static_cast<uint32_t>(modelIndex));
        SolidModel solid;
        solid.model = static_cast<uint32_t>(modelIndex);
        solid.offset = glm::vec3(model.origin[0], model.origin[1], model.origin[2]);
        m_solidModels.push_back(solid);
    }

    m_loaded = true;
    return true;
}

TraceResult YlvMap::TraceLine(const glm::vec3& start, const glm::vec3& end, int hullIndex) const {
    TraceResult out;
    out.fraction = 1.0f;
    out.endPos = end;
    out.allSolid = false;
    out.planeNormal = glm::vec3(0.0f, 1.0f, 0.0f);
    if (!m_loaded) return out;

    const HullBox hull = HullForIndex(hullIndex);
    const glm::vec3 a = ToAuthoring(start);
    const glm::vec3 b = ToAuthoring(end);

    ylv::BoxTraceResult best = m_collision.TraceBox(0, a, b, hull.mins, hull.maxs, hull.mask);

    for (const SolidModel& solid : m_solidModels) {
        const ylv::BoxTraceResult result = m_collision.TraceBox(solid.model, a, b, hull.mins, hull.maxs, hull.mask, solid.offset);
        best.startSolid = best.startSolid || result.startSolid;
        best.allSolid = best.allSolid || result.allSolid;
        if (result.fraction < best.fraction) {
            best.fraction = result.fraction;
            best.normal = result.normal;
            best.contents = result.contents;
            best.brush = result.brush;
        }
    }

    out.fraction = best.fraction;
    out.startSolid = best.startSolid;
    out.allSolid = best.allSolid;
    if (best.fraction < 1.0f) {
        out.endPos = start + (end - start) * best.fraction;
        out.planeNormal = ToEngine(best.normal);
    }

    const uint32_t startContents = m_collision.PointContents(0, a);
    out.inWater = (startContents & (ylv::kContentsWater | ylv::kContentsSlime | ylv::kContentsLava)) != 0;
    out.inOpen = !out.startSolid && !out.inWater;
    return out;
}

glm::vec3 YlvMap::SlideMove(const glm::vec3& start, const glm::vec3& end, int hullIndex) const {
    glm::vec3 current = start;
    const glm::vec3 remaining = end - start;

    if (glm::length(remaining) < 0.0001f) return start;

    // Hareket alt adimlara bolunur: tek adimda ince duvarlarin icinden gecilmesin.
    const float kMaxStep = 64.0f;
    const int kMaxSubSteps = 8;
    const int kMaxBumps = 4;

    const float totalLength = glm::length(remaining);
    int subSteps = static_cast<int>(std::ceil(totalLength / kMaxStep));
    if (subSteps < 1) subSteps = 1;
    if (subSteps > kMaxSubSteps) subSteps = kMaxSubSteps;

    const glm::vec3 stepVector = remaining / static_cast<float>(subSteps);

    std::vector<glm::vec3> planeNormals;
    planeNormals.reserve(kMaxBumps);

    for (int step = 0; step < subSteps; ++step) {
        glm::vec3 stepRemaining = stepVector;
        planeNormals.clear();

        for (int bump = 0; bump < kMaxBumps; ++bump) {
            if (glm::length(stepRemaining) < 0.0001f) break;

            const glm::vec3 target = current + stepRemaining;
            const TraceResult trace = TraceLine(current, target, hullIndex);

            if (trace.fraction >= 1.0f) {
                current = target;
                break;
            }

            const glm::vec3 unresolved = target - trace.endPos;
            current = trace.endPos;
            planeNormals.push_back(trace.planeNormal);

            // Kalan hareket, o ana kadar carpilan tum yuzeylerin duzleminden temizlenir (kose/oluk).
            glm::vec3 clipped = unresolved;
            for (const glm::vec3& normal : planeNormals) clipped = ClipVelocity(clipped, normal, 1.0f);
            stepRemaining = clipped;

            // Hareket tamamen ters yone donduyse dur.
            if (glm::dot(stepRemaining, stepVector) < 0.0f) {
                stepRemaining = glm::vec3(0.0f);
                break;
            }
        }
    }
    return current;
}

bool YlvMap::IsPointSolid(const glm::vec3& enginePos, int hullIndex) const {
    if (!m_loaded) return false;

    const HullBox hull = HullForIndex(hullIndex);
    const glm::vec3 p = ToAuthoring(enginePos);
    return m_collision.TraceBox(0, p, p, hull.mins, hull.maxs, hull.mask).startSolid;
}

int YlvMap::GetLiquidAt(const glm::vec3& enginePos) const {
    if (!m_loaded) return LIQUID_NONE;

    const uint32_t contents = m_collision.PointContents(0, ToAuthoring(enginePos));
    if (contents & ylv::kContentsLava) return LIQUID_LAVA;
    if (contents & ylv::kContentsSlime) return LIQUID_SLIME;
    if (contents & ylv::kContentsWater) return LIQUID_WATER;
    return LIQUID_NONE;
}

bool YlvMap::GetModelBounds(int modelIndex, glm::vec3* outMins, glm::vec3* outMaxs) const {
    if (!m_loaded || outMins == nullptr || outMaxs == nullptr) return false;
    if (modelIndex < 0 || static_cast<uint32_t>(modelIndex) >= m_collision.ModelCount()) return false;

    // Model-yerel kutu + dosyadaki origin = dunya kutusu; sonra motor uzayina cevrilir. Eksen degisiminde
    // min/max yer degistirir (BSPMap::GetModelBounds ile ayni).
    const ylv::Model& model = m_collision.GetModel(static_cast<uint32_t>(modelIndex));
    const glm::vec3 origin(model.origin[0], model.origin[1], model.origin[2]);
    const glm::vec3 mins = glm::vec3(model.mins[0], model.mins[1], model.mins[2]) + origin;
    const glm::vec3 maxs = glm::vec3(model.maxs[0], model.maxs[1], model.maxs[2]) + origin;

    *outMins = glm::vec3(mins.x, mins.z, -maxs.y);
    *outMaxs = glm::vec3(maxs.x, maxs.z, -mins.y);
    return true;
}
