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

InterfaceReg* InterfaceReg::head = nullptr;

InterfaceReg::InterfaceReg(InstantiateInterfaceFn fn, const char* interfaceName)
    : createFn(fn), name(interfaceName), next(head) {
    head = this;
}

Y_EXPORT void* CreateInterface(const char* name, int* returnCode) {
    for (InterfaceReg* reg = InterfaceReg::head; reg != nullptr; reg = reg->next) {
        if (std::strcmp(reg->name, name) == 0) {
            if (returnCode) *returnCode = 0;
            return reg->createFn();
        }
    }
    if (returnCode) *returnCode = 1;
    return nullptr;
}