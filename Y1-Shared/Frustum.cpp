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

#include "Frustum.h"

Frustum Frustum::FromViewProjection(const glm::dmat4& m) {
    Frustum f;

    // Gribb-Hartmann yontemi. glm mat4 sutun-major oldugu icin m[col][row] ile erisiliyor.
    glm::vec4 row0(m[0][0], m[1][0], m[2][0], m[3][0]);
    glm::vec4 row1(m[0][1], m[1][1], m[2][1], m[3][1]);
    glm::vec4 row2(m[0][2], m[1][2], m[2][2], m[3][2]);
    glm::vec4 row3(m[0][3], m[1][3], m[2][3], m[3][3]);

    glm::vec4 raw[6] = {
        row3 + row0, // left
        row3 - row0, // right
        row3 + row1, // bottom
        row3 - row1, // top
        row3 + row2, // near
        row3 - row2  // far
    };

    for (int i = 0; i < 6; i++) {
        glm::dvec3 n(raw[i].x, raw[i].y, raw[i].z);
        double len = glm::length(n);
        if (len < 1e-12f) len = 1e-12f;
        f.planes[i].normal = n / len;
        f.planes[i].d = raw[i].w / len;
    }

    return f;
}

bool Frustum::IntersectsAABB(const glm::dvec3& mins, const glm::dvec3& maxs) const {
    for (const auto& plane : planes) {
        // AABB'nin bu duzlem normaline gore "en ileri" kosesini bul (positive vertex)
        glm::dvec3 p;
        p.x = (plane.normal.x >= 0.0f) ? maxs.x : mins.x;
        p.y = (plane.normal.y >= 0.0f) ? maxs.y : mins.y;
        p.z = (plane.normal.z >= 0.0f) ? maxs.z : mins.z;

        if (plane.DistanceToPoint(p) < 0.0f) {
            return false; // AABB bu duzlemin tamamen disinda -> frustum disinda
        }
    }
    return true;
}