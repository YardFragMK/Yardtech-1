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
#include <string>
#include <vector>
#include <functional>
#include <windows.h>
#include <GL/gl.h>
#include "viewsetup.h"

struct MenuButton {
    float x, y, w, h;
    std::string label;
    std::function<void()> onClick;
    bool hovered = false;
};

class MainMenu {
public:
    static void Init();
    static void Update(float deltaTime);
    static void Render(int windowWidth, int windowHeight);

    static void HandleMouseMove(int mx, int my);
    static void HandleMouseClick(int mx, int my);

    // Kendi buton duzenini kurmak icin: once ClearButtons(), sonra istedigin kadar AddButton.
    static void ClearButtons();
    static void AddButton(float x, float y, float w, float h, const std::string& label, std::function<void()> onClick);

    // MenuStatic arkaplan resmi (TGA). Basarisiz olursa duz koyu renge duser.
    static bool LoadBackgroundImage(const std::string& tgaPath);
    static bool LoadBackgroundImageFromMemory(const std::vector<uint8_t>& buffer);

    // MenuLive'da dunyayi cizerken kullanilan, yavasca donen menu kamerasi:
    // client.dll'in verdigi konum korunur, sadece bakis acilari ustune yazilir.
    static void ApplyLiveView(ViewSetup& view);

private:
    static void UpdateLiveCamera(float deltaTime);

    static GLuint s_bgTexture;
    static std::vector<MenuButton> s_buttons;
    static float s_liveCamYaw;
};