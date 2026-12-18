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
#include"../Logger.h"
#include<vector>
#include<string>
#include<SDL.h>

class Console {
public:
	static void Init();
	static void Toggle();
	static void Shutdown();
	static bool IsOpen();
	static void HandleEvent(const SDL_Event& event);

	static void Update(float deltaTime);
	static void Render(int windowWidth, int windowHeight);
	static void Log(const std::string& line);
	static void DrawTextAt(float x, float y, const std::string& text, float r = 1.0f, float g = 1.0f, float b = 1.0f);
	static void ExecuteLine(const std::string& line);

private:
	static void ExecuteCommand();
	static bool s_open;
	static std::string s_input;

	static std::vector<std::string> s_log; // komut ciktilari / gecmis
	static float s_currentHeight; // pikselde, o an ekranda kapladigi yukseklik
	static float s_targetHeight;  // acikken ulasmasi gereken hedef yukseklik
	static float s_slideSpeed;    // ne kadar hizli acilip kapanacak
};