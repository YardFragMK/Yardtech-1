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

#include "YLVCollision.h"

#include <utility>

namespace ylv {

    bool Collision::Build(const LoadedMap& map, std::string& error) {
        Clear();

        // Yapisal denetim: dosya ValidateMapData'dan gecmis olsa da bu sinif kendi indekslerine guvenmez
        // (LoadedMap baska bir kaynaktan, dogrulanmadan gelmis olabilir).
        for (const BrushSide& side : map.brushSides) {
            if (side.plane >= map.planes.size()) { error = "brush yuzu gecersiz duzlem indeksine bakiyor"; return false; }
        }
        for (const Brush& brush : map.brushes) {
            if (static_cast<uint64_t>(brush.firstSide) + brush.sideCount > map.brushSides.size()) { error = "brush yuz araligi tasiyor"; return false; }
        }
        for (const BvhNode& node : map.bvh) {
            if (node.count > 0 && static_cast<uint64_t>(node.leftFirst) + node.count > map.brushes.size()) { error = "BVH yapragi brush araligini asiyor"; return false; }
        }

        // Her modelin BVH'si: cocuklar ebeveynden buyuk indeksli (dongu yok), derinlik sinirli, aralik icinde.
        for (const Model& model : map.models) {
            if (model.brushCount == 0) continue;
            if (model.bvhRoot >= map.bvh.size()) { error = "model BVH koku gecersiz"; return false; }
            if (static_cast<uint64_t>(model.firstBrush) + model.brushCount > map.brushes.size()) { error = "model brush araligi tasiyor"; return false; }

            std::vector<std::pair<uint32_t, int>> stack;
            stack.emplace_back(model.bvhRoot, 0);
            while (!stack.empty()) {
                const std::pair<uint32_t, int> current = stack.back();
                stack.pop_back();
                if (current.second > kMaxBvhDepth) { error = "BVH cok derin (en cok " + std::to_string(kMaxBvhDepth) + ")"; return false; }

                const BvhNode& node = map.bvh[current.first];
                if (node.count > 0) continue;

                const uint64_t left = node.leftFirst;
                if (left <= current.first || left + 1 >= map.bvh.size()) { error = "BVH cocuk indeksi gecersiz"; return false; }
                stack.emplace_back(static_cast<uint32_t>(left), current.second + 1);
                stack.emplace_back(static_cast<uint32_t>(left + 1), current.second + 1);
            }
        }

        m_planes.reserve(map.planes.size());
        for (const Plane& plane : map.planes) {
            m_planes.push_back(StoredPlane{ glm::vec3(plane.normal[0], plane.normal[1], plane.normal[2]), plane.dist });
        }
        m_sidePlane.reserve(map.brushSides.size());
        for (const BrushSide& side : map.brushSides) m_sidePlane.push_back(side.plane);

        m_brushes = map.brushes;
        m_bvh = map.bvh;
        m_models = map.models;
        return true;
    }

    void Collision::Clear() {
        m_planes.clear();
        m_sidePlane.clear();
        m_brushes.clear();
        m_bvh.clear();
        m_models.clear();
    }

    template <typename Visitor>
    void Collision::QueryBvh(const Model& model, const glm::vec3& queryMin, const glm::vec3& queryMax, Visitor&& visit) const {
        if (model.brushCount == 0) return;

        // Build, derinligi kMaxBvhDepth ile sinirladi: yigin, en kotu durumda derinlik + 1 oge tutar.
        uint32_t stack[kMaxBvhDepth + 2];
        int top = 0;
        stack[top++] = model.bvhRoot;

        while (top > 0) {
            const BvhNode& node = m_bvh[stack[--top]];

            if (node.maxs[0] < queryMin.x || node.mins[0] > queryMax.x
                || node.maxs[1] < queryMin.y || node.mins[1] > queryMax.y
                || node.maxs[2] < queryMin.z || node.mins[2] > queryMax.z) {
                continue;
            }

            if (node.count > 0) {
                for (uint32_t i = 0; i < node.count; ++i) visit(node.leftFirst + i);
            }
            else {
                stack[top++] = node.leftFirst + 1;
                stack[top++] = node.leftFirst;
            }
        }
    }

    void Collision::TraceThroughBrush(const Brush& brush, int brushIndex, const glm::vec3& start, const glm::vec3& end,
        const glm::vec3& mins, const glm::vec3& maxs, BoxTraceResult& result) const {

        if (brush.sideCount == 0) return;

        float enterFraction = -1.0f;
        float leaveFraction = 1.0f;
        const StoredPlane* clipPlane = nullptr;
        bool startOut = false;      // baslangic, en az bir genisletilmis duzlemin onunde
        bool getOut = false;        // bitis, en az bir genisletilmis duzlemin onunde

        for (uint32_t i = 0; i < brush.sideCount; ++i) {
            const StoredPlane& plane = m_planes[m_sidePlane[brush.firstSide + i]];

            // Duzlemi kutu kadar disari iter: kutunun duzleme EN YAKIN kosesi icin bir nokta izlemesi yapilir.
            const glm::vec3 corner(
                plane.normal.x < 0.0f ? maxs.x : mins.x,
                plane.normal.y < 0.0f ? maxs.y : mins.y,
                plane.normal.z < 0.0f ? maxs.z : mins.z);
            const float expandedDist = plane.dist - glm::dot(corner, plane.normal);

            const float d1 = glm::dot(start, plane.normal) - expandedDist;
            const float d2 = glm::dot(end, plane.normal) - expandedDist;

            if (d2 > 0.0f) getOut = true;
            if (d1 > 0.0f) startOut = true;

            // Hareketin tamami bu duzlemin onunde: brush'a hic degmez.
            if (d1 > 0.0f && (d2 >= kSurfaceClipEpsilon || d2 >= d1)) return;

            // Hareketin tamami duzlemin arkasinda: bu duzlem kesisimi daraltmaz.
            if (d1 <= 0.0f && d2 <= 0.0f) continue;

            if (d1 > d2) {   // brush'a giriyor
                const float fraction = (d1 - kSurfaceClipEpsilon) / (d1 - d2);
                if (fraction > enterFraction) {
                    enterFraction = fraction;
                    clipPlane = &plane;
                }
            }
            else {           // brush'tan cikiyor
                const float fraction = (d1 + kSurfaceClipEpsilon) / (d1 - d2);
                if (fraction < leaveFraction) leaveFraction = fraction;
            }
        }

        if (!startOut) {
            result.startSolid = true;
            if (!getOut) result.allSolid = true;
            return;
        }

        if (enterFraction < leaveFraction && enterFraction > -1.0f && enterFraction < result.fraction) {
            if (enterFraction < 0.0f) enterFraction = 0.0f;
            result.fraction = enterFraction;
            result.normal = clipPlane->normal;
            result.contents = brush.contents;
            result.brush = brushIndex;
        }
    }

    BoxTraceResult Collision::TraceBox(uint32_t modelIndex, const glm::vec3& start, const glm::vec3& end,
        const glm::vec3& mins, const glm::vec3& maxs, uint32_t contentsMask, const glm::vec3& modelOffset) const {

        BoxTraceResult result;
        if (modelIndex >= m_models.size()) return result;
        const Model& model = m_models[modelIndex];
        if (model.brushCount == 0) return result;

        const glm::vec3 localStart = start - modelOffset;
        const glm::vec3 localEnd = end - modelOffset;

        // Taranan hacmin sinir kutusu (1 birim pay): BVH ve brush sinir kutusu on elemesi icin.
        const glm::vec3 sweepMin = glm::min(localStart, localEnd) + mins - glm::vec3(1.0f);
        const glm::vec3 sweepMax = glm::max(localStart, localEnd) + maxs + glm::vec3(1.0f);

        QueryBvh(model, sweepMin, sweepMax, [&](uint32_t brushIndex) {
            const Brush& brush = m_brushes[brushIndex];
            if ((brush.contents & contentsMask) == 0) return;
            if (brush.maxs[0] < sweepMin.x || brush.mins[0] > sweepMax.x
                || brush.maxs[1] < sweepMin.y || brush.mins[1] > sweepMax.y
                || brush.maxs[2] < sweepMin.z || brush.mins[2] > sweepMax.z) {
                return;
            }
            TraceThroughBrush(brush, static_cast<int>(brushIndex), localStart, localEnd, mins, maxs, result);
            });

        // Baslangic ve bitis kutusu ayni katinin icinde: hicbir yone hareket yok.
        if (result.allSolid) result.fraction = 0.0f;
        return result;
    }

    uint32_t Collision::PointContents(uint32_t modelIndex, const glm::vec3& point, const glm::vec3& modelOffset) const {
        if (modelIndex >= m_models.size()) return 0;
        const Model& model = m_models[modelIndex];

        const glm::vec3 local = point - modelOffset;
        uint32_t contents = 0;

        QueryBvh(model, local, local, [&](uint32_t brushIndex) {
            const Brush& brush = m_brushes[brushIndex];
            if (local.x < brush.mins[0] || local.x > brush.maxs[0]
                || local.y < brush.mins[1] || local.y > brush.maxs[1]
                || local.z < brush.mins[2] || local.z > brush.maxs[2]) {
                return;
            }

            for (uint32_t i = 0; i < brush.sideCount; ++i) {
                const StoredPlane& plane = m_planes[m_sidePlane[brush.firstSide + i]];
                if (glm::dot(local, plane.normal) - plane.dist > 0.0f) return;   // brush'in disinda
            }
            contents |= brush.contents;
            });
        return contents;
    }

}  // namespace ylv
