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

#include "ShaderLibrary.h"
#include "../ConVarRegistry.h"
#include "../console/Console.h"
#include <unordered_map>

namespace {
    struct Entry {
        std::string vertPath;
        std::string fragPath;
        ShaderProgram program;
    };

    // Dugum tabanli kapsayici: Entry adresleri ekleme/silme ile degismez.
    std::unordered_map<std::string, Entry>& Entries() {
        static std::unordered_map<std::string, Entry> entries;
        return entries;
    }

    bool s_commandsRegistered = false;
}

bool ShaderLibrary::Load(const std::string& name, const std::string& vertName) {
    Entry& entry = Entries()[name];
    entry.vertPath = "shader/" + (vertName.empty() ? name : vertName) + ".vert";
    entry.fragPath = "shader/" + name + ".frag";

    const bool ok = entry.program.Load(entry.vertPath, entry.fragPath);
    if (ok) Console::Log("Shader yuklendi: " + name);
    return ok;
}

ShaderProgram* ShaderLibrary::Get(const std::string& name) {
    auto it = Entries().find(name);
    if (it == Entries().end() || !it->second.program.IsValid()) return nullptr;
    return &it->second.program;
}

void ShaderLibrary::ReloadAll() {
    int loaded = 0;
    for (auto& pair : Entries()) {
        Entry& entry = pair.second;
        if (entry.program.Load(entry.vertPath, entry.fragPath)) ++loaded;
    }
    Console::Log("Shader'lar yeniden yuklendi: " + std::to_string(loaded) + "/" + std::to_string(Entries().size()));
}

void ShaderLibrary::RegisterCommands() {
    if (s_commandsRegistered) return;
    s_commandsRegistered = true;

    ConVarRegistry::RegisterCommand("shader_reload",
        [](int, const char* const*) { ShaderLibrary::ReloadAll(); },
        "Tum shader dosyalarini VFS'ten yeniden yukler", CVAR_NONE);
}