#pragma once
#include "eureka.hpp"

namespace re1999::battle::local::mechanics
{
struct Inspiration : Module
{
    static constexpr const char* Id="inspiration";
    static void Validate(const Json& row) {
        const auto integer=[&](const char* key,int limit) {
            if (row.contains(key) && (!row.at(key).is_number_integer() || row.at(key)<0 || row.at(key)>limit))
                throw std::runtime_error("INVALID_NOTE_INTEGER");
        };
        if (row.at("op")=="noteWeight") {
            integer("bonus",10000);
            if (!row.contains("bonus") || !row.at("tags").is_array() || row.at("tags").empty())
                throw std::runtime_error("INVALID_NOTE_WEIGHT");
            for (const auto& tag:row.at("tags")) if (!tag.is_number_integer() || tag<1 || tag>10000)
                throw std::runtime_error("INVALID_NOTE_TAG");
            return;
        }
        integer("each",8); integer("points",100000); integer("hits",58); integer("career",7);
        for (const auto* key:{"bonus","critStep","critDamageStep","overflowToCritDamage"})
            if (row.contains(key) && (!row.at(key).is_number() || row.at(key)<0 || row.at(key)>100))
                throw std::runtime_error("INVALID_NOTE_MODIFIER");
    }
    static void Apply(Context ctx,const EntityRuntime& owner,const Json& row) {
        auto& d=ctx.world.mechanics;
        if (!Enabled(d,Id) || !d.value("inspire",false) || owner.team!="ally" || !Active(owner)) return;
        if (row.at("op")=="noteWeight") {
            for (const auto& tag:row.at("tags"))
                d["noteWeights"][owner.entityId][tag.dump()]=row.at("bonus");
            return;
        }
        if (row.value("each",0)>0 && row.at("on")=="beforeSelect") {
            for (auto& c:ctx.world.battle.hand)
                if (c.stockRoot && !c.tempCard)
                    c.energy=std::min<int>(d.value("noteLimit",5),c.energy+row.at("each").get<int>());
        }
        const int points=row.value("points",0);
        if (points) {
            d["lastPlayer"]=owner.entityId;
            d["used"]=std::min(1000000,d.value("used",0)+points);
        }
        d["extraNotes"]=std::min(58,d.value("extraNotes",0)+row.value("hits",0));
        d["improvBonus"]=d.value("improvBonus",0.)+row.value("bonus",0.);
        auto& options=d["noteOptions"];
        if (options.is_null()) options=Json::object();
        if (row.contains("career")) options["career"]=row.at("career");
        for (const auto* key:{"critStep","critDamageStep","overflowToCritDamage"}) options[key]=options.value(key,0.)+row.value(key,0.);
        ctx.events.push_back({{"type","improvisationChanged"},{"actor",owner.entityId},{"used",d.at("used")},
            {"extraNotes",d.at("extraNotes")},{"bonus",d.at("improvBonus")}});
    }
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
        d.erase("lastPlayer");
        d.erase("noteOptions");
        d["roundPool"]=d.value("pool",0);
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
        Action action{d.value("lastPlayer",""),traits::One("improv"),"",false};
        if (action.actor.empty()) return;
        action.payload["sharedOptions"]=d.value("noteOptions",Json::object());
        cast(action,points,Hits(points,d.value("extraNotes",0)));
    }
    static void Deal(World& w,const UltimateTest& ultimate,const CardTag& tag={})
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
        d["dealPool"]=points;
        std::map<int,std::size_t> bonuses;
        if (tag && d.contains("noteWeights")) for (const auto& u:w.battle.entities) {
            const auto& weights=d.at("noteWeights");
            if (!Active(u) || !weights.contains(u.entityId)) continue;
            for (const auto& [key,value]:weights.at(u.entityId).items())
                if (value>0) bonuses[std::stoi(key)]+=value.get<std::size_t>();
        }
        while (points>0 && !choices.empty())
        {
            std::size_t index=0;
            if (bonuses.empty()) index=Pick(w,choices.size());
            else {
                std::vector<std::size_t> cumulative;
                std::size_t total=0;
                for (const auto* card:choices) cumulative.push_back(total+=100+bonuses[tag(*card)]);
                index=std::upper_bound(cumulative.begin(),cumulative.end(),Pick(w,total))-cumulative.begin();
            }
            auto& card=*choices[index];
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
