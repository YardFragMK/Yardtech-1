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
#include <vector>
#include <glm/glm.hpp>
#include "netentity.h"

// Mermi isiklari gibi gecici dinamik isiklarin her kare toplandigi liste. Dunya
// shader'i (worldlit) en yakin MAX_SHADER_LIGHTS isigi piksel basina isler.
namespace DynamicLights {
    constexpr int MAX_SHADER_LIGHTS = 8; // worldlit.frag'daki dizi boyutuyla ayni olmali

    struct Light {
        glm::vec3 position{ 0.0f };
        glm::vec3 color{ 1.0f };  // isik rengi * siddet
        float radius = 200.0f;
    };

    void Clear();
    void Add(const glm::vec3& position, const glm::vec3& color, float radius);

    // Sunucudan gelen entity'lerden isik uretir (su an yalniz mermiler: kirmizi).
    void CollectFromEntities(const std::vector<NetEntityState>& entities);

    // r_dlights cvar'i acik mi?
    bool IsEnabled();

    // Goz konumuna en yakin en fazla MAX_SHADER_LIGHTS isik.
    std::vector<Light> GetNearest(const glm::vec3& eye);
}