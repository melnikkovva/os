#include "TileCache.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include "Morton.h"

TileCache::TileCache(const std::string& filename, uint32_t width, uint32_t height,
                     uint32_t levels, bool createNew)
{
    size_t offset = HEADER_SIZE;
    for (uint32_t level = 0; level < levels; level++)
    {
        uint32_t w = std::max<uint32_t>(1, width >> level);
        uint32_t h = std::max<uint32_t>(1, height >> level);
        uint32_t tx = (w + TILE_SIZE - 1) / TILE_SIZE;
        uint32_t ty = (h + TILE_SIZE - 1) / TILE_SIZE;

        uint32_t side = 1;
        while (side < std::max(tx, ty))
        {
            side *= 2;
        }

        m_tilesX.push_back(tx);
        m_tilesY.push_back(ty);
        m_levelOffset.push_back(offset);
        offset += (size_t)side * side * TILE_BYTES;
    }

    if (createNew)
    {
        FileHeader header = {FILE_MAGIC, width, height, levels};
        std::ofstream out(filename, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(&header), sizeof(header));
        out.close();

        std::filesystem::resize_file(filename, offset);
    }

    m_file = bip::file_mapping(filename.c_str(), bip::read_write);
}

Tile* TileCache::GetTile(uint32_t x, uint32_t y, int level)
{
    if (level < 0 || level >= static_cast<int>(m_tilesX.size())||
        x >= m_tilesX[level] || y >= m_tilesY[level])
    {
        return nullptr;
    }

    size_t offset = m_levelOffset[level] + MortonEncode(x, y) * TILE_BYTES;

    auto it = m_map.find(offset);
    if (it != m_map.end())
    {
        m_lru.splice(m_lru.begin(), m_lru, it->second);
        return &*it->second;
    }

    bip::mapped_region region(m_file, bip::read_write, offset, TILE_BYTES);

    m_lru.emplace_front();
    Tile& tile = m_lru.front();
    tile.offset = offset;
    tile.region = std::move(region);
    m_map[offset] = m_lru.begin();

    if (m_lru.size() > MAX_CACHED_TILES)
    {
        Tile& old = m_lru.back();
        if (old.dirty)
        {
            old.region.flush();
        }
        m_map.erase(old.offset);
        m_lru.pop_back();
    }
    return &tile;
}

void TileCache::FlushAll()
{
    for (Tile& tile : m_lru)
    {
        if (tile.dirty)
        {
            tile.region.flush();
            tile.dirty = false;
        }
    }
}