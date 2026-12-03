#pragma once
#include <cstddef>
#include <cstdint>
#include <boost/interprocess/mapped_region.hpp>

namespace bip = boost::interprocess;

constexpr int TILE_SIZE = 32;
constexpr int HALF_TILE = TILE_SIZE / 2;
constexpr int TILE_BYTES = TILE_SIZE * TILE_SIZE * 4;
constexpr size_t MAX_CACHED_TILES = 1024;
constexpr int WINDOW_WIDTH = 800;
constexpr int WINDOW_HEIGHT = 600;
constexpr uint32_t MAX_MIP_LEVELS = 16;
constexpr size_t HEADER_SIZE = 4096; 
constexpr uint32_t FILE_MAGIC = 0x67526752;

struct FileHeader
{
    uint32_t magic;
    uint32_t width;
    uint32_t height;
    uint32_t mipLevels;
};

struct Tile
{
    size_t offset = 0;
    bool dirty = false;
    bip::mapped_region region;

    uint32_t* pixels()
    {
        return static_cast<uint32_t*>(region.get_address());
    }
};