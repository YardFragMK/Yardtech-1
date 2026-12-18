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
#include <glm/glm.hpp>
#include "ienginecommon.h"
#include "iservergamedll.h"
#include "ServerPlayer.h"

struct PlayerSlot {
    bool connected = false;
    ServerPlayer player;
    glm::vec3 eyePosition{ 0.0f };
    float moveSpeed = 320.0f;
};

// server.dll'in modul-ici paylasilan durumu: engine arayuzleri ve oyuncu slotlari.
// Yalnizca bu DLL'in icinden erisilir; baska modullerle paylasilmaz.
class ServerContext {
public:
    static constexpr int MAX_PLAYERS = 16;

    IEngineConsole* console = nullptr;
    IEngineServer* engine = nullptr;
    IWorldQuery* world = nullptr;
    PlayerSlot slots[MAX_PLAYERS];

    void Log(const char* message) const;
    PlayerSlot* GetSlot(int clientIndex);
    // Bagli oyuncular arasinda verilen noktaya en yakin olani; yoksa nullptr.
    PlayerSlot* FindNearestPlayer(const glm::vec3& from);
};

ServerContext& Ctx();