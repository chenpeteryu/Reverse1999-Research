#pragma once

#include <string>
#include <vector>

#include "re1999/battle_session.hpp"

namespace re1999::battle::local
{
// Base for a future production local::Rules. It implements only the parts
// directly supported by client-side evidence:
//   - Plan: client card-operation validation via PlanCards;
//   - Controlled: client hard-control buff features (research-D);
//   - Targets: MySide target candidates via GetTargetCandidates.
// Begin/EnemyChoices/Resolve/End remain pure virtual: AP/card generation,
// server-only damage formulas and enemy AI are intentionally not invented.
class LocalRulesBase : public Rules
{
public:
    explicit LocalRulesBase(CardRuleTable cards);

    [[nodiscard]] const CardRuleTable& Cards() const noexcept { return cards_; }
    Draft Plan(World&, const Json& operations) const override;
    bool Controlled(const World&, const Action&) const override;
    std::vector<std::string> Targets(const World&, const Action&) const override;

protected:
    [[nodiscard]] static bool HasBuffFeature(const EntityRuntime& entity, const std::string& feature);

private:
    CardRuleTable cards_;
};
}
