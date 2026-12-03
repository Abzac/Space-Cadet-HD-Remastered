#pragma once

// Discretionary breaks for the longest words in the Russian cabinet messages.
// The specimen generator reads these same spellings for its browser layout.
namespace cabinetHyphens
{
    constexpr const char32_t* words[] = {
        U"гра|ви|та|ци|он|ный", U"от|ремон|ти|ро|ван",
        U"лик|ви|ди|ро|ва|на", U"ис|крив|ле|ние", U"де|мон|стра|ция",
        U"про|дол|жа|ет|ся", U"ги|пер|тун|нель", U"ги|пер|тун|не|ля",
        U"ино|пла|нет|ная", U"не|по|движ|ным",
    };
}
