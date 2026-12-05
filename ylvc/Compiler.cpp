#include "Compiler.h"
#include "Geometry.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <sstream>
#include <unordered_map>

namespace ylvc {
namespace {

constexpr double kMetersPerUnit = 0.0254;        // GoldSrc birimi ~ 1 inc
constexpr int kMaxPiecesPerPolygon = 4096;       // bir yuzun bolunebilecegi en cok parca (asiri buyuk yuzleri yakalar)
constexpr size_t kBvhLeafSize = 4;               // BVH yapragindaki en cok brush
constexpr double kNormalScale = 127.0;           // int8 normal olcegi: -127..127 -> -1..1
constexpr double kPlaneNormalQuantum = 1.0e5;    // duzlem tekillestirme: normal bu hassasiyetle yuvarlanir
constexpr double kPlaneDistQuantum = 100.0;      // ... mesafe 0.01 birim hassasiyetle
constexpr size_t kMaxNameLength = 63;            // Material::name uzunlugu (sonlandirici haric)

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::string Describe(const ymp::SourceBrush& brush) {
    std::string text = "brush";
    if (brush.id >= 0) text += " #" + std::to_string(brush.id);
    if (!brush.name.empty()) text += " \"" + brush.name + "\"";
    return text + " (satir " + std::to_string(brush.line) + ")";
}

//==========================================================================
// Malzemeler
//==========================================================================
bool ContainsWord(const std::string& text, const char* word) { return text.find(word) != std::string::npos; }

// Malzeme bayraklari doku ADINDAN cikarilir (motorun BSP30 yolundaki kurallarla ayni).
uint32_t ClassifyMaterial(const std::string& name) {
    const std::string lower = Lower(name);
    uint32_t flags = 0;

    if (lower == "sky") flags |= ylv::kMaterialSky | ylv::kMaterialNoLightmap;
    if (!lower.empty() && lower[0] == '{') flags |= ylv::kMaterialMasked;

    if (!lower.empty() && (lower[0] == '!' || lower[0] == '*')) {
        uint32_t liquid = 1;   // su
        if (ContainsWord(lower, "lava")) liquid = 3;
        else if (ContainsWord(lower, "slime") || ContainsWord(lower, "acid") || ContainsWord(lower, "toxic") || ContainsWord(lower, "goo")) liquid = 2;
        else if (ContainsWord(lower, "blood")) liquid = 4;

        flags |= (liquid << ylv::kMaterialLiquidShift) | ylv::kMaterialNoLightmap;
        if (liquid != 3) flags |= ylv::kMaterialTranslucent;   // lav opak, digerleri saydam
    }

    static const char* const kNoDrawNames[] = { "nodraw", "clip", "playerclip", "monsterclip", "null", "trigger", "origin", "hint", "skip", "sector", "portal" };
    for (const char* noDraw : kNoDrawNames) {
        if (lower == noDraw) flags |= ylv::kMaterialNoDraw;
    }
    return flags;
}

class MaterialTable {
public:
    // Ada gore indeks verir; yoksa ekler (ilk gorulme sirasi: deterministik).
    bool Get(const std::string& name, uint32_t& index, std::string& error) {
        const auto found = m_index.find(name);
        if (found != m_index.end()) { index = found->second; return true; }

        if (name.size() > kMaxNameLength) {
            error = "malzeme adi cok uzun (en cok " + std::to_string(kMaxNameLength) + " karakter): " + name;
            return false;
        }

        ylv::Material material{};
        std::memcpy(material.name, name.c_str(), name.size());
        material.flags = ClassifyMaterial(name);
        index = static_cast<uint32_t>(m_materials.size());
        m_materials.push_back(material);
        m_index.emplace(name, index);
        return true;
    }

    const std::vector<ylv::Material>& Materials() const { return m_materials; }

private:
    std::vector<ylv::Material> m_materials;
    std::unordered_map<std::string, uint32_t> m_index;
};

//==========================================================================
// Contents eslemesi
//==========================================================================
// Carpismaya katilan brush'larin ylv contents bitleri. Sektor/portal carpismaya katilmaz.
bool CollisionContents(ymp::Contents contents, bool detail, uint32_t& out) {
    switch (contents) {
    case ymp::Contents::Solid:       out = ylv::kContentsSolid; break;
    case ymp::Contents::Water:       out = ylv::kContentsWater; break;
    case ymp::Contents::Slime:       out = ylv::kContentsSlime; break;
    case ymp::Contents::Lava:        out = ylv::kContentsLava; break;
    case ymp::Contents::Clip:        out = ylv::kContentsPlayerClip | ylv::kContentsMonsterClip; break;
    case ymp::Contents::PlayerClip:  out = ylv::kContentsPlayerClip; break;
    case ymp::Contents::MonsterClip: out = ylv::kContentsMonsterClip; break;
    case ymp::Contents::Ladder:      out = ylv::kContentsLadder; break;
    default: return false;
    }
    if (detail) out |= ylv::kContentsDetail;
    return true;
}

bool IsDrawnContents(ymp::Contents contents) {
    return contents == ymp::Contents::Solid || contents == ymp::Contents::Water
        || contents == ymp::Contents::Slime || contents == ymp::Contents::Lava;
}

//==========================================================================
// Carpisma: duzlem tekillestirme ve BVH
//==========================================================================
class PlaneTable {
public:
    explicit PlaneTable(std::vector<ylv::Plane>& planes) : m_planes(planes) {}

    uint32_t Get(const Plane& plane) {
        const std::array<long long, 4> key = {
            std::llround(plane.normal.x * kPlaneNormalQuantum), std::llround(plane.normal.y * kPlaneNormalQuantum),
            std::llround(plane.normal.z * kPlaneNormalQuantum), std::llround(plane.dist * kPlaneDistQuantum) };

        const auto found = m_index.find(key);
        if (found != m_index.end()) return found->second;

        ylv::Plane stored{};
        stored.normal[0] = static_cast<float>(plane.normal.x);
        stored.normal[1] = static_cast<float>(plane.normal.y);
        stored.normal[2] = static_cast<float>(plane.normal.z);
        stored.dist = static_cast<float>(plane.dist);

        const uint32_t index = static_cast<uint32_t>(m_planes.size());
        m_planes.push_back(stored);
        m_index.emplace(key, index);
        return index;
    }

private:
    std::vector<ylv::Plane>& m_planes;
    std::map<std::array<long long, 4>, uint32_t> m_index;
};

// BVH siralamasindan once bir carpisma brush'i.
struct BrushBuild {
    uint32_t contents = 0;
    glm::dvec3 mins{ 0.0 };
    glm::dvec3 maxs{ 0.0 };
    std::vector<ylv::BrushSide> sides;
    int originalIndex = 0;     // esit durumlarda deterministik siralama icin
};

class BvhBuilder {
public:
    BvhBuilder(std::vector<BrushBuild>& brushes, uint32_t brushBase, std::vector<ylv::BvhNode>& nodes)
        : m_brushes(brushes), m_brushBase(brushBase), m_nodes(nodes) {}

    // Kok dugumun indeksini dondurur. Brush listesi BVH yaprak sirasina gore yeniden siralanir.
    uint32_t Build() {
        const uint32_t root = static_cast<uint32_t>(m_nodes.size());
        m_nodes.push_back(ylv::BvhNode{});
        Fill(root, 0, m_brushes.size());
        return root;
    }

private:
    void Fill(uint32_t nodeIndex, size_t begin, size_t end) {
        glm::dvec3 mins(1.0e30), maxs(-1.0e30);
        for (size_t i = begin; i < end; ++i) {
            mins = glm::min(mins, m_brushes[i].mins);
            maxs = glm::max(maxs, m_brushes[i].maxs);
        }
        for (int axis = 0; axis < 3; ++axis) {
            m_nodes[nodeIndex].mins[axis] = static_cast<float>(mins[axis]);
            m_nodes[nodeIndex].maxs[axis] = static_cast<float>(maxs[axis]);
        }

        if (end - begin <= kBvhLeafSize) {
            m_nodes[nodeIndex].leftFirst = m_brushBase + static_cast<uint32_t>(begin);
            m_nodes[nodeIndex].count = static_cast<uint32_t>(end - begin);
            return;
        }

        // En genis agirlik merkezi araligina gore ortanca bolme.
        glm::dvec3 centroidMin(1.0e30), centroidMax(-1.0e30);
        for (size_t i = begin; i < end; ++i) {
            const glm::dvec3 centroid = (m_brushes[i].mins + m_brushes[i].maxs) * 0.5;
            centroidMin = glm::min(centroidMin, centroid);
            centroidMax = glm::max(centroidMax, centroid);
        }
        const glm::dvec3 extent = centroidMax - centroidMin;
        int axis = 0;
        if (extent.y > extent[axis]) axis = 1;
        if (extent.z > extent[axis]) axis = 2;

        std::stable_sort(m_brushes.begin() + static_cast<std::ptrdiff_t>(begin), m_brushes.begin() + static_cast<std::ptrdiff_t>(end),
            [axis](const BrushBuild& a, const BrushBuild& b) {
                const double ca = a.mins[axis] + a.maxs[axis];
                const double cb = b.mins[axis] + b.maxs[axis];
                if (ca != cb) return ca < cb;
                return a.originalIndex < b.originalIndex;
            });

        const size_t middle = begin + (end - begin) / 2;

        // Iki cocuk yan yana ayrilir: sol = leftFirst, sag = leftFirst + 1 (ikisi de ebeveynden buyuk indeks).
        const uint32_t left = static_cast<uint32_t>(m_nodes.size());
        m_nodes.push_back(ylv::BvhNode{});
        m_nodes.push_back(ylv::BvhNode{});
        m_nodes[nodeIndex].leftFirst = left;
        m_nodes[nodeIndex].count = 0;

        Fill(left, begin, middle);
        Fill(left + 1, middle, end);
    }

    std::vector<BrushBuild>& m_brushes;
    uint32_t m_brushBase;
    std::vector<ylv::BvhNode>& m_nodes;
};

//==========================================================================
// Cizim ag parcalari
//==========================================================================
struct Polygon {
    Winding winding;                  // model-yerel (origin cikarilmis) koordinatlar
    glm::dvec3 normal{ 0.0 };
    const ymp::SourceFace* face = nullptr;
    uint32_t material = 0;
    glm::dvec3 modelOrigin{ 0.0 };    // doku koordinati icin: p + modelOrigin = orijinal konum
};

struct ChunkKey {
    int model = 0;
    int ix = 0, iy = 0, iz = 0;
    bool operator<(const ChunkKey& other) const {
        if (model != other.model) return model < other.model;
        if (ix != other.ix) return ix < other.ix;
        if (iy != other.iy) return iy < other.iy;
        return iz < other.iz;
    }
};

struct ChunkBuild {
    glm::dvec3 origin{ 0.0 };
    glm::dvec3 mins{ 1.0e30 };
    glm::dvec3 maxs{ -1.0e30 };
    std::vector<ylv::Vertex> vertices;
    std::map<uint32_t, std::vector<uint32_t>> indicesByMaterial;   // malzeme sirasi: deterministik
};

int8_t PackNormal(double value) {
    return static_cast<int8_t>(std::lround(std::max(-1.0, std::min(1.0, value)) * kNormalScale));
}

// Bir cokgen parcasini chunk'a ekler: koseler (chunk origin'ine gore yerel), uv (texel), normal, ucgen yelpazesi.
void AddPiece(const Polygon& polygon, const Winding& piece, ChunkBuild& chunk) {
    const uint32_t base = static_cast<uint32_t>(chunk.vertices.size());
    const ymp::SourceFace& face = *polygon.face;

    for (const glm::dvec3& point : piece) {
        ylv::Vertex vertex{};
        for (int axis = 0; axis < 3; ++axis) vertex.position[axis] = static_cast<float>(point[axis] - chunk.origin[axis]);
        vertex.normal[0] = PackNormal(polygon.normal.x);
        vertex.normal[1] = PackNormal(polygon.normal.y);
        vertex.normal[2] = PackNormal(polygon.normal.z);

        // Doku koordinati orijinal (origin oteleme oncesi) konumdan; texel biriminde, motor doku boyutuna boler.
        const glm::dvec3 original = point + polygon.modelOrigin;
        vertex.uv[0] = static_cast<float>(glm::dot(original, face.uAxis) / face.scaleU + face.uOffset);
        vertex.uv[1] = static_cast<float>(glm::dot(original, face.vAxis) / face.scaleV + face.vOffset);
        vertex.color[0] = vertex.color[1] = vertex.color[2] = vertex.color[3] = 255;
        chunk.vertices.push_back(vertex);

        chunk.mins = glm::min(chunk.mins, point);
        chunk.maxs = glm::max(chunk.maxs, point);
    }

    std::vector<uint32_t>& indices = chunk.indicesByMaterial[polygon.material];
    for (uint32_t k = 1; k + 1 < piece.size(); ++k) {
        indices.push_back(base);
        indices.push_back(base + k);
        indices.push_back(base + k + 1);
    }
}

//==========================================================================
// Entity metni
//==========================================================================
std::string BuildEntityText(const ymp::SourceMap& source, const std::vector<int>& modelOfEntity) {
    std::string text;
    for (size_t i = 0; i < source.entities.size(); ++i) {
        const ymp::SourceEntity& entity = source.entities[i];
        const bool hasModel = modelOfEntity[i] > 0;

        text += "{\n";
        for (const auto& pair : entity.pairs) {
            if (hasModel && pair.first == "model") continue;   // derleyici kendi "*N" degerini yazar
            text += "\"" + pair.first + "\" \"" + pair.second + "\"\n";
        }
        if (i == 0 && !source.settings.sky.empty() && entity.Get("skyname") == nullptr) {
            text += "\"skyname\" \"" + source.settings.sky + "\"\n";
        }
        if (hasModel) text += "\"model\" \"*" + std::to_string(modelOfEntity[i]) + "\"\n";
        text += "}\n";
    }
    return text;
}

bool ParseOrigin(const std::string& text, glm::dvec3& out) {
    std::istringstream stream(text);
    return static_cast<bool>(stream >> out.x >> out.y >> out.z);
}

void CopyText(char* destination, size_t capacity, const std::string& text) {
    std::memset(destination, 0, capacity);
    std::memcpy(destination, text.c_str(), std::min(text.size(), capacity - 1));
}

struct ModelBuild {
    int entityIndex = 0;
    glm::dvec3 origin{ 0.0 };
    std::vector<const ymp::SourceBrush*> brushes;
};

}  // namespace

bool Compile(const ymp::SourceMap& source, unsigned long long sourceHash, const CompileOptions& options,
    ylv::LoadedMap& out, CompileStats& stats, std::vector<std::string>& warnings, std::string& error) {

    out = ylv::LoadedMap();
    stats = CompileStats();
    warnings = source.warnings;

    const double chunkSize = source.settings.chunkSize;

    //----------------------------------------------------------------------
    // 1. Modelleri belirle: model 0 = worldspawn, sonrakiler brush'lu entity'ler.
    //----------------------------------------------------------------------
    std::vector<ModelBuild> models;
    std::vector<int> modelOfEntity(source.entities.size(), -1);

    ModelBuild world;
    world.entityIndex = 0;
    for (const ymp::SourceBrush& brush : source.entities[0].brushes) world.brushes.push_back(&brush);
    models.push_back(world);
    modelOfEntity[0] = 0;

    for (size_t e = 1; e < source.entities.size(); ++e) {
        const ymp::SourceEntity& entity = source.entities[e];

        ModelBuild model;
        model.entityIndex = static_cast<int>(e);
        for (const ymp::SourceBrush& brush : entity.brushes) {
            // Sektor/portal brush'lari model olusturmaz (M4'te kume bilgisine donusecek).
            if (brush.contents != ymp::Contents::Sector && brush.contents != ymp::Contents::Portal) model.brushes.push_back(&brush);
        }
        if (model.brushes.empty()) continue;

        // Entity'nin "origin" anahtari modelin donme/oteleme merkezidir; geometri bu merkeze gore
        // yerel tutulur (Half-Life'in origin brush'i ile ayni anlam), motor cizerken geri otelemeler.
        if (const std::string* origin = entity.Get("origin")) {
            if (!ParseOrigin(*origin, model.origin)) {
                warnings.push_back("satir " + std::to_string(entity.line) + ": gecersiz origin anahtari yok sayildi: " + *origin);
                model.origin = glm::dvec3(0.0);
            }
        }

        modelOfEntity[e] = static_cast<int>(models.size());
        models.push_back(model);
    }

    //----------------------------------------------------------------------
    // 2. Brush'lari isle: cokgenler, carpisma brush'lari, cizim cokgenleri.
    //----------------------------------------------------------------------
    MaterialTable materials;
    PlaneTable planeTable(out.planes);
    std::vector<std::vector<BrushBuild>> collisionBrushes(models.size());
    std::vector<Polygon> polygons;
    std::vector<int> polygonModel;

    glm::dvec3 worldMins(1.0e30), worldMaxs(-1.0e30);

    for (size_t m = 0; m < models.size(); ++m) {
        const ModelBuild& model = models[m];

        for (const ymp::SourceBrush* brushPtr : model.brushes) {
            const ymp::SourceBrush& brush = *brushPtr;
            ++stats.sourceBrushes;

            if (brush.contents == ymp::Contents::Sector || brush.contents == ymp::Contents::Portal) {
                ++stats.skippedBrushes;
                continue;
            }

            // Duzlemler model origin'ine gore yerel hale getirilir.
            std::vector<Plane> planes;
            for (const ymp::SourceFace& face : brush.faces) {
                planes.push_back(Plane{ face.normal, face.dist - glm::dot(face.normal, model.origin) });
            }

            BrushGeometry geometry;
            std::string brushError;
            if (!BuildBrushGeometry(planes, geometry, brushError)) {
                error = Describe(brush) + ": " + brushError;
                return false;
            }
            worldMins = glm::min(worldMins, geometry.mins + model.origin);
            worldMaxs = glm::max(worldMaxs, geometry.maxs + model.origin);

            // Malzeme indeksleri (carpisma yuzleri ve cizim icin).
            std::vector<uint32_t> faceMaterial(brush.faces.size());
            for (size_t f = 0; f < brush.faces.size(); ++f) {
                if (!materials.Get(brush.faces[f].material, faceMaterial[f], error)) {
                    error = Describe(brush) + ": " + error;
                    return false;
                }
            }

            // --- Carpisma ---
            uint32_t contents = 0;
            if (CollisionContents(brush.contents, brush.detail, contents)) {
                BrushBuild build;
                build.contents = contents;
                build.mins = geometry.mins;
                build.maxs = geometry.maxs;
                build.originalIndex = static_cast<int>(collisionBrushes[m].size());

                for (size_t f = 0; f < geometry.faces.size(); ++f) {
                    if (geometry.faces[f].winding.empty()) continue;   // artik duzlem: brush'i sinirlamiyor

                    ylv::BrushSide side{};
                    side.plane = planeTable.Get(geometry.faces[f].plane);
                    side.material = faceMaterial[f];
                    build.sides.push_back(side);
                }
                for (const Plane& bevel : ComputeBevelPlanes(geometry)) {
                    ylv::BrushSide side{};
                    side.plane = planeTable.Get(bevel);
                    side.material = ylv::kNone;
                    side.flags = ylv::kBrushSideBevel;
                    build.sides.push_back(side);
                    ++stats.bevelSides;
                }
                collisionBrushes[m].push_back(std::move(build));
                ++stats.collisionBrushes;
            }

            // --- Cizim ---
            if (IsDrawnContents(brush.contents) && !brush.nodraw) {
                for (size_t f = 0; f < geometry.faces.size(); ++f) {
                    if (geometry.faces[f].winding.empty()) continue;
                    if (materials.Materials()[faceMaterial[f]].flags & ylv::kMaterialNoDraw) continue;

                    Polygon polygon;
                    polygon.winding = geometry.faces[f].winding;
                    polygon.normal = geometry.faces[f].plane.normal;
                    polygon.face = &brush.faces[f];
                    polygon.material = faceMaterial[f];
                    polygon.modelOrigin = model.origin;
                    polygons.push_back(std::move(polygon));
                    polygonModel.push_back(static_cast<int>(m));
                    ++stats.polygons;
                }
            }
        }
    }

    //----------------------------------------------------------------------
    // 3. Cizim agi: cokgenleri parca izgarasina bol, parcalara ve malzemelere dagit.
    //----------------------------------------------------------------------
    std::map<ChunkKey, ChunkBuild> chunkBuilds;

    for (size_t p = 0; p < polygons.size(); ++p) {
        const Polygon& polygon = polygons[p];

        glm::dvec3 mins(1.0e30), maxs(-1.0e30);
        for (const glm::dvec3& point : polygon.winding) {
            mins = glm::min(mins, point);
            maxs = glm::max(maxs, point);
        }

        int lo[3], hi[3];
        long long cells = 1;
        for (int axis = 0; axis < 3; ++axis) {
            lo[axis] = static_cast<int>(std::floor(mins[axis] / chunkSize));
            hi[axis] = std::max(lo[axis], static_cast<int>(std::ceil(maxs[axis] / chunkSize)) - 1);
            cells *= static_cast<long long>(hi[axis] - lo[axis] + 1);
        }
        if (cells > kMaxPiecesPerPolygon) {
            error = "bir yuz cok fazla parcaya bolunuyor (" + std::to_string(cells) + "); chunk size'i buyutun ya da yuzu bolun";
            return false;
        }

        for (int ix = lo[0]; ix <= hi[0]; ++ix) {
            for (int iy = lo[1]; iy <= hi[1]; ++iy) {
                for (int iz = lo[2]; iz <= hi[2]; ++iz) {
                    Winding piece;
                    if (cells == 1) {
                        piece = polygon.winding;    // tek hucre: kirpma yok, koseler degismez
                    }
                    else {
                        const glm::dvec3 cellMin(ix * chunkSize, iy * chunkSize, iz * chunkSize);
                        piece = ClipWindingToBox(polygon.winding, cellMin, cellMin + glm::dvec3(chunkSize));
                    }
                    if (piece.size() < 3) continue;

                    const ChunkKey key{ polygonModel[p], ix, iy, iz };
                    ChunkBuild& chunk = chunkBuilds[key];
                    chunk.origin = glm::dvec3(ix * chunkSize, iy * chunkSize, iz * chunkSize);
                    AddPiece(polygon, piece, chunk);
                    ++stats.polygonPieces;
                }
            }
        }
    }

    // Parcalari anahtar sirasiyla yaz; model basina ardisik aralik elde edilir.
    std::vector<uint32_t> firstChunkOfModel(models.size(), 0);
    std::vector<uint32_t> chunkCountOfModel(models.size(), 0);
    std::vector<glm::dvec3> modelMins(models.size(), glm::dvec3(1.0e30));
    std::vector<glm::dvec3> modelMaxs(models.size(), glm::dvec3(-1.0e30));
    std::vector<bool> modelSeen(models.size(), false);

    for (const auto& entry : chunkBuilds) {
        const ChunkKey& key = entry.first;
        const ChunkBuild& build = entry.second;
        const size_t m = static_cast<size_t>(key.model);

        if (!modelSeen[m]) { modelSeen[m] = true; firstChunkOfModel[m] = static_cast<uint32_t>(out.chunks.size()); }
        ++chunkCountOfModel[m];

        ylv::Chunk chunk{};
        for (int axis = 0; axis < 3; ++axis) {
            chunk.origin[axis] = static_cast<float>(build.origin[axis]);
            chunk.mins[axis] = static_cast<float>(build.mins[axis]);
            chunk.maxs[axis] = static_cast<float>(build.maxs[axis]);
        }
        chunk.firstVertex = static_cast<uint32_t>(out.vertices.size());
        chunk.vertexCount = static_cast<uint32_t>(build.vertices.size());
        chunk.firstIndex = static_cast<uint32_t>(out.indices.size());
        chunk.firstBatch = static_cast<uint32_t>(out.batches.size());
        chunk.cluster = ylv::kNone;

        out.vertices.insert(out.vertices.end(), build.vertices.begin(), build.vertices.end());

        for (const auto& materialIndices : build.indicesByMaterial) {
            ylv::Batch batch{};
            batch.material = materialIndices.first;
            batch.lightmapPage = ylv::kNone;
            batch.firstIndex = static_cast<uint32_t>(out.indices.size());
            batch.indexCount = static_cast<uint32_t>(materialIndices.second.size());
            for (uint32_t local : materialIndices.second) out.indices.push_back(chunk.firstVertex + local);   // mutlak kose indeksi
            out.batches.push_back(batch);
            stats.triangles += static_cast<int>(materialIndices.second.size() / 3);
        }

        chunk.indexCount = static_cast<uint32_t>(out.indices.size()) - chunk.firstIndex;
        chunk.batchCount = static_cast<uint32_t>(out.batches.size()) - chunk.firstBatch;
        out.chunks.push_back(chunk);

        modelMins[m] = glm::min(modelMins[m], build.mins);
        modelMaxs[m] = glm::max(modelMaxs[m], build.maxs);
        worldMins = glm::min(worldMins, build.mins + models[m].origin);
        worldMaxs = glm::max(worldMaxs, build.maxs + models[m].origin);
    }

    //----------------------------------------------------------------------
    // 4. Carpisma: model basina BVH, brush'lari BVH sirasiyla yaz.
    //----------------------------------------------------------------------
    for (size_t m = 0; m < models.size(); ++m) {
        ylv::Model model{};
        std::vector<BrushBuild>& brushes = collisionBrushes[m];

        model.firstChunk = firstChunkOfModel[m];
        model.chunkCount = chunkCountOfModel[m];
        model.firstBrush = static_cast<uint32_t>(out.brushes.size());
        model.brushCount = static_cast<uint32_t>(brushes.size());
        for (int axis = 0; axis < 3; ++axis) model.origin[axis] = static_cast<float>(models[m].origin[axis]);

        glm::dvec3 mins = modelMins[m];
        glm::dvec3 maxs = modelMaxs[m];

        if (!brushes.empty()) {
            BvhBuilder builder(brushes, model.firstBrush, out.bvh);
            model.bvhRoot = builder.Build();

            for (const BrushBuild& build : brushes) {
                ylv::Brush brush{};
                brush.firstSide = static_cast<uint32_t>(out.brushSides.size());
                brush.sideCount = static_cast<uint32_t>(build.sides.size());
                brush.contents = build.contents;
                for (int axis = 0; axis < 3; ++axis) {
                    brush.mins[axis] = static_cast<float>(build.mins[axis]);
                    brush.maxs[axis] = static_cast<float>(build.maxs[axis]);
                }
                out.brushSides.insert(out.brushSides.end(), build.sides.begin(), build.sides.end());
                out.brushes.push_back(brush);

                mins = glm::min(mins, build.mins);
                maxs = glm::max(maxs, build.maxs);
            }
        }

        if (mins.x > maxs.x) { mins = glm::dvec3(0.0); maxs = glm::dvec3(0.0); }   // bos model
        for (int axis = 0; axis < 3; ++axis) {
            model.mins[axis] = static_cast<float>(mins[axis]);
            model.maxs[axis] = static_cast<float>(maxs[axis]);
        }
        out.models.push_back(model);
    }

    //----------------------------------------------------------------------
    // 5. Malzemeler, entity metni, meta.
    //----------------------------------------------------------------------
    out.materials = materials.Materials();
    out.entities = BuildEntityText(source, modelOfEntity);

    if (worldMins.x > worldMaxs.x) { worldMins = glm::dvec3(0.0); worldMaxs = glm::dvec3(0.0); }
    CopyText(out.meta.mapName, sizeof(out.meta.mapName), source.name.empty() ? "unnamed" : source.name);
    CopyText(out.meta.author, sizeof(out.meta.author), source.author);
    CopyText(out.meta.compiler, sizeof(out.meta.compiler), options.compilerName);
    out.meta.sourceHash = sourceHash;
    out.meta.buildTimeUnix = options.buildTimeUnix;
    for (int axis = 0; axis < 3; ++axis) {
        out.meta.worldMins[axis] = static_cast<float>(worldMins[axis]);
        out.meta.worldMaxs[axis] = static_cast<float>(worldMaxs[axis]);
    }
    out.meta.chunkSize = static_cast<float>(chunkSize);
    out.meta.metersPerUnit = static_cast<float>(kMetersPerUnit);
    out.meta.coordSystem = ylv::kCoordSystemZUpRightHanded;

    stats.models = static_cast<int>(out.models.size());
    stats.planes = static_cast<int>(out.planes.size());
    stats.bvhNodes = static_cast<int>(out.bvh.size());
    stats.chunks = static_cast<int>(out.chunks.size());
    stats.batches = static_cast<int>(out.batches.size());
    stats.vertices = static_cast<int>(out.vertices.size());
    stats.materials = static_cast<int>(out.materials.size());
    if (stats.skippedBrushes > 0) {
        warnings.push_back(std::to_string(stats.skippedBrushes) + " sektor/portal brush'i M4'e kadar derlenmiyor");
    }

    // Uretilen harita, okuyucunun kurallarina uymali: uymuyorsa derleyicide hata var demektir.
    std::string validateError;
    if (!ylv::ValidateMapData(out, validateError)) {
        error = "dahili hata: uretilen harita gecersiz: " + validateError;
        return false;
    }
    return true;
}

}  // namespace ylvc
