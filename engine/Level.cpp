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

#include "Level.h"
#include "Engine.h"
#include "MapLoader.h"
#include "ModuleLoader.h"
#include "LocalGame.h"
#include "Logger.h"
#include <cctype>
#include <vector>

namespace {
    std::string s_levelName;
    bool s_serverLevelActive = false;

    enum class MapFormat { Bsp, Ylv };

    // Acilacak harita dosyasi: modullere bildirilen ad (uzantisiz), VFS yolu ve bicim.
    struct MapFile {
        std::string levelName;
        std::string vfsPath;
        MapFormat format = MapFormat::Bsp;
    };

    bool EndsWithNoCase(const std::string& text, const char* suffix) {
        const std::string tail(suffix);
        if (text.size() < tail.size()) return false;

        const size_t start = text.size() - tail.size();
        for (size_t i = 0; i < tail.size(); ++i) {
            const char a = static_cast<char>(std::tolower(static_cast<unsigned char>(text[start + i])));
            const char b = static_cast<char>(std::tolower(static_cast<unsigned char>(tail[i])));
            if (a != b) return false;
        }
        return true;
    }

    // Istek bicimleri:
    //   "hangar.ylv", "cs_assault.bsp"  uzanti belirtilmis: yalnizca o dosya aranir
    //   "firstmap"                      uzantisiz: once .bsp, yoksa .ylv (eski davranis korunur;
    //                                   sunucudan gelen harita adlari da uzantisizdir)
    // Moduller (server.dll, client.dll) harita adini uzantisiz alir.
    bool ResolveMapFile(const std::string& request, MapFile& out) {
        constexpr size_t kExtensionLength = 4;   // ".bsp" / ".ylv"

        if (EndsWithNoCase(request, ".bsp") || EndsWithNoCase(request, ".ylv")) {
            const bool isYlv = EndsWithNoCase(request, ".ylv");
            out.levelName = request.substr(0, request.size() - kExtensionLength);
            out.format = isYlv ? MapFormat::Ylv : MapFormat::Bsp;
            out.vfsPath = "map/" + out.levelName + (isYlv ? ".ylv" : ".bsp");
            return vfs.Exists(out.vfsPath);
        }

        out.levelName = request;
        out.vfsPath = "map/" + request + ".bsp";
        out.format = MapFormat::Bsp;
        if (vfs.Exists(out.vfsPath)) return true;

        out.vfsPath = "map/" + request + ".ylv";
        out.format = MapFormat::Ylv;
        return vfs.Exists(out.vfsPath);
    }
}

const std::string& GetCurrentLevelName() {
    return s_levelName;
}

void UnloadLevel() {
    if (s_levelName.empty()) return;

    if (IBaseClientDLL* client = GetClientDLL()) client->LevelShutdown();

    if (s_serverLevelActive) {
        if (IServerGameDLL* server = GetServerDLL()) {
            server->ClientDisconnect(0);
            server->LevelShutdown();
        }
        s_serverLevelActive = false;
    }

    s_levelName.clear();
    LocalGame_Reset();
}

bool LoadLevel(const std::string& mapName, bool runLocalServer) {
    UnloadLevel();

    MapFile mapFile;
    if (!ResolveMapFile(mapName, mapFile)) {
        Logger::error("Harita bulunamadi: " + mapName + " (map/<ad>.bsp ya da map/<ad>.ylv)");
        return false;
    }

    std::vector<uint8_t> buffer = vfs.ReadFile(mapFile.vfsPath);
    const bool loaded = (mapFile.format == MapFormat::Ylv)
        ? LoadYlvMapFromMemory(buffer, mapFile.levelName)
        : LoadMapFromMemory(buffer, mapFile.levelName);
    if (buffer.empty() || !loaded) {
        Logger::error("Harita yuklenemedi: " + mapFile.vfsPath);
        return false;
    }

    LocalGame_Reset();

    // Seviye adi server baslatilmadan once atanir: IWorldQuery::GetMapName
    // server'in LevelInit'i sirasinda da gecerli olmalidir.
    s_levelName = mapFile.levelName;

    if (runLocalServer) {
        if (IServerGameDLL* server = GetServerDLL()) {
            if (!server->LevelInit(mapFile.levelName.c_str())) {
                Logger::error("server.dll LevelInit basarisiz: " + mapFile.levelName);
                s_levelName.clear();
                return false;
            }

            // Yerel oyunda tek oyuncu 0 numarali slota baglanir.
            server->ClientConnect(0, "Player");
            server->ClientPutInServer(0);
            s_serverLevelActive = true;
        }
    }

    if (IBaseClientDLL* client = GetClientDLL()) {
        client->LevelInit(mapFile.levelName.c_str());
    }
    return true;
}
