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

inline std::vector<EntityRuntime*> EntryOrder(World& w)
{
    std::vector<EntityRuntime*> order;
    for (auto& unit:w.battle.entities) if (Active(unit)) order.push_back(&unit);
    std::stable_sort(order.begin(),order.end(),[](const auto* a,const auto* b) {
        if (a->team!=b->team) return a->team=="enemy";
        return a->position<b->position;
    });
    return order;
}

inline void RefreshSources(World& w,Events& events,const Roster&)
{
    auto& d=w.mechanics;
    auto& modules=d["teamModules"];
    if (modules.is_null()) modules=Json::object();
    if (!d.contains("mode")) d["mode"]="";
    if (!d.contains("noteLimit")) d["noteLimit"]=5;
    const auto& excludes=traits::Rules().excludes;
    // Process only new requests. A replacement never reorders previous entries.
    if (d.contains("moduleRequests"))
    {
        const auto& queue=d.at("moduleRequests");
        for (size_t i=d.value("requestsHandled",size_t{0});i<queue.size();++i)
        {
            const auto actor=queue[i].at("actor").get<std::string>();
            const auto key=queue[i].at("mode").get<std::string>();
            if (d.contains("disabledModules") && d.at("disabledModules").contains(key)) {
                events.push_back({{"type","moduleDisabled"},{"actor",actor},{"module",key}});
                continue;
            }
            const auto deps=queue[i].value("requires",std::vector<std::string>{});
            if (std::any_of(deps.begin(),deps.end(),[&](const auto& dep){return !modules.contains(dep);})) {
                d["moduleConflicts"].push_back({{"type","dependencyBlocked"},{"actor",actor},{"module",key}});
                continue;
            }
            const auto& spec=d.at("teamProviders").at(actor).at(key);
            if (modules.contains(key))
            {
                if (key=="inspiration" && spec.value("noteLimit",5)==8) d["noteLimit"]=8;
                continue;
            }
            std::string blocker;
            const auto denies=[&](const std::string& a,const std::string& b) {
                if (!d.contains("extensionExcludes") || !d.at("extensionExcludes").contains(a)) return false;
                const auto& list=d.at("extensionExcludes").at(a);
                return std::find(list.begin(),list.end(),b)!=list.end();
            };
            for (const auto& active:d.value("moduleOrder",std::vector<std::string>{}))
                if (denies(active,key) || denies(key,active) || (excludes.contains(active) && excludes.at(active).contains(key)) ||
                    (excludes.contains(key) && excludes.at(key).contains(active)))
                { blocker=active; break; }
            if (!blocker.empty())
            {
                d["resourceConflict"]=true;
                Json conflict={{"type","moduleBlocked"},{"actor",actor},{"module",key},{"kept",blocker}};
                d["moduleConflicts"].push_back(conflict);
                events.push_back(conflict);
                continue;
            }
            modules[key]=true;
            if (key.starts_with("ext_")) d["extensionSource"][key]=actor;
            d["moduleOrder"].push_back(key);
            if (key=="blood" || key=="glow" || key=="eye") d["mode"]=key;
            if (key=="inspiration") d["noteLimit"]=spec.value("noteLimit",5);
            events.push_back({{"type","moduleEnabled"},{"actor",actor},{"module",key}});
        }
        d["requestsHandled"]=queue.size();
    }
    d["inspire"]=modules.contains("inspiration");
    Sources sources;
    for (const auto& u:w.battle.entities)
        if (Active(u) && u.team=="ally") sources.teamMax+=static_cast<double>(u.maxHp);
    if (modules.contains("inspiration")) sources.flags.insert("inspire");
    if (d.at("noteLimit")==8) sources.flags.insert("extendedNotes");
    Modules::Refresh({w,events},sources);
}

inline void EnterUnit(World& w,Events& events,const Roster& roster,EntityRuntime& u)
{
    auto& entered=w.mechanics["entered"];
    if (u.team!="ally" || entered.contains(u.entityId)) return;
    entered[u.entityId]=true;
    Modules::Enter({w,events},u,roster.at(u.characterId));
}

inline void EnterTeam(World& w,Events& events,const Roster& roster)
{
    RefreshSources(w,events,roster);
    for (auto* u:EntryOrder(w)) EnterUnit(w,events,roster,*u);
}

inline void StartTeam(World& w,Events& events,const Roster& roster)
{
    for (auto& u:w.battle.entities)
        if (Active(u) && u.team=="ally") Modules::RoundUnit({w,events},u,roster.at(u.characterId));
    Modules::Round({w,events});
}
}
