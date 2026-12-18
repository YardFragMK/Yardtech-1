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

#include "interface.h"
#include "ienginecommon.h"
#include "ConVarRegistry.h"
#include "console/Console.h"

// Engine'in DLL'lere sundugu konsol arayuzu. Komut ve degisken kaydi
// ConVarRegistry'de tutulur; komut satirlari konsolun kendi ayristiricisindan gecer.
class EngineConsoleImpl : public IEngineConsole {
public:
    void Print(const char* message) override {
        Console::Log(message != nullptr ? message : "");
    }

    void Execute(const char* commandLine) override {
        if (commandLine != nullptr) Console::ExecuteLine(commandLine);
    }

    void RegisterCommand(const char* name, ConCommandFn fn, const char* help, int flags) override {
        ConVarRegistry::RegisterCommand(name, fn, help, flags);
    }

    float* RegisterFloat(const char* name, float defaultValue, const char* help, int flags) override {
        return ConVarRegistry::RegisterFloat(name, defaultValue, help, flags);
    }

    int* RegisterInt(const char* name, int defaultValue, const char* help, int flags) override {
        return ConVarRegistry::RegisterInt(name, defaultValue, help, flags);
    }
};

EXPOSE_SINGLE_INTERFACE(EngineConsoleImpl, IEngineConsole, ENGINE_CONSOLE_INTERFACE_VERSION);