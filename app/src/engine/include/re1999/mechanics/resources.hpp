#pragma once
#include "buffs.hpp"

namespace re1999::battle::local::mechanics
{
struct Shields
{
    static double Absorb(World& w, EntityRuntime& u, double damage)
    {
        double best=0, remaining=0;
        auto& marks=w.mechanics["timed"];
        for (auto it=marks.begin();it!=marks.end();)
        {
            if (!it->value("shield",false) || it->at("target")!=u.entityId) { ++it; continue; }
            const double value=it->at("value").get<double>();
            best=std::max(best,value);
            if (value<=damage) { it=marks.erase(it); continue; }
            (*it)["value"]=value-damage;
            remaining=std::max(remaining,value-damage);
            ++it;
        }
        u.shieldValue=static_cast<std::int64_t>(std::floor(remaining));
        return std::min(best,damage);
    }

    static void Grant(Context ctx,const Action& action,EntityRuntime& target,int id,int group,int turns,
                      double amount,double ceiling,double reduction)
    {
        auto& marks=ctx.world.mechanics["timed"];
        for (const auto& mark:marks)
            if (mark.value("shield",false) && mark.at("target")==target.entityId && mark.at("buffGroup")==group)
                amount+=mark.at("value").get<double>();
        amount=std::min(amount,ceiling);
        if (amount<=0) return;
        Buffs::Apply(ctx,action,target,{{"id",id},{"group",group},{"turns",turns},{"negative",false},
            {"category","benefit"},{"modifiers",{{"reduction",reduction}}}});
        marks.back()["shield"]=true;
        marks.back()["value"]=amount;
        ctx.events.back()["mark"]=marks.back();
        Absorb(ctx.world,target,0);
    }
};

struct Moxie
{
    static void Gain(World& w,EntityRuntime& u,int limit)
    {
        if (w.mechanics.contains("alternateGauge") && w.mechanics.at("alternateGauge").contains(u.entityId)) return;
        if (u.exPoint<limit) { ++u.exPoint; return; }
        auto& d=w.mechanics;
        if (!d.contains("bankLimit") || !d.at("bankLimit").contains(u.entityId)) return;
        auto& n=d["bank"][u.entityId];
        n=std::min(d.at("bankLimit").at(u.entityId).get<int>(),n.is_null()?1:n.get<int>()+1);
    }
    // Global simulator setting. Keep this separate from character passives.
    static constexpr int allyEntryBonus=2;
    static void Enter(Context ctx,EntityRuntime& unit)
    {
        if (unit.team!="ally" || !Active(unit)) return;
        auto& data=ctx.world.mechanics;
        if (data.contains("alternateGauge") && data.at("alternateGauge").contains(unit.entityId)) return;
        auto& awarded=data["entryMoxieGranted"];
        if (awarded.contains(unit.entityId)) return;
        const int limit=data.contains("moxieLimits") ? data.at("moxieLimits").value(unit.entityId,5) : 5;
        const auto before=unit.exPoint;
        for (int point=0;point<allyEntryBonus;++point) Gain(ctx.world,unit,limit);
        awarded[unit.entityId]=true;
        ctx.events.push_back({{"type","entryMoxie"},{"target",unit.entityId},{"amount",unit.exPoint-before}});
    }
    static void Restore(Context ctx,EntityRuntime& u,int limit)
    {
        auto& d=ctx.world.mechanics;
        if (!d.contains("bank") || !d.at("bank").contains(u.entityId)) return;
        auto& n=d["bank"][u.entityId];
        const int amount=std::min(n.get<int>(),std::max(0,limit-static_cast<int>(u.exPoint)));
        if (!amount) return;
        u.exPoint+=amount;
        n=n.get<int>()-amount;
        ctx.events.push_back({{"type","moxieRestored"},{"target",u.entityId},{"amount",amount}});
    }
};

}
