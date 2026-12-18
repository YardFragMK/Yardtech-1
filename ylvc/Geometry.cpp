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

#include "Geometry.h"

#include <algorithm>
#include <cmath>

namespace ylvc {
namespace {

constexpr double kBaseQuadHalfSize = 2.0e6;       // baslangic cokgeninin yari boyu (birim); kapali brush'ta tamamen kirpilir
constexpr double kMaxCoordinate = 1.0e6;          // bundan uzak kose, brush'in kapali olmadigini gosterir
constexpr double kClipEpsilon = 0.01;             // duzleme "uzerinde" sayilan mesafe (birim)
constexpr double kPointMergeEpsilon = 0.01;       // birbirine bu kadar yakin kose noktalari birlestirilir (birim)
constexpr double kMinFaceArea = 0.01;             // bundan kucuk yuz cokgeni dejenere sayilir (birim^2)
constexpr double kDuplicatePlaneDot = 0.99999;    // iki duzlem normalinin kosinus benzerligi bu kadar yuksekse ayni say
constexpr double kDuplicatePlaneDist = 0.01;      // ... ve mesafeleri bu kadar yakinsa (birim)
constexpr int kMinValidFaces = 4;                 // konveks bir hacim icin en az yuz sayisi (dortyuzlu)

constexpr double kAxialEdgeThreshold = 0.99999;   // kenar yonunun bir ekseni bu kadar iyi izliyorsa "eksen hizali kenar"
constexpr double kMinBevelNormalLength = 0.5;     // pah normali icin capraz carpim bu kadar kisaysa kenar eksene paralel
constexpr double kBevelDuplicateDot = 0.999;      // iki duzlemin normal benzerligi (kosinus) bu degerin ustundeyse ayni say
constexpr double kBevelDuplicateDist = 0.01;      // ... ve mesafeleri bu kadar yakinsa ayni duzlem
constexpr double kBevelCutTolerance = 0.1;        // pah duzlemi brush noktalarini bu kadardan fazla keserse gecersiz

// Duzleme dik, buyuk bir baslangic cokgeni: kose siralamasi normale disaridan bakinca CCW.
Winding BaseWindingForPlane(const Plane& plane) {
    // Normale en az paralel eksen, cokgenin "yukari" yonu icin referans olur.
    const glm::dvec3 absNormal = glm::abs(plane.normal);
    glm::dvec3 reference(0.0, 0.0, 1.0);
    if (absNormal.x <= absNormal.y && absNormal.x <= absNormal.z) reference = glm::dvec3(1.0, 0.0, 0.0);
    else if (absNormal.y <= absNormal.z) reference = glm::dvec3(0.0, 1.0, 0.0);

    // (right, up, normal) sag-el bir cerceve olusturur.
    const glm::dvec3 right = glm::normalize(glm::cross(reference, plane.normal));
    const glm::dvec3 up = glm::cross(plane.normal, right);
    const glm::dvec3 origin = plane.normal * plane.dist;
    const double s = kBaseQuadHalfSize;

    return Winding{
        origin - right * s - up * s,
        origin + right * s - up * s,
        origin + right * s + up * s,
        origin - right * s + up * s
    };
}

// Ardisik cok yakin noktalari (ve basla-son cakismasini) birlestirir.
void RemoveDuplicatePoints(Winding& winding) {
    Winding cleaned;
    for (const glm::dvec3& point : winding) {
        if (cleaned.empty() || glm::length(point - cleaned.back()) > kPointMergeEpsilon) cleaned.push_back(point);
    }
    while (cleaned.size() > 1 && glm::length(cleaned.front() - cleaned.back()) <= kPointMergeEpsilon) cleaned.pop_back();
    winding = std::move(cleaned);
}

}  // namespace

double WindingArea(const Winding& winding) {
    if (winding.size() < 3) return 0.0;

    glm::dvec3 sum(0.0);
    for (size_t i = 2; i < winding.size(); ++i) {
        sum += glm::cross(winding[i - 1] - winding[0], winding[i] - winding[0]);
    }
    return 0.5 * glm::length(sum);
}

Winding ClipWindingByPlane(const Winding& winding, const Plane& plane) {
    const size_t count = winding.size();
    if (count == 0) return Winding();

    // Her kose icin duzleme isaretli uzaklik; +: onunde (atilacak), -: arkasinda (kalacak).
    std::vector<double> distance(count);
    bool anyFront = false;
    bool anyBack = false;
    for (size_t i = 0; i < count; ++i) {
        distance[i] = glm::dot(plane.normal, winding[i]) - plane.dist;
        if (distance[i] > kClipEpsilon) anyFront = true;
        if (distance[i] < -kClipEpsilon) anyBack = true;
    }

    if (!anyFront) return winding;          // tamami arkada ya da duzlemin uzerinde: aynen kalir
    if (!anyBack) return Winding();         // tamami onunde: tamamen atilir

    Winding result;
    for (size_t i = 0; i < count; ++i) {
        const glm::dvec3& current = winding[i];
        const glm::dvec3& next = winding[(i + 1) % count];
        const double dCurrent = distance[i];
        const double dNext = distance[(i + 1) % count];

        if (dCurrent <= kClipEpsilon) result.push_back(current);

        // Kenar duzlemi gercekten kesiyorsa kesisim noktasini ekle.
        const bool currentFront = dCurrent > kClipEpsilon;
        const bool nextFront = dNext > kClipEpsilon;
        const bool currentBack = dCurrent < -kClipEpsilon;
        const bool nextBack = dNext < -kClipEpsilon;
        if ((currentFront && nextBack) || (currentBack && nextFront)) {
            const double t = dCurrent / (dCurrent - dNext);
            result.push_back(current + (next - current) * t);
        }
    }

    RemoveDuplicatePoints(result);
    return result;
}

Winding ClipWindingToBox(const Winding& winding, const glm::dvec3& mins, const glm::dvec3& maxs) {
    Winding result = winding;
    for (int axis = 0; axis < 3 && !result.empty(); ++axis) {
        glm::dvec3 normal(0.0);

        normal[axis] = 1.0;                                    // n . p <= maxs
        result = ClipWindingByPlane(result, Plane{ normal, maxs[axis] });
        if (result.empty()) break;

        normal[axis] = -1.0;                                   // -p <= -mins
        result = ClipWindingByPlane(result, Plane{ normal, -mins[axis] });
    }
    if (result.size() < 3 || WindingArea(result) < kMinFaceArea) return Winding();
    return result;
}

bool BuildBrushGeometry(const std::vector<Plane>& planes, BrushGeometry& out, std::string& error) {
    out = BrushGeometry();
    out.faces.resize(planes.size());

    for (size_t i = 0; i < planes.size(); ++i) {
        out.faces[i].plane = planes[i];

        // Ayni duzlemin ikinci kopyasi: ilki yuzu temsil eder, bu artik sayilir (cift cokgen olmasin).
        bool duplicate = false;
        for (size_t j = 0; j < i && !duplicate; ++j) {
            duplicate = glm::dot(planes[j].normal, planes[i].normal) > kDuplicatePlaneDot
                && std::fabs(planes[j].dist - planes[i].dist) < kDuplicatePlaneDist;
        }
        if (duplicate) continue;

        Winding winding = BaseWindingForPlane(planes[i]);
        for (size_t j = 0; j < planes.size() && !winding.empty(); ++j) {
            if (j == i) continue;
            winding = ClipWindingByPlane(winding, planes[j]);
        }

        if (winding.size() < 3 || WindingArea(winding) < kMinFaceArea) continue;   // artik yuz

        // Kapali olmayan brush: kirpilmamis baslangic kenarlari cok uzakta kalir.
        for (const glm::dvec3& point : winding) {
            if (std::fabs(point.x) > kMaxCoordinate || std::fabs(point.y) > kMaxCoordinate || std::fabs(point.z) > kMaxCoordinate) {
                error = "brush kapali degil (yuz #" + std::to_string(i) + " sonsuza uzaniyor)";
                return false;
            }
        }

        out.faces[i].winding = std::move(winding);
        ++out.validFaceCount;
    }

    if (out.validFaceCount < kMinValidFaces) {
        error = "brush bos ya da dejenere (" + std::to_string(out.validFaceCount) + " gecerli yuz)";
        return false;
    }

    out.mins = glm::dvec3(1.0e30);
    out.maxs = glm::dvec3(-1.0e30);
    for (const BrushFace& face : out.faces) {
        for (const glm::dvec3& point : face.winding) {
            out.mins = glm::min(out.mins, point);
            out.maxs = glm::max(out.maxs, point);
        }
    }
    return true;
}

std::vector<Plane> ComputeBevelPlanes(const BrushGeometry& geometry) {
    std::vector<Plane> bevels;

    // Mevcut tum duzlemler (yuzler + eklenen pahlar): tekrar eklemeyi onlemek icin.
    std::vector<Plane> known;
    for (const BrushFace& face : geometry.faces) {
        if (!face.winding.empty()) known.push_back(face.plane);
    }

    auto alreadyKnown = [&known](const Plane& candidate) {
        for (const Plane& plane : known) {
            if (glm::dot(plane.normal, candidate.normal) > kBevelDuplicateDot
                && std::fabs(plane.dist - candidate.dist) < kBevelDuplicateDist) {
                return true;
            }
        }
        return false;
    };

    auto add = [&](const Plane& plane) {
        known.push_back(plane);
        bevels.push_back(plane);
    };

    // 1) Eksen hizali pahlar: brush'in sinir kutusunun alti yuzu da bir duzlemle temsil edilmeli.
    for (int axis = 0; axis < 3; ++axis) {
        for (int sign = -1; sign <= 1; sign += 2) {
            Plane plane;
            plane.normal = glm::dvec3(0.0);
            plane.normal[axis] = static_cast<double>(sign);
            plane.dist = (sign > 0) ? geometry.maxs[axis] : -geometry.mins[axis];
            if (!alreadyKnown(plane)) add(plane);
        }
    }

    // 2) Kenar pahlari: her kenar icin, kenar yonu ile her eksenin capraz carpimindan bir aday.
    for (const BrushFace& face : geometry.faces) {
        const Winding& winding = face.winding;
        for (size_t j = 0; j < winding.size(); ++j) {
            const glm::dvec3& start = winding[j];
            const glm::dvec3& end = winding[(j + 1) % winding.size()];
            const glm::dvec3 edge = glm::normalize(end - start);

            // Eksen hizali kenarlar eksen pahlariyla zaten karsilanir.
            if (std::fabs(edge.x) > kAxialEdgeThreshold || std::fabs(edge.y) > kAxialEdgeThreshold || std::fabs(edge.z) > kAxialEdgeThreshold) continue;

            for (int axis = 0; axis < 3; ++axis) {
                for (int sign = -1; sign <= 1; sign += 2) {
                    glm::dvec3 direction(0.0);
                    direction[axis] = static_cast<double>(sign);

                    glm::dvec3 normal = glm::cross(edge, direction);
                    if (glm::length(normal) < kMinBevelNormalLength) continue;   // kenar bu eksene paralel
                    normal = glm::normalize(normal);

                    Plane candidate;
                    candidate.normal = normal;
                    candidate.dist = glm::dot(start, normal);
                    if (alreadyKnown(candidate)) continue;

                    // Gecerli bir kenar pahi, brush'in HICBIR noktasini kesmez (hepsi arkasinda kalir).
                    bool cutsBrush = false;
                    for (const BrushFace& other : geometry.faces) {
                        for (const glm::dvec3& point : other.winding) {
                            if (glm::dot(point, candidate.normal) - candidate.dist > kBevelCutTolerance) { cutsBrush = true; break; }
                        }
                        if (cutsBrush) break;
                    }
                    if (!cutsBrush) add(candidate);
                }
            }
        }
    }
    return bevels;
}

}  // namespace ylvc
