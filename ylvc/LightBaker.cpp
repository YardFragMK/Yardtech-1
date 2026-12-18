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

#include "LightBaker.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>

namespace ylvc {
namespace {

constexpr uint32_t kMaxPageSize = 8192;           // YLVFile.cpp'deki sayfa boyutu siniri ile ayni
constexpr uint32_t kMinPageSize = 256;            // otomatik sayfa boyutu aramasinin baslangici (piksel)
constexpr double kInsideTolerance = 1e-9;         // cokgen ici testinde sayisal tolerans (birim^2)

// Normale dik iki eksen: (right, up, normal) sag-el bir cerceve (Geometry.cpp ile ayni kurulum).
void PlaneBasis(const glm::dvec3& normal, glm::dvec3& right, glm::dvec3& up) {
    const glm::dvec3 absNormal = glm::abs(normal);
    glm::dvec3 reference(0.0, 0.0, 1.0);
    if (absNormal.x <= absNormal.y && absNormal.x <= absNormal.z) reference = glm::dvec3(1.0, 0.0, 0.0);
    else if (absNormal.y <= absNormal.z) reference = glm::dvec3(0.0, 1.0, 0.0);

    right = glm::normalize(glm::cross(reference, normal));
    up = glm::cross(normal, right);
}

// Konveks, CCW cokgen icindeyse noktayi, disindaysa cokgenin en yakin noktasini dondurur.
// Kenara dusen ornekler karanlik kalmasin diye luxel merkezleri cokgenin icine cekilir.
glm::dvec2 ClampToPolygon(const std::vector<glm::dvec2>& polygon, const glm::dvec2& point) {
    const size_t count = polygon.size();
    if (count < 3) return point;

    bool inside = true;
    for (size_t i = 0; i < count && inside; ++i) {
        const glm::dvec2& a = polygon[i];
        const glm::dvec2& b = polygon[(i + 1) % count];
        const double cross = (b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x);
        if (cross < -kInsideTolerance) inside = false;
    }
    if (inside) return point;

    glm::dvec2 best = polygon[0];
    double bestDistance = 1.0e300;
    for (size_t i = 0; i < count; ++i) {
        const glm::dvec2& a = polygon[i];
        const glm::dvec2& b = polygon[(i + 1) % count];
        const glm::dvec2 edge = b - a;
        const double lengthSquared = glm::dot(edge, edge);
        const double t = (lengthSquared > 0.0) ? std::max(0.0, std::min(1.0, glm::dot(point - a, edge) / lengthSquared)) : 0.0;
        const glm::dvec2 candidate = a + edge * t;
        const double distance = glm::dot(point - candidate, point - candidate);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = candidate;
        }
    }
    return best;
}

// Isin, hicbir katiya (kContentsSolid) carpmadan ucuna ulasiyor mu?
bool Visible(const ylv::Collision& collision, const glm::dvec3& from, const glm::dvec3& to) {
    const ylv::BoxTraceResult trace = collision.TraceBox(0, glm::vec3(from), glm::vec3(to), glm::vec3(0.0f), glm::vec3(0.0f), ylv::kContentsSolid);
    return trace.fraction >= 1.0f && !trace.startSolid;
}

// Bir noktadaki toplam isik (1.0 = dokunun kendi rengi).
glm::dvec3 Shade(const glm::dvec3& point, const glm::dvec3& normal, const LightSetup& lights,
    const ylv::Collision& collision, uint64_t& rays) {

    glm::dvec3 total = lights.ambient;

    for (const PointLight& light : lights.points) {
        const glm::dvec3 delta = light.position - point;
        const double distance = glm::length(delta);
        if (distance < 1e-6) continue;

        const double cosine = glm::dot(normal, delta / distance);
        if (cosine <= 0.0) continue;                              // yuzun arkasinda

        const double ratio = (light.intensity * kPointLightFullBrightFactor) / std::max(distance, kMinLightDistance);
        const glm::dvec3 contribution = light.color * (ratio * ratio * cosine);
        if (std::max(contribution.x, std::max(contribution.y, contribution.z)) < kNegligibleLight) continue;

        ++rays;
        if (Visible(collision, point, light.position)) total += contribution;
    }

    if (lights.sun.enabled) {
        const double cosine = glm::dot(normal, lights.sun.towardSun);
        if (cosine > 0.0) {
            const glm::dvec3 contribution = lights.sun.color * (lights.sun.intensity * cosine);
            if (std::max(contribution.x, std::max(contribution.y, contribution.z)) >= kNegligibleLight) {
                ++rays;
                if (Visible(collision, point, point + lights.sun.towardSun * kSunRayLength)) total += contribution;
            }
        }
    }
    return total;
}

uint8_t ToByte(double value) {
    return static_cast<uint8_t>(std::max(0.0, std::min(255.0, std::floor(value * kLightmapOne + 0.5))));
}

struct Pending {
    size_t polygon = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgb;       // width * height * 3
    uint32_t page = 0;
    uint32_t rectX = 0;             // gutter dahil dikdortgenin sol-ust kosesi
    uint32_t rectY = 0;
};

// Raf (shelf) paketleyici sayfasi.
struct Shelf {
    uint32_t y = 0;
    uint32_t height = 0;
    uint32_t cursorX = 0;
};
struct Page {
    std::vector<Shelf> shelves;
    uint32_t nextShelfY = 0;
};

// Dikdortgenleri (gutter dahil) verilen kenarli sayfalara paketler; yerlesimi pending'e yazar, sayfa sayisini dondurur.
// Siralama: yukseklige gore azalan, esitlikte genislik, sonra yuz sirasi (deterministik).
uint32_t PackRects(std::vector<Pending>& pending, const std::vector<size_t>& order, uint32_t pageSize) {
    std::vector<Page> pages;

    for (size_t index : order) {
        Pending& item = pending[index];
        const uint32_t rectWidth = item.width + 2 * kLightmapGutter;
        const uint32_t rectHeight = item.height + 2 * kLightmapGutter;

        bool placed = false;
        for (size_t pageIndex = 0; pageIndex < pages.size() && !placed; ++pageIndex) {
            Page& page = pages[pageIndex];

            for (Shelf& shelf : page.shelves) {
                if (shelf.height >= rectHeight && shelf.cursorX + rectWidth <= pageSize) {
                    item.page = static_cast<uint32_t>(pageIndex);
                    item.rectX = shelf.cursorX;
                    item.rectY = shelf.y;
                    shelf.cursorX += rectWidth;
                    placed = true;
                    break;
                }
            }
            if (placed) break;

            if (page.nextShelfY + rectHeight <= pageSize) {
                Shelf shelf;
                shelf.y = page.nextShelfY;
                shelf.height = rectHeight;
                shelf.cursorX = rectWidth;
                item.page = static_cast<uint32_t>(pageIndex);
                item.rectX = 0;
                item.rectY = shelf.y;
                page.nextShelfY += rectHeight;
                page.shelves.push_back(shelf);
                placed = true;
            }
        }

        if (!placed) {
            Page page;
            Shelf shelf;
            shelf.y = 0;
            shelf.height = rectHeight;
            shelf.cursorX = rectWidth;
            page.nextShelfY = rectHeight;
            page.shelves.push_back(shelf);
            item.page = static_cast<uint32_t>(pages.size());
            item.rectX = 0;
            item.rectY = 0;
            pages.push_back(page);
        }
    }
    return static_cast<uint32_t>(pages.size());
}

}  // namespace

glm::vec2 LightmapUv(const LightmapMapping& mapping, const glm::dvec3& localPoint, uint32_t pageSize) {
    const double s = glm::dot(localPoint, mapping.right);
    const double t = glm::dot(localPoint, mapping.up);

    // Luxel i, ornegin gridMin + i * luxel konumundan alinir; texel merkezi i + 0.5'tedir.
    const double texelU = mapping.texelX + (s - mapping.gridMinS) / mapping.luxel + 0.5;
    const double texelV = mapping.texelY + (t - mapping.gridMinT) / mapping.luxel + 0.5;
    return glm::vec2(static_cast<float>(texelU / pageSize), static_cast<float>(texelV / pageSize));
}

bool BakeLightmaps(const std::vector<LightmapInput>& inputs, const LightSetup& lights, const ylv::Collision& collision,
    const BakeSettings& settings, std::vector<LightmapMapping>& mappings, ylv::LightmapData& out, BakeStats& stats,
    std::string& error) {

    out = ylv::LightmapData();
    stats = BakeStats();
    mappings.assign(inputs.size(), LightmapMapping());

    if (settings.luxel <= 0.0) { error = "luxel boyu pozitif olmali"; return false; }
    if (settings.pageSize < kMaxLightmapDimension + 2 * kLightmapGutter || settings.pageSize > kMaxPageSize) {
        error = "lightmap sayfa boyutu " + std::to_string(kMaxLightmapDimension + 2 * kLightmapGutter) + ".." + std::to_string(kMaxPageSize) + " araliginda olmali";
        return false;
    }

    //----------------------------------------------------------------------
    // 1. Her yuz icin luxel izgarasi (seri, ucuz).
    //----------------------------------------------------------------------
    std::vector<Pending> pending;

    for (size_t p = 0; p < inputs.size(); ++p) {
        const LightmapInput& input = inputs[p];
        if (!input.enabled || input.winding.size() < 3 || input.densityScale <= 0.0) continue;

        LightmapMapping& mapping = mappings[p];
        PlaneBasis(input.normal, mapping.right, mapping.up);

        double minS = 1.0e300, maxS = -1.0e300, minT = 1.0e300, maxT = -1.0e300;
        for (const glm::dvec3& point : input.winding) {
            const double s = glm::dot(point, mapping.right);
            const double t = glm::dot(point, mapping.up);
            minS = std::min(minS, s); maxS = std::max(maxS, s);
            minT = std::min(minT, t); maxT = std::max(maxT, t);
        }

        double luxel = settings.luxel / input.densityScale;

        // Cok buyuk yuzler: luxel sayisi sinirli kalsin diye daha seyrek orneklenir.
        const double limit = static_cast<double>(kMaxLightmapDimension - 2);
        if ((maxS - minS) / luxel > limit || (maxT - minT) / luxel > limit) {
            luxel = std::max((maxS - minS) / limit, (maxT - minT) / limit);
            ++stats.cappedFaces;
        }

        const double firstS = std::floor(minS / luxel);
        const double firstT = std::floor(minT / luxel);
        mapping.luxel = luxel;
        mapping.gridMinS = firstS * luxel;
        mapping.gridMinT = firstT * luxel;
        mapping.width = std::min(kMaxLightmapDimension, static_cast<uint32_t>(std::ceil(maxS / luxel) - firstS) + 1);
        mapping.height = std::min(kMaxLightmapDimension, static_cast<uint32_t>(std::ceil(maxT / luxel) - firstT) + 1);

        Pending item;
        item.polygon = p;
        item.width = mapping.width;
        item.height = mapping.height;
        item.rgb.resize(static_cast<size_t>(item.width) * item.height * 3);
        pending.push_back(std::move(item));

        stats.luxels += static_cast<uint64_t>(mapping.width) * mapping.height;
        ++stats.litPolygons;
    }

    if (pending.empty()) return true;

    //----------------------------------------------------------------------
    // 2. Isik hesabi: yuzler birbirinden bagimsiz oldugu icin is parcaciklari arasinda dagitilir.
    //    Her yuzun sonucu yalnizca kendi girdisine baglidir: cikti is parcacigi sayisindan bagimsizdir.
    //----------------------------------------------------------------------
    auto shadeItem = [&](Pending& item, uint64_t& rays) {
        const LightmapInput& input = inputs[item.polygon];
        const LightmapMapping& mapping = mappings[item.polygon];

        std::vector<glm::dvec2> polygon2d;
        polygon2d.reserve(input.winding.size());
        for (const glm::dvec3& point : input.winding) {
            polygon2d.emplace_back(glm::dot(point, mapping.right), glm::dot(point, mapping.up));
        }

        // Yuz duzleminin bir noktasi: normal boyunca ilk koseye kadar olan bilesen.
        const glm::dvec3 planeOrigin = input.normal * glm::dot(input.normal, input.winding[0]);

        for (uint32_t j = 0; j < item.height; ++j) {
            for (uint32_t i = 0; i < item.width; ++i) {
                const glm::dvec2 wanted(mapping.gridMinS + i * mapping.luxel, mapping.gridMinT + j * mapping.luxel);
                const glm::dvec2 sample2d = ClampToPolygon(polygon2d, wanted);

                const glm::dvec3 local = planeOrigin + mapping.right * sample2d.x + mapping.up * sample2d.y;
                const glm::dvec3 world = local + input.modelOffset + input.normal * kSampleNormalOffset;

                const glm::dvec3 color = Shade(world, input.normal, lights, collision, rays);
                uint8_t* pixel = &item.rgb[(static_cast<size_t>(j) * item.width + i) * 3];
                pixel[0] = ToByte(color.x);
                pixel[1] = ToByte(color.y);
                pixel[2] = ToByte(color.z);
            }
        }
    };

    size_t threadCount = (settings.threads > 0) ? settings.threads : std::max(1u, std::thread::hardware_concurrency());
    threadCount = std::max<size_t>(1, std::min(threadCount, pending.size()));

    std::atomic<size_t> nextItem(0);
    std::vector<uint64_t> rayCounts(threadCount, 0);
    auto worker = [&](size_t id) {
        for (;;) {
            const size_t index = nextItem.fetch_add(1);
            if (index >= pending.size()) break;
            shadeItem(pending[index], rayCounts[id]);
        }
    };

    std::vector<std::thread> threads;
    for (size_t id = 1; id < threadCount; ++id) threads.emplace_back(worker, id);
    worker(0);
    for (std::thread& thread : threads) thread.join();
    for (uint64_t count : rayCounts) stats.rays += count;

    //----------------------------------------------------------------------
    // 3. Atlas: tum yuzlerin sigdigi EN KUCUK sayfa boyutu (en buyuk sayfa boyutuna kadar); tek sayfaya
    //    sigmiyorsa en buyuk boyutta birden cok sayfa.
    //----------------------------------------------------------------------
    std::vector<size_t> order(pending.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&pending](size_t a, size_t b) {
        if (pending[a].height != pending[b].height) return pending[a].height > pending[b].height;
        if (pending[a].width != pending[b].width) return pending[a].width > pending[b].width;
        return pending[a].polygon < pending[b].polygon;
    });

    std::vector<uint32_t> candidates;
    for (uint32_t size = kMinPageSize; size < settings.pageSize; size *= 2) candidates.push_back(size);
    candidates.push_back(settings.pageSize);

    uint32_t pageSize = settings.pageSize;
    uint32_t pageCount = 0;
    for (uint32_t candidate : candidates) {
        if (candidate < kMaxLightmapDimension + 2 * kLightmapGutter) continue;
        pageCount = PackRects(pending, order, candidate);
        pageSize = candidate;
        if (pageCount == 1) break;
    }
    if (pageCount != 1 && pageSize != settings.pageSize) {
        pageSize = settings.pageSize;
        pageCount = PackRects(pending, order, pageSize);
    }

    //----------------------------------------------------------------------
    // 4. Sayfalari doldur: ic bolge + kenar kopyasi (gutter).
    //----------------------------------------------------------------------
    out.pageCount = pageCount;
    out.pageSize = pageSize;
    out.pixelFormat = ylv::kLightmapRgb8;
    out.pixels.assign(static_cast<size_t>(out.pageCount) * pageSize * pageSize * 3, 0);
    stats.pages = out.pageCount;

    for (const Pending& item : pending) {
        uint8_t* pageBase = out.pixels.data() + static_cast<size_t>(item.page) * pageSize * pageSize * 3;

        const int outerWidth = static_cast<int>(item.width + 2 * kLightmapGutter);
        const int outerHeight = static_cast<int>(item.height + 2 * kLightmapGutter);
        for (int y = 0; y < outerHeight; ++y) {
            const int sourceY = std::max(0, std::min(static_cast<int>(item.height) - 1, y - static_cast<int>(kLightmapGutter)));
            for (int x = 0; x < outerWidth; ++x) {
                const int sourceX = std::max(0, std::min(static_cast<int>(item.width) - 1, x - static_cast<int>(kLightmapGutter)));
                const uint8_t* source = &item.rgb[(static_cast<size_t>(sourceY) * item.width + static_cast<size_t>(sourceX)) * 3];
                uint8_t* target = pageBase + ((static_cast<size_t>(item.rectY) + static_cast<size_t>(y)) * pageSize + item.rectX + static_cast<size_t>(x)) * 3;
                std::memcpy(target, source, 3);
            }
        }

        LightmapMapping& mapping = mappings[item.polygon];
        mapping.valid = true;
        mapping.page = item.page;
        mapping.texelX = static_cast<double>(item.rectX + kLightmapGutter);
        mapping.texelY = static_cast<double>(item.rectY + kLightmapGutter);
    }
    return true;
}

}  // namespace ylvc
