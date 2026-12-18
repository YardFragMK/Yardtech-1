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
#include <glm/glm.hpp>
#include "iclientdll.h"
#include "ienginesound.h"

// Half-Life tarzi "cumleler": sound/sentences.txt icinde adlandirilmis kelime listeleri.
// Bir cumle, kelime ses dosyalarinin (sound/<dizin>/<kelime>.wav) arka arkaya calinmasidir.
// Dosya yoksa cumle sistemi sessizce devre disi kalir.
namespace SentenceBank {
    // Onceki oynatmalari temizler; ayristirilan dosya korunur.
    void Init(IEngineClient* engine, IEngineSound* sound);
    void Shutdown();

    // Cumleyi ya da bir grubun rastgele uyesini oynatir (grup: sonundaki rakamlar atilinca ad
    // eslesen cumleler). Bulunamazsa false.
    bool Play(const std::string& nameOrGroup, const glm::vec3& position, bool everywhere,
        float volume, float maxDistance);

    // Her karede cagrilir: siradaki kelimeyi calar.
    void Update(float deltaTime);
}