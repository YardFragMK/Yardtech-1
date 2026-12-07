#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "ICollisionWorld.h"
#include "YLVCollision.h"
#include "YLVFile.h"

// .ylv haritasinin ICollisionWorld gerceklestirmesi (BSPMap'in karsiligi). Dosyayi yukler, carpisma
// verisini ve entity listesini tutar; motorun Y-yukari uzayi ile dosyanin Z-yukari uzayi arasinda
// tek noktada cevirir: engine = (x, z, -y), yazarlik = (x, -z, y) (BSP30 ile ayni).
//
// Grafik API'sine bagimli degildir; sunucu, istemci tahmini ve motor ayni sinifi kullanir.
class YlvMap : public ICollisionWorld {
public:
    // Sikistirilmis lump'lar icin cozucu (ornegin miniz). Verilmezse sikistirilmis dosyalar reddedilir.
    void SetCodec(const ylv::Codec& codec) { m_codec = codec; }

    // Basarisizsa false doner; neden GetLastError()'dadir. Basarisiz yuklemede harita bos kalir.
    bool LoadFromMemory(const std::vector<uint8_t>& data) override;
    const std::string& GetLastError() const { return m_lastError; }
    bool IsLoaded() const { return m_loaded; }

    // hullIndex: 0 nokta, 1 ayakta, 2 buyuk, 3 comelme (BSP30 ile ayni anlam; boyutlar yazarlik uzayinda
    // +-(16,16,36), +-(32,32,32), +-(16,16,18)). Gecersiz indeks 1 sayilir.
    TraceResult TraceLine(const glm::vec3& start, const glm::vec3& end, int hullIndex = 1) const override;
    glm::vec3 SlideMove(const glm::vec3& start, const glm::vec3& end, int hullIndex = 1) const override;
    bool IsPointSolid(const glm::vec3& enginePos, int hullIndex) const override;
    int GetLiquidAt(const glm::vec3& enginePos) const override;
    bool GetModelBounds(int modelIndex, glm::vec3* outMins, glm::vec3* outMaxs) const override;

    const std::vector<Entity>& GetEntities() const override { return m_entities; }
    const std::string& GetSkyName() const override { return m_skyName; }

    // Test ve hata ayiklama icin: carpisma izleyen (katı) brush entity sayisi.
    size_t SolidBrushEntityCount() const { return m_solidModels.size(); }

private:
    // Izlemeye katilan brush entity modeli: model indeksi ve dosyadaki origin'i (yazarlik uzayi).
    struct SolidModel {
        uint32_t model = 0;
        glm::vec3 offset{ 0.0f };
    };

    void Reset();
    bool Fail(const std::string& message);

    ylv::Collision m_collision;
    std::vector<Entity> m_entities;
    std::vector<SolidModel> m_solidModels;
    std::string m_skyName;
    std::string m_lastError;
    ylv::Codec m_codec;
    bool m_loaded = false;
};
