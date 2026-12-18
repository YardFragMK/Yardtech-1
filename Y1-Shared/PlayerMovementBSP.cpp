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

#include "PlayerMovement.h"
#include "iworldquery.h"
#include "ICollisionWorld.h"

namespace {
    // ICollisionWorld'u IWorldQuery arayuzune uyarlayan, yalnizca fizik icin yeterli bir
    // sarmalayici. Entity ve harita adi sorgulari bu yolda kullanilmaz. Hangi harita bicimi
    // (BSP30, YLV) oldugunu bilmez; bu yuzden bu dosya BSPMap kodunu link etmez.
    class CollisionWorldQueryAdapter : public IWorldQuery {
    public:
        explicit CollisionWorldQueryAdapter(const ICollisionWorld& world) : m_world(world) {}

        bool IsLoaded() const override { return true; }
        const char* GetMapName() const override { return ""; }

        TraceResult TraceLine(const glm::vec3& start, const glm::vec3& end, int hullIndex) const override {
            return m_world.TraceLine(start, end, hullIndex);
        }
        glm::vec3 SlideMove(const glm::vec3& start, const glm::vec3& end, int hullIndex) const override {
            return m_world.SlideMove(start, end, hullIndex);
        }
        bool IsPointSolid(const glm::vec3& position, int hullIndex) const override {
            return m_world.IsPointSolid(position, hullIndex);
        }

        int GetEntityCount() const override { return 0; }
        const char* GetEntityKeyValue(int, const char*) const override { return nullptr; }

        bool GetBrushModelBounds(int modelIndex, glm::vec3* outMins, glm::vec3* outMaxs) const override {
            return m_world.GetModelBounds(modelIndex, outMins, outMaxs);
        }

    private:
        const ICollisionWorld& m_world;
    };
}

PlayerPhysicsEvents SimulatePlayerPhysics(
    PlayerPhysicsState& state,
    const PlayerInputCommand& input,
    const ICollisionWorld& world,
    float deltaTime,
    float gravity,
    float jumpforce)
{
    CollisionWorldQueryAdapter adapter(world);
    return SimulatePlayerPhysics(state, input, adapter, deltaTime, gravity, jumpforce);
}