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

#include "pch.h"
#include "ServerContext.h"
#include <cfloat>

ServerContext& Ctx() {
    static ServerContext context;
    return context;
}

void ServerContext::Log(const char* message) const {
    if (console != nullptr) console->Print(message);
}

PlayerSlot* ServerContext::GetSlot(int clientIndex) {
    if (clientIndex < 0 || clientIndex >= MAX_PLAYERS) return nullptr;
    return &slots[clientIndex];
}

PlayerSlot* ServerContext::FindNearestPlayer(const glm::vec3& from) {
    PlayerSlot* best = nullptr;
    float bestDistance = FLT_MAX;

    for (PlayerSlot& slot : slots) {
        if (!slot.connected) continue;

        float distance = glm::length(slot.eyePosition - from);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = &slot;
        }
    }
    return best;
}