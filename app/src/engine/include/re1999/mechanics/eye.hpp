#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct Eye : Module
{
    static constexpr const char* Id="eye";
    static void Providers(Sources& sources,const Passives& p)
    {
        if (p.contains(31550140)||p.contains(31590140)) sources.modes.insert("eye");
    }
    static void Enter(Context ctx,EntityRuntime&,const Passives& p)
    {
        auto& d=ctx.world.mechanics;
        if (d["mode"]=="eye" && p.contains(31550140)) d["eye"]=std::min(15,d.value("eye",0)+4);
    }
};
}
