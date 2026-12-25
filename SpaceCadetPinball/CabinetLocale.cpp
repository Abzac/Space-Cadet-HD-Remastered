#include "pch.h"
#include "CabinetLocale.h"
#include "third_party/tinyxml2/tinyxml2.h"
#include <array>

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

namespace {
struct Entry { const char* id; const char* english; };
const Entry uiKeys[] = {
#define UI_TEXT(id, text) {#id,text},
#include "CabinetMessages.inc"
#undef UI_TEXT
};
const std::array<Entry,static_cast<int>(Msg::Max)>& tableKeys()
{
    static const auto keys=[] {
        std::array<Entry,static_cast<int>(Msg::Max)> entries{};
#define TABLE_TEXT(id, text) entries[static_cast<int>(Msg::id)]={#id,text};
#include "TableMessages.inc"
#undef TABLE_TEXT
        return entries;
    }();
    return keys;
}

// Keep the strings alive across live language changes. Queued game notices
// and several upstream call sites identify messages by their resource pointer.
struct Catalog {
    std::array<std::string,static_cast<int>(Ui::Count)> ui;
    std::array<std::string,static_cast<int>(Msg::Max)> table;
    bool attempted=false;
};

std::string placeholders(const char* s)
{
    std::string pattern;
    while (*s) {
        if (*s++!='%') continue;
        if (*s=='l' && s[1]=='d') { pattern+="L"; s+=2; }
        else if (*s=='s' || *s=='d' || *s=='%') pattern+=*s++;
        else return "?";
    }
    return pattern;
}

void readCatalog(Catalog& catalog, const char* code)
{
    char* base=SDL_GetBasePath();
    const auto path=std::string(base ? base : "")+"Locales/"+code+".xml";
    SDL_free(base);
    auto file=fopenu(path.c_str(),"rb");
    if (!file) return;
    tinyxml2::XMLDocument doc;
    const auto loaded=doc.LoadFile(file);
    fclose(file);
    const auto root=doc.FirstChildElement("language");
    if (loaded!=tinyxml2::XML_SUCCESS || !root || !root->Attribute("code",code)) return;
    for (auto line=root->FirstChildElement();line;line=line->NextSiblingElement()) {
        const auto key=line->Attribute("id"), value=line->GetText();
        if (!key || !value || !*value) continue;
        const bool ui=!strcmp(line->Name(),"ui");
        if (!ui && strcmp(line->Name(),"message")) continue;
        const Entry* keys=ui ? uiKeys : tableKeys().data();
        const auto count=ui ? catalog.ui.size() : catalog.table.size();
        for (size_t i=0;i<count;++i) {
            if (strcmp(keys[i].id,key)) continue;
            const auto signature=placeholders(value);
            if (signature!="?" && signature==placeholders(keys[i].english))
                (ui ? catalog.ui[i] : catalog.table[i])=value;
            break;
        }
    }
}

Catalog& currentCatalog()
{
    static std::array<Catalog,int(Lang::Max)> catalogs;
    const auto current=translations::GetCurrentLanguage();
    auto& catalog=catalogs[static_cast<int>(current->Language)];
    if (!catalog.attempted) {
        catalog.attempted=true;
        readCatalog(catalog,current->ShortName);
    }
    return catalog;
}
}

bool hasTranslation(Ui key)
{
    return !currentCatalog().ui[static_cast<int>(key)].empty();
}

bool hasTranslation(Msg key)
{
    return !currentCatalog().table[static_cast<int>(key)].empty();
}

const char* label(Ui key)
{
    const auto i=static_cast<int>(key);
    const auto& text=currentCatalog().ui[i];
    return text.empty() ? uiKeys[i].english : text.c_str();
}

std::string rulesText(Ui key, bool maxis, bool manual)
{
    std::string text=label(key);
    const auto at=text.find("{game}");
    if (at!=std::string::npos) text.replace(at,6,manual?label(Ui::ManualRules):maxis?"Maxis Full Tilt!":"Windows XP");
    return text;
}

const char* tableMessage(Msg key)
{
    if (key<Msg::Min || key>=Msg::Max) return "!Missing MsgId!";
    const auto i=static_cast<int>(key);
    const auto& text=currentCatalog().table[i];
    return text.empty() ? tableKeys()[i].english : text.c_str();
}

bool international()
{
    const auto language = translations::GetCurrentLanguage()->Language;
    return language != Lang::English && language != Lang::Russian;
}

void tooltip(Ui text)
{
    ImGui::BeginTooltip();
    const float maxWidth=std::min(400.f,ImGui::GetIO().DisplaySize.x*.8f);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+maxWidth);
    ImGui::TextUnformatted(label(text));
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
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
