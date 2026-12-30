#pragma once
#include "resources.hpp"
#include "glow.hpp"

namespace re1999::battle::local::mechanics
{
// Definitions are immutable. Counters, cards and reactions belong to the copied World.
class Recipes
{
    std::map<std::string,std::vector<Json>> byOwner_;
public:
    void Bind(const std::string& key,const Json& rows,const Passives& passives)
    {
        static const std::set<std::string> signals={"hit","entry","roundStart","roundEnd","cast","critical","teamAttacked","kill","spent","beforeAction"};
        static const std::set<std::string> ops={"provider","halo","gain","restore","bank","grant","cleanse","shield","refill","react","copy","create","burn"};
        for (const auto& row:rows)
        {
            if (row.contains("passive") && !passives.contains(row.at("passive").get<int>())) continue;
            if (!signals.contains(row.at("on").get<std::string>()) ||
                !ops.contains(row.at("op").get<std::string>()) ||
                (row.contains("buff") && !BuffTable::Valid(row.at("buff"))) ||
                (row.at("on")=="spent" && row.contains("spend")))
                throw std::runtime_error("INVALID_BATTLE_RECIPE");
            byOwner_[key].push_back(row);
        }
    }

    bool Run(const std::string& signal,Context ctx,EntityRuntime& owner,const Action& action,
             double power=0,double chance=0,double outgoing=0,
             const std::function<double(const std::string&)>& received={},const std::string& spentKey="") const
    {
        const auto found=byOwner_.find(owner.characterId);
        if (found==byOwner_.end()) return false;
        auto& w=ctx.world;
        auto& data=w.mechanics;
        const auto& id=owner.entityId;
        bool ran=false;
        for (const auto& row:found->second)
        {
            if (row.at("on")!=signal || (row.contains("skill") && row.at("skill")!=action.skill) ||
                (signal=="spent" && row.value("resource","")!=spentKey)) continue;
            const auto op=row.at("op").get<std::string>();
            const auto key=row.value("resource","");
            if (row.contains("perRound"))
            {
                auto& counter=data["triggerCounts"][id][key];
                if (counter.is_null() || counter.at("round")!=w.battle.round)
                    counter={{"round",w.battle.round},{"used",0}};
                if (counter.at("used")>=row.at("perRound")) continue;
                counter["used"]=counter.at("used").get<int>()+1;
            }
            bool spent=false;
            if (row.contains("spend") && !(signal=="cast" && action.payload.value("extraAction",false)))
            {
                const auto cost=row.at("spend").get<std::string>();
                auto& value=data["charges"][id][cost];
                if (value.is_number_integer() && value.get<int>()>0)
                {
                    value=value.get<int>()-1;
                    spent=true;
                    ctx.events.push_back({{"type","resourceSpent"},{"actor",id},{"resource",cost},{"remaining",value}});
                    Run("spent",ctx,owner,action,power,chance,outgoing,received,cost);
                }
            }
            if (!spent && row.value("requireSpend",false)) continue;
            ran=true;
            const Action grant{id,row.value("passive",action.skill)};
            if (op=="provider")
                data["teamProviders"][id]=row.at("mode");
            else if (op=="bank") data["bankLimit"][id]=row.at("cap");
            else if (op=="gain") Moxie::Gain(w,owner,row.at("limit").get<int>());
            else if (op=="restore") Moxie::Restore(ctx,owner,row.at("limit").get<int>());
            else if (op=="refill") data["charges"][id][key]=row.at("amount");
            else if (op=="react")
                w.reactions.push_back({id,row.at("cast").get<int>(),"",false,{{"extraAction",true},{"source",key}}});
            else if (op=="copy" || op=="create")
            {
                CardState card;
                if (op=="copy")
                {
                    const auto index=row.at("index").get<std::size_t>();
                    if (index>=w.battle.hand.size()) continue;
                    card=w.battle.hand.at(index);
                }
                else { card.uid=id; card.skillId=row.at("card").get<int>(); }
                card.tempCard=row.value("temporary",card.tempCard);
                w.nextHand.push_back(card);
            }
            else for (auto& target:w.battle.entities)
            {
                const auto side=row.value("target","self");
                if (signal=="hit")
                {
                    if (target.entityId!=action.target) continue;
                }
                else if (!Active(target) || (side=="team"?target.team!=owner.team:
                    side=="enemies"?target.team==owner.team:target.entityId!=id)) continue;
                const auto& to=target.entityId;
                if ((op=="burn" || op=="halo") && Enabled(data,Glow::Id))
                    Glow::Apply(w,grant,target,power,row.at("layers").get<int>(),op=="halo");
                if ((op=="cleanse" || spent) && row.contains("categories"))
                {
                    const auto types=row.at("categories").get<std::set<std::string>>();
                    if (Buffs::PurifyKinds(ctx,to,id,row.value("kinds",1),types) && op=="cleanse") continue;
                }
                if (row.contains("buff")) Buffs::Apply(ctx,grant,target,row.at("buff"));
                if (op!="shield") continue;
                const double factor=row.at("rate").get<double>()+(spent?chance*row.value("critScale",0.0):0);
                const double base=factor*power;
                const auto bonus=std::max(0.0,1+outgoing);
                const auto incoming=std::max(0.0,1+(received?received(to):0));
                const auto amount=base*bonus*incoming;
                if (amount<=0) continue;
                Shields::Grant(ctx,grant,target,row.at("id").get<int>(),row.at("group").get<int>(),
                    row.at("turns").get<int>(),amount,power*row.at("ceiling").get<double>(),row.value("reduction",0.0));
                ctx.events.back()["calculation"]={{"base",base},{"shield",bonus},{"received",incoming},{"amount",amount}};
            }
        }
        return ran;
    }
};
}
