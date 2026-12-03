#include "Editor.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

GigapixelEditor::~GigapixelEditor()
{
    if (cache)
    {
        while (!stale.empty())
        {
            RebuildOne();
        }
        cache->FlushAll();
    }
    if (texture)
    {
        SDL_DestroyTexture(texture);
    }
    if (renderer)
    {
        SDL_DestroyRenderer(renderer);
    }
    if (window)
    {
        SDL_DestroyWindow(window);
    }
    SDL_Quit();
}

bool GigapixelEditor::Init(const std::string& filename, uint32_t width, uint32_t height, uint32_t mipLevels)
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0)
    {
        std::cerr << "SDL init failed: " << SDL_GetError() << std::endl;
        return false;
    }
    window = SDL_CreateWindow("Gigapixel Editor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_SHOWN);
    renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED) : nullptr;
    texture = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                           WINDOW_WIDTH, WINDOW_HEIGHT) : nullptr;

    frame.resize(WINDOW_WIDTH * WINDOW_HEIGHT);

    bool newFile = !std::filesystem::exists(filename);
    if (!newFile)
    {
        std::ifstream in(filename, std::ios::binary);
        in.read(reinterpret_cast<char*>(&header), sizeof(header));
        if (!in || header.magic != FILE_MAGIC || header.width == 0 || header.height == 0 ||
            header.mipLevels == 0 || header.mipLevels > MAX_MIP_LEVELS)
        {
            std::cerr << "File is not a valid image file" << std::endl;
            return false;
        }
    }
    else
    {
        if (width == 0 || height == 0)
        {
            std::cerr << "Wrong image size" << std::endl;
            return false;
        }
        uint32_t levels = 1;
        while (levels < mipLevels && levels < MAX_MIP_LEVELS)
        {
            uint32_t w = std::max<uint32_t>(1, width >> (levels - 1));
            uint32_t h = std::max<uint32_t>(1, height >> (levels - 1));
            if (std::max(w, h) <= (uint32_t)TILE_SIZE)
            {
                break;
            }
            levels++;
        }
        header = {FILE_MAGIC, width, height, levels};
    }

    cache = std::make_unique<TileCache>(filename, header.width, header.height,
                                        header.mipLevels, newFile);
    return true;
}

void GigapixelEditor::BuildTile(int level, uint32_t x, uint32_t y)
{
    Tile* destination = cache->GetTile(x, y, level);
    uint32_t* out = destination->pixels();

    for (int j = 0; j < 2; j++)
    {
        for (int i = 0; i < 2; i++)
        {
            Tile* src = cache->GetTile(x * 2 + i, y * 2 + j, level - 1);
            const uint32_t* p = src ? src->pixels() : nullptr;

            for (int cy = 0; cy < HALF_TILE; cy++)
            {
                for (int cx = 0; cx < HALF_TILE; cx++)
                {
                    uint32_t result = 0;
                    if (p)
                    {
                        int sx = cx * 2;
                        int sy = cy * 2;
                        uint32_t c[4] = {p[sy * TILE_SIZE + sx], p[sy * TILE_SIZE + sx + 1],
                                         p[(sy + 1) * TILE_SIZE + sx], p[(sy + 1) * TILE_SIZE + sx + 1]};
                        for (int shift = 0; shift < 32; shift += 8)
                        {
                            uint32_t sum = 0;
                            for (int k = 0; k < 4; k++)
                            {
                                sum += (c[k] >> shift) & 0xFF;
                            }
                            result |= (sum / 4) << shift;
                        }
                    }
                    out[(j * HALF_TILE + cy) * TILE_SIZE + i * HALF_TILE + cx] = result;
                }
            }
        }
    }
    destination->dirty = true;
}

void GigapixelEditor::MarkStale(uint32_t tileX, uint32_t tileY)
{
    for (uint32_t level = 1; level < header.mipLevels; level++)
    {
        tileX >>= 1;
        tileY >>= 1;
        stale.insert({level, tileX, tileY});
    }
}

void GigapixelEditor::RebuildOne()
{
    auto [level, x, y] = *stale.begin();
    stale.erase(stale.begin());
    BuildTile(level, x, y);
}

void GigapixelEditor::RebuildStale(int budgetMs)
{
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(budgetMs);
    while (!stale.empty() && std::chrono::steady_clock::now() < deadline)
    {
        RebuildOne();
    }
}

void GigapixelEditor::SetPixel(int x, int y, uint32_t color)
{
    if (x < 0 || y < 0 || x >= header.width || y >= header.height)
    {
        return;
    }
    Tile* tile = cache->GetTile(x / TILE_SIZE, y / TILE_SIZE, 0);
    tile->pixels()[(y % TILE_SIZE) * TILE_SIZE + (x % TILE_SIZE)] = color;
    tile->dirty = true;
    MarkStale(x / TILE_SIZE, y / TILE_SIZE);
}

void GigapixelEditor::DrawLine(int x0, int y0, int x1, int y1)
{
    int dx = std::abs(x1 - x0);
    int dy = -std::abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    while (true)
    {
        SetPixel(x0, y0, brushColor);
        if (x0 == x1 && y0 == y1)
        {
            break;
        }
        int e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void GigapixelEditor::ScreenToImage(int sx, int sy, int& ix, int& iy)
{
    ix = std::floor(viewX + sx / zoom);
    iy = std::floor(viewY + sy / zoom);
}

void GigapixelEditor::ClampView()
{
    double visW = WINDOW_WIDTH / zoom;
    double visH = WINDOW_HEIGHT / zoom;
    viewX = std::max(-visW / 2, std::min(viewX, header.width - visW / 2));
    viewY = std::max(-visH / 2, std::min(viewY, header.height - visH / 2));
}

void GigapixelEditor::ZoomAt(int screenX, int screenY, double factor)
{
    double imgX = viewX + screenX / zoom;
    double imgY = viewY + screenY / zoom;

    double minZoom = 1.0 / (1 << (header.mipLevels - 1));
    zoom = std::max(minZoom, std::min(32.0, zoom * factor));

    viewX = imgX - screenX / zoom;
    viewY = imgY - screenY / zoom;
    ClampView();
}

int GigapixelEditor::ChooseLevel() const
{
    int level = 0;
    while (level + 1 < header.mipLevels && zoom * (1 << (level + 1)) <= 1.0)
    {
        level++;
    }
    return level;
}

void GigapixelEditor::Render()
{
    std::fill(frame.begin(), frame.end(), 0xFF672852);

    int level = ChooseLevel();
    double scale = (1 << level);
    double tileSize = TILE_SIZE * scale;

    int firstX = std::max(0, static_cast<int>(std::floor(viewX / tileSize)));
    int firstY = std::max(0, static_cast<int>(std::floor(viewY / tileSize)));
    int lastX = std::min(static_cast<int>(cache->TilesX(level)) - 1, static_cast<int>(std::floor((viewX + WINDOW_WIDTH / zoom) / tileSize)));
    int lastY = std::min(static_cast<int>(cache->TilesY(level)) - 1, static_cast<int>(std::floor((viewY + WINDOW_HEIGHT / zoom) / tileSize)));

    for (int ty = firstY; ty <= lastY; ty++)
    {
        for (int tx = firstX; tx <= lastX; tx++)
        {
            const uint32_t* src = cache->GetTile(tx, ty, level)->pixels();

            int x0 = std::max(0, static_cast<int>(std::floor((tx * tileSize - viewX) * zoom)));
            int y0 = std::max(0, static_cast<int>(std::floor((ty * tileSize - viewY) * zoom)));
            int x1 = std::min(WINDOW_WIDTH, static_cast<int>(std::ceil(((tx + 1) * tileSize - viewX) * zoom)));
            int y1 = std::min(WINDOW_HEIGHT, static_cast<int>(std::ceil(((ty + 1) * tileSize - viewY) * zoom)));

            for (int y = y0; y < y1; y++)
            {
                int py = static_cast<int>(std::floor((viewY + y / zoom) / scale)) - ty * TILE_SIZE;
                py = std::clamp(py, 0, TILE_SIZE - 1);
                for (int x = x0; x < x1; x++)
                {
                    int px = static_cast<int>(std::floor((viewX + x / zoom) / scale)) - tx * TILE_SIZE;
                    px = std::clamp(px, 0, TILE_SIZE - 1);
                    frame[static_cast<size_t>(y) * WINDOW_WIDTH + x] = src[py * TILE_SIZE + px];
                }
            }
        }
    }

    SDL_UpdateTexture(texture, nullptr, frame.data(), WINDOW_WIDTH * 4);
    SDL_RenderCopy(renderer, texture, nullptr, nullptr);
    SDL_RenderPresent(renderer);
}

void GigapixelEditor::HandleEvents()
{
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
        if (e.type == SDL_QUIT)
        {
            running = false;
        }
        else if (e.type == SDL_KEYDOWN)
        {
            double pan = 50.0 / zoom;
            SDL_Keycode key = e.key.keysym.sym;
            if (key == SDLK_UP)
            {
                viewY -= pan;
            }
            if (key == SDLK_DOWN)
            {
                viewY += pan;
            }
            if (key == SDLK_LEFT)
            {
                viewX -= pan;
            }
            if (key == SDLK_RIGHT)
            {
                viewX += pan;
            }
            if (key == SDLK_EQUALS || key == SDLK_PLUS || key == SDLK_KP_PLUS)
            {
                ZoomAt(WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2, 1.2);
            }
            if (key == SDLK_MINUS || key == SDLK_KP_MINUS)
            {
                ZoomAt(WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2, 1.0 / 1.2);
            }
            if (key >= SDLK_1 && key <= SDLK_6)
            {
                brushColor = colors[key - SDLK_1];
            }
            if (key == SDLK_s)
            {
                cache->FlushAll();
            }
            ClampView();
        }
        else if (e.type == SDL_MOUSEBUTTONDOWN)
        {
            if (e.button.button == SDL_BUTTON_LEFT)
            {
                drawing = true;
                ScreenToImage(e.button.x, e.button.y, lastX, lastY);
                SetPixel(lastX, lastY, brushColor);
            }
            else
            {
                panning = true;
            }
        }
        else if (e.type == SDL_MOUSEBUTTONUP)
        {
            if (e.button.button == SDL_BUTTON_LEFT)
            {
                drawing = false;
            }
            else
            {
                panning = false;
            }
        }
        else if (e.type == SDL_MOUSEMOTION)
        {
            if (drawing)
            {
                int ix, iy;
                ScreenToImage(e.motion.x, e.motion.y, ix, iy);
                DrawLine(lastX, lastY, ix, iy);
                lastX = ix;
                lastY = iy;
            }
            if (panning)
            {
                viewX -= e.motion.xrel / zoom;
                viewY -= e.motion.yrel / zoom;
                ClampView();
            }
        }
    }
}

void GigapixelEditor::Run()
{
    while (running)
    {
        HandleEvents();
        RebuildStale(5);
        Render();
        SDL_Delay(16);
    }
}