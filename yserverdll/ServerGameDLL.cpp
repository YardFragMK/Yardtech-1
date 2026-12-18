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
#include <string>
#include "iservergamedll.h"
#include "ienginecommon.h"
#include "ServerContext.h"
#include "BotManager.h"
#include "Combat.h"

// server.dll'in gercek gerceklestirmesi. Hem oyun exe'si (tek oyunculu/listen
// server) hem dedicated server tarafindan yuklenir; host'a ozgu hicbir sey
// bilmez, yalnizca arayuzleri kullanir.
class ServerGameDLL : public IServerGameDLL {
public:
    bool DLLInit(CreateInterfaceFn engineFactory) override {
        ServerContext& ctx = Ctx();
        ctx.console = GetInterface<IEngineConsole>(engineFactory, ENGINE_CONSOLE_INTERFACE_VERSION);
        ctx.engine = GetInterface<IEngineServer>(engineFactory, ENGINE_SERVER_INTERFACE_VERSION);

        if (ctx.console == nullptr) return false;

        ctx.Log("server.dll: DLLInit basarili");
        if (ctx.engine == nullptr) ctx.Log("server.dll: IEngineServer saglanamadi");
        return true;
    }

    void DLLShutdown() override {
        ServerContext& ctx = Ctx();
        ctx.Log("server.dll: DLLShutdown");
        Combat::Reset();
        BotManager::Shutdown();
        ctx.world = nullptr;
        ctx.engine = nullptr;
        ctx.console = nullptr;
    }

    bool LevelInit(const char* mapName) override {
        ServerContext& ctx = Ctx();

        ctx.world = (ctx.engine != nullptr) ? ctx.engine->GetWorld() : nullptr;
        if (ctx.world == nullptr) {
            ctx.Log("server.dll: dunya sorgu arayuzu yok, LevelInit basarisiz");
            return false;
        }

        for (PlayerSlot& slot : ctx.slots) slot = PlayerSlot();

        Combat::Reset();
        BotManager::Init();
        ctx.Log((std::string("server.dll: LevelInit ") + (mapName ? mapName : "")).c_str());
        return true;
    }

    void LevelShutdown() override {
        ServerContext& ctx = Ctx();
        Combat::Reset();
        BotManager::Shutdown();
        for (PlayerSlot& slot : ctx.slots) slot = PlayerSlot();
        ctx.world = nullptr;
        ctx.Log("server.dll: LevelShutdown");
    }

    void GameFrame(float frameTime) override {
        ServerContext& ctx = Ctx();

        for (int i = 0; i < ServerContext::MAX_PLAYERS; i++) {
            PlayerSlot& slot = ctx.slots[i];
            if (slot.connected) slot.player.Think(frameTime, i, slot.eyePosition);
        }

        Combat::Update(frameTime);
        BotManager::Update(frameTime);
    }

    bool ClientConnect(int clientIndex, const char*) override {
        PlayerSlot* slot = Ctx().GetSlot(clientIndex);
        if (slot == nullptr) return false;

        *slot = PlayerSlot();
        slot->connected = true;
        return true;
    }

    void ClientPutInServer(int) override {}

    void ClientDisconnect(int clientIndex) override {
        if (PlayerSlot* slot = Ctx().GetSlot(clientIndex)) *slot = PlayerSlot();
    }

    // Oyuncu hareketi Faz 3'te server'a tasinacak.
    void RunPlayerCommand(int, const PlayerInputCommand&, float) override {}
    bool GetPlayerState(int, PlayerPhysicsState*) override { return false; }

    void SetPlayerView(int clientIndex, const glm::vec3& eyePosition, float moveSpeed) override {
        PlayerSlot* slot = Ctx().GetSlot(clientIndex);
        if (slot == nullptr || !slot->connected) return;

        slot->eyePosition = eyePosition;
        slot->moveSpeed = moveSpeed;
    }

    void RunPlayerActions(int clientIndex, const PlayerActionCommand& actions) override {
        PlayerSlot* slot = Ctx().GetSlot(clientIndex);
        if (slot == nullptr || !slot->connected) return;

        slot->player.QueueActions(actions);
    }

    bool GetPlayerStats(int clientIndex, PlayerStats* outStats) override {
        PlayerSlot* slot = Ctx().GetSlot(clientIndex);
        if (slot == nullptr || !slot->connected || outStats == nullptr) return false;

        *outStats = slot->player.GetStats();
        return true;
    }

    int GetEntityStates(NetEntityState* outStates, int maxCount) override {
        if (outStates == nullptr || maxCount <= 0) return 0;

        int count = BotManager::CollectEntityStates(outStates, maxCount);
        count += Combat::CollectEntityStates(outStates + count, maxCount - count);
        return count;
    }
};

EXPOSE_SINGLE_INTERFACE(ServerGameDLL, IServerGameDLL, SERVER_GAME_DLL_INTERFACE_VERSION);