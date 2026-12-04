#pragma once
#include "translations.h"

namespace cabinetLocale
{
struct Choice { Lang language; const char* code; const char* name; };
extern const Choice choices[22];
const Choice* find(const char* code);
const char* text(const char* russian, const char* english);
bool international();
bool denseMatrix();
void buildMenuFonts(ImFontAtlas* atlas);
void cellText(const char* label, ImU32 color);

struct Bitmap { unsigned short code; unsigned char width; unsigned short rows[16]; };
const Bitmap* bitmap(unsigned code);
}
