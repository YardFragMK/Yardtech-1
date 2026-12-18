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

// Engine'den bagimsiz tus kodlari. Exe, SDL scancode'larini bu kodlara
// cevirir; client.dll SDL'i hic bilmez. Harfler ve rakamlar buyuk harf
// ASCII degerleriyle ('A'..'Z', '0'..'9') temsil edilir.
enum ButtonCode : int {
    BUTTON_INVALID = 0,
    BUTTON_SPACE = 32,

    BUTTON_ESCAPE = 256, BUTTON_ENTER, BUTTON_TAB, BUTTON_BACKSPACE,
    BUTTON_LCTRL, BUTTON_LSHIFT, BUTTON_LALT, BUTTON_GRAVE,
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT,
    BUTTON_F1, BUTTON_F2, BUTTON_F3, BUTTON_F4, BUTTON_F5, BUTTON_F6,
    BUTTON_F7, BUTTON_F8, BUTTON_F9, BUTTON_F10, BUTTON_F11, BUTTON_F12,

    BUTTON_MOUSE_LEFT = 512, BUTTON_MOUSE_RIGHT, BUTTON_MOUSE_MIDDLE
};