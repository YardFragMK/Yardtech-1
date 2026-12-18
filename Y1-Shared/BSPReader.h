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

//---------------------------------------------------------
//(.bsp version 30) header / lump yapisi
//---------------------------------------------------------

#pragma pack(push, 1)
struct BSPLump
{
    int32_t offset;
    int32_t length;
};

struct BSPHeader
{
    int32_t version;    //  30
    BSPLump  lumps[15]; // LUMP_ENTITIES = 0
};
#pragma pack(pop)

constexpr int LUMP_ENTITIES = 0;

// .bsp dosyasindan sadece entity lump'ini okur ve ham metin olarak dondurur.
// Basarisiz olursa bos string dondurur.
std::string ReadEntityLump(const std::string& bspPath);