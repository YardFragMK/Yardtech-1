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

#include "YmpParser.h"

#include <cctype>
#include <cmath>
#include <cstdlib>

namespace ymp {
    namespace {

        constexpr double kNormalTolerance = 1e-3;     // |n| - 1 bu degerden buyukse yuz reddedilir
        constexpr double kMinNormalLength = 0.5;      // bundan kisa normal normalize edilemez
        constexpr int kMaxNestingDepth = 32;          // asiri ic ice bloklara karsi (yigin tasmasi)

        //==========================================================================
        // 1. Sozcuklere ayirma
        //==========================================================================
        enum class TokenKind { Number, String, Ident, LBrace, RBrace, Newline, End };

        struct Token {
            TokenKind kind = TokenKind::End;
            std::string text;
            double number = 0.0;
            int line = 1;
        };

        std::string LineError(int line, const std::string& message) {
            return "satir " + std::to_string(line) + ": " + message;
        }

        bool IsIdentStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
        bool IsIdentChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

        bool Tokenize(const std::string& text, std::vector<Token>& tokens, std::string& error) {
            size_t i = 0;
            int line = 1;

            auto push = [&](TokenKind kind, const std::string& value = std::string(), double number = 0.0) {
                Token token;
                token.kind = kind;
                token.text = value;
                token.number = number;
                token.line = line;
                tokens.push_back(token);
                };

            while (i < text.size()) {
                const char c = text[i];

                if (c == '\n') { push(TokenKind::Newline); ++line; ++i; continue; }
                if (c == ' ' || c == '\t' || c == '\r') { ++i; continue; }

                // Yorumlar: "// ..." satir sonuna kadar, "/* ... */" birden cok satir olabilir.
                if (c == '/' && i + 1 < text.size() && text[i + 1] == '/') {
                    while (i < text.size() && text[i] != '\n') ++i;
                    continue;
                }
                if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
                    const size_t end = text.find("*/", i + 2);
                    if (end == std::string::npos) { error = LineError(line, "kapanmamis /* yorumu"); return false; }
                    for (size_t k = i; k < end; ++k) if (text[k] == '\n') ++line;
                    i = end + 2;
                    continue;
                }

                if (c == '{') { push(TokenKind::LBrace); ++i; continue; }
                if (c == '}') { push(TokenKind::RBrace); ++i; continue; }

                if (c == '"') {
                    size_t end = i + 1;
                    while (end < text.size() && text[end] != '"' && text[end] != '\n') ++end;
                    if (end >= text.size() || text[end] != '"') { error = LineError(line, "kapanmamis metin (\" eksik)"); return false; }
                    push(TokenKind::String, text.substr(i + 1, end - i - 1));
                    i = end + 1;
                    continue;
                }

                if (std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '+' || c == '.') {
                    const char* start = text.c_str() + i;
                    char* endPtr = nullptr;
                    const double value = std::strtod(start, &endPtr);
                    if (endPtr == start) { error = LineError(line, std::string("gecersiz sayi: '") + c + "'"); return false; }
                    if (!std::isfinite(value)) { error = LineError(line, "sayi sonlu degil"); return false; }
                    push(TokenKind::Number, std::string(start, static_cast<size_t>(endPtr - start)), value);
                    i += static_cast<size_t>(endPtr - start);
                    continue;
                }

                if (IsIdentStart(c)) {
                    size_t end = i + 1;
                    while (end < text.size() && IsIdentChar(text[end])) ++end;
                    push(TokenKind::Ident, text.substr(i, end - i));
                    i = end;
                    continue;
                }

                error = LineError(line, std::string("beklenmeyen karakter '") + c + "'");
                return false;
            }

            push(TokenKind::End);
            return true;
        }

        //==========================================================================
        // 2. Genel agac
        //==========================================================================
        struct Value {
            bool isNumber = false;
            double number = 0.0;
            std::string text;     // metin ya da tanimlayici
        };

        struct Node {
            enum class Kind { Block, Key, Pair };
            Kind kind = Kind::Key;
            std::string name;             // blok/anahtar adi ya da cift anahtari
            std::string label;            // blok etiketi (ornek: layer "zemin" {)
            std::vector<Value> values;    // anahtar degerleri; cift icin tek deger
            std::vector<Node> children;   // blok icerigi
            int line = 0;
        };

        class TreeParser {
        public:
            explicit TreeParser(const std::vector<Token>& tokens) : m_tokens(tokens) {}

            bool ParseFile(int& version, std::vector<Node>& nodes, std::string& error) {
                SkipNewlines();
                if (Peek().kind != TokenKind::Ident || Peek().text != "ymp") {
                    error = LineError(Peek().line, "dosya 'ymp <surum>' ile baslamali");
                    return false;
                }
                ++m_pos;
                if (Peek().kind != TokenKind::Number) { error = LineError(Peek().line, "surum sayisi bekleniyordu"); return false; }
                version = static_cast<int>(Peek().number);
                ++m_pos;

                SkipNewlines();
                while (Peek().kind != TokenKind::End) {
                    Node node;
                    if (!ParseItem(node, 0, error)) return false;
                    nodes.push_back(std::move(node));
                    SkipNewlines();
                }
                return true;
            }

        private:
            const Token& Peek(size_t offset = 0) const {
                const size_t index = m_pos + offset;
                return index < m_tokens.size() ? m_tokens[index] : m_tokens.back();
            }

            void SkipNewlines() {
                while (Peek().kind == TokenKind::Newline) ++m_pos;
            }

            bool ParseBlockBody(std::vector<Node>& children, int depth, std::string& error) {
                SkipNewlines();
                while (Peek().kind != TokenKind::RBrace) {
                    if (Peek().kind == TokenKind::End) { error = LineError(Peek().line, "kapanmamis blok ('}' eksik)"); return false; }

                    Node child;
                    if (!ParseItem(child, depth, error)) return false;
                    children.push_back(std::move(child));
                    SkipNewlines();
                }
                ++m_pos;   // '}'
                return true;
            }

            bool ParseItem(Node& node, int depth, std::string& error) {
                if (depth > kMaxNestingDepth) { error = LineError(Peek().line, "bloklar cok ic ice"); return false; }

                const Token first = Peek();
                node.line = first.line;

                // Cift: "anahtar" "deger"  (entity anahtarlari, Quake bicimi)
                if (first.kind == TokenKind::String) {
                    ++m_pos;
                    if (Peek().kind != TokenKind::String) { error = LineError(first.line, "\"" + first.text + "\" icin deger yok"); return false; }
                    node.kind = Node::Kind::Pair;
                    node.name = first.text;
                    Value value;
                    value.text = Peek().text;
                    node.values.push_back(value);
                    ++m_pos;
                    return true;
                }

                if (first.kind != TokenKind::Ident) { error = LineError(first.line, "bir blok ya da anahtar adi bekleniyordu"); return false; }
                ++m_pos;
                node.name = first.text;

                // Blok: ADI ["etiket"] {
                if (Peek().kind == TokenKind::String && Peek(1).kind == TokenKind::LBrace) {
                    node.label = Peek().text;
                    ++m_pos;
                }
                if (Peek().kind == TokenKind::LBrace) {
                    ++m_pos;
                    node.kind = Node::Kind::Block;
                    return ParseBlockBody(node.children, depth + 1, error);
                }

                // Anahtar: ADI deger* (satir sonuna ya da '}' oncesine kadar)
                node.kind = Node::Kind::Key;
                while (Peek().kind == TokenKind::Number || Peek().kind == TokenKind::String || Peek().kind == TokenKind::Ident) {
                    const Token& token = Peek();
                    Value value;
                    value.isNumber = (token.kind == TokenKind::Number);
                    value.number = token.number;
                    value.text = token.text;
                    node.values.push_back(value);
                    ++m_pos;
                }

                const TokenKind after = Peek().kind;
                if (after != TokenKind::Newline && after != TokenKind::RBrace && after != TokenKind::End) {
                    error = LineError(Peek().line, "'" + node.name + "' satirinda beklenmeyen oge");
                    return false;
                }
                return true;
            }

            const std::vector<Token>& m_tokens;
            size_t m_pos = 0;
        };

        //==========================================================================
        // 3. Anlamsal cikarim
        //==========================================================================
        struct Extractor {
            SourceMap& map;
            std::string& error;

            bool Fail(int line, const std::string& message) {
                error = LineError(line, message);
                return false;
            }

            void Warn(int line, const std::string& message) {
                map.warnings.push_back(LineError(line, message));
            }

            // key.values[index] sayi olmak zorunda.
            bool Number(const Node& key, size_t index, double& out) {
                if (index >= key.values.size() || !key.values[index].isNumber) {
                    return Fail(key.line, "'" + key.name + "' icin " + std::to_string(index + 1) + ". deger sayi olmali");
                }
                out = key.values[index].number;
                return true;
            }

            bool Text(const Node& key, size_t index, std::string& out) {
                if (index >= key.values.size() || key.values[index].isNumber) {
                    return Fail(key.line, "'" + key.name + "' icin " + std::to_string(index + 1) + ". deger metin/sozcuk olmali");
                }
                out = key.values[index].text;
                return true;
            }

            bool Vec3(const Node& key, size_t index, glm::dvec3& out) {
                return Number(key, index, out.x) && Number(key, index + 1, out.y) && Number(key, index + 2, out.z);
            }

            bool ExtractMeta(const Node& block) {
                for (const Node& child : block.children) {
                    if (child.kind != Node::Kind::Key) continue;

                    std::string value;
                    if (child.name == "name") { if (!Text(child, 0, map.name)) return false; }
                    else if (child.name == "author") { if (!Text(child, 0, map.author)) return false; }
                    else if (child.name == "units") {
                        if (!Text(child, 0, value)) return false;
                        if (value != "goldsrc") return Fail(child.line, "desteklenmeyen birim sistemi: " + value + " (yalnizca goldsrc)");
                    }
                    else if (child.name == "up") {
                        if (!Text(child, 0, value)) return false;
                        if (value != "z") return Fail(child.line, "desteklenmeyen yukari eksen: " + value + " (yalnizca z)");
                    }
                    else Warn(child.line, "meta icinde bilinmeyen anahtar: " + child.name);
                }
                return true;
            }

            bool ExtractSettings(const Node& block) {
                SourceSettings& settings = map.settings;
                for (const Node& child : block.children) {
                    if (child.kind == Node::Kind::Key) {
                        if (child.name == "sky") { if (!Text(child, 0, settings.sky)) return false; }
                        else if (child.name == "texture_path") { if (!Text(child, 0, settings.texturePath)) return false; }
                        else if (child.name == "ambient") { if (!Vec3(child, 0, settings.ambient)) return false; }
                        else Warn(child.line, "settings icinde bilinmeyen anahtar: " + child.name);
                    }
                    else if (child.kind == Node::Kind::Block) {
                        if (child.name == "chunk") {
                            for (const Node& sub : child.children) {
                                if (sub.name == "size") {
                                    if (!Number(sub, 0, settings.chunkSize)) return false;
                                    if (settings.chunkSize < 64.0 || settings.chunkSize > 16384.0) {
                                        return Fail(sub.line, "chunk size 64..16384 araliginda olmali");
                                    }
                                }
                            }
                        }
                        else if (child.name == "lightmap") {
                            for (const Node& sub : child.children) {
                                double value = 0.0;
                                if (sub.name == "luxel") { if (!Number(sub, 0, settings.luxel)) return false; }
                                else if (sub.name == "pagesize") { if (!Number(sub, 0, value)) return false; settings.lightmapPageSize = static_cast<int>(value); }
                            }
                        }
                        else if (child.name == "sun") {
                            settings.sunEnabled = true;
                            for (const Node& sub : child.children) {
                                if (sub.name == "angles") { if (!Vec3(sub, 0, settings.sunAngles)) return false; }
                                else if (sub.name == "color") { if (!Vec3(sub, 0, settings.sunColor)) return false; }
                                else if (sub.name == "ambient") { if (!Vec3(sub, 0, settings.ambient)) return false; }
                                else if (sub.name == "intensity") {
                                    if (!Number(sub, 0, settings.sunIntensity)) return false;
                                    if (settings.sunIntensity < 0.0) return Fail(sub.line, "sun intensity negatif olamaz");
                                }
                                else Warn(sub.line, "sun icinde bilinmeyen anahtar: " + sub.name);
                            }
                        }
                        else Warn(child.line, "settings icinde bilinmeyen blok: " + child.name);
                    }
                }
                return true;
            }

            bool ExtractFace(const Node& key, SourceFace& face) {
                face.line = key.line;
                const size_t count = key.values.size();

                // face nx ny nz d "malzeme" [u ux uy uz off] [v vx vy vz off] [scale su sv] [lm k]
                if (!Vec3(key, 0, face.normal) || !Number(key, 3, face.dist)) return false;
                if (count < 5 || key.values[4].isNumber) return Fail(key.line, "face: 5. deger malzeme adi (metin) olmali");
                face.material = key.values[4].text;
                if (face.material.empty()) return Fail(key.line, "face: malzeme adi bos");

                const double length = glm::length(face.normal);
                if (length < kMinNormalLength) return Fail(key.line, "face: normal sifira cok yakin");
                if (std::fabs(length - 1.0) > kNormalTolerance) return Fail(key.line, "face: normal birim uzunlukta degil (|n| = " + std::to_string(length) + ")");
                face.dist /= length;
                face.normal /= length;

                for (size_t i = 5; i < count;) {
                    if (key.values[i].isNumber) return Fail(key.line, "face: beklenmeyen sayi (sozcuk bekleniyordu: u, v, scale, lm)");
                    const std::string& word = key.values[i].text;

                    if (word == "u") {
                        if (!Vec3(key, i + 1, face.uAxis) || !Number(key, i + 4, face.uOffset)) return false;
                        i += 5;
                    }
                    else if (word == "v") {
                        if (!Vec3(key, i + 1, face.vAxis) || !Number(key, i + 4, face.vOffset)) return false;
                        i += 5;
                    }
                    else if (word == "scale") {
                        if (!Number(key, i + 1, face.scaleU) || !Number(key, i + 2, face.scaleV)) return false;
                        if (face.scaleU == 0.0 || face.scaleV == 0.0) return Fail(key.line, "face: scale sifir olamaz");
                        i += 3;
                    }
                    else if (word == "lm") {
                        if (!Number(key, i + 1, face.lightmapScale)) return false;
                        if (face.lightmapScale <= 0.0) return Fail(key.line, "face: lm pozitif olmali");
                        i += 2;
                    }
                    else return Fail(key.line, "face: bilinmeyen sozcuk '" + word + "'");
                }
                return true;
            }

            bool ExtractBrush(const Node& block, SourceBrush& brush) {
                brush.line = block.line;
                bool hasContents = false;

                for (const Node& child : block.children) {
                    if (child.kind != Node::Kind::Key) {
                        Warn(child.line, "brush icinde beklenmeyen oge: " + child.name);
                        continue;
                    }

                    double number = 0.0;
                    std::string word;
                    if (child.name == "id") { if (!Number(child, 0, number)) return false; brush.id = static_cast<int>(number); }
                    else if (child.name == "name") { if (!Text(child, 0, brush.name)) return false; }
                    else if (child.name == "contents") {
                        if (!Text(child, 0, word)) return false;
                        hasContents = true;
                        if (word == "solid") brush.contents = Contents::Solid;
                        else if (word == "water") brush.contents = Contents::Water;
                        else if (word == "slime") brush.contents = Contents::Slime;
                        else if (word == "lava") brush.contents = Contents::Lava;
                        else if (word == "clip") brush.contents = Contents::Clip;
                        else if (word == "playerclip") brush.contents = Contents::PlayerClip;
                        else if (word == "monsterclip") brush.contents = Contents::MonsterClip;
                        else if (word == "ladder") brush.contents = Contents::Ladder;
                        else if (word == "sector") brush.contents = Contents::Sector;
                        else if (word == "portal") brush.contents = Contents::Portal;
                        else return Fail(child.line, "bilinmeyen contents: " + word);
                    }
                    else if (child.name == "flags") {
                        for (size_t i = 0; i < child.values.size(); ++i) {
                            if (!Text(child, i, word)) return false;
                            if (word == "detail") brush.detail = true;
                            else if (word == "nodraw") brush.nodraw = true;
                            else Warn(child.line, "bilinmeyen brush bayragi: " + word);
                        }
                    }
                    else if (child.name == "connects") {
                        for (size_t i = 0; i < child.values.size(); ++i) {
                            if (!Text(child, i, word)) return false;
                            brush.connects.push_back(word);
                        }
                    }
                    else if (child.name == "face") {
                        SourceFace face;
                        if (!ExtractFace(child, face)) return false;
                        brush.faces.push_back(face);
                    }
                    else Warn(child.line, "brush icinde bilinmeyen anahtar: " + child.name);
                }

                if (!hasContents) return Fail(block.line, "brush: 'contents' eksik");
                if (brush.faces.size() < 4) return Fail(block.line, "brush: en az 4 yuz gerekir (" + std::to_string(brush.faces.size()) + " var)");
                return true;
            }

            bool ExtractEntity(const Node& block, SourceEntity& entity) {
                entity.line = block.line;

                for (const Node& child : block.children) {
                    if (child.kind == Node::Kind::Pair) {
                        entity.pairs.emplace_back(child.name, child.values.empty() ? std::string() : child.values[0].text);
                    }
                    else if (child.kind == Node::Kind::Block && child.name == "brush") {
                        SourceBrush brush;
                        if (!ExtractBrush(child, brush)) return false;
                        entity.brushes.push_back(std::move(brush));
                    }
                    else if (child.kind == Node::Kind::Block && child.name == "terrain") {
                        ++entity.terrainBlocks;
                        Warn(child.line, "arazi bloku simdilik derlenmiyor (M3)");
                    }
                    else Warn(child.line, "entity icinde bilinmeyen oge: " + child.name);
                }

                if (entity.Get("classname") == nullptr) return Fail(block.line, "entity: 'classname' eksik");
                return true;
            }
        };

    }  // namespace

    const std::string* SourceEntity::Get(const std::string& key) const {
        for (const auto& pair : pairs) {
            if (pair.first == key) return &pair.second;
        }
        return nullptr;
    }

    unsigned long long HashText(const std::string& text) {
        unsigned long long hash = 1469598103934665603ull;     // FNV-1a ofset tabani
        for (unsigned char c : text) {
            hash ^= c;
            hash *= 1099511628211ull;                         // FNV asal carpani
        }
        return hash;
    }

    bool ParseSourceMap(const std::string& text, SourceMap& out, std::string& error) {
        out = SourceMap();

        std::vector<Token> tokens;
        if (!Tokenize(text, tokens, error)) return false;

        std::vector<Node> nodes;
        TreeParser parser(tokens);
        if (!parser.ParseFile(out.version, nodes, error)) return false;
        if (out.version != 1) {
            error = "desteklenmeyen .ymp surumu: " + std::to_string(out.version) + " (beklenen 1)";
            return false;
        }

        Extractor extractor{ out, error };
        for (const Node& node : nodes) {
            if (node.kind == Node::Kind::Block && node.name == "meta") {
                if (!extractor.ExtractMeta(node)) return false;
            }
            else if (node.kind == Node::Kind::Block && node.name == "settings") {
                if (!extractor.ExtractSettings(node)) return false;
            }
            else if (node.kind == Node::Kind::Block && node.name == "entity") {
                SourceEntity entity;
                if (!extractor.ExtractEntity(node, entity)) return false;
                out.entities.push_back(std::move(entity));
            }
            else if (node.kind == Node::Kind::Block && node.name == "editor") {
                // Editor verisi derleyici icin yok sayilir.
            }
            else {
                extractor.Warn(node.line, "ust duzeyde bilinmeyen oge: " + node.name);
            }
        }

        if (out.entities.empty()) {
            error = "harita bos: en az bir entity (worldspawn) gerekir";
            return false;
        }
        const std::string* firstClass = out.entities[0].Get("classname");
        if (firstClass == nullptr || *firstClass != "worldspawn") {
            error = "ilk entity 'worldspawn' olmali";
            return false;
        }
        return true;
    }

}  // namespace ymp
