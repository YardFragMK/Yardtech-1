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
#include <glm/glm.hpp>
#include "playerstats.h"

// Ileri bildirimler: bu dosyanin harita siniflarina header seviyesinde
// bagimli olmasina gerek yok, sadece referans gecirilecek.
class ICollisionWorld;
class IWorldQuery;

// Bir oyuncunun fizik simulasyonu icin gereken tum durumu tasir. Ne client'a
// ne server'a ozgu bir kavram icermez -- sadece sayilar ve bayraklar. Hem
// server'in yetkili simulasyonunda hem client'in tahminde (prediction)
// ayni struct kullanilir. Havada nasil kalindigi (ziplama/sert inis) bilgisi de
// burada tutulur; her tick'te yeniden olusturulan bir state bu bayraklari
// kaybeder ve inis olaylari hic tetiklenmez, bu yuzden state kalici tutulmalidir.
struct PlayerPhysicsState {
    glm::vec3 position{ 0.0f };
    float verticalVelocity = 0.0f;
    bool onGround = false;
    bool isCrouching = false;

    bool airborneFromJump = false;
    bool airborneFromHardSlam = false;
};

// O anki tick'te oyuncunun ne yapmak istedigini tasir. Client bunu klavyeden
// okuyup gonderir; server aynen bu komutu kullanarak simulasyonu kosturur --
// boylece iki taraf da ayni girdiyle ayni sonuca ulasir (deterministik).
struct PlayerInputCommand {
    bool jumpPressed = false;   // bu tick'te YENI basildi mi (latch, cagiran taraf hesaplar)
    bool ctrlPressed = false;   // bu tick'te YENI basildi mi
    bool ctrlHeld = false;      // su an basili mi
    bool noclip = false;
    bool consoleOpen = false;   // konsol/menu acikken fizik dondurulur
    float yaw = 0.0f;           // bakis yonu (yatay hareket vektorunu hesaplamak icin)
    float moveForwardAxis = 0.0f; // -1..1, W/S
    float moveRightAxis = 0.0f;   // -1..1, D/A
    float moveSpeed = 320.0f;
    bool canHardSlam = true;
    float pitch = 0.0f;

    // Silah eylemleri (atis, reload, silah degistirme); fizikte kullanilmaz,
    // oyun mantigini (server.dll) besler.
    PlayerActionCommand actions;
};

// Fizigin bu tick'te urettigi olaylar. Cagiran taraf (client) bunlari gorsel
// efektler (landing shake gibi) tetiklemek icin kullanir; bu struct'in
// kendisi hicbir gorsel kavram icermez, sadece "ne oldu" bilgisini tasir.
struct PlayerPhysicsEvents {
    bool jumpLanded = false;
    bool hardSlamLanded = false;
};

// GoldSrc hull yari-yukseklikleri.
namespace PlayerPhysicsConstants {
    constexpr float HALF_STAND = 36.0f;
    constexpr float HALF_CROUCH = 18.0f;
    constexpr float HULL_DIFF = HALF_STAND - HALF_CROUCH;
    constexpr float FALL_GRAVITY_MULTIPLIER = 1.6f;
    constexpr float HARD_SLAM_VELOCITY_MULTIPLIER = 4.0f;
}

// Bir tick'lik fizik simulasyonunu kosturur. state icindeki degerleri yerinde
// gunceller, o tick'te olusan olaylari dondurur. Hicbir global degiskene
// (kamera, konsol, cvar, SDL) dokunmaz; harita erisimi IWorldQuery uzerindendir.
PlayerPhysicsEvents SimulatePlayerPhysics(
    PlayerPhysicsState& state,
    const PlayerInputCommand& input,
    const IWorldQuery& map,
    float deltaTime,
    float gravity,
    float jumpforce
);

// Uyumluluk: BSPMap'i dogrudan tutan kodlar (dedicated server, NetClient
// reconciliation) icin. Gerceklestirmesi PlayerMovementBSP.cpp'dedir; bu
// sayede yalnizca bunu kullanan moduller BSPMap kodunu link eder.
PlayerPhysicsEvents SimulatePlayerPhysics(
    PlayerPhysicsState& state,
    const PlayerInputCommand& input,
    const ICollisionWorld& world,
    float deltaTime,
    float gravity,
    float jumpforce
);