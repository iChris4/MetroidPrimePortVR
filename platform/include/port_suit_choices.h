#pragma once
#include <array>
#include <string>
namespace PortSuitChoices {
// The rows of Video > Display > "Suit look", and the values of `suit_look`.
inline constexpr std::array<const char*,9> Names={"Automatic","Power","Varia","Gravity","Phazon",
    "Fusion Power","Fusion Varia","Fusion Gravity","Fusion Phazon"};
inline constexpr std::array<const char*,9> Keys={"auto","power","varia","gravity","phazon",
    "fusion","fusion_varia","fusion_gravity","fusion_phazon"};
inline constexpr int Count=int(Names.size());
// CPlayerState::EPlayerSuit (Power, Gravity, Varia, Phazon), +4 for the Fusion Suit;
// -1 for the suit worn.
inline constexpr std::array<int,9> Native={-1,0,2,1,3,4,6,5,7};
// The row of the suit worn, for Debug > Suit testing.
inline int Choice(int base,bool fusion) {
    const int native=base+(fusion?4:0);
    for (int i=1;i<Count;++i) if (Native[i]==native) return i;
    return 1;
}
// The row of a `suit_look` value, -1 for an unknown one.
inline int FromKey(const std::string& key) {
    for (int i=0;i<Count;++i) if (key==Keys[i]) return i;
    return -1;
}
}
