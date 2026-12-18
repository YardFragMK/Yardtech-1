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

// Silah mermilerinin GLB modelleri. Dosyalar nvs1/models/weapons/ altinda aranir; yoksa
// Draw false doner ve cagiran taraf yedek primitifi cizer.
namespace WeaponModels {
    // Yerel koordinatin sifir noktasinda cizer. Cagiran, once cevirmeyi (ve roket icin
    // ucus yonunu) uygulamis olmalidir. spin01: testere donusu (0..1).
    bool Draw(uint16_t classId, float timeSeconds, float spin01);

    // Prints which weapon model files exist ("fx_status").
    void LogStatus();

    bool IsAvailable(uint16_t classId);
}