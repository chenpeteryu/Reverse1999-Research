#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
inline std::int64_t ConvertSpent(World& w,const EntityRuntime& u,std::int64_t spent)
{
    auto& d=w.mechanics;
    if (spent<=0 || u.team!="ally" || !d.value("inspire",false)) return 0;
    d["pool"]=d.value("pool",0)+spent;
    return spent;
}
}
