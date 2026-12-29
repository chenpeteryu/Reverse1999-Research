#pragma once
#include <cstdint>

namespace re1999::battle::local
{
// Verified subsets of 4.2.0 / 190. Never interpret an unknown behavior as damage.
struct Support
{
    enum Target { None, Party, Lowest, Selected, Self, Opponents } target = None;
    double attack = 0, maxHp = 0, missing = 0, lowHpExtra = 0, critBonus = 0;
    double defense = 0, mdefense = 0;
    double secondHeal = 0, regeneration = 0, inspiration = 0, debilitate = 0;
    int turns = 0;
    bool sturdy = false, noCrit = false, secondSturdy = false;
};

inline Support SupportFor(std::int64_t skill)
{
    Support s;
    const auto group = skill / 10;
    const auto rank = skill % 10;
    if (rank < 1 || rank > 3) return s;
    const auto scale = [rank](double a,double b,double c) { return rank==1 ? a : rank==2 ? b : c; };
    using T = Support;
    s.target = T::Party;
    switch (group)
    {
    case 3009012: s.regeneration=scale(.50,.75,1.25); s.turns=2; break;
    case 3014013: s.attack=2; break;
    case 3022012: s.attack=scale(.60,.90,1.50); s.lowHpExtra=s.attack/2; break;
    case 3024012: s.missing=scale(.25,.30,.40); break;
    case 3024013: s.target=T::Lowest; s.missing=.10; break;
    case 3028012: case 3050012: s.target=T::Lowest; s.attack=scale(.40,.60,1); break;
    case 3028013: s.target=T::Lowest; s.attack=1; break;
    case 3095011: s.target=T::Lowest; s.attack=.50; break;
    case 3050013: s.target=T::Self; s.missing=.15; break;
    case 3030012: case 3047012: case 3053012:
        s.attack=scale(.8,1.2,2); s.sturdy=group==3047012; s.critBonus=group==3053012 ? .30 : 0; break;
    case 3079012: s.target=T::Selected; break;
    case 3082012:
        s.target=T::Selected; s.maxHp=scale(.15,.25,.40); s.sturdy=true;
        s.secondHeal=scale(.10,.15,.25); s.secondSturdy=rank>1; break;
    case 3087012: s.target=T::Selected; s.attack=scale(1,1.5,2.5); s.sturdy=true; break;
    case 3125012: s.missing=.25; s.maxHp=scale(.20,.25,.30); s.noCrit=true; break;
    case 3023012: s.inspiration=scale(.15,.20,.25); s.turns=rank==3 ? 3 : 2; break;
    case 3020012: s.target=T::Opponents; s.debilitate=scale(.15,.20,.25); s.turns=rank==3 ? 3 : 2; break;
    default: return {};
    }
    return s;
}
}
