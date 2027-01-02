#pragma once
#include "buffs.hpp"

namespace re1999::battle::local::mechanics
{
struct Poison {
    static bool UsesClock(const Json& m) {
        return m.contains("poison") || (m.contains("definitionId") && m.value("clock","round")=="poison" && Status::Has(m,"poison"));
    }
    static Json Collect(const World& w,const std::string& target,const std::string& source={}) {
        Json result=Json::array();
        if (w.mechanics.contains("timed")) for (const auto& m:w.mechanics.at("timed"))
            if (UsesClock(m) && (target.empty() || m.at("target")==target) &&
                (source.empty() || m.at("source")==source)) result.push_back(m);
        return result;
    }

    static void Validate(const Json& r) {
        for (const auto* key:{"layers","turns","spread","minPoison","maxPoison"})
            if (r.contains(key) && (!r.at(key).is_number_integer() || r.at(key)<0 || r.at(key)>100000))
                throw std::runtime_error("INVALID_POISON_PARAMETER");
        if (r.at("op")=="poison" && (!r.contains("turns") || r.at("turns")==0 || r.value("layers",1)<1 ||
            r.value("layers",1)>128 || r.value("spread",0)>128 || !r.at("rate").is_number() ||
            r.at("rate")<=0 || (r.contains("locked") && !r.at("locked").is_boolean())))
            throw std::runtime_error("INVALID_POISON");
        if (r.at("op")=="convertPoison" && (!r.contains("buff") || r.value("layers",1)<1 ||
            r.value("layers",1)>128 || r.at("buff").at("group")==6003))
            throw std::runtime_error("INVALID_POISON_CONVERSION");
    }

    static void Apply(Context ctx,const Action& grant,const EntityRuntime& target,const Json& row,double attack) {
        Json mark={{"id",row.value("buffId",6003)},{"group",6003},{"typeId",6003},{"featureIds",Json::array({803})},
            {"name","中毒"},{"negative",true},{"category","ailment"},{"modifiers",Json::object()},
            {"stacking","independent"},{"clock","manual"},{"turns",row.at("turns")},
            {"poison",{{"attack",attack},{"rate",row.at("rate")},{"locked",row.value("locked",false)}}}};
        for (int i=0;i<row.value("layers",1);++i) Buffs::Apply(ctx,grant,target,mark);
        if (!row.value("spread",0)) return;
        std::vector<std::string> others;
        for (const auto& peer:ctx.world.battle.entities)
            if (peer.team==target.team && peer.entityId!=target.entityId && Active(peer)) others.push_back(peer.entityId);
        std::shuffle(others.begin(),others.end(),ctx.world.random);
        others.resize(std::min(others.size(),row.at("spread").get<std::size_t>()));
        for (const auto& to:others) Buffs::Apply(ctx,grant,Unit(ctx.world,to),mark);
    }

    static void Select(Context ctx,const Action& grant,const EntityRuntime& target,const Json& row) {
        const auto& id=target.entityId;
        auto batch=Collect(ctx.world,id,row.value("mine",false)?grant.actor:"");
        // Conversion and locking operate on native poison storage only.
        std::erase_if(batch.get_ref<Json::array_t&>(),[](const Json& mark){return !mark.contains("poison");});
        const auto op=row.at("op").get<std::string>();
        if (row.contains("layers") && batch.size()>row.at("layers").get<std::size_t>())
            batch.erase(batch.begin()+row.at("layers").get<int>(),batch.end());
        auto& marks=ctx.world.mechanics["timed"];
        for (const auto& m:batch) {
            auto it=std::find_if(marks.begin(),marks.end(),[&](const Json& current){
                return current.contains("poison") && current.at("instance")==m.at("instance");
            });
            if (it==marks.end()) continue;
            if (op=="lockPoison") {
                (*it)["poison"]["locked"]=row.value("locked",true);
                continue;
            }
            marks.erase(it);
            ctx.events.push_back({{"type","consumed"},{"mark",m},{"target",id},{"source",grant.actor}});
            if (op=="convertPoison") Buffs::Apply(ctx,grant,target,row.at("buff"));
        }
    }
};
}
