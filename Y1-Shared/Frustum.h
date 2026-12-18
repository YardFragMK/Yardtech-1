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
#include <array>

// Basit AABB vs frustum culling icin 6 duzlemli frustum.
// Duzlem denklemi: normal . p + d = 0, normal ic tarafa (frustum'un icine) bakar.
struct FrustumPlane {
    glm::dvec3 normal{ 0.0f };
    double d = 0.0f;

    double DistanceToPoint(const glm::dvec3& p) const {
        return glm::dot(normal, p) + d;
    }
};

struct Frustum {
    // sira onemli degil, hepsi test ediliyor
    std::array<FrustumPlane, 6> planes;

    // vp: projection * view (ayni sirayla carpilmis kombinasyon matrisi)
    static Frustum FromViewProjection(const glm::dmat4& vp);

    // AABB frustum'un tamamen disindaysa false, kesisiyor/icindeyse true
    bool IntersectsAABB(const glm::dvec3& mins, const glm::dvec3& maxs) const;
};