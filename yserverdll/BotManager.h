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
#include <memory>
#include <vector>
#include <glm/glm.hpp>
#include "e_BotBase.h"
#include "BotProjectile.h"
#include "netentity.h"

class BotManager {
public:
    // Dunyanin entity listesini tarar; "bot_stilar" siniflarinin her biri icin
    // bir bot olusturur. "origin" ve "difficulty" anahtarlari okunur.
    static void Init();
    static void Shutdown();

    static void Update(float deltaTime);
    static void SpawnProjectile(const glm::vec3& origin, const glm::vec3& direction, float speed, int damage);
    // Silah sistemi (Combat) vurus testi icin botlara erisir.
    static std::vector<std::unique_ptr<e_BotBase>>& GetBots() { return s_bots; }

    // Canli bot ve mermileri replikasyon icin entity durumlarina cevirir.
    static int CollectEntityStates(NetEntityState* outStates, int maxCount);

private:
    static std::vector<std::unique_ptr<e_BotBase>> s_bots;
    static std::vector<BotProjectile> s_projectiles;
    static int32_t s_nextEntityId;

    static void UpdateProjectiles(float deltaTime);
};