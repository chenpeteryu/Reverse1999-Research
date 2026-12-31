#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct Eye : Module
{
    static constexpr const char* Id="eye";
    static void Enter(Context ctx,EntityRuntime& u,const Passives&)
    {
        auto& d=ctx.world.mechanics;
        if (d["mode"]=="eye") d["eye"]=std::min(15,d.value("eye",0)+EntryAmount(d,u,Id));
    }
};
}
