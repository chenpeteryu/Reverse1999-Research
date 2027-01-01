#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct Field : Module
{
    static constexpr const char* Id="field";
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
