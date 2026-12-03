#pragma once
#include <SDL2/SDL.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <stop_token>
#include <thread>
#include "Types.h"
#include "TileCache.h"

const uint32_t RED = 0xFFFF0000;
const uint32_t GREEN = 0xFF00FF00;
const uint32_t BLUE = 0xFF0000FF;
const uint32_t YELLOW = 0xFFFFFF00;
const uint32_t WHITE = 0xFFFFFFFF;
const uint32_t BLACK = 0xFF000000;

class GigapixelEditor
{
public:
    ~GigapixelEditor();
    bool Init(const std::string& filename, uint32_t width, uint32_t height, uint32_t mipLevels);
    void Run();
 
private:
    void BuildTile(int level, uint32_t x, uint32_t y);
    void MarkStale(uint32_t tileX, uint32_t tileY);
    void RebuildOne();
    void RebuildStale(int budgetMs);
 
    void SetPixel(int x, int y, uint32_t color);
    void DrawLine(int x0, int y0, int x1, int y1);
 
    void ScreenToImage(int sx, int sy, int& ix, int& iy);
    void ClampView();
    void ZoomAt(int screenX, int screenY, double factor);
    int ChooseLevel() const;
 
    void Render();
    void HandleEvents();
 
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    std::vector<uint32_t> frame;
 
    FileHeader header{};
    std::unique_ptr<TileCache> cache;
 
    std::set<std::tuple<int, uint32_t, uint32_t>> stale;
 
    double viewX = 0;
    double viewY = 0;
    double zoom = 1.0;
 
    bool running = true;
    bool drawing = false;
    bool panning = false;
    int lastX = 0;
    int lastY = 0;
 
    uint32_t brushColor = RED;
    uint32_t colors[6] = {RED, GREEN, BLUE, YELLOW, WHITE, BLACK};

};