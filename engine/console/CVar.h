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

// Engine'e (exe) ait degiskenler. Kamera/girdi ayarlari (cm_sensitivity, cm_speed
// vb.) client.dll'in kaydettigi degiskenlerdir ve ConVarRegistry'de yasar.
class CVar {
public:
	bool cm_noclip = false;
	bool nvs_cheats = true;
	int nvs_developer = 1;
	float nvs_gravity = 900.0f;   // unit/s^2
	float nvs_jumpforce = 250.0f; // unit/s, ziplama baslangic dikey hizi
	float nvs_mastervolume = 1.0f; // 0.0-1.0
	float nvs_musicvolume = 1.0f;  // 0.0-1.0

	void cm_noclipF(int cm_noclipValue);
	void nvs_cheatsF(int nvs_cheatsValue);
	void nvs_developerF(int developer);
	void nvs_gravityF(float value);
	void nvs_jumpforceF(float value);
	void helpF() const;
	void r_retromodeF(int r_retromodeValue);
	void nvs_doombarenabledF(int value);
};

extern CVar g_CVar;