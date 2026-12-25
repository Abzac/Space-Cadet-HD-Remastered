#pragma once
#include <string>
#include <cstdint>
#include "SDL.h"

namespace RailReflections
{
    void Init(const std::string& hdDirectory, bool mappedShooter);
    void AddShooterSample(int x, int y, float nx, float ny, float strength);
    void Shutdown();
    void Draw(SDL_Renderer* renderer, const SDL_FRect& destination, int viewWidth, int viewHeight,
              const uint16_t* owners, int hdPitch, int boardWidth, float cx, float cy, float radius,
              const uint32_t* ballPixels, int side, int originX, int originY);
    int LastSampleCount();
    float ReturnCoverage(int x, int y);
    void SetDiagnosticBypass(bool bypass);
    void SetAdditionalDiagnosticBypass(bool bypass);
}
