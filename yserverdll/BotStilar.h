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
#include "e_BotBase.h"

class BotStilar : public e_BotBase {
public:
    void SpawnAt(const glm::vec3& spawnPosition, int difficulty, int32_t id);

    void Spawn() override;
    void Live(float deltaTime) override;
    void Run(float deltaTime) override;
    void Shoot() override;
    uint16_t GetClassId() const override;

private:
    enum class State { Cooldown, Firing, Jumping };
    State m_state = State::Cooldown;
    float m_stateTimer = 0.0f;
    int m_shotsFiredThisBurst = 0;

    glm::vec3 m_jumpVelocity{ 0.0f };
    float m_groundY = 0.0f;
    bool m_contactDamageDealtThisJump = false;

    static constexpr int BURST_COUNT = 6;
    static constexpr float FIRE_INTERVAL = 0.15f;
    static constexpr float COOLDOWN_TIME = 2.5f;

    static constexpr float JUMP_HORIZONTAL_SPEED = 220.0f;
    static constexpr float JUMP_VERTICAL_SPEED = 260.0f;
    static constexpr float JUMP_GRAVITY = 700.0f;
    static constexpr float CONTACT_RADIUS = 40.0f;

    void StartJumpTowardPlayer();
    void UpdateJump(float deltaTime);
};