#pragma once
#include "buffs.hpp"

namespace re1999::battle::local::mechanics
{
struct Shields
{
    static double Absorb(World& w, EntityRuntime& u, double damage)
    {
        double best=0, remaining=0;
        std::set<std::string> shared;
        auto& marks=w.mechanics["timed"];
        for (auto it=marks.begin();it!=marks.end();)
        {
            if (!it->value("shield",false) || it->at("target")!=u.entityId) { ++it; continue; }
            const double value=it->at("value").get<double>();
            best=std::max(best,value);
            if (damage>0 && it->contains("pool")) shared.insert(it->at("pool").get<std::string>());
            if (value<=damage) { it=marks.erase(it); continue; }
            (*it)["value"]=value-damage;
            remaining=std::max(remaining,value-damage);
            ++it;
        }
        if (!shared.empty()) {
            for (auto it=marks.begin();it!=marks.end();) {
                if (it->at("target")==u.entityId || !shared.contains(it->value("pool",""))) { ++it; continue; }
                const double left=it->at("value").get<double>()-damage;
                if (left<=0) it=marks.erase(it);
                else { (*it)["value"]=left; ++it; }
            }
            for (auto& other:w.battle.entities) if (other.entityId!=u.entityId) Absorb(w,other,0);
        }
        u.shieldValue=static_cast<std::int64_t>(std::floor(remaining));
        return std::min(best,damage);
    }

    static void Shared(Context ctx,const Action& action,const EntityRuntime& owner,const Json& row,double amount)
    {
        auto& w=ctx.world;
        auto& marks=w.mechanics["timed"];
        const int group=row.at("group").get<int>();
        const auto pool=owner.team+"/"+std::to_string(group);
        for (const auto& mark:marks) if (mark.value("pool","")==pool) {
            const auto stack=row.value("stack","sum");
            if (stack=="max") amount=std::max(amount,mark.at("value").get<double>());
            else if (stack!="replace") amount+=mark.at("value").get<double>();
            break;
        }
        for (auto& unit:w.battle.entities) {
            if (!Active(unit) || unit.team!=owner.team) continue;
            if (!row.value("refreshDuration",true)) {
                auto prior=std::find_if(marks.begin(),marks.end(),[&](const Json& m){
                    return m.value("pool","")==pool && m.at("target")==unit.entityId;
                });
                if (prior!=marks.end()) {
                    (*prior)["value"]=std::min(amount,row.at("poolCap").get<double>());
                    ctx.events.push_back({{"type","shieldUpdated"},{"mark",*prior}});
                    Absorb(w,unit,0);
                    continue;
                }
            }
            Buffs::Apply(ctx,action,unit,{{"id",row.at("id")},{"group",group},{"dispellable",row.value("dispellable",true)},{"turns",row.at("turns")},
                {"category","benefit"},{"negative",false},{"modifiers",{{"reduction",row.value("reduction",0.0)}}}});
            auto& mark=marks.back();
            mark["shield"]=true;
            Status::Tag(mark,"shield");
            mark["pool"]=pool;
            mark["controlUses"]=row.value("controlUses",0);
            mark["value"]=std::min(amount,row.at("poolCap").get<double>());
            ctx.events.back()["mark"]=mark;
            Absorb(w,unit,0);
        }
    }
    static void Grant(Context ctx,const Action& action,EntityRuntime& target,int id,int group,int turns,
                      double amount,double ceiling,double reduction,const std::string& stack="sum",bool refreshDuration=true,bool dispellable=true)
    {
        auto& marks=ctx.world.mechanics["timed"];
        for (auto& mark:marks)
            if (mark.value("shield",false) && mark.at("target")==target.entityId && mark.at("buffGroup")==group)
            {
                amount=stack=="max"?std::max(amount,mark.at("value").get<double>()):
                       stack=="replace"?amount:amount+mark.at("value").get<double>();
                if (!refreshDuration) {
                    mark["value"]=std::min(amount,ceiling);
                    ctx.events.push_back({{"type","shieldUpdated"},{"mark",mark}});
                    Absorb(ctx.world,target,0);
                    return;
                }
            }
        amount=std::min(amount,ceiling);
        if (amount<=0) return;
        Buffs::Apply(ctx,action,target,{{"id",id},{"group",group},{"turns",turns},{"dispellable",dispellable},{"negative",false},
            {"category","benefit"},{"modifiers",{{"reduction",reduction}}}});
        marks.back()["shield"]=true;
        Status::Tag(marks.back(),"shield");
        marks.back()["value"]=amount;
        ctx.events.back()["mark"]=marks.back();
        Absorb(ctx.world,target,0);
    }
};

struct Moxie
{
    static bool Linked(const World& w,const std::string& id) {
        const auto& d=w.mechanics;
        if (!d.contains("contracts")) return false;
        for (const auto& [partner,source]:d.at("contracts").items()) {
            if (partner!=id && source.get<std::string>()!=id) continue;
            int live=0;
            for (const auto& u:w.battle.entities) if ((u.entityId==partner || u.entityId==source.get<std::string>()) && Active(u)) ++live;
            if (live==2) return true;
        }
        return false;
    }
    static EntityRuntime& Receiver(World& w,EntityRuntime& u) {
        const auto& d=w.mechanics;
        if (d.contains("contracts") && d.at("contracts").contains(u.entityId) && Linked(w,u.entityId) &&
            !(d.contains("alternateGauge") && d.at("alternateGauge").contains(u.entityId)))
            for (auto& other:w.battle.entities) if (other.entityId==d.at("contracts").at(u.entityId).get<std::string>()) return other;
        return u;
    }
    static bool Blocked(const World& w,const EntityRuntime& unit);
    static void Award(World& w,EntityRuntime& u,int limit,int amount,Events& events,const char* reason)
    {
        auto& receiver=Receiver(w,u);
        if (Blocked(w,u) || Blocked(w,receiver) || (w.mechanics.contains("alternateGauge") &&
            w.mechanics.at("alternateGauge").contains(receiver.entityId))) return;
        const auto before=receiver.exPoint;
        for (int i=0;i<amount;++i) Gain(w,u,limit);
        events.push_back({{"type","resourceChanged"},{"actor",receiver.entityId},{"source",u.entityId},
            {"resource","gauge"},{"reason",reason},{"before",before},{"after",receiver.exPoint},
            {"delta",receiver.exPoint-before},{"overflow",amount-(receiver.exPoint-before)}});
    }
    static void Gain(World& w,EntityRuntime& u,int limit)
    {
        if (Blocked(w,u)) return;
        auto& receiver=Receiver(w,u);
        if (&receiver!=&u) {
            Gain(w,receiver,w.mechanics.at("moxieLimits").at(receiver.entityId).get<int>());
            return;
        }
        if (w.mechanics.contains("alternateGauge") && w.mechanics.at("alternateGauge").contains(u.entityId)) return;
        if (u.exPoint<limit) { ++u.exPoint; return; }
        auto& d=w.mechanics;
        if (!d.contains("bankLimit") || !d.at("bankLimit").contains(u.entityId)) return;
        auto& n=d["bank"][u.entityId];
        n=std::min(d.at("bankLimit").at(u.entityId).get<int>(),n.is_null()?1:n.get<int>()+1);
    }
    static void Restore(Context ctx,EntityRuntime& u,int limit)
    {
        auto& d=ctx.world.mechanics;
        if (Blocked(ctx.world,u)) return;
        if (!d.contains("bank") || !d.at("bank").contains(u.entityId)) return;
        auto& n=d["bank"][u.entityId];
        const int amount=std::min(n.get<int>(),std::max(0,limit-static_cast<int>(u.exPoint)));
        if (!amount) return;
        auto& receiver=Receiver(ctx.world,u);
        if (&receiver!=&u) {
            if (Blocked(ctx.world,receiver)) return;
            for (int i=0;i<amount;++i) Gain(ctx.world,u,limit);
        } else u.exPoint+=amount;
        n=n.get<int>()-amount;
        ctx.events.push_back({{"type","moxieRestored"},{"target",receiver.entityId},{"amount",amount}});
    }
};

}
