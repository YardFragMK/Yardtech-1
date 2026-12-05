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
