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
#include "iclientdll.h"
#include "ienginecommon.h"
#include "ienginesound.h"

// Haritadaki ses entity'lerinin tamamini yonetir: ambient_generic, env_sound, speaker,
// target_cdaudio / trigger_cdaudio ve bunlari tetikleyen trigger_once / trigger_multiple /
// trigger_relay / trigger_auto.
//
// NOT: tetikleyici islemleri simdilik yalnizca SES hedefleri icindir. Oyunun genel entity
// girdi/cikti sistemi (kapilar, butonlar...) server.dll'e yazilinca bu kisim oraya tasinmalidir.
namespace MapSounds {
    // Harita yuklenince cagrilir: entity'leri tarar ve baslangic seslerini baslatir.
    void Init(IEngineClient* engine, IEngineSound* sound, IEngineConsole* console);

    // Her karede cagrilir. playerOrigin: oyuncunun fizik merkezi (tetikleyici temasi icin),
    // eye: goz konumu (duyma mesafesi ve oda efekti icin).
    void Update(float deltaTime, const glm::vec3& playerOrigin, const glm::vec3& eye);

    void Shutdown();
}