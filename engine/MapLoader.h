#pragma once
#include <string>
#include <vector>
#include <cstdint>

bool LoadMap(const std::string& bspPath);

// BSP30 haritasi: carpisma (BSPMap) ve cizim (BSPMapRenderer) tarafini yukler, etkin haritayi BSP'ye alir.
bool LoadMapFromMemory(const std::vector<uint8_t>& bspData, const std::string& mapName);

// .ylv haritasi: carpisma (YlvMap) ve cizim (YlvRenderer) tarafini yukler, etkin haritayi bunlara alir.
bool LoadYlvMapFromMemory(const std::vector<uint8_t>& ylvData, const std::string& mapName);
