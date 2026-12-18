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
#include "playerstats.h"

// Client tarafindaki oyuncu "aynasi". Oyun durumunun sahibi server.dll'dir; bu sinif her
// tick'te server'dan gelen istatistikleri tutar ve HUD gibi tuketicilerin alanlari ve
// getter'lari okumasini saglar.
class Player {
public:
	int maxHealth = 200;
	int maxArmor = 200;
	int Health = 200;
	int Armor = 200;
	int CurrentWeapon = PISTOL;
	bool RGDitem = true; // client tarafi ozelligi: havada sert inis izni

	int GetCurrentBullet() const { return m_bullets; }
	int GetCurrentMaxBullet() const { return m_maxBullets; }
	int GetCurrentAmmo() const { return m_reserveAmmo; }
	bool IsReloading() const { return m_isReloading; }
	float GetCharge() const { return m_charge; } // testere donusu / lastgun sarji, 0..1

	void ApplyStats(const PlayerStats& stats);

private:
	int m_bullets = 15;
	int m_maxBullets = 15;
	int m_reserveAmmo = 60;
	bool m_isReloading = false;
	float m_charge = 0.0f;
};

extern Player g_Player;