#pragma once

#include <string>
#include <vector>

// App's own picture of a card, independent of where data came from
// Sync Service fills these from ygoprodeck; later stages store and query them (design doc Section 6)

namespace ygo::catalog {

// One printing of a card in one set, e.g. Blue-Eyes White Dragon as LOB-001, Ultra Rare
// A card can be printed many times: in several sets, and even several times in the same set
// (LOB has LOB-001, LOB-E001 and LOB-EN001 printings, which don't always share a rarity)
struct Printing {
    std::string setName; // "Legend of Blue Eyes White Dragon"
    std::string setCode; // "LOB-001": set prefix + number, unique per printing
    std::string rarity;  // "Ultra Rare", matches the rarity names in data/*.json
};

struct Card {
    int id = 0;               // ygoprodeck/Konami passcode, e.g. 89631139; also names cached image file
    std::string name;
    std::string type;         // "Normal Monster", "Spell Card"...
    std::string description;  // card text; can be empty (a few cards have none)
    std::string imageUrl;     // one artwork (see Section 12); downloaded once and cached, never hotlinked (Section 2)
    std::vector<Printing> printings;
};

} // namespace ygo::catalog
