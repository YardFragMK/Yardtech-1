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
#include <vector>
#include <cstdint>
#include <windows.h>
#include <GL/gl.h>

// Half-Life WAD3 texture paketi okuyucu.
// Bir .wad dosyasindaki tum miptex'leri decode edip
// isimle (uppercase) erisilebilir GL texture'lara cevirir.
class WadFile {
public:
    bool Load(const std::string& wadPath);
    bool LoadFromMemory(const std::vector<uint8_t>& wadData);

    // isim HL'de case-insensitive, biz hep uppercase karsilastiriyoruz
    GLuint GetTexture(const std::string& name, int* outWidth = nullptr, int* outHeight = nullptr) const;
    bool Contains(const std::string& name) const;
    bool IsMasked(const std::string& name) const;

private:
    struct Entry {
        GLuint glTex = 0;
        int width = 0;
        int height = 0;
        bool isMasked = false;
    };
    std::unordered_map<std::string, Entry> m_textures;

    static std::string ToUpper(const std::string& s);
};

// bpp=8 indexed data + 256 renkli palet -> RGBA8 buffer
// name '{' ile basliyorsa index 255 transparan kabul edilir (HL convention)
std::vector<uint8_t> DecodeIndexedToRGBA(const uint8_t* indices, int width, int height,
    const uint8_t* palette, bool useColorKey);

GLuint CreateGLTextureFromRGBA(const std::vector<uint8_t>& rgba, int width, int height);