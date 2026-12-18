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
#include <cstring>

// Moduller (exe, client.dll, server.dll) arasinda nesne paylasimi icin ortak
// mekanizma. Her modul sabit isimli arayuzlerini bir "factory" fonksiyonu
// uzerinden disariya verir; diger moduller arayuzun somut sinifini bilmeden
// yalnizca (isim -> pointer) eslemesiyle erisir.

#define Y_EXPORT extern "C" __declspec(dllexport)

typedef void* (*CreateInterfaceFn)(const char* name, int* returnCode);
typedef void* (*InstantiateInterfaceFn)();

class InterfaceReg {
public:
    InterfaceReg(InstantiateInterfaceFn fn, const char* interfaceName);

    InstantiateInterfaceFn createFn;
    const char* name;
    InterfaceReg* next;
    static InterfaceReg* head;
};

// Bir sinifi, verilen versiyon ismiyle tek (singleton) arayuz olarak kaydeder.
#define EXPOSE_SINGLE_INTERFACE(className, interfaceType, versionString)            \
    static void* Create_##className() {                                              \
        static className instance;                                                   \
        return static_cast<interfaceType*>(&instance);                               \
    }                                                                                \
    static InterfaceReg s_reg_##className(Create_##className, versionString)

// Her modul kendi kopyasini export eder; LoadLibrary + GetProcAddress ile
// modul bazinda cagrildigi icin modulller arasinda isim cakismasi olmaz.
Y_EXPORT void* CreateInterface(const char* name, int* returnCode);

template <typename T>
T* GetInterface(CreateInterfaceFn factory, const char* version) {
    if (factory == nullptr) return nullptr;
    int code = 0;
    return static_cast<T*>(factory(version, &code));
}