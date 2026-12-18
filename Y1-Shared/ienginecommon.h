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

#define ENGINE_CONSOLE_INTERFACE_VERSION "EngineConsole001"

enum ConVarFlags : int {
    CVAR_NONE = 0,
    CVAR_SINGLEPLAYER_ONLY = 1 << 0, // sunucuya bagliyken reddedilir
    CVAR_SERVER_ONLY = 1 << 1,       // yalnizca dedicated server konsolundan
    CVAR_CLIENT_ONLY = 1 << 2,
    CVAR_CHEAT = 1 << 3,             // nvs_cheats kapaliysa reddedilir
    CVAR_ARCHIVE = 1 << 4,           // config dosyasina kaydedilir
    CVAR_DEVELOPER = 1 << 5          // nvs_developer kapaliysa reddedilir
};

typedef void (*ConCommandFn)(int argc, const char* const* argv);

// Hem client hem server tarafindaki engine bu arayuzu sunar. DLL'ler komut ve
// degisken kaydini buradan yapar; degisken pointer'lari engine'e aittir ve
// surec boyunca sabit kalir.
class IEngineConsole {
public:
    virtual void Print(const char* message) = 0;
    virtual void Execute(const char* commandLine) = 0;
    virtual void RegisterCommand(const char* name, ConCommandFn fn, const char* help, int flags) = 0;
    virtual float* RegisterFloat(const char* name, float defaultValue, const char* help, int flags) = 0;
    virtual int* RegisterInt(const char* name, int defaultValue, const char* help, int flags) = 0;
};