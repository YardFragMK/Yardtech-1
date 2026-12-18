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
#include <cstdint>
#include <glm/glm.hpp>

// Entity sinif kimlikleri. Engine bu degerleri yorumlamaz; oyun (server.dll) ve onu
// cizen taraf (client/exe) arasinda ortak sozlesmedir.
enum EntityClassId : uint16_t {
    ENT_CLASS_NONE = 0,
    ENT_CLASS_BOT_STILAR = 1,
    ENT_CLASS_PROJECTILE = 2,    // botlarin enerji topu

    // Oyuncu silahlarinin mermileri
    ENT_CLASS_ROCKET = 10,
    ENT_CLASS_GRENADE = 11,
    ENT_CLASS_FOG_BOMB = 12,
    ENT_CLASS_LAVA_BOMB = 13,
    ENT_CLASS_SAWBLADE = 14,
    ENT_CLASS_STAPLE_BALL = 15,
    ENT_CLASS_LAST_BALL = 16,
    ENT_CLASS_ACID_BOMB = 17,

    // Gecici gorsel etkiler ve alan tehlikeleri
    ENT_CLASS_BEAM = 20,         // raygun isini
    ENT_CLASS_EXPLOSION = 21,
    ENT_CLASS_FOG_CLOUD = 22,
    ENT_CLASS_LAVA_POOL = 23,
    ENT_CLASS_ACID_POOL = 24,
    ENT_CLASS_BFG_EXPLOSION = 25
};

// Gecici etkilerin omru (saniye). Sis ve havuzlarda omur NetEntityState::pitch alanindadir.
constexpr float BEAM_EFFECT_LIFE = 0.90f;
constexpr float EXPLOSION_EFFECT_LIFE = 0.50f;
constexpr float BFG_EXPLOSION_LIFE = 1.20f;

// Server'in client'a bildirdigi entity ozeti (replikasyon). Alan anlamlari sinifa gore:
//  - mermiler: origin konum, yaw/pitch ucus yonu (derece); testerede flags = donus * 100
//  - BEAM: origin baslangic, yaw/pitch yon, flags = uzunluk, health = yas (santisaniye)
//  - EXPLOSION, BFG_EXPLOSION: flags = yaricap, health = yas (santisaniye)
//  - FOG_CLOUD, LAVA_POOL, ACID_POOL: flags = yaricap, health = yas (santisaniye), pitch = toplam omur (sn)
struct NetEntityState {
    int32_t id = 0;
    uint16_t classId = ENT_CLASS_NONE;
    uint16_t flags = 0;
    int16_t health = 0;
    glm::vec3 origin{ 0.0f };
    float yaw = 0.0f;
    float pitch = 0.0f;
};