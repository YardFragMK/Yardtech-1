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
#include <cstdint>

// GoldSrc'nin klasik pencere kromunu (ikon + baslik + kapatma kutusu, iki
// katmanli cerceve: kenarliksiz siyah dis kutu + beyaz kenarlikli ic kutu),
// kirmizi-siyah-beyaz palette uyarlar. Icerigi cizmez, sadece cerceveyi cizip
// icerigin baslayabilecegi konumu geri verir. Settings, ServerMenu gibi tum
// acilir panel turleri bu sinifi kullanir.
class UIWindow {
public:
    // Bir kere, program baslarken cagrilir. Basarisiz olursa ikon cizilmez,
    // pencereler ikon olmadan calismaya devam eder.
    static bool GBLoadIcon(const std::string& iconTgaPath);

    static bool GBLoadIconFromMemory(const std::vector<uint8_t>& buffer);

    static void Draw(float x, float y, float w, float h, const std::string& title);

    enum class Hit { None, Close };
    static Hit HandleClick(float x, float y, float w, float h, int mx, int my);

    // Icerigin baslayabilecegi Y konumu (baslik satirinin hemen alti).
    static float ContentStartY(float y);

    // Icerigin baslayabilecegi X konumu (ic kenarlik payi).
    static float ContentStartX(float x);

    // Ic kenarlikli kutunun disina ne kadar pay birakildigini (dis kutu ile
    // ic kutu arasindaki mesafe) dondurur -- genislik/yukseklik hesaplarken
    // disaridan da kullanilabilmesi icin acik.
    static float GetMargin();

private:
    static unsigned int s_iconTexture;
};