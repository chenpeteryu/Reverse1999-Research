#pragma once
#include "buffs.hpp"

namespace re1999::battle::local::mechanics
{
struct Purification : Module
{
    static constexpr const char* Id="purification";
    static double ActionCrit(const Action& action)
    {
        return action.skill==30530131 ? .30 : 0;
    }
    static void AfterDamage(Context ctx,const DamageResult& hit)
    {
        if (hit.kind!="primary" || hit.shared || !hit.critical || hit.action.skill!=30530131) return;
        for (const auto& unit:ctx.world.battle.entities)
            if (Active(unit) && unit.team==hit.actor.team)
                Buffs::Dispel(ctx,unit.entityId,{"weakening","ailment","control"},hit.actor.entityId);
    }
};
}
