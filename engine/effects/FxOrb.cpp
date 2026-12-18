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

#include "FxEmitters.h"
#include "../renderer/ShaderLibrary.h"
#include "../renderer/ShaderProgram.h"
#include <windows.h>
#include <GL/gl.h>

// A sparkling ball: bright core, soft halo and rotating star rays, all computed by the
// "orb" shader on a camera-facing square. Without the shader file nothing is drawn.
void Fx::DrawEnergyOrb(const glm::vec3& center, float size, const glm::vec3& color, float seed, float spikes,
    float timeSeconds, const CameraBasis& camera) {

    ShaderProgram* shader = ShaderLibrary::Get("orb");
    if (shader == nullptr) return;

    const float halfSize = size * 0.5f;
    const glm::vec3 right = camera.right * halfSize;
    const glm::vec3 up = camera.up * halfSize;

    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_ONE, GL_ONE);   // additive: the shader output is the brightness itself

    shader->Bind();
    shader->SetVec3("uColor", color.r, color.g, color.b);
    shader->SetFloat("uTime", timeSeconds);
    shader->SetFloat("uSeed", seed);
    shader->SetFloat("uSpikes", spikes);

    // The shader works in -1..1 square coordinates.
    glBegin(GL_QUADS);
    EmitTexturedVertex(-1.0f, -1.0f, center - right - up);
    EmitTexturedVertex(1.0f, -1.0f, center + right - up);
    EmitTexturedVertex(1.0f, 1.0f, center + right + up);
    EmitTexturedVertex(-1.0f, 1.0f, center - right + up);
    glEnd();

    ShaderProgram::Unbind();
}