#pragma once
#include <cstdint>
#include <vector>
#include "EntityParser.h"
#include "Frustum.h"

// Haritanin GORSEL tarafi: harita bicimi (BSP30, ileride YLV) bu arayuzun ardinda saklanir.
// Cizim cagrilari GL baglami hazirken, ana iplikten yapilir.
class IMapRenderer {
public:
    virtual ~IMapRenderer() = default;

    // Dosya iceriginden yukler (doku, lightmap ve GL kaynaklari dahil). Basarisizsa false.
    virtual bool LoadFromMemory(const std::vector<uint8_t>& data) = 0;

    // Dunya yuzeylerini (opak, maskeli, sivi) gorus hacmine gore cizer.
    virtual void RenderWorld(const Frustum& frustum) const = 0;

    // Brush entity modellerini ("*N") cizer.
    virtual void RenderBrushEntities(const std::vector<Entity>& entities, const Frustum& frustum) const = 0;
};