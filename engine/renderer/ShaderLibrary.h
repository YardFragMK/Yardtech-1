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
#include "ShaderProgram.h"

// Adla erisilen shader programlari. "ad" icin shader/<ad>.frag ve
// shader/<vertAd>.vert dosyalari VFS'ten okunur (vertAd bos ise <ad>.vert).
// Boylece birden fazla fragment shader ortak bir vertex shader'i paylasabilir.
namespace ShaderLibrary {
    bool Load(const std::string& name, const std::string& vertName = "");

    // Yuklenmemis ya da hatali programlar icin nullptr doner. Isaretci, yeniden
    // yuklemelerde (shader_reload) gecerli kalir; yine de her karede sorgulanmasi onerilir.
    ShaderProgram* Get(const std::string& name);

    void ReloadAll();

    // Konsola "shader_reload" komutunu ekler.
    void RegisterCommands();
}