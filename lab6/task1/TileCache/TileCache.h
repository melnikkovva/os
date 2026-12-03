#pragma once
#include "Types.h"
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <boost/interprocess/file_mapping.hpp>


class TileCache
{
public:
    TileCache(const std::string& filename, uint32_t width, uint32_t height,
              uint32_t levels, bool createNew);
 
    Tile* GetTile(uint32_t x, uint32_t y, int level);
    void FlushAll();
 
    uint32_t TilesX(int level) const { return m_tilesX[level]; }
    uint32_t TilesY(int level) const { return m_tilesY[level]; }
 
private:
    bip::file_mapping m_file;
    std::vector<uint32_t> m_tilesX, m_tilesY;
    std::vector<size_t> m_levelOffset;
 
    std::list<Tile> m_lru; 
    std::unordered_map<size_t, std::list<Tile>::iterator> m_map; 
};