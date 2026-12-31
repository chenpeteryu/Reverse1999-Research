#pragma once
#include "inspiration.hpp"
#include "blood.hpp"
#include "glow.hpp"
#include "eye.hpp"
#include "field.hpp"
#include "purification.hpp"
#include "resources.hpp"

namespace re1999::battle::local::mechanics
{
using Modules=Pipeline<Inspiration,Power,Eye,Glow,Blood,Field,Purification>;

inline void RefreshSources(World& w,Events& events,const Roster& roster)
{
    auto& d=w.mechanics;
    Sources sources;
    auto& modes=sources.modes;
    const auto unlocked=d.value("mode","");
    for (const auto& u:w.battle.entities)
    {
        if (!Active(u) || u.team!="ally") continue;
        sources.teamMax+=static_cast<double>(u.maxHp);
        Modules::Providers(d,sources,roster.at(u.characterId));
        if (d.contains("teamProviders") && d.at("teamProviders").contains(u.entityId))
        {
            const auto mode=d.at("teamProviders").at(u.entityId).get<std::string>();
            if (Enabled(d,mode.c_str())) modes.insert(mode);
        }
    }
    if (!unlocked.empty()) modes.insert(unlocked);
    const bool conflict=modes.size()>1;
    if (conflict && !d.value("resourceConflict",false))
        events.push_back({{"type","unverified"},{"reason","EXCLUSIVE_TEAM_RESOURCES"}});
    d["resourceConflict"]=conflict;
    if (unlocked.empty()) d["mode"]=modes.size()==1 ? *modes.begin() : "";
    Modules::Refresh({w,events},sources);
}

inline void EnterTeam(World& w,Events& events,const Roster& roster)
{
    RefreshSources(w,events,roster);
    auto& entered=w.mechanics["entered"];
    for (auto& u:w.battle.entities)
    {
        if (!Active(u)||u.team!="ally") continue;
        const auto& p=roster.at(u.characterId);
        if (!entered.contains(u.entityId))
        {
            entered[u.entityId]=true;
            Modules::Enter({w,events},u,p);
        }
    }
}

inline void StartTeam(World& w,Events& events,const Roster& roster)
{
    for (auto& u:w.battle.entities)
        if (Active(u) && u.team=="ally") Modules::RoundUnit({w,events},u,roster.at(u.characterId));
    Modules::Round({w,events});
}
}
