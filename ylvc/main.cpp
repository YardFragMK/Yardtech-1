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

// ylvc: .ymp -> .ylv derleyici komut satiri araci.
//
// Kullanim:  ylvc girdi.ymp -o cikti.ylv [--stats] [--stamp] [--quiet]
//   --stats  derleme istatistiklerini yazar
//   --stamp  META'ya derleme zamanini yazar (varsayilan: 0; ayni girdi -> ayni bayt)
//   --quiet  uyarilari yazmaz
// Cikis kodlari: 0 basarili, 1 hatali kullanim ya da dosya hatasi, 2 derleme hatasi.
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Compiler.h"
#include "YLVFile.h"
#include "YmpParser.h"

namespace {

void PrintUsage() {
    std::printf("Kullanim: ylvc girdi.ymp -o cikti.ylv [--stats] [--stamp] [--quiet]\n");
}

bool ReadTextFile(const std::string& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;

    std::stringstream buffer;
    buffer << file.rdbuf();
    out = buffer.str();

    // UTF-8 BOM (Windows editorleri ekleyebilir) ayristiriciyi sasirtmasin.
    if (out.size() >= 3 && static_cast<unsigned char>(out[0]) == 0xEF && static_cast<unsigned char>(out[1]) == 0xBB
        && static_cast<unsigned char>(out[2]) == 0xBF) {
        out.erase(0, 3);
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::string inputPath;
    std::string outputPath;
    bool printStats = false;
    bool stamp = false;
    bool quiet = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-o" && i + 1 < argc) outputPath = argv[++i];
        else if (arg == "--stats") printStats = true;
        else if (arg == "--stamp") stamp = true;
        else if (arg == "--quiet") quiet = true;
        else if (!arg.empty() && arg[0] == '-') { std::printf("bilinmeyen secenek: %s\n", arg.c_str()); PrintUsage(); return 1; }
        else if (inputPath.empty()) inputPath = arg;
        else { PrintUsage(); return 1; }
    }
    if (inputPath.empty() || outputPath.empty()) { PrintUsage(); return 1; }

    std::string text;
    if (!ReadTextFile(inputPath, text)) { std::printf("HATA: girdi okunamadi: %s\n", inputPath.c_str()); return 1; }

    ymp::SourceMap source;
    std::string error;
    if (!ymp::ParseSourceMap(text, source, error)) {
        std::printf("%s: HATA: %s\n", inputPath.c_str(), error.c_str());
        return 2;
    }

    ylvc::CompileOptions options;
    if (stamp) options.buildTimeUnix = static_cast<unsigned long long>(std::time(nullptr));

    ylv::LoadedMap map;
    ylvc::CompileStats stats;
    std::vector<std::string> warnings;
    if (!ylvc::Compile(source, ymp::HashText(text), options, map, stats, warnings, error)) {
        std::printf("%s: HATA: %s\n", inputPath.c_str(), error.c_str());
        return 2;
    }

    std::vector<uint8_t> bytes;
    if (!ylv::SaveMapData(map, ylv::Codec(), false, bytes, error)) {
        std::printf("HATA: yazilamadi: %s\n", error.c_str());
        return 2;
    }

    std::ofstream output(outputPath, std::ios::binary);
    if (!output) { std::printf("HATA: cikti dosyasi acilamadi: %s\n", outputPath.c_str()); return 1; }
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!output) { std::printf("HATA: cikti yazilamadi: %s\n", outputPath.c_str()); return 1; }

    if (!quiet) {
        for (const std::string& warning : warnings) std::printf("%s: uyari: %s\n", inputPath.c_str(), warning.c_str());
    }
    std::printf("%s: %zu bayt yazildi\n", outputPath.c_str(), bytes.size());

    if (printStats) {
        std::printf("  model %d | brush %d (carpisma %d, atlanan %d) | duzlem %d (pah yuzu %d) | BVH dugumu %d\n",
            stats.models, stats.sourceBrushes, stats.collisionBrushes, stats.skippedBrushes, stats.planes, stats.bevelSides, stats.bvhNodes);
        std::printf("  cokgen %d -> parca %d | chunk %d | grup %d | kose %d | ucgen %d | malzeme %d\n",
            stats.polygons, stats.polygonPieces, stats.chunks, stats.batches, stats.vertices, stats.triangles, stats.materials);
    }
    return 0;
}
