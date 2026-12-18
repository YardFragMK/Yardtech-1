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
#include <unordered_map>
#include <windows.h>
#include <GL/gl.h>

// Atlas icindeki tek bir glyph'in normalize UV kutusu ve orijinal piksel boyutu.
// Piksel boyutu, cizim sirasinda genislik/yukseklik oranini korumak icin kullanilir.
struct BitmapGlyph {
    float u0, v0, u1, v1;
    float pixelWidth;
    float pixelHeight;
};

class BitmapFont {
public:
    bool Load(const std::string& atlasTgaPath);
    bool LoadFromMemory(const std::vector<uint8_t>& buffer);
    bool IsLoaded() const { return m_texture != 0; }

    // text UTF-8 kodlu olabilir (Turkce karakterler dahil). pixelHeight, glyph'in
    // ekranda kaplayacagi dikey piksel yuksekligidir; genislik orana gore olceklenir.
    // Donus degeri metnin toplam genisligidir (hizalama/ortalama icin kullanilabilir).
    float DrawText(float x, float y, const std::string& text, float pixelHeight,
        float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f) const;

    float MeasureTextWidth(const std::string& text, float pixelHeight) const;

private:
    GLuint m_texture = 0;
    std::unordered_map<char32_t, BitmapGlyph> m_glyphs;

    static void BuildGlyphTable(std::unordered_map<char32_t, BitmapGlyph>& glyphs, int atlasW, int atlasH);
};

extern BitmapFont g_HudFont;