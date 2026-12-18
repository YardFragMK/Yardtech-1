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
#include "FxCommon.h"

// Entry points of the individual effects. The director (WeaponEffects.cpp) decides
// WHEN to call them; each Fx*.cpp file decides what the effect looks like.
namespace Fx {

    //--- Particle emitters -------------------------------------------------------
    void SpawnExplosion(const glm::vec3& center, float radius);
    void SpawnBfgExplosion(const glm::vec3& center, float radius);
    void SpawnRayBeamFlashes(const NetEntityState& beam);

    void EmitFog(const NetEntityState& cloud, EmitterState& state, float deltaTime, bool justAppeared);
    void EmitPool(const NetEntityState& pool, EmitterState& state, float deltaTime, bool justAppeared, bool isAcid);
    void EmitProjectileTrail(const NetEntityState& projectile, EmitterState& state, float deltaTime);

    //--- Geometry drawn every frame (translucent pass, depth writes off) ---------
    void DrawEnergyOrb(const glm::vec3& center, float size, const glm::vec3& color, float seed, float spikes,
        float timeSeconds, const CameraBasis& camera);
    void DrawRayBeam(const NetEntityState& beam, const CameraBasis& camera);
    void DrawLiquidPool(const NetEntityState& pool, EmitterState& state, bool isAcid, float timeSeconds);

}  // namespace Fx