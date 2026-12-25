#pragma once

#include <string>
#include <vector>
#include "SDL.h"

struct gdrv_bitmap8;

// Pages are cached at the DAT panel's native dot pitch. The window scale
// applies to the complete cabinet, including this aperture and the score.
class CabinetDisplay
{
public:
    ~CabinetDisplay();
    int Draw(SDL_Renderer* renderer, SDL_Rect aperture, int nativeWidth, int nativeHeight,
             const char* text, int endTicks, SDL_Point panelOrigin, int availableWearDots);
    static int DrawCounterWear();
    static void SampleCounterGlyph(const gdrv_bitmap8& glyph, const SDL_Surface& surface);
    static void ClearCounterInk();
    static void PreviewContacts();
    static constexpr int MaxWearDots = 5;
    void BeginMessage(int ticks);
    static bool SupportsLanguage();
    static bool CheckMessageLayout(const char* text, int nativeWidth, int nativeHeight);
    static bool ExportFontSamples(const std::string& path);
    static void DrawNumber(const std::string& digits, float right, float centerY, float pitch, Uint32 color);

private:
    SDL_Texture* texture = nullptr;
    std::string cachedText;
    int width = 0, height = 0, pages = 0, startTicks = 0;
    int pageDwellMs = 0;
    int cachedLanguage=-1;
    std::vector<std::vector<SDL_Point>> pageSites;
};
