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

bool LoadMap(const std::string& bspPath);

// BSP30 haritasi: carpisma (BSPMap) ve cizim (BSPMapRenderer) tarafini yukler, etkin haritayi BSP'ye alir.
bool LoadMapFromMemory(const std::vector<uint8_t>& bspData, const std::string& mapName);

// .ylv haritasi: carpisma (YlvMap) ve cizim (YlvRenderer) tarafini yukler, etkin haritayi bunlara alir.
bool LoadYlvMapFromMemory(const std::vector<uint8_t>& ylvData, const std::string& mapName);
