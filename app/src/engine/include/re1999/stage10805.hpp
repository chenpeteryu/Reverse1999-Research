#pragma once
#include "re1999/local_world.hpp"
#include <memory>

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
    double Calculate() const;
    Json Trace() const;
};
struct Attributes
{
    Json values=Json::object();
    double independent=1;
    void Add(const Json& modifiers);
    double Get(const char* key) const { return values.value(key,0.0); }
    double Stat(const Json& stats, const char* key) const;
    double Power(bool ritual, bool extra) const;
    static bool Advantage(std::int64_t from, std::int64_t to);
};

// Single ledger for local powerId 1. A failed spend never grants inspiration.
int Eureka(const EntityRuntime&);
bool ChangeEureka(World&, EntityRuntime&, int delta, Events&, const char* reason);

[[nodiscard]] int HandLimit(int front, bool reserve);
[[nodiscard]] std::unique_ptr<Rules> CreateStage10805(const WorldBuildResult& built, const ContentCatalog& content);
}
