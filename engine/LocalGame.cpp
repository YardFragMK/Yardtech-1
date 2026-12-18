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

#include "LocalGame.h"
#include "ModuleLoader.h"
#include "../game/src/Player.h"

namespace {
	constexpr int MAX_LOCAL_ENTITIES = 512;
	constexpr int LOCAL_CLIENT_INDEX = 0;

	std::vector<NetEntityState> s_entities;
}

void LocalGame_Reset() {
	s_entities.clear();
	g_Player = Player();
}

void LocalGame_Tick(float frameTime, const PlayerActionCommand& actions,
	const glm::vec3& eyePosition, float moveSpeed) {
	IServerGameDLL* server = GetServerDLL();
	if (server == nullptr) return;

	IBaseClientDLL* client = GetClientDLL();

	server->SetPlayerView(LOCAL_CLIENT_INDEX, eyePosition, moveSpeed);
	server->RunPlayerActions(LOCAL_CLIENT_INDEX, actions);
	server->GameFrame(frameTime);

	PlayerStats stats;
	if (server->GetPlayerStats(LOCAL_CLIENT_INDEX, &stats)) {
		g_Player.ApplyStats(stats);
		if (client != nullptr) client->ReceivePlayerStats(stats);
	}

	NetEntityState buffer[MAX_LOCAL_ENTITIES];
	int count = server->GetEntityStates(buffer, MAX_LOCAL_ENTITIES);
	s_entities.assign(buffer, buffer + count);
	if (client != nullptr) client->ReceiveEntityStates(buffer, count);
}

const std::vector<NetEntityState>& LocalGame_GetEntities() {
	return s_entities;
}