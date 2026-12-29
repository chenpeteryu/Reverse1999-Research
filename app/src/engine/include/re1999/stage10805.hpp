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
    double Calculate() const;
};

[[nodiscard]] int HandLimit(int front, bool reserve);
[[nodiscard]] std::unique_ptr<Rules> CreateStage10805(const WorldBuildResult& built, const ContentCatalog& content);
}
