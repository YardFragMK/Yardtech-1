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
#include"Windows.h"
#include"Window.h"
#include"SDL.h"
#include"renderer/Renderer.h"
#include"BSPMap.h"
#include"VFSypak.h"

class Engine {
public:
	Engine() = default;
	~Engine();
	bool initSystems(int argc = 0, char* argv[] = nullptr);
	void gameLoop();
	void windowsError(const std::wstring& message, const std::wstring& title);

private:
	int windowWidth = 1920;
	int windowHeight = 1080;
	SDL_GLContext glContext = nullptr;
	bool running=true;
	Uint64 lastCounter = 0;
	Window window1;
	void RenderFrame(float alpha, float deltaTime);

	std::string m_overrideMap = "";
	std::string m_gameDir = "";

};

extern Renderer renderer;
extern VirtualFileSystem vfs;