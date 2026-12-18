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
#include "PlayerMovement.h"

// Istemcinin sunucuya olan ag baglantisini ve prediction/reconciliation
// icin gereken input gecmisini yonetir. ClientPlayerController, her tick'te
// SendInputCommand'i cagirir; server'dan gelen otoriter durumlar Update()
// icinde islenip reconciliation tetiklenir, sonuc GetReconciledState() ile
// okunur.
class NetClient {
public:
    static bool Connect(const std::string& hostAddress);
    static void Disconnect();

    // Her karede cagrilmasi gerekir; sunucudan gelen paketleri isler ve
    // gerekiyorsa reconciliation yapar.
    static void Update(float gravity, float jumpforce);

    static bool IsConnected();

    // Bu tick'in input'unu sunucuya gonderir ve kendi tahmin gecmisine
    // (localState ile birlikte) kaydeder. localState, bu input uygulandiktan
    // SONRAKI client tahminidir -- cagiran taraf SimulatePlayerPhysics'i
    // cagirdiktan hemen sonra buraya iletmelidir.
   static void SendInputCommand(const PlayerInputCommand& cmd, float deltaTime);

    // Reconciliation sonrasi son bilinen dogru (server tarafindan onaylanmis,
    // henuz onaylanmamis input'lar tekrar oynatilarak guncellenmis) durumu
    // dondurur. ClientPlayerController, kendi tahmini yerine bunu kullanabilir.
    static bool HasReconciledState();
    static const PlayerPhysicsState& GetReconciledState();

    // Sunucudan yeni bir harita bildirimi geldiyse true doner ve haritanin
    // adini outMapName'e yazar; ayni zamanda bayragi temizler (bir sonraki
    // cagrida tekrar true donmez). Cagiran taraf (Engine::gameLoop) bunu her
    // karede kontrol edip gerekiyorsa LoadMap cagirir.
    static bool PollMapChange(std::string& outMapName);
};