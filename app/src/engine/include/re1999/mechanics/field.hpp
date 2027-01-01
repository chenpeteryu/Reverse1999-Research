#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct Field : Module
{
    static constexpr const char* Id="field";
    static double Crit(const Json& data,const EntityRuntime& actor)
    {
        const auto field=data.value("circle",Json::object());
        return field.value("team","")==actor.team && field.value("id",0)==10006 ? .40 : 0;
    }
    static double Outgoing(const Json& data,const EntityRuntime& actor,double missing)
    {
        if (!data.contains("circle") || data.at("circle").value("team","")!=actor.team) return 0;
        const int id=data.at("circle").value("id",0);
        if (id==10002) {
            const int family=data.contains("damageFamilies")?data.at("damageFamilies").value(actor.entityId,0):0;
            return family==1?.4:.2;
        }
        return id==10004?std::min(8.0,std::floor(missing*10))*.05:0;
    }
    static void Modify(const Strike& strike,Hit& hit)
    {
        if (!strike.data.contains("circle")) return;
        const auto& field=strike.data.at("circle");
        const int id=field.value("id",0);
        const auto team=field.value("team","");
        if (strike.shared && strike.action.payload.contains("teamFieldBonus"))
            hit.bonus+=strike.action.payload.at("teamFieldBonus").get<double>();
        else hit.bonus+=Outgoing(strike.data,strike.actor,strike.missingFraction);
        if (team==strike.victim.team && id==10004) hit.bonus-=.2;
    }
    static void Round(Context ctx)
    {
        auto& events=ctx.events;
        auto& d=ctx.world.mechanics;
        if (d.contains("circle"))
        {
            const int left=d.at("circle").at("left").get<int>()-1;
            if (left>0) d["circle"]["left"]=left;
            else { events.push_back({{"type","fieldExpired"},{"field",d.at("circle")}}); d.erase("circle"); }
        }
    }
    static void Place(Context ctx,const Action& a,const EntityRuntime& actor,int circle)
    {
        auto& data=ctx.world.mechanics;
        auto& events=ctx.events;
        if (data.contains("objects"))
        {
            auto& objects=data.at("objects");
            for (auto it=objects.begin();it!=objects.end();) {
                if (it->at("kind")!="field") { ++it; continue; }
                events.push_back({{"type","objectRemoved"},{"actor",it->at("owner")},{"resource",it->at("key")}});
                it=objects.erase(it);
            }
        }
        if (data.contains("circle")) events.push_back({{"type","fieldReplaced"},{"field",data.at("circle")}});
        data["circle"]={{"id",circle},{"source",a.actor},{"team",actor.team},{"left",3}};
        events.push_back({{"type","field"},{"field",data.at("circle")}});
    }
};
}
