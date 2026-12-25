#pragma once
#include "translations.h"

enum class Ui {
#define UI_TEXT(id, text) id,
#include "CabinetMessages.inc"
#undef UI_TEXT
    Count
};

namespace cabinetLocale
{
struct Choice { Lang language; const char* code; const char* name; };
extern const Choice choices[22];
const Choice* find(const char* code);
bool hasTranslation(Ui key);
bool hasTranslation(Msg key);
const char* label(Ui key);
std::string rulesText(Ui key, bool maxis, bool manual=false);
const char* tableMessage(Msg key);
bool international();
bool denseMatrix();
void buildMenuFonts(ImFontAtlas* atlas);
void tooltip(Ui text);
void cellText(const char* label, ImU32 color);

struct Bitmap { unsigned short code; unsigned char width; unsigned short rows[16]; };
const Bitmap* bitmap(unsigned code);
}
