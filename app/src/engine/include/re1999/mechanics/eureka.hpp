#pragma once
#include "inspiration_pool.hpp"

namespace re1999::battle::local
{
inline int Eureka(const EntityRuntime& u)
{
    auto it=u.powerInfos.find(1);
    return it==u.powerInfos.end()?0:static_cast<int>(it->second.num);
}

inline bool ChangeEureka(World& w,EntityRuntime& u,int delta,Events& events,const char* reason)
{
    if (!mechanics::Enabled(w.mechanics,"eureka")) return false;
    if (!delta || !u.powerInfos.contains(1) || u.dead || !u.inList || u.listType!="normal") return false;
    auto& p=u.powerInfos.at(1);
    const auto before=p.num;
    if (before+delta<0) return false;
    p.num=std::min(p.max,before+delta);
    const auto spent=std::max<std::int64_t>(0,before-p.num);
    const auto converted=mechanics::ConvertSpent(w,u,spent);
    events.push_back({{"type","powerChange"},{"powerId",1},{"actor",u.entityId},{"reason",reason},
        {"before",before},{"after",p.num},{"max",p.max},{"delta",p.num-before},
        {"overflow",before+delta-p.num},{"inspiration",converted}});
    return p.num!=before;
}

}

namespace re1999::battle::local::mechanics
{
struct Power : Module
{
    static constexpr const char* Id="eureka";
    static void Limit(Context ctx,EntityRuntime& owner,int bonus) {
        auto& d=ctx.world.mechanics;
        if (!Enabled(d,Id) || !owner.powerInfos.contains(1)) return;
        auto& power=owner.powerInfos.at(1);
        auto& base=d["baseEurekaLimit"][owner.entityId];
        if (base.is_null()) base=power.max;
        power.max=base.get<std::int64_t>()+bonus;
        power.num=std::min(power.num,power.max);
        ctx.events.push_back({{"type","powerLimitChanged"},{"actor",owner.entityId},{"max",power.max},{"power",power.num}});
    }
};
}
