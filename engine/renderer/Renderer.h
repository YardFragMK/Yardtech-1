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
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
//#include<glad/glad.h>
#include<glm/glm.hpp>
#include<glm/gtc/type_ptr.hpp>
#include"viewsetup.h"
#include"../console/Console.h"
#include"PostProcess.h"

class Renderer {
public:
	bool Init(int width, int height);
	void BeginFrame(const ViewSetup& view);
	void EndFrame();
	void DrawTestTriangle();

	void ToggleRetroMode() {
		m_retroMode = !m_retroMode;
	}
	void SetRetroMode(bool enable);
	bool IsRetroMode() const { return m_retroMode; }

	const glm::dmat4 GetProjectionMatrix() const { return m_lastProjection; }
	const glm::dmat4 GetViewMatrix() const { return m_lastView; }

	// Tam ekran efektleri (CRT, ruya, su alti, kara delik).
	PostProcess& GetPostProcess() { return m_postProcess; }

private:
	GLuint m_retroTexture = 0;
	bool m_retroMode = false;
	int m_windowWidth = 1920;
	int m_windowHeight = 1080;
	const int RETRO_WIDTH = 320;
	const int RETRO_HEIGHT = 240;

	glm::dmat4 m_lastProjection = glm::mat4(1.0f);
	glm::dmat4 m_lastView = glm::mat4(1.0f);
	ViewSetup m_lastViewSetup;
	PostProcess m_postProcess;

	void ApplyProjection(int width, int height, const ViewSetup& view);
};