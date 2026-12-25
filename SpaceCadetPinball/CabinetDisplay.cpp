#include "pch.h"
#include "CabinetDisplay.h"
#include "CabinetWear.h"
#include "CabinetLocale.h"
#include "options.h"
#include "translations.h"
#include "CabinetCyrillic.h"
#include "CabinetHyphens.h"
#include "TPinballTable.h"
#include "pb.h"
#include "score.h"
#include "GroupData.h"
#include "fullscrn.h"
#include "winmain.h"
#include <array>
#include <cmath>
#include <climits>

namespace
{
    // Five columns per row, leftmost LED in bit 4. Lowercase forms keep their
    // ascenders and descenders, including Cyrillic breve, diaeresis and tails.
    struct Stencil { char32_t code; uint8_t rows[7]; };
    const Stencil font[] = {
        {U'?',{14,17,1,2,4,0,4}}, {U'!',{4,4,4,4,4,0,4}},
        {U'.',{0,0,0,0,0,0,4}}, {U',',{0,0,0,0,0,4,8}},
        {U':',{0,0,4,0,0,4,0}}, {U';',{0,0,4,0,0,4,8}},
        {U'/',{1,1,2,4,8,16,16}}, {U'\\',{16,16,8,4,2,1,1}},
        {U'-',{0,0,0,14,0,0,0}}, {U'—',{0,0,0,31,0,0,0}},
        {U'(',{2,4,8,8,8,4,2}}, {U')',{8,4,2,2,2,4,8}},
        {U'[',{14,8,8,8,8,8,14}}, {U']',{14,2,2,2,2,2,14}},
        {U'%',{25,26,2,4,8,11,19}}, {U'+',{0,4,4,31,4,4,0}},
        {U'*',{0,21,14,31,14,21,0}}, {U'=',{0,0,31,0,31,0,0}},
        {U'×',{0,17,10,4,10,17,0}},
        {U'«',{0,0,10,20,10,0,0}}, {U'»',{0,0,10,5,10,0,0}},
        {U'…',{0,0,0,0,0,0,21}}, {U'"',{10,10,0,0,0,0,0}},
        {U'\'',{4,4,0,0,0,0,0}}, {U'_',{0,0,0,0,0,0,31}},
        {U'&',{12,18,20,8,21,18,13}}, {U'№',{17,25,21,19,17,3,3}},
        {U'#',{10,10,31,10,31,10,10}}, {U'·',{0,0,0,4,0,0,0}},
        {U'<',{0,2,4,8,4,2,0}}, {U'>',{0,8,4,2,4,8,0}},
        {U'0',{14,17,19,21,25,17,14}}, {U'1',{4,12,4,4,4,4,14}},
        {U'2',{14,17,1,2,4,8,31}}, {U'3',{30,1,1,14,1,1,30}},
        {U'4',{2,6,10,18,31,2,2}}, {U'5',{31,16,16,30,1,1,30}},
        {U'6',{6,8,16,30,17,17,14}}, {U'7',{31,1,2,4,8,8,8}},
        {U'8',{14,17,17,14,17,17,14}}, {U'9',{14,17,17,15,1,2,12}},
        {U'A',{14,17,17,31,17,17,17}}, {U'B',{30,17,17,30,17,17,30}},
        {U'C',{14,17,16,16,16,17,14}}, {U'D',{28,18,17,17,17,18,28}},
        {U'E',{31,16,16,30,16,16,31}}, {U'F',{31,16,16,30,16,16,16}},
        {U'G',{14,17,16,23,17,17,15}}, {U'H',{17,17,17,31,17,17,17}},
        {U'I',{14,4,4,4,4,4,14}}, {U'J',{7,2,2,2,2,18,12}},
        {U'K',{17,18,20,24,20,18,17}}, {U'L',{16,16,16,16,16,16,31}},
        {U'M',{17,27,21,21,17,17,17}}, {U'N',{17,25,25,21,19,19,17}},
        {U'O',{14,17,17,17,17,17,14}}, {U'P',{30,17,17,30,16,16,16}},
        {U'Q',{14,17,17,17,21,18,13}}, {U'R',{30,17,17,30,20,18,17}},
        {U'S',{15,16,16,14,1,1,30}}, {U'T',{31,4,4,4,4,4,4}},
        {U'U',{17,17,17,17,17,17,14}}, {U'V',{17,17,17,17,17,10,4}},
        {U'W',{17,17,17,21,21,27,17}}, {U'X',{17,17,10,4,10,17,17}},
        {U'Y',{17,17,10,4,4,4,4}}, {U'Z',{31,1,2,4,8,16,31}},
        {U'a',{0,0,14,1,15,17,15}}, {U'b',{16,16,22,25,17,17,30}},
        {U'c',{0,0,14,17,16,17,14}}, {U'd',{1,1,13,19,17,17,15}},
        {U'e',{0,0,14,17,31,16,14}}, {U'f',{6,9,8,28,8,8,8}},
        {U'g',{0,0,15,17,15,1,14}}, {U'h',{16,16,22,25,17,17,17}},
        {U'i',{4,0,12,4,4,4,14}}, {U'j',{2,0,6,2,2,18,12}},
        {U'k',{16,16,18,20,24,20,18}}, {U'l',{12,4,4,4,4,4,14}},
        {U'm',{0,0,26,21,21,21,21}}, {U'n',{0,0,22,25,17,17,17}},
        {U'o',{0,0,14,17,17,17,14}}, {U'p',{0,0,30,17,30,16,16}},
        {U'q',{0,0,15,17,15,1,1}}, {U'r',{0,0,22,25,16,16,16}},
        {U's',{0,0,15,16,14,1,30}}, {U't',{8,8,28,8,8,9,6}},
        {U'u',{0,0,17,17,17,19,13}}, {U'v',{0,0,17,17,17,10,4}},
        {U'w',{0,0,17,17,21,21,10}}, {U'x',{0,0,17,10,4,10,17}},
        {U'y',{0,0,17,17,15,1,14}}, {U'z',{0,0,31,2,4,8,31}},
        {U'Б',{31,16,16,30,17,17,30}}, {U'Г',{31,16,16,16,16,16,16}},
        {U'Д',{6,10,10,10,10,31,17}}, {U'Ё',{10,0,31,16,30,16,31}},
        {U'Ж',{21,21,14,4,14,21,21}}, {U'З',{14,17,1,6,1,17,14}},
        {U'И',{17,17,19,21,25,17,17}}, {U'Й',{10,4,17,19,21,25,17}},
        {U'Л',{7,9,9,9,9,9,17}}, {U'П',{31,17,17,17,17,17,17}},
        {U'У',{17,17,17,15,1,2,12}}, {U'Ф',{4,14,21,21,21,14,4}},
        {U'Ц',{18,18,18,18,18,31,1}}, {U'Ч',{17,17,17,15,1,1,1}},
        {U'Ш',{21,21,21,21,21,21,31}}, {U'Щ',{21,21,21,21,21,31,1}},
        {U'Ъ',{24,8,8,14,9,9,14}}, {U'Ы',{17,17,17,29,21,21,29}},
        {U'Ь',{16,16,16,30,17,17,30}}, {U'Э',{14,17,1,15,1,17,14}},
        {U'Ю',{18,21,21,29,21,21,18}}, {U'Я',{15,17,17,15,5,9,17}},
        {U'б',{3,12,16,30,17,17,14}}, {U'в',{0,0,30,17,30,17,30}},
        {U'г',{0,0,31,16,16,16,16}}, {U'д',{0,0,6,10,10,31,17}},
        {U'ё',{10,0,14,17,31,16,14}}, {U'ж',{0,0,21,14,4,14,21}},
        {U'з',{0,0,14,1,6,1,14}}, {U'и',{0,0,17,19,21,25,17}},
        {U'й',{10,4,17,19,21,25,17}}, {U'к',{0,0,17,18,28,18,17}},
        {U'л',{0,0,7,9,9,9,17}}, {U'м',{0,0,17,27,21,17,17}},
        {U'н',{0,0,17,17,31,17,17}}, {U'п',{0,0,31,17,17,17,17}},
        {U'т',{0,0,31,4,4,4,4}}, {U'ф',{4,4,14,21,21,14,4}},
        {U'ц',{0,0,18,18,18,31,1}}, {U'ч',{0,0,17,17,15,1,1}},
        {U'ш',{0,0,21,21,21,21,31}}, {U'щ',{0,0,21,21,21,31,1}},
        {U'ъ',{0,0,24,8,14,9,14}}, {U'ы',{0,0,17,17,29,21,29}},
        {U'ь',{0,0,16,16,30,17,30}}, {U'э',{0,0,14,1,7,1,14}},
        {U'ю',{0,0,18,21,29,21,18}}, {U'я',{0,0,15,17,15,9,17}}
    };

    char32_t equivalent(char32_t code)
    {
        const char32_t* alternatives = U"АВСЕНКМОРТХаесорух–‑−“”‘’";
        const char32_t* shapes       = U"ABCEHKMOPTXaecopyx———\"\"''";
        for (int i = 0; alternatives[i]; ++i)
            if (alternatives[i] == code) return shapes[i];
        return code;
    }

    struct Letter { const Stencil* face; int first, width; };
    Letter glyph(char32_t code)
    {
        code = equivalent(code);
        const Stencil* face = &font[0];
        for (const auto& entry : font)
            if (entry.code == code) { face = &entry; break; }
        int bits = 0;
        for (auto row : face->rows) bits |= row;
        int first = 0, last = 4;
        while (!(bits & (16 >> first))) ++first;
        while (!(bits & (16 >> last))) --last;
        return {face, first, last - first + 1};
    }

    struct MatrixLetter
    {
        int width = 0;
        char32_t code = 0;
        std::vector<SDL_Point> sites;
    };

    MatrixLetter readLetter(char32_t code, int stockFont, bool russianText)
    {
        MatrixLetter ch;
        ch.code = code;
        if (const auto* letter = cabinetCyrillic::find(code, russianText))
        {
            ch.width = 2 * letter->width;
            for (int y = 0; y < 11; ++y)
                for (int x = 0; x < letter->width; ++x)
                    if (letter->rows[y] & (1 << x)) ch.sites.push_back({2*x, 2*y});
            return ch;
        }
        code = equivalent(code);
        gdrv_bitmap8* source = nullptr;
        const bool counterDigit = code >= U'0' && code <= U'9' && !pb::FullTiltMode && pb::MainTable && pb::MainTable->CurScoreStruct;
        if (counterDigit)
            source = pb::MainTable->CurScoreStruct->CharBmp[code - U'0'];
        else if (!russianText && code>=32 && code<128 && stockFont>=0)
            source=pb::record_table->GetBitmap(stockFont+int(code)-32);

        if (source && source->IndexedBmpPtr)
        {
            ch.width = source->Width;
            for (int y = 0; y < source->Height; ++y)
            {
                const auto* row = reinterpret_cast<const Uint8*>(source->IndexedBmpPtr) + (source->Height - 1 - y) * source->IndexedStride;
                for (int x = 0; x < source->Width; ++x)
                    if (row[x] == 100) ch.sites.push_back({x,y}); // centre of an original emitting lens
            }
            if (!ch.sites.empty())
            {
                if (counterDigit)
                {
                    int left=source->Width, right=0;
                    const int top=ch.sites.front().y;
                    for (const auto& p : ch.sites) { left=std::min(left,p.x); right=std::max(right,p.x); }
                    for (auto& p : ch.sites) { p.x-=left; p.y-=top; }
                    ch.width=right-left+2;
                }
                else
                {
                    // PB_MSGFT glyphs have integer-pixel side bearings. Place
                    // their original silhouettes onto the panel's two-pixel lattice.
                    const int bearing=ch.sites.front().x % 2;
                    for (auto& p : ch.sites)
                    {
                        p.x-=bearing;
                        p.y-=p.y%2;
                    }
                    ch.width=(ch.width+1-bearing)/2*2;
                }
                return ch;
            }
        }
        const auto fallback=glyph(code);
        ch.width=2*fallback.width;
        for (int y=0;y<7;++y)
            for (int x=0;x<fallback.width;++x)
                if (fallback.face->rows[y] & (16>>(x+fallback.first)))
                    ch.sites.push_back({2*x,2*y+(russianText ? 4 : 2)});
        return ch;
    }

    using Word = std::vector<MatrixLetter>;
    MatrixLetter internationalLetter(char32_t code)
    {
        const auto* glyph=cabinetLocale::bitmap(code);
        if (!glyph) glyph=cabinetLocale::bitmap('?');
        MatrixLetter ch;
        ch.code=code;
        int first=glyph->width, last=-1;
        for (int y=0;y<16;++y)
            for (int x=0;x<glyph->width;++x)
                if (glyph->rows[y] & (1u<<(glyph->width-1-x)))
                {
                    first=std::min(first,x); last=std::max(last,x);
                    ch.sites.push_back({x,y});
                }
        for (auto& site : ch.sites) site.x-=first;
        ch.width=last>=first ? last-first+1 : 3;
        return ch;
    }

    using Paragraph = std::vector<Word>;
    std::vector<Paragraph> readWords(const char* text, bool russianText, MatrixLetter& hyphen)
    {
        const int stockFont=pb::record_table && !pb::FullTiltMode ? pb::record_table->record_labeled("pbmsg_ft") : -1;
        const bool extra=cabinetLocale::international();
        const auto letter=[&](char32_t c){ return extra ? internationalLetter(c) : readLetter(c,stockFont,russianText); };
        hyphen = letter(U'-');
        std::vector<Paragraph> paragraphs(1);
        Word word;
        while (*text)
        {
            unsigned code;
            const int count = ImTextCharFromUtf8(&code,text,nullptr);
            if (count<=0) break;
            text+=count;
            if (code=='\r') continue;
            if (code=='\n' || code==' ' || code=='\t' || code==0xa0 || code==0x202f || code==0x3000)
            {
                if (!word.empty()) { paragraphs.back().push_back(std::move(word)); word.clear(); }
                if (code=='\n') paragraphs.emplace_back();
            }
            else word.push_back(letter(code));
        }
        if (!word.empty()) paragraphs.back().push_back(std::move(word));
        return paragraphs;
    }

    struct Positioned { const MatrixLetter* letter; int x; };
    using Line = std::vector<Positioned>;
    std::vector<size_t> softBreaks(const Word& word)
    {
        // Strip quotation marks and sentence punctuation only for matching.
        std::u32string spelling;
        size_t first = 0;
        bool ended = false;
        for (const auto& ch : word)
        {
            auto c = ch.code;
            if (c >= U'А' && c <= U'Я') c += U'а' - U'А';
            if (c == U'Ё') c = U'ё';
            if ((c >= U'а' && c <= U'я') || c == U'ё')
            {
                if (ended) return {};
                spelling += c;
            }
            else if (spelling.empty()) ++first;
            else ended = true;
        }
        for (const auto marked : cabinetHyphens::words)
        {
            std::vector<size_t> positions;
            size_t i = 0;
            const auto* p = marked;
            for (; *p; ++p)
            {
                if (*p == U'|') positions.push_back(first + i);
                else if (i == spelling.size() || spelling[i++] != *p) break;
            }
            if (!*p && i == spelling.size()) return positions;
        }
        // A custom specimen or a future message may contain a new word.
        // Take only unambiguous vowel–consonant–vowel breaks, with two
        // letters on each side. Leave abbreviations and consonant clusters alone.
        std::vector<size_t> positions;
        const std::u32string vowels = U"аеёиоуыэюя";
        const std::u32string consonants = U"бвгджзклмнпрстфхцчшщ";
        const bool lower = std::any_of(word.begin(), word.end(), [](const MatrixLetter& ch) {
            return (ch.code >= U'а' && ch.code <= U'я') || ch.code == U'ё';
        });
        if (lower)
            for (size_t i = 2; i + 1 < spelling.size(); ++i)
                if (vowels.find(spelling[i-1]) != std::u32string::npos &&
                    consonants.find(spelling[i]) != std::u32string::npos &&
                    vowels.find(spelling[i+1]) != std::u32string::npos)
                    positions.push_back(first+i);
        return positions;
    }

    std::vector<Line> wrap(const std::vector<Paragraph>& text, int width, bool russianText, const MatrixLetter& hyphen)
    {
        const int gap=cabinetLocale::international() ? 1 : 2, space=3*gap;
        std::vector<Line> lines;
        for (const auto& paragraph : text)
        {
            lines.emplace_back();
            int cursor=0;
            for (size_t w = 0; w < paragraph.size(); ++w)
            {
                const auto& word = paragraph[w];
                int wordWidth=-gap;
                for (const auto& ch : word) wordWidth+=gap+ch.width;
                int keepWidth = wordWidth;
                if (russianText && w+1 < paragraph.size())
                {
                    // Keep a count with its label when both fit on a fresh line.
                    const auto& next = paragraph[w+1];
                    if (std::all_of(next.begin(), next.end(), [](const MatrixLetter& ch) {
                            return ch.code >= U'0' && ch.code <= U'9';
                        }))
                    {
                        int pairWidth = wordWidth + space;
                        for (const auto& ch : next) pairWidth += gap + ch.width;
                        if (pairWidth <= width) keepWidth = pairWidth;
                    }
                }
                const auto breaks = russianText && wordWidth > width ? softBreaks(word) : std::vector<size_t>{};
                // An overwide word may start on a partially filled line if a
                // real syllable or compound boundary will fit there.
                if (russianText && wordWidth > width)
                {
                    int prefix = -gap;
                    for (size_t i = 0; i < word.size(); ++i)
                    {
                        prefix += word[i].width + gap;
                        if (word[i].code == U'-') keepWidth = std::min(keepWidth, prefix);
                        else if (std::binary_search(breaks.begin(), breaks.end(), i+1))
                            keepWidth = std::min(keepWidth, prefix + gap + hyphen.width);
                    }
                }
                if (cursor && cursor+space+keepWidth>width) { lines.emplace_back(); cursor=0; }
                if (cursor) cursor+=space;
                for (size_t start = 0; start < word.size();)
                {
                    size_t end = start, compound = start, soft = start;
                    int pos = cursor;
                    while (end < word.size() && (end == start || pos + word[end].width <= width))
                    {
                        pos += word[end].width + gap;
                        if (word[end++].code == U'-') compound = end;
                        if (pos + hyphen.width <= width && std::binary_search(breaks.begin(), breaks.end(), end))
                            soft = end;
                    }
                    bool insertHyphen = false;
                    if (russianText && end < word.size())
                    {
                        if (compound > start) end = compound;
                        else if (soft > start) { end = soft; insertHyphen = true; }
                        else if (word.size()-end == 1 && end-start >= 3) --end;
                    }
                    if (cabinetLocale::denseMatrix() && end<word.size())
                    {
                        static const std::u32string closing=U"，。！？、：；）》」』】〉）”";
                        static const std::u32string opening=U"（《「『【〈“";
                        while (end>start+1 && (closing.find(word[end].code)!=std::u32string::npos ||
                                               opening.find(word[end-1].code)!=std::u32string::npos))
                            --end;
                    }
                    for (; start < end; ++start)
                    {
                        lines.back().push_back({&word[start], cursor});
                        cursor += word[start].width + gap;
                    }
                    if (insertHyphen) lines.back().push_back({&hyphen, cursor});
                    if (start < word.size()) { lines.emplace_back(); cursor = 0; }
                }
            }
        }
        return lines;
    }

    constexpr int texels = 4;
    constexpr int lensSize = 12;
    // The light centre coincides with the centre of its original native pixel.
    constexpr int lensInset = (lensSize - texels) / 2;
    using Lens = std::array<SDL_Color, lensSize * lensSize>;

    const Lens& fallbackLens()
    {
        // Symmetric quarter of a lens measured from the ten HD score glyphs.
        // Unlike a radial glow, its cyan centre has four short violet rays.
        static const Lens lens = [] {
            constexpr SDL_Color quarter[6][2] = {
                {{181,240,255,255},{181,214,254,255}},
                {{181,214,254,255},{155,171,243,255}},
                {{172,165,248,255},{115,104,202,255}},
                {{137,108,224,255},{ 75, 50,148,255}},
                {{ 94, 57,174,255},{ 51, 24,108,255}},
                {{ 52, 25, 99,255},{ 37, 16, 72,255}}
            };
            Lens pixels{};
            for (int y=0; y<lensSize; ++y)
                for (int x=0; x<lensSize; ++x)
                {
                    const int dx=std::abs(2*x+1-lensSize)/2;
                    const int dy=std::abs(2*y+1-lensSize)/2;
                    if (std::min(dx,dy)<2)
                        pixels[y*lensSize+x]=quarter[std::max(dx,dy)][std::min(dx,dy)];
                }
            return pixels;
        }();
        return lens;
    }

    // Each DAT pixel covers 4x4 HD texels. Classify both the original digits
    // and new lettering by the same layout of neighbouring lit sites.
    using Block = std::array<SDL_Color,texels*texels>;
    struct Ink
    {
        Block normal;
        std::array<SDL_Color,4> compact;

        explicit Ink(const Block& block) : normal(block)
        {
            // Approximate linear-light downsampling once per sample. Averaging
            // sRGB directly dulls narrow strokes at the international dot pitch.
            for (int i=0;i<4;++i)
            {
                const auto p=&normal[(i/2)*2*texels+(i%2)*2];
                const auto mean=[p](Uint8 SDL_Color::*c) {
                    const auto square=[c](SDL_Color color) { return (color.*c)*(color.*c); };
                    const int sum=square(p[0])+square(p[1])+square(p[texels])+square(p[texels+1]);
                    return Uint8(std::lround(std::sqrt(sum*.25)));
                };
                compact[i]={mean(&SDL_Color::r),mean(&SDL_Color::g),mean(&SDL_Color::b),255};
            }
        }
    };
    constexpr int core=16;
    std::array<std::vector<Ink>,32> counterInk;
    constexpr int dx[]={-1,1,0,0,-1,1,-1,1};
    constexpr int dy[]={0,0,-1,1,-1,-1,1,1};

    template<class Lit>
    int inkType(int x,int y,Lit lit)
    {
        if (lit(x,y)) return core;
        int rays=0, corners=0;
        for (int i=0;i<4;++i)
        {
            if (lit(x-dx[i],y-dy[i])) rays|=1<<i;
            if (lit(x-dx[i+4],y-dy[i+4])) corners|=1<<i;
        }
        // 1..15: rays and bridges. 17..31: only the faint diagonal halo.
        return rays ? rays : corners ? core+corners : 0;
    }

    Block fallbackInk(int type)
    {
        int x=lensInset, y=lensInset;
        if (type!=core)
        {
            const int mask=type&15;
            int arm=0;
            while (!(mask&(1<<arm))) ++arm;
            if (type>core) arm+=4;
            x+=dx[arm]*texels;
            y+=dy[arm]*texels;
        }
        Block ink{};
        for (int j=0;j<texels;++j)
            std::copy_n(&fallbackLens()[(y+j)*lensSize+x],texels,&ink[j*texels]);
        return ink;
    }

    void drawSites(std::vector<SDL_Color>& frame,int width,int height,int top,
                   const std::vector<SDL_Point>& sites,bool dense)
    {
        const int pitch=dense ? texels/2 : texels;
        const int cols=width/pitch, rows=height/pitch;
        std::vector<Uint8> cells(cols*rows);
        const int spacing=texels/pitch;
        for (auto p : sites)
            cells[(p.y*spacing)*cols+p.x*spacing]=1;
        const auto lit=[&](int x,int y) {
            return x>=0 && y>=0 && x<cols && y<rows && cells[y*cols+x]!=0;
        };
        for (int y=0;y<rows;++y)
            for (int x=0;x<cols;++x)
            {
                const int type=inkType(x,y,lit);
                if (!type) continue;
                auto& samples=counterInk[type];
                if (samples.empty()) samples.emplace_back(fallbackInk(type));
                // Keep the glass fixed to the panel, including across page changes.
                const uint32_t seed=uint32_t(x)*2654435761u+uint32_t(y)*2246822519u;
                const auto& ink=samples[seed%samples.size()];
                const int px=x*pitch+(dense?1:0), py=y*pitch+(dense?1:0);
                const auto pixels=dense?ink.compact.data():ink.normal.data();
                for (int j=0;j<pitch && py+j<height;++j)
                    std::copy_n(pixels+j*pitch,std::min(pitch,width-px),&frame[(top+py+j)*width+px]);
            }
    }

    constexpr int pageGuard = 2; // separate the filtered edges of neighboring pages
    SDL_Texture* rasterize(SDL_Renderer* renderer, const char* text, int width, int panelHeight, bool russianText,
                           int& pageCount, std::vector<std::vector<SDL_Point>>& pageSites)
    {

        MatrixLetter hyphen;
        const auto paragraphs=readWords(text,russianText,hyphen);
        constexpr int marginX=2;
        const bool dense=cabinetLocale::international();
        const int leading=dense ? 16 : 22;
        const auto lines=wrap(paragraphs,std::max(1,width-2*marginX),russianText,hyphen);
        const int rowsPerPage=std::max(1,panelHeight/leading);
        const int pages=(int(lines.size())+rowsPerPage-1)/rowsPerPage;
        const int pageStride=panelHeight+2*pageGuard;
        const int height=pages*pageStride;
        const int tw=width*texels, th=height*texels;
        std::vector<SDL_Color> pixels(tw*th,{0,0,0,0});
        std::vector<std::vector<SDL_Point>> sites(pages);
        for (size_t i=0;i<lines.size();++i)
            for (const auto& at : lines[i])
                for (const auto& p : at.letter->sites)
                {
                    const int x=marginX+at.x+p.x;
                    const int rowY=1+(int(i)%rowsPerPage)*leading+p.y;
                    if (x>=0 && x<width && rowY>=0 && rowY<panelHeight) {
                        sites[i/rowsPerPage].push_back({x,rowY});
                    }
                }

        for (int page=0;page<pages;++page)
            drawSites(pixels,tw,panelHeight*texels,(page*pageStride+pageGuard)*texels,sites[page],dense);
        auto texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,tw,th);
        if (!texture) return nullptr;
        if (SDL_UpdateTexture(texture,nullptr,pixels.data(),tw*sizeof(SDL_Color))!=0)
        {
            SDL_DestroyTexture(texture);
            return nullptr;
        }
        SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(texture,SDL_ScaleModeLinear);
        pageCount=pages;
        pageSites.swap(sites);
        return texture;
    }

    struct WornDiode { SDL_Point position; float loss; };

    void shadeDiodes(const WornDiode* sites, int count, SDL_Rect rect, int width, int height, bool dense=false)
    {
        const auto scale=ImGui::GetIO().DisplayFramebufferScale;
        if (rect.w<=0 || rect.h<=0 || scale.x<=0 || scale.y<=0) return;
        const float left=rect.x/scale.x, top=rect.y/scale.y;
        const float dx=rect.w/(scale.x*width), dy=rect.h/(scale.y*height);
        const float amount = options::Options.CabinetWearAmount.V / 100.f;
        auto draw=ImGui::GetBackgroundDrawList();
        draw->PushClipRect({left,top},{left+width*dx,top+height*dy},true);
        for (int i=0;i<count;++i) {
            if (sites[i].loss<=0.f) continue;
            const auto& p=sites[i].position;
            const int shade=int(std::lround(255.f*.78f*sites[i].loss*amount));
            // Cover one diode (two native pixels), including its coloured shoulder.
            const float edge=dense ? 0.f : .5f;
            draw->AddRectFilled({left+(p.x-edge)*dx,top+(p.y-edge)*dy},
                                {left+(p.x+1.f+edge)*dx,top+(p.y+1.f+edge)*dy},IM_COL32(0,0,0,shade));
        }
        draw->PopClipRect();
    }

    bool previewPending = false;
    float previewStart = -2.f;
    uint32_t previewSequence = 0;

    cabinetWear::DisplayEvent matrixEvent()
    {
        const float now = winmain::CabinetWearTime;
        if (previewPending)
        {
            previewStart = now;
            previewPending = false;
        }
        const float age = now - previewStart;
        const uint32_t seed = cabinetWear::mix(previewSequence ^ 0x473abe21u);
        cabinetWear::DisplayEvent preview{seed, age, cabinetWear::contactLoss(age, seed)};
        return previewSequence && preview.active() ? preview : cabinetWear::display(now);
    }

    int shadeTextDiodes(const std::vector<SDL_Point>& lit, SDL_Point origin, SDL_Rect rect,
                        int width, int height, int available)
    {
        const auto event = matrixEvent();
        if (lit.empty() || available <= 0 || pb::FullTiltMode || !options::Options.CabinetWearAmount.V || !event.active()) return 0;
        const int count = std::min(available, 1 + static_cast<int>(lit.size()/90));
        WornDiode selected[CabinetDisplay::MaxWearDots];
        // The sites are in reading order. Pick one lit diode per section so the
        // brief dips are spread over the words, including on multiline pages.
        for (int i = 0; i < count; ++i) {
            const size_t first = lit.size()*i/count, end = lit.size()*(i+1)/count;
            uint32_t best = UINT32_MAX;
            uint32_t contact = 0;
            for (size_t j = first; j < end; ++j) {
                const auto p = lit[j];
                const uint32_t address = uint32_t(origin.y+p.y)*65536u + uint32_t(origin.x+p.x);
                const uint32_t wear = cabinetWear::mix(address);
                // A fixed subset of physical emitters is more prone to wear.
                // The event seed chooses among them once for the whole burst.
                const uint32_t rank = (wear & 0xe0000000u) | (cabinetWear::mix(wear ^ event.seed) >> 3);
                if (rank <= best) {
                    best = rank;
                    selected[i].position = p;
                    contact = wear;
                }
            }
            selected[i].loss = cabinetWear::textContactLoss(event.age,cabinetWear::mix(contact ^ event.seed ^ 0x854cd179u));
        }
        shadeDiodes(selected,count,rect,width,height,cabinetLocale::international());
        return count;
    }
}

void CabinetDisplay::ClearCounterInk()
{
    for (auto& samples:counterInk) samples.clear();
}

void CabinetDisplay::SampleCounterGlyph(const gdrv_bitmap8& glyph, const SDL_Surface& surface)
{
    if (!glyph.IndexedBmpPtr || surface.w!=glyph.Width*texels || surface.h!=glyph.Height*texels) return;
    std::vector<SDL_Color> pixels(surface.w*surface.h);
    if (SDL_ConvertPixels(surface.w,surface.h,surface.format->format,surface.pixels,surface.pitch,
                          SDL_PIXELFORMAT_RGBA32,pixels.data(),surface.w*sizeof(SDL_Color))!=0) return;
    auto lit=[&](int x,int y) {
        return x>=0 && x<glyph.Width && y>=0 && y<glyph.Height &&
               glyph.IndexedBmpPtr[(glyph.Height-1-y)*glyph.IndexedStride+x]==100;
    };
    for (int y=0;y<glyph.Height;++y)
        for (int x=0;x<glyph.Width;++x)
        {
            const int type=inkType(x,y,lit);
            if (!type) continue;
            Block ink;
            for (int j=0;j<texels;++j)
                std::copy_n(&pixels[(y*texels+j)*surface.w+x*texels],texels,&ink[j*texels]);
            counterInk[type].emplace_back(ink);
        }
}

void CabinetDisplay::PreviewContacts()
{
    if (options::Options.CabinetWearAmount.V > 0) {
        ++previewSequence;
        previewPending = true;
    }
}

bool CabinetDisplay::SupportsLanguage()
{
    return cabinetLocale::find(translations::GetCurrentLanguage()->ShortName)!=nullptr;
}

bool CabinetDisplay::ExportFontSamples(const std::string& path)
{
    const int stock = pb::record_table->record_labeled("pbmsg_ft");
    if (stock < 0) return false;
    auto file = fopenu(path.c_str(), "w");
    if (!file) return false;
    for (bool russian : {false, true})
    {
        const auto writeGlyph = [&](char32_t code) {
            const auto letter = readLetter(code, stock, russian);
            fprintf(file, "g %d %u %d", int(russian), unsigned(code), letter.width);
            for (const auto& p : letter.sites) fprintf(file, " %d %d", p.x, p.y);
            fputc('\n', file);
        };
        for (char32_t c = U'!'; c <= U'~'; ++c) writeGlyph(c);
        for (char32_t c = U'А'; c <= U'я'; ++c) writeGlyph(c);
        for (char32_t c : std::u32string(U"Ёё×№«»–—‑−“”‘’…·")) writeGlyph(c);
    }
    fprintf(file, "l %d %d %d ", texels, lensSize, lensInset);
    std::vector<SDL_Color> sample(lensSize*lensSize);
    drawSites(sample,lensSize,lensSize,0,{{1,1}},false);
    for (const auto& p : sample) fprintf(file, "%02x%02x%02x%02x", p.r, p.g, p.b, p.a);
    fputc('\n', file);
    const bool ok = !ferror(file);
    return fclose(file) == 0 && ok;
}

void CabinetDisplay::DrawNumber(const std::string& digits, float right, float centerY, float pitch, Uint32 color)
{
    if (digits.empty()) return;
    auto list = ImGui::GetWindowDrawList();
    float left = right - (digits.size() * 6 - 1) * pitch;
    for (const char digit : digits)
    {
        const auto face = glyph(digit).face;
        for (int y = 0; y < 7; ++y)
            for (int x = 0; x < 5; ++x)
                if (face->rows[y] & (16 >> x))
                    list->AddCircleFilled({left + (x + .5f) * pitch, centerY + (y - 3) * pitch},
                                          pitch * .44f, color, 8);
        left += 6 * pitch;
    }
}

CabinetDisplay::~CabinetDisplay()
{
    if (texture) SDL_DestroyTexture(texture);
}

bool CabinetDisplay::CheckMessageLayout(const char* text,int nativeWidth,int nativeHeight)
{
    const bool international=cabinetLocale::international();
    const bool russian=translations::GetCurrentLanguage()->Language==Lang::Russian;
    const int width=international ? nativeWidth*3/4 : nativeWidth;
    const int height=international ? nativeHeight*3/4 : nativeHeight;
    const int leading=international ? 16 : 22;
    const int rows=std::max(1,height/leading);
    MatrixLetter hyphen;
    const auto paragraphs=readWords(text,russian,hyphen);
    const auto lines=wrap(paragraphs,width-4,russian,hyphen);
    std::vector<const MatrixLetter*> expected, displayed;
    for (const auto& paragraph : paragraphs)
        for (const auto& word : paragraph)
            for (const auto& ch : word) expected.push_back(&ch);
    for (size_t i=0;i<lines.size();++i)
        for (const auto& at : lines[i])
        {
            if (at.letter!=&hyphen) displayed.push_back(at.letter);
            for (const auto& point : at.letter->sites)
            {
                const int x=2+at.x+point.x, y=1+(int(i)%rows)*leading+point.y;
                if (x<0 || y<0 || x>=width || y>=height) return false;
            }
        }
    return !expected.empty() && displayed==expected;
}

void CabinetDisplay::BeginMessage(int ticks)
{
    startTicks=ticks;
    pageDwellMs=0;
}

int CabinetDisplay::Draw(SDL_Renderer* renderer, SDL_Rect rect, int nativeWidth, int nativeHeight,
                         const char* text, int endTicks, SDL_Point panelOrigin, int availableWearDots)
{
    if (rect.w < 1 || rect.h < 1 || nativeWidth < 1 || nativeHeight < 1 || !text || !*text) return 0;

    const auto language = translations::GetCurrentLanguage()->Language;
    const bool russianText = language == Lang::Russian;
    // A fixed 4:3 lens pitch gives the 16-row face two lines in the 44-pixel aperture.
    // Letter and panel metrics always change together, independent of the message.
    if (cabinetLocale::international()) {
        nativeWidth=std::max(1,nativeWidth*3/4);
        nativeHeight=std::max(1,nativeHeight*3/4);
    }
    if (!texture || cachedLanguage != int(language) || cachedText != text || width != nativeWidth || height != nativeHeight)
    {
        auto replacement = rasterize(renderer, text, nativeWidth, nativeHeight, russianText, pages, pageSites);
        if (!replacement) return 0;
        if (cachedText != text) BeginMessage(pb::time_ticks);
        if (texture) SDL_DestroyTexture(texture);
        texture = replacement;
        cachedText = text;
        cachedLanguage = int(language);
        width = nativeWidth; height = nativeHeight;
    }
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    if (scale.x <= 0 || scale.y <= 0) return 0;
    const int elapsed=std::max(0, pb::time_ticks-startTicks);
    if (!pageDwellMs)
    {
        // A queued notice can get a final 250 ms on screen after its own
        // deadline. Keep that first page steady. Refreshing the same notice
        // later must not change the pace or rewind the displayed page.
        pageDwellMs=1800;
        if (endTicks>=0)
        {
            const int share=(endTicks-startTicks)/pages;
            pageDwellMs=share>=450 ? std::min(1800,share) : INT_MAX;
        }
    }
    const int page=(elapsed/pageDwellMs)%pages;
    const int stride=height+2*pageGuard;
    const float top=float(page*stride+pageGuard)/(pages*stride);
    const float bottom=float(page*stride+pageGuard+height)/(pages*stride);
    ImGui::GetBackgroundDrawList()->AddImage(texture, ImVec2(rect.x / scale.x, rect.y / scale.y),
        ImVec2((rect.x + rect.w) / scale.x, (rect.y + rect.h) / scale.y), {0,top}, {1,bottom});
    return shadeTextDiodes(pageSites[page],panelOrigin,rect,width,height,availableWearDots);
}

int CabinetDisplay::DrawCounterWear()
{
    const auto table=pb::MainTable;
    const auto event = matrixEvent();
    if (!table || pb::FullTiltMode || !options::Options.CabinetWearAmount.V || !event.active()) return 0;
    const auto site = cabinetWear::counterSite(event.seed);
    if (site.x<0) return 0;
    for (const auto counter:{table->CurScoreStruct,table->ScoreBallcount,table->ScorePlayerNumber1}) {
        if (!counter || counter->Score<0 || counter->Score>1000000000) continue;
        const SDL_Point point{site.x-counter->OffsetX,site.y-counter->OffsetY};
        if (point.x<0 || point.x>=counter->Width || point.y<0 || point.y>=counter->Height) continue;
        const auto digits=std::to_string(counter->Score);
        int x=counter->Width;
        for (auto it=digits.rbegin();it!=digits.rend();++it) {
            const auto bmp=counter->CharBmp[*it-'0'];
            if (!bmp || !bmp->IndexedBmpPtr) break;
            x-=bmp->Width;
            const int column=point.x-x;
            if (column<0 || column>=bmp->Width || point.y>=bmp->Height) continue;
            const auto row=bmp->IndexedBmpPtr+(bmp->Height-1-point.y)*bmp->IndexedStride;
            if (row[column]!=100) break;
            const auto rect=fullscrn::GetScreenRectFromPinballRect({counter->OffsetX,counter->OffsetY,counter->Width,counter->Height});
            // Reserve this counter contact through the gaps too. Reassigning
            // its slot would move the text contacts mid-burst.
            const WornDiode diode{point,event.counterLoss};
            shadeDiodes(&diode,1,rect,counter->Width,counter->Height);
            return 1;
        }
    }
    return 0;
}
