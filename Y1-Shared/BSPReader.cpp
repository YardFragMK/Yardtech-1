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

#include "BSPReader.h"
#include <fstream>
#include <cstdio>
//#include"../engine/console/Console.h"

std::string ReadEntityLump(const std::string& bspPath){
    std::ifstream file(bspPath, std::ios::binary);
    if (!file) {
        //Console::Log("WARNING-> bsp acilamadi: " + bspPath + " NO:2");
        return "";
    }

    BSPHeader header{};
    file.read(reinterpret_cast<char*>(&header), sizeof(BSPHeader));

    if (header.version != 30) {
        //Console::Log("WARNING-> bsp versiyonu uyumlu degil" + header.version);
    }

    const BSPLump& entLump = header.lumps[LUMP_ENTITIES];

    std::string entityData(static_cast<size_t>(entLump.length), '\0');
    file.seekg(entLump.offset, std::ios::beg);
    file.read(entityData.data(), entLump.length);

    //Console::Log("=================================================");
    //Console::Log(bspPath);
    //Console::Log(bspPath + " Okunuyor");
    return entityData; // "{ \"key\" \"value\" ... } { ... } ..."
}