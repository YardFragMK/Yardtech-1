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
*/#pragma once
#include <glm/glm.hpp>
#include "viewsetup.h"

// client.dll'in sahip oldugu oyuncu kamerasi: pozisyon, bakis acilari, goz
// yuksekligi, roll, yurume sallanmasi (view bob) ve inis sarsintisi. Ayarlar
// (hassasiyet, roll siniri vb.) cvar'lardan okunup metotlara parametre olarak
// verilir; bu sinif engine'e veya global duruma bagli degildir.
class ClientCamera {
public:
    glm::vec3 position{ 0.0f, 60.0f, 0.0f };
    float yaw = -90.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    float targetRoll = 0.0f;
    bool isCrouching = false;

    float eyeHeightOffset = 30.0f;
    float eyeHeightStanding = 28.0f;
    float eyeHeightCrouching = 12.0f;
    float eyeHeightLerpSpeed = 10.0f;

    float bobTimer = 0.0f;
    float bobOffsetY = 0.0f;
    float bobOffsetX = 0.0f;
    float doomBobPhase = 0.0f;

    // Yere sert inis anindaki dikey kamera darbesi: inis aninda negatif bir
    // deger atanir, sonra sifira dogru soner.
    float landingShakeOffset = 0.0f;
    float landingShakeDecaySpeed = 9.0f;

    glm::vec3 Forward() const;
    glm::vec3 Right() const;
    glm::vec3 GetEyePosition() const;

    void Reset(const glm::vec3& newPosition, float newYaw);
    void ProcessMouseMovement(float xOffset, float yOffset, float sensitivity);

    // Yanal harekete gore kamerayi saga/sola yatirma hedefini belirler.
    void SetRollInput(float moveRightAxis, float maxRoll);

    // Her sabit tick'te bir kez cagrilir.
    void Update(float deltaTime, float rollLerpSpeed);
    void UpdateViewBob(float deltaTime, float horizontalSpeed, bool grounded, int style);
    void TriggerLandingShake(float shakeAmount);

    void FillView(ViewSetup* outView) const;
};