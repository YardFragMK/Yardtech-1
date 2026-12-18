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
#include <windows.h>
#include <GL/gl.h>

// Minimal bir glTF/GLB yukleyici (cgltf ile). Statik geometri + tek bir
// diffuse texture (base color) okur. Multi-material/multi-primitive/
// animasyon/skin desteklenmiyor -- "en kolay yol" kapsaminda ilk mesh'in
// ilk primitive'i ve onun base-color texture'i kullanilir.
class GLBModel {
public:
    bool Load(const std::string& glbPath);
    void Render() const;
    bool IsLoaded() const { return !m_positions.empty(); }

private:
    std::vector<glm::vec3> m_positions;
    std::vector<glm::vec3> m_normals;
    std::vector<glm::vec2> m_texcoords;
    std::vector<unsigned int> m_indices;

    GLuint m_diffuseTexture = 0;
};