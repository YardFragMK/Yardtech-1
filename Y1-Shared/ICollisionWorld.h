#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "EntityParser.h"
#include "iworldquery.h"   // TraceResult

// Bir noktanin icinde bulundugu sivi turu.
enum LiquidKind {
    LIQUID_NONE = 0,
    LIQUID_WATER = 1,
    LIQUID_SLIME = 2,
    LIQUID_LAVA = 3
};

// Haritanin CARPISMA ve ENTITY tarafi: harita bicimi (BSP30, ileride YLV) bu arayuzun
// ardinda saklanir. Grafik API'si bilmez; sunucu, istemci tahmini ve motor ayni arayuzu
// kullanir. Koordinatlar MOTOR uzayindadir (Y yukari).
//
// Not: Bu, motorun kendi icinde kullandigi C++ arayuzudur (STL tipleri icerir) ve modul
// sinirini gecmez; modullere IWorldQuery verilir.
class ICollisionWorld {
public:
    virtual ~ICollisionWorld() = default;

    // Dosya iceriginden yukler (dosya okuma VFS'te yapilir). Basarisizsa false.
    virtual bool LoadFromMemory(const std::vector<uint8_t>& data) = 0;

    // hullIndex: 0 nokta, 1 ayakta, 2 buyuk, 3 comelme.
    virtual TraceResult TraceLine(const glm::vec3& start, const glm::vec3& end, int hullIndex = 1) const = 0;
    virtual glm::vec3 SlideMove(const glm::vec3& start, const glm::vec3& end, int hullIndex = 1) const = 0;
    virtual bool IsPointSolid(const glm::vec3& position, int hullIndex) const = 0;

    // Noktanin worldspawn icindeki sivi hacmi (LiquidKind); brush entity'ler dahil degildir.
    virtual int GetLiquidAt(const glm::vec3& position) const = 0;

    // Brush modelinin ("*N") motor uzayindaki sinir kutusu; bilinmiyorsa false.
    virtual bool GetModelBounds(int modelIndex, glm::vec3* outMins, glm::vec3* outMaxs) const = 0;

    virtual const std::vector<Entity>& GetEntities() const = 0;
    virtual const std::string& GetSkyName() const = 0;
};