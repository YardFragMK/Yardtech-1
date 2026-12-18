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
#include "ienginecommon.h"

// DLL'lerin IEngineConsole uzerinden kaydettigi komut ve degiskenlerin deposu.
// Konsol, kendi sabit komutlarini bulamazsa satiri buraya yonlendirir. Kayit
// bayraklari (tek oyunculu, hile, gelistirici) ayarlama aninda burada uygulanir.
namespace ConVarRegistry {
    void RegisterCommand(const char* name, ConCommandFn fn, const char* help, int flags);
    float* RegisterFloat(const char* name, float defaultValue, const char* help, int flags);
    int* RegisterInt(const char* name, int defaultValue, const char* help, int flags);

    // Kayitli degiskenin pointer'ini dondurur; yoksa veya turu farkliysa nullptr.
    float* FindFloat(const char* name);
    int* FindInt(const char* name);

    // Konsol satirini ayristirir. Kayitli bir komut/degisken bulunduysa true doner
    // (hata olsa bile); bulunamazsa false doner.
    bool TryExecute(const std::string& commandLine);

    void PrintAll();
}