#pragma once
#include "CabinetLocale.h"
#include <string>

namespace guideText
{
    struct Guide
    {
        const char* titles[31];
        const char* help[31];
        const char* extra[14];
        const char* missions[17];
        const char* stages[8];
    };

    inline const Guide& current(Lang language = translations::GetCurrentLanguage()->Language)
    {
        switch (language)
        {
#include "FlightGuideText.inc"
        default: return current(Lang::English);
        }
    }

    inline const char* title(int index) { return current().titles[index]; }
    inline const char* stage(int step) { return current().stages[step]; }

    inline std::string jackpot()
    {
        std::string label = cabinetLocale::tableMessage(Msg::MaxisJackpot);
        label = label.substr(0, label.find('\n'));
        if (label.compare(0, 2, "¡") == 0) label.erase(0, 2);
        if (label.size() >= 3 && label.compare(label.size()-3, 3, "！") == 0) label.resize(label.size()-3);
        while (!label.empty() && (label.back() == '!' || label.back() == ' ')) label.pop_back();
        return label;
    }

    inline void insert(std::string& str, const char* token, const char* value)
    {
        auto pos = str.find(token);
        if (pos != std::string::npos) str.replace(pos, std::char_traits<char>::length(token), value);
    }

    inline std::string help(int index, bool ft, bool manual)
    {
        const auto& g = current();
        const auto& x = g.extra;
        std::string s = (index == 1 && ft) ? x[0] : g.help[index];
        const auto add = [&](const std::string& line) { s += "\n" + line; };
        const auto diff = [&](const char* actual, const char* book) {
            if (ft) add(std::string("Full Tilt!   ") + actual + "\n" + x[10] + "   " + book);
        };
        switch (index)
        {
        case 0:
            add(ft ? "100,000  +  500,000  +  " + jackpot() : "10,000  +  500,000");
            break;
        case 1:
            if (ft) add(x[5]);
            add(g.help[21]);
            add(x[ft ? 4 : 3]);
            break;
        case 2:
            add("1 / 5    +15,000\n2 / 4    +30,000\n3         +75,000\n6         +7,500");
            break;
        case 9:
        case 10:
            if (index == 9) add(manual ? "+500" : "+2,000");
            add(x[(ft && !(manual && index == 10)) ? 2 : 1]);
            if (index == 9) diff("2,000","500");
            break;
        case 11:
        case 12:
            add(x[9]);
            add(index == 11 ? "500 / 1,000 / 1,500 / 2,000" : "1,500 / 2,500 / 3,500 / 4,500");
            break;
        case 16:
            diff("25,000","10,000");
            break;
        case 20:
        case 21:
            add(x[ft ? 4 : 3]);
            if (index == 21) diff("2,500 / 7,500 / 10,000","1,000 / 5,000 / 2,000");
            break;
        case 22:
            add(manual ? "0     +5,000" : "0     +10,000");
            add(std::string("1     ") + x[ft ? 7 : 6]);
            add(std::string("2     ") + title(28) + "   +20,000");
            add(std::string("3     ") + x[8] + "   +50,000");
            add(std::string("4     ") + title(24) + "   +150,000");
            diff("10,000","5,000");
            break;
        case 23:
            diff("20,000","5,000");
            break;
        case 29:
            if (ft) add(x[5]);
            break;
        }
        insert(s,"{a}",manual ? "1,000" : "2,500");
        insert(s,"{b}",manual ? "5,000" : "7,500");
        insert(s,"{c}",manual ? "5,000" : "20,000");
        insert(s,"{d}",manual ? "2,000" : "10,000");
        insert(s,"{r}",manual ? "10,000" : "25,000");
        insert(s,"{s}",manual ? "60" : "30");
        insert(s,"{storm}",cabinetLocale::tableMessage(Msg::STRING117));
        return s;
    }

    inline std::string mission(int id, bool ft, bool manual)
    {
        const auto& g = current();
        std::string s = g.missions[id-2];
        if (id == 10) insert(s,"{n}",manual ? "12" : "8");
        if (id == 12) insert(s,"{n}",manual ? "5" : "3");
        if (id == 18 && ft) s += std::string(" ") + g.extra[13];
        return s;
    }

    inline std::string note(int id, bool ft, bool manual)
    {
        const auto& x = current().extra;
        const auto diff = [&](const std::string& actual, const std::string& book) {
            return std::string("Full Tilt!   ") + actual + "\n" + x[10] + "   " + book;
        };
        if (ft && (id == 10 || id == 12))
            return std::string(x[11]) + "\n" + (id == 10 ? diff("8","12") : diff("3","5"));
        if (id == 17)
        {
            std::string s = std::string(title(5)) + "   +1   /   +12\n" + title(22)
                          + (manual ? "   -1   /   +12" : "   -1   /   0");
            if (ft) s += "\n" + diff("2,000,000","2,000,000 + " + jackpot());
            return s;
        }
        if (!ft) return {};
        if (id == 7) return diff("1,000,000 + " + jackpot(),"1,500,000 + " + jackpot());
        if (id == 15 || id == 16)
        {
            const std::string plague=cabinetLocale::tableMessage(Msg::STRING174);
            const std::string secret=cabinetLocale::tableMessage(Msg::STRING175);
            return std::string(cabinetLocale::tableMessage(Msg::STRING192)) + " / "
                + cabinetLocale::tableMessage(Msg::STRING193) + "\n" + x[12] + "\n"
                + diff(plague+" / "+secret,secret+" / "+plague);
        }
        if (id == 8 || id == 18) return std::string(title(21)) + "\n" + diff("10,000","2,000");
        return {};
    }
}
