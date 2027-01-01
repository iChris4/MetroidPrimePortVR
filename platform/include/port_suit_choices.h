#pragma once
#include <array>
namespace PortSuitChoices {
inline constexpr std::array<const char*,9> Names={"Power","Varia","Gravity","Phazon",
    "Fusion Power","Fusion Varia","Fusion Gravity","Fusion Phazon","Automatic"};
inline constexpr int Automatic=8;
// Native suit order is Power, Gravity, Varia, Phazon.
inline constexpr std::array<int,8> Native={0,2,1,3,4,6,5,7};
inline int Choice(int base,bool fusion) {
    const int native=base+(fusion?4:0);
    for (int i=0;i<8;++i) if (Native[i]==native) return i;
    return 0;
}
}
