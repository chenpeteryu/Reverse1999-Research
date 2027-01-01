#pragma once
#include "re1999/local_world.hpp"

namespace re1999::battle::local
{
// Percentage inputs use fractions (0.30 means 30%). See docs/R90_EVIDENCE.md.
struct Hit
{
    double attack = 0, defense = 0, penetration = 0, defenseDown = 0;
    double rate = 1, bonus = 0, power = 0, restraint = 1, critical = 1;
    bool genesis = false;
    double genesisBonus = 0;
    double finalFactor=1, periodicFactor=1;
    bool useGenesisPower=false;
    double Calculate() const;
    Json Trace() const;
};
struct Attributes
{
    Json values=Json::object();
    double independent=1;
    void Add(const Json& modifiers,int layers=1);
    double Get(const char* key) const { return values.value(key,0.0); }
    double Stat(const Json& stats, const char* key) const;
    double Power(bool ritual, bool extra) const;
    static bool Advantage(std::int64_t from, std::int64_t to);
};

// Only the private combat profile is prepared. Source tables keep their raw values.
struct CriticalStats {
    double chance, multiplier;
    static void Prepare(Json& stats);
    static CriticalStats Panel(const Json& stats,const Attributes& mods,double teamBonus);
    CriticalStats Against(const Json& target,const Attributes& defense,double actionBonus=0) const;
    double Factor(double overflowRate) const;
};
}
