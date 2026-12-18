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
#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include <windows.h>
#include <GL/gl.h>
#include "viewsetup.h"

class ShaderProgram;

// Sahne cizildikten sonra, arayuzden once calisan tam ekran efekt zinciri:
// su alti -> kara delik -> ruya -> CRT. FBO kullanmaz; her gecis ekrani bir
// dokuya kopyalayip shader ile yeniden cizer. Efektler cvar'larla kontrol edilir
// ve ilgili shader dosyalari bulunamazsa sessizce atlanir.
class PostProcess {
public:
    bool Init(int width, int height);
    void Apply(const glm::dmat4& view, const glm::dmat4& projection, const ViewSetup& viewSetup);

    // Dis kaynakli zorlama (orn. oyun mantigi). Dunya sivilarindan gelen otomatik
    // tespitle birlestirilir (ikisinden biri yeterli).
    void SetUnderwater(bool underwater) { m_underwaterExternal = underwater; }

private:
    struct BlackHole {
        glm::vec3 position{ 0.0f };
        float radius = 64.0f;   // olay ufku yaricapi (dunya birimi)
        float strength = 1.0f;
        float fade = 0.0f;      // gorus hatti acikken 1, engelliyken 0'a yumusakca iner
    };

    void CreateTexture(GLuint& texture);
    void CopyFramebufferTo(GLuint texture);
    void RefreshBlackHoles();
    int BuildHoleUniforms(const glm::dmat4& view, const glm::dmat4& projection,
        const ViewSetup& viewSetup, float deltaTime, float outData[16]);
    void BeginPass(ShaderProgram& program);
    void EndPass();

    bool m_ready = false;
    int m_width = 0;
    int m_height = 0;
    GLuint m_sceneTexture = 0;
    GLuint m_historyTexture = 0; // ruya efektinin onceki kare dokusu (iz/hayalet etkisi)

    int* m_masterCvar = nullptr;
    float* m_crtCvar = nullptr;
    float* m_dreamCvar = nullptr;
    float* m_underwaterCvar = nullptr;
    int* m_blackHoleCvar = nullptr;
    int* m_blackHoleTestCvar = nullptr;

    bool m_underwaterTarget = false;
    float m_underwaterAuto = 0.0f;
    bool m_dreamWasActive = false;
    bool m_underwaterExternal = false;
    int m_liquidKind = 0; // en son icinde bulunulan sivi (LiquidKind); cikista solarak biten efekt rengini korur

    float m_time = 0.0f;
    uint32_t m_lastTicks = 0;

    std::string m_holesLevel;
    std::vector<BlackHole> m_blackHoles;
    BlackHole m_testHole;
    bool m_testHoleActive = false;
};