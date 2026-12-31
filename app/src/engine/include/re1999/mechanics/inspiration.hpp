#pragma once
#include "eureka.hpp"

namespace re1999::battle::local::mechanics
{
struct Inspiration : Module
{
    static constexpr const char* Id="inspiration";
    static void Refresh(Context ctx,const Sources& sources)
    {
        auto& d=ctx.world.mechanics;
        auto& w=ctx.world;
        const bool inspire=sources.flags.contains("inspire") || d.value("inspire",false);
        d["inspire"]=inspire;
        d["noteLimit"]=sources.flags.contains("extendedNotes") ? 8 : 5;
        if (!inspire)
        {
            for (auto& card:w.battle.hand) card.energy=0;
            d.erase("pool");
            d.erase("lastPlayer");
            d["used"]=0;
            d["extraNotes"]=0;
        }
    }
    static void Enter(Context ctx,EntityRuntime& u,const Passives&)
    {
        auto& d=ctx.world.mechanics;
        if (d.value("inspire",false)) d["pool"]=d.value("pool",0)+EntryAmount(d,u,Id);
    }
    static void Round(Context ctx)
    {
        auto& d=ctx.world.mechanics;
        d["used"]=0;
        d["extraNotes"]=0;
        d["improvBonus"]=0.0;
    }
    static void Cast(Context ctx,EntityRuntime& actor,const Action& a)
    {
        auto& data=ctx.world.mechanics;
        const int noted=actor.team=="ally" && data.value("inspire",false) ? a.payload.value("inspiration",0) : 0;
        if (noted>0)
        {
            data["used"]=data.value("used",0)+noted;
            data["lastPlayer"]=a.actor;
        }
    }
    static void Finish(Context ctx,EntityRuntime& actor,const Action& a,const Passives& p,int)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        auto& data=w.mechanics;
        const auto group=a.skill/10;
        const bool plusHit=traits::Has("noteHit",group);
        const bool plusDamage=traits::Has("noteDamage",group);
        if ((plusHit || plusDamage || traits::Has("noteSpend",group)) && ChangeEureka(w,actor,-2,events,"skill"))
        {
            if (plusHit) data["extraNotes"]=data.value("extraNotes",0)+1;
            if (plusDamage) data["improvBonus"]=data.value("improvBonus",0.0)+traits::Ranked("improvBonus",a.skill,.20);
            if (traits::Match("refundNotes",p) && Pick(w,4)==0)
                ChangeEureka(w,actor,1,events,"refund");
        }
    }
    static void End(Context ctx,const Roster&)
    {
        for (auto& card:ctx.world.battle.hand) card.energy=0;
    }
    static void Modify(const Strike& strike,Hit& hit)
    {
        if (!strike.shared || strike.action.skill!=traits::One("improv")) return;
        hit.rate=2.0+.15*strike.data.value("used",0);
        hit.bonus+=strike.data.value("improvBonus",0.0);
    }
    static void AfterAllies(Context ctx,const TeamCast& cast)
    {
        const auto& d=ctx.world.mechanics;
        const int points=d.value("used",0);
        if (!d.value("inspire",false) || !points) return;
        cast({d.at("lastPlayer").get<std::string>(),traits::One("improv"),"",false},
             points,Hits(points,d.value("extraNotes",0)));
    }
    static void Deal(World& w,const UltimateTest& ultimate)
    {
        auto& d=w.mechanics;
        std::vector<CardState*> choices;
        for (auto& card:w.battle.hand)
        {
            card.energy=0;
            if (!ultimate(card)) choices.push_back(&card);
        }
        if (!d.value("inspire",false)) return;
        int points=d.value("pool",0);
        while (points>0 && !choices.empty())
        {
            auto& card=*choices[Pick(w,choices.size())];
            ++card.energy;
            --points;
            if (card.energy>=d.value("noteLimit",5)) std::erase(choices,&card);
        }
        d["pool"]=points;
    }
    static int Hits(int points,int extra)
    {
        return 1+(points>=20 ? 5 : points>=12 ? 3 : points>=6 ? 2 : points>=3 ? 1 : 0)+extra;
    }
};
}
