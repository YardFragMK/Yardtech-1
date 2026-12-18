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

#include "KeyInput.h"
#include "console/Console.h"
#include "GameState.h"
#include "MainMenu.h"
#include "PauseMenu.h"
#include "Settings.h"
#include "ServerMenu.h"
#include "InputBridge.h"
#include "YguiBridge.h"
#include <SDL.h>

void KeyInput::Update(bool& running)
{
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        Console::HandleEvent(event);

        // Oyun girdisi client.dll'e, menu girdisi YGUI'ye gider. YGUI penceresi
        // yokken olaylar ImGui tarafinda zararsizca yok sayilir.
        ForwardEventToClient(event, Console::IsOpen());
        ForwardEventToYgui(event, Console::IsOpen());

        // Ayarlar veya sunucu listesi acikken altindaki FFP menulere girdi gitmez.
        const bool modalOpen = Settings::IsOpen() || ServerMenu::IsOpen();

        if (!Console::IsOpen() && !modalOpen) {
            if (event.type == SDL_MOUSEMOTION) {
                if (g_State == GameState::Paused) {
                    PauseMenu::HandleMouseMove(event.motion.x, event.motion.y);
                }
                else if (g_State != GameState::Playing) {
                    MainMenu::HandleMouseMove(event.motion.x, event.motion.y);
                }
            }

            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                if (g_State == GameState::Paused) {
                    PauseMenu::HandleMouseClick(event.button.x, event.button.y);
                }
                else if (g_State != GameState::Playing) {
                    MainMenu::HandleMouseClick(event.button.x, event.button.y);
                }
            }
        }

        if (event.type == SDL_QUIT) {
            running = false;
        }

        if (event.type == SDL_KEYDOWN) {
            if (event.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
                if (ServerMenu::IsOpen()) {
                    ServerMenu::Close();
                }
                else if (Settings::IsOpen()) {
                    Settings::Close();
                }
                else if (g_State == GameState::Paused) {
                    ResumeFromPause();
                }
                else if (g_State == GameState::Playing) {
                    EnterPaused();
                }
                else {
                    running = false;
                }
            }

            if (event.key.keysym.scancode == SDL_SCANCODE_GRAVE) {
                Console::Toggle();
            }
        }
    }
}