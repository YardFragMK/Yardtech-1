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
#include <map>
#include <cstdlib>

// ---------------------------------------------------------
// Entity temsili: ham key-value harita
// ---------------------------------------------------------
struct Entity{
    std::map<std::string, std::string> keyValues;

    const std::string* Get(const std::string& key) const{
        auto it = keyValues.find(key);
        return (it != keyValues.end()) ? &it->second : nullptr;
    }

    bool Is(const std::string& classnameToCheck) const{
        const std::string* cn = Get("classname");
        return cn && *cn == classnameToCheck;
    }

    // Yardimci: sayisal deger okuma (orn. "material" "1" -> 1)
    int GetInt(const std::string& key, int defaultValue = 0) const{
        const std::string* v = Get(key);
        return v ? std::atoi(v->c_str()) : defaultValue;
    }

    float GetFloat(const std::string& key, float defaultValue = 0.0f) const{
        const std::string* v = Get(key);
        return v ? static_cast<float>(std::atof(v->c_str())) : defaultValue;
    }
};

// Ham entity metnini (BSPReader::ReadEntityLump ciktisi) parse edip
// Entity listesine cevirir.
std::vector<Entity> ParseEntities(const std::string& entityText);


namespace EntityKeys
{
    constexpr const char* Classname = "classname";
    constexpr const char* Origin = "origin";
    constexpr const char* Model = "model";
    constexpr const char* Angle = "angle";
    constexpr const char* Angles = "angles";
    constexpr const char* Spawnflags = "spawnflags";
    constexpr const char* Targetname = "targetname";
    constexpr const char* Target = "target";
    constexpr const char* RenderMode = "rendermode";
    constexpr const char* RenderAmt = "renderamt";
    constexpr const char* RenderColor = "rendercolor";
    constexpr const char* Health = "health";

    // poly_breakable
    constexpr const char* Material = "material";
    constexpr const char* Gibmodel = "gibmodel";
    constexpr const char* Explosion = "explosion";
}

// ---------------------------------------------------------
// "classname" isimleri
// ---------------------------------------------------------
namespace EntityClassnames
{
    constexpr const char* Worldspawn = "worldspawn";
    constexpr const char* PolyBreakable = "poly_breakable";
    constexpr const char* PolyDoor = "poly_door";
    constexpr const char* PolyWall = "poly_wall";
    constexpr const char* PlayerStart = "player_start";
    constexpr const char* LightEntity = "light";
}

// ---------------------------------------------------------
// poly_breakable "material" alaninin deger isimleri
// ---------------------------------------------------------
enum class BreakableMaterial {
    Glass = 0,
    Wood = 1,
    Metal = 2,
    Flesh = 3,
    CinderBlock = 4,
    CeilingTile = 5,
    Computer = 6,
    UnbreakableGlass = 7,
    Rocks = 8
};