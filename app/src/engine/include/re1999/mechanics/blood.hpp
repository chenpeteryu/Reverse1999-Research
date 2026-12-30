#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct Blood : Module
{
    static constexpr const char* Id="blood";
    static void Providers(Sources& sources,const Passives& p)
    {
        if (p.contains(31200142)||p.contains(31250141)||p.contains(31260141)||p.contains(31610140)||p.contains(31670140))
            sources.modes.insert("blood");
    }
    static void Refresh(Context ctx,const Sources& sources)
    {
        auto& d=ctx.world.mechanics;
        if (d["mode"]=="blood") d["teamMaxHp"]=sources.teamMax;
    }
    static void Loss(World& w,double lost,bool attacked)
    {
        auto& d=w.mechanics;
        if (d.value("mode","")!="blood") return;
        const double total=d.value("bloodRemainder",0.0)+lost*(attacked ? .30 : 1);
        const int gain=static_cast<int>(total/3000);
        d["bloodRemainder"]=total-3000.0*gain;
        d["bloodEarned"]=d.value("bloodEarned",0)+gain;
    }
};
}
