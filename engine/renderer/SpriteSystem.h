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
#include <windows.h>
#include <GL/gl.h>

// Effect sprites, loaded from nvs1/sprites/<name>.tga through the VFS.
// There are NO built-in or generated fallbacks: when a file is missing the sprite is
// unavailable and every effect that needs it is skipped. Animated sprites are frame
// grids (left to right, top to bottom) in a single file.
enum SpriteId {
    SPR_GLOW = 0,    // soft glow, additive
    SPR_SMOKE,       // smoke puff, alpha blended
    SPR_FIRE,        // 4x4 animated fireball (greyscale; the particle supplies the colour)
    SPR_SPARK,       // small spark
    SPR_RING,        // shockwave ring
    SPR_BUBBLE,      // liquid bubble
    SPR_BEAM,        // beam cross-section (soft across the width)
    SPR_POOL_MASK,   // irregular pool edge (alpha channel)
    SPR_LAVA,        // lava texture (tileable)
    SPR_ACID,        // acid texture (tileable)
    SPR_COUNT
};

struct SpriteInfo {
    GLuint texture = 0;   // 0: the file was not found
    int cols = 1;
    int rows = 1;
};

namespace SpriteSystem {
    // Loads the sprite on first use (a GL context is required).
    const SpriteInfo& Get(SpriteId id);
    bool Available(SpriteId id);
    const char* FileName(SpriteId id);

    // Prints which sprite files exist ("fx_status").
    void LogStatus();

    // Deletes all sprites; they are loaded again when next used ("sprite_reload").
    void Reload();
}