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
#include <vector>
#include "YLVFile.h"
#include "YmpParser.h"

// ylvc derleme hatti: SourceMap (.ymp) -> LoadedMap (.ylv icerigi).
//
// Asamalar (spesifikasyon bolum 11.3, MVP = M1): brush duzlemlerinden cokgenler, carpisma
// brush'lari (pahlar + BVH), cizim ag parcalari (parca izgarasi, malzeme gruplari), entity
// metni. Isik pisirme, arazi, sektor/portal sonraki asamalardir; ilgili ogeler uyari ile atlanir.
namespace ylvc {

    struct CompileOptions {
        std::string compilerName = "ylvc 0.1.0";
        unsigned long long buildTimeUnix = 0;   // 0: ayni girdi -> ayni bayt (deterministik cikti)
        bool bakeLight = true;                  // false: lightmap pisirilmez (yuzeyler tam parlak cizilir)
        double luxel = 0.0;                     // > 0: haritadaki luxel ayarini ezer (birim / luxel)
    };

    struct CompileStats {
        int models = 0;               // dunya dahil
        int sourceBrushes = 0;
        int skippedBrushes = 0;       // sektor/portal: M4'e kadar derlenmez
        int collisionBrushes = 0;
        int bevelSides = 0;           // derleyicinin ekledigi pah duzlemleri (toplam)
        int planes = 0;               // tekillestirilmis carpisma duzlemleri
        int bvhNodes = 0;
        int polygons = 0;             // cizilen yuz cokgenleri (parcalara bolunmeden once)
        int polygonPieces = 0;        // parca izgarasina gore bolunmus cokgenler
        int chunks = 0;
        int batches = 0;
        int vertices = 0;
        int triangles = 0;
        int materials = 0;
        int lightmapPages = 0;
        int litPolygons = 0;
        int cappedFaces = 0;          // luxel sayisi sinirini asip seyrek orneklenen yuzler
        long long luxels = 0;
        long long lightRays = 0;
        double bakeSeconds = 0.0;
    };

    // sourceHash: kaynak metnin ozeti (ymp::HashText). Basarisizsa false ve error dolu.
    bool Compile(const ymp::SourceMap& source, unsigned long long sourceHash, const CompileOptions& options,
        ylv::LoadedMap& out, CompileStats& stats, std::vector<std::string>& warnings, std::string& error);

}  // namespace ylvc
