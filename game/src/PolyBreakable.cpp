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

#include"PolyBreakable.h"
#include <cstdio>

PolyBreakable::PolyBreakable(const Entity& ent)
{
    if (const std::string* targetname = ent.Get(EntityKeys::Targetname))
        name = *targetname;

    health = ent.GetInt(EntityKeys::Health, 100);

    material = static_cast<BreakableMaterial>(ent.GetInt(EntityKeys::Material));
}

void PolyBreakable::Damage()
{
    health -= 25; // Geçici
    Console::Log("Hasar aldı");

    if (health <= 0)
        Break();
}

void PolyBreakable::Break()
{
    switch (material)
    {
        case BreakableMaterial::Wood:
            Console::Log("Odun kırıldı");
            break;

        case BreakableMaterial::Glass:
            Console::Log("Cam kırıldı");
            break;
        case BreakableMaterial::UnbreakableGlass:
            break;

        case BreakableMaterial::Metal:
            Console::Log("Metal kırıldı");
            break;

        default:
            Console::Log("kırıldı");
            break;
    }
}