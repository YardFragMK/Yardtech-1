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

// Ayarlar penceresi: YGUI (ImGui tabanli) ile cizilir. Sekmeler ve kontroller
// her karede YGUI cagrilariyla tanimlanir; fare ve klavye girdisini ImGui isler,
// bu sinif yalnizca acik/kapali durumunu tutar.
class Settings {
public:
    static void Open();
    static void Close();
    static bool IsOpen();

    // YGUI::NewFrame ile YGUI::EndFrame arasinda cagrilmalidir.
    static void Render(int windowWidth, int windowHeight);

private:
    enum class Category { Graphics = 0, Sound, Gameplay, Count };

    static bool s_open;
    static Category s_activeCategory;

    static void DrawGraphicsTab();
    static void DrawSoundTab();
    static void DrawGameplayTab();
};