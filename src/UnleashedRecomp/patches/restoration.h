#pragma once
#include <array>
#include <cstdint>

namespace Restoration {
// Retail country->piece lookup at 82038618. Apotos/Mazuri and
// Shamar/Empire City share land masses. Eggmanland occupies the last one.
constexpr std::array<unsigned,9> pieceFor{0,2,1,0,3,4,5,4,6};
constexpr unsigned all = (1u<<7)-1;
constexpr unsigned completePieces(unsigned countries) {
    unsigned result=all;
    for (unsigned i=0;i<pieceFor.size();++i)
        if (!(countries & (1u<<i))) result &= ~(1u<<pieceFor[i]);
    return result;
}

// The union models are cumulative. A completed island can move home ahead
// of its neighbours, but the game must only swap the contiguous prefix.
constexpr unsigned joinedPrefix(unsigned pieces) {
    unsigned mask=0;
    for (unsigned i=0;i<7 && (pieces & (1u<<i));++i) mask|=1u<<i;
    return mask;
}
// Include every playable row once, even when several retail mission
// records use its sequence. Uninstalled trials have no selector row.
struct Checklist {
    unsigned present=0;
    unsigned missing=0;
    void include(unsigned country, bool cleared) {
        present |= 1u<<country;
        if (!cleared) missing |= 1u<<country;
    }
    unsigned complete() const { return present & ~missing; }
};

struct Progress {
    unsigned home=0;
    unsigned moving=0;
    bool known=false;
    void read(unsigned complete) {
        const auto now=completePieces(complete);
        moving=known ? now & ~home : 0;
        home=now;
        known=true;
    }
};
}
