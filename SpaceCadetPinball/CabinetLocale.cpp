#include "pch.h"
#include "CabinetLocale.h"

namespace cabinetLocale
{
const Choice choices[] = {
    {Lang::English,"en","English"}, {Lang::Czech,"cs","Čeština"}, {Lang::Danish,"da","Dansk"},
    {Lang::German,"de","Deutsch"}, {Lang::Spanish,"es","Español"}, {Lang::French,"fr","Français"},
    {Lang::Italian,"it","Italiano"}, {Lang::Hungarian,"hu","Magyar"}, {Lang::Dutch,"nl","Nederlands"},
    {Lang::Norwegian,"nb","Norsk bokmål"}, {Lang::Polish,"pl","Polski"},
    {Lang::BrazilianPortuguese,"pt_BR","Português (Brasil)"}, {Lang::Portuguese,"pt_PT","Português (Portugal)"},
    {Lang::Finnish,"fi","Suomi"}, {Lang::Swedish,"sv","Svenska"}, {Lang::Turkish,"tr","Türkçe"},
    {Lang::Greek,"el","Ελληνικά"}, {Lang::Russian,"ru","Русский"}, {Lang::Japanese,"ja","日本語"},
    {Lang::Korean,"ko","한국어"}, {Lang::SimplifiedChinese,"zh_CN","简体中文"},
    {Lang::TraditionalChinese,"zh_TW","繁體中文"}
};

const Choice* find(const char* code)
{
    for (const auto& choice : choices)
        if (!strcmp(code,choice.code)) return &choice;
    return nullptr;
}

static constexpr Lang extraLanguages[] = {
    Lang::Czech, Lang::Danish, Lang::German, Lang::Greek, Lang::Spanish, Lang::Finnish, Lang::French,
    Lang::Hungarian, Lang::Italian, Lang::Japanese, Lang::Korean, Lang::Norwegian, Lang::Dutch, Lang::Polish,
    Lang::BrazilianPortuguese, Lang::Portuguese, Lang::Swedish, Lang::Turkish, Lang::SimplifiedChinese, Lang::TraditionalChinese
};
struct Message { const char* english; const char* localized[sizeof(extraLanguages)/sizeof(Lang)]; };
static const Message messages[] = {
#include "CabinetMessages.inc"
};

const char* text(const char* russian, const char* english)
{
    const auto language = translations::GetCurrentLanguage()->Language;
    if (language == Lang::English) return english;
    if (language == Lang::Russian) return russian;
    const auto column = std::find(std::begin(extraLanguages), std::end(extraLanguages), language);
    if (column == std::end(extraLanguages)) return english;
    const auto row = std::lower_bound(std::begin(messages),std::end(messages),english,
        [](const Message& entry,const char* key) { return strcmp(entry.english,key)<0; });
    if (row==std::end(messages) || strcmp(row->english,english)) return english;
    return row->localized[column-std::begin(extraLanguages)];
}

bool international()
{
    const auto language = translations::GetCurrentLanguage()->Language;
    return language != Lang::English && language != Lang::Russian;
}

void cellText(const char* label, ImU32 color)
{
    const auto pos=ImGui::GetCursorScreenPos();
    const float width=std::max(1.f,ImGui::GetContentRegionAvail().x);
    auto font=ImGui::GetFont();
    const float height=ImGui::GetFontSize();
    const float size=std::min(height,width/std::max(.01f,font->CalcTextSizeA(1.f,FLT_MAX,0.f,label).x));
    ImGui::GetWindowDrawList()->AddText(font,size,{pos.x,pos.y+(height-size)*.5f},color,label);
    ImGui::Dummy({0,height});
}

bool denseMatrix()
{
    const auto lang = translations::GetCurrentLanguage()->Language;
    return lang==Lang::Japanese || lang==Lang::Korean || lang==Lang::SimplifiedChinese || lang==Lang::TraditionalChinese;
}

// Fixed dot patterns shared by the matrix, the countdown and missing UI glyphs.
static const Bitmap glyphs[] = {
#include "CabinetBitmap.inc"
};
const Bitmap* bitmap(unsigned code)
{
    const auto it=std::lower_bound(std::begin(glyphs),std::end(glyphs),code,
        [](const Bitmap& glyph,unsigned c){ return glyph.code < c; });
    return it!=std::end(glyphs) && it->code==code ? it : nullptr;
}

void buildMenuFonts(ImFontAtlas* atlas)
{
    if (atlas->Fonts.empty()) atlas->AddFontDefault();
    char* base=SDL_GetBasePath();
    const std::string fileName=std::string(base ? base : "")+"CabinetUI.otf";
    SDL_free(base);
    if (auto file=fopenu(fileName.c_str(),"rb"))
    {
        fclose(file);
        static const ImWchar asian[]={0x2e80,0xffef,0};
        const int baseFonts=atlas->ConfigData.Size;
        for (int i=0;i<baseFonts;++i)
        {
            const auto& original=atlas->ConfigData[i];
            ImFontConfig merge{};
            merge.MergeMode=true;
            merge.DstFont=original.DstFont;
            merge.OversampleH=2;
            merge.OversampleV=2;
            atlas->AddFontFromFileTTF(fileName.c_str(),original.SizePixels*1.12f,&merge,asian);
        }
    }
    atlas->Build();
    struct Addition { int rect; const Bitmap* glyph; };
    std::vector<Addition> additions;
    for (auto font : atlas->Fonts)
    {
        const float scale = font->FontSize / 16.f;
        for (const auto& glyph : glyphs)
        {
            if (font->FindGlyphNoFallback(glyph.code)) continue;
            const int w=std::max(1,int(std::round(glyph.width*scale)));
            const int h=std::max(1,int(std::round(16*scale)));
            const int id=atlas->AddCustomRectFontGlyph(font,glyph.code,w,h,float(w));
            additions.push_back({id,&glyph});
        }
    }
    if (additions.empty()) return;
    atlas->Build();
    unsigned char* pixels;
    int width,height;
    atlas->GetTexDataAsAlpha8(&pixels,&width,&height);
    for (const auto& entry : additions)
    {
        const auto rect=atlas->GetCustomRectByIndex(entry.rect);
        if (!rect->IsPacked()) continue;
        const auto& g=*entry.glyph;
        for (int y=0;y<rect->Height;++y)
            for (int x=0;x<rect->Width;++x)
                if (g.rows[y*16/rect->Height] & (1u<<(g.width-1-x*g.width/rect->Width)))
                    pixels[(rect->Y+y)*width+rect->X+x]=255;
    }
}
}
