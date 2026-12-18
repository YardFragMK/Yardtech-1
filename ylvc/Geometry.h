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

// Derleyicinin geometri yardimcilari: brush duzlemlerinden yuz cokgenleri (winding),
// cokgen kirpma ve carpisma pahlari (bevel). Hesaplar cift duyarlikla yapilir.
//
// Uzay: yazarlik uzayi (Z yukari). Cokgenler, normale DISARIDAN bakildiginda saat yonunun
// TERSINE (CCW) siralidir.
namespace ylvc {

using Winding = std::vector<glm::dvec3>;

struct Plane {
    glm::dvec3 normal{ 0.0, 0.0, 1.0 };   // brush'in DISINA bakar
    double dist = 0.0;                    // n . p = dist
};

// Yuzeyin tek kopyasi: duzlem + (varsa) cokgen. Cokgeni olmayan duzlem artik (gereksiz) yuzdur.
struct BrushFace {
    Plane plane;
    Winding winding;                      // bos: bu duzlem brush'in sinirini olusturmuyor
};

struct BrushGeometry {
    std::vector<BrushFace> faces;         // girdi duzlemleriyle ayni sirada
    glm::dvec3 mins{ 0.0 };
    glm::dvec3 maxs{ 0.0 };
    int validFaceCount = 0;
};

// --- Cokgen islemleri ---
double WindingArea(const Winding& winding);

// Cokgenin duzlemin ARKASINDA (n . p <= dist) kalan kismini dondurur; tamami onundeyse bos.
Winding ClipWindingByPlane(const Winding& winding, const Plane& plane);

// Cokgeni eksen hizali kutuya kirpar; icinde kalmazsa bos.
Winding ClipWindingToBox(const Winding& winding, const glm::dvec3& mins, const glm::dvec3& maxs);

// --- Brush ---
// Duzlemlerin kesisiminden cokgenleri uretir. Hatalar: kapali olmayan (sonsuza uzayan) brush,
// 4'ten az gecerli yuz. error doluysa false doner.
bool BuildBrushGeometry(const std::vector<Plane>& planes, BrushGeometry& out, std::string& error);

// Quake 3 tarzi carpisma pahlari: kutu izlerinin kose ve kenarlarda dogru calismasi icin.
// Eksen hizali pahlar (brush sinir kutusuna) ve kenar pahlari. Mevcut yuz duzlemlerine ek
// olarak eklenecek duzlemleri dondurur (normal disa bakar).
std::vector<Plane> ComputeBevelPlanes(const BrushGeometry& geometry);

}  // namespace ylvc
