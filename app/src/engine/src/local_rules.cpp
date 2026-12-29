#include "re1999/local_rules.hpp"

#include <stdexcept>
#include <utility>

namespace re1999::battle::local
{
LocalRulesBase::LocalRulesBase(CardRuleTable cards) : cards_(std::move(cards))
{
}

bool LocalRulesBase::HasBuffFeature(const EntityRuntime& entity, const std::string& feature)
{
    for (const auto& [uid, buff] : entity.buffs)
    {
        (void)uid;
        if (!buff.is_object())
        {
            continue;
        }
        const auto features = buff.find("featureTypes");
        if (features == buff.end() || !features->is_array())
        {
            continue;
        }
        for (const Json& value : *features)
        {
            if (value.is_string() && value.get<std::string>() == feature)
            {
                return true;
            }
        }
    }
    return false;
}

Draft LocalRulesBase::Plan(World& world, const Json& operations) const
{
    return PlanCards(world, operations, cards_);
}

bool LocalRulesBase::Controlled(const World& world, const Action& action) const
{
    const auto find = [&world](const std::string& id) -> const EntityRuntime* {
        for (const EntityRuntime& unit : world.battle.entities)
        {
            if (unit.entityId == id)
            {
                return &unit;
            }
        }
        return nullptr;
    };
    const EntityRuntime* actor = find(action.actor);
    if (actor == nullptr)
    {
        return false;
    }
    for (const char* feature : {"Dizzy", "Charm", "Petrified", "Sleep", "Frozen", "Freeze", "CastChannel"})
    {
        if (HasBuffFeature(*actor, feature))
        {
            return true;
        }
    }
    if (HasBuffFeature(*actor, "Seal"))
    {
        if (action.ultimate)
        {
            return true;
        }
        throw std::runtime_error("UNSUPPORTED_CONTROL_FEATURE_SEAL");
    }
    if (HasBuffFeature(*actor, "Disarm") || HasBuffFeature(*actor, "Forbid"))
    {
        throw std::runtime_error("UNSUPPORTED_CONTROL_FEATURE");
    }
    return false;
}

std::vector<std::string> LocalRulesBase::Targets(const World& world, const Action& action) const
{
    const auto actor = [&world](const std::string& id) -> const EntityRuntime* {
        for (const EntityRuntime& unit : world.battle.entities)
        {
            if (unit.entityId == id)
            {
                return &unit;
            }
        }
        return nullptr;
    }(action.actor);
    if (actor == nullptr || actor->team != "ally")
    {
        throw std::runtime_error("UNSUPPORTED_ENEMY_TARGETS");
    }
    return GetTargetCandidates(world.battle, cards_, static_cast<int>(action.skill), action.actor);
}
}
