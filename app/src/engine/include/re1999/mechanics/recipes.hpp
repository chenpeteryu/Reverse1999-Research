#pragma once
#include "resources.hpp"
#include "glow.hpp"

namespace re1999::battle::local::mechanics
{
// Definitions are immutable. Counters, cards and reactions belong to the copied World.
class Recipes
{
    std::map<std::string,std::vector<Json>> byOwner_;
    std::map<std::string,Json> providers_;
    std::map<std::string,std::vector<std::string>> requestOrder_;
public:
    void RequireFeature(const std::string& owner,const std::string& key)
    {
        if (!providers_[owner].contains(key))
        {
            requestOrder_[owner].push_back(key);
            providers_[owner][key]=Json::object();
        }
    }
    void RequestModules(World& w,const EntityRuntime& u) const
    {
        const auto found=providers_.find(u.characterId);
        if (u.team!="ally" || !Active(u) || found==providers_.end()) return;
        auto& d=w.mechanics;
        if (d["teamProviders"].contains(u.entityId)) return;
        d["teamProviders"][u.entityId]=found->second;
        for (const auto& key:requestOrder_.at(u.characterId))
            d["moduleRequests"].push_back({{"actor",u.entityId},{"mode",key}});
    }

    static void ValidateWhen(const Json& condition,int depth=0)
    {
        if (!condition.is_object() || depth>12) throw std::runtime_error("INVALID_RULE_CONDITION");
        for (const auto& [name,v]:condition.items())
        {
            if (name=="not") { ValidateWhen(v,depth+1); continue; }
            if ((name=="all" || name=="any") && v.is_array() && !v.empty())
            {
                for (const auto& child:v) ValidateWhen(child,depth+1);
                continue;
            }
            if (name=="status" && v.is_object() && (v.contains("group") || v.contains("category")) &&
                (v.value("unit","owner")=="owner" || v.value("unit","owner")=="target") &&
                (!v.contains("group") || v.at("group").is_number_integer()) &&
                (!v.contains("category") || v.at("category").is_string()) &&
                (!v.contains("min") || (v.at("min").is_number_integer() && v.at("min")>0)) &&
                (!v.contains("mine") || v.at("mine").is_boolean()))
            {
                for (const auto& field:v.items())
                    if (field.key()!="unit" && field.key()!="group" && field.key()!="category" &&
                        field.key()!="min" && field.key()!="mine") throw std::runtime_error("INVALID_STATUS_FIELD");
                continue;
            }
            if (name=="charges" && v.is_object() && v.size()==2 && v.contains("resource") &&
                v.at("resource").is_string() && v.contains("min") && v.at("min").is_number_integer() && v.at("min")>=0) continue;
            if ((name=="feature" || name=="damageKind" || name=="damageType") && v.is_string()) continue;
            if ((name=="ultimate" || name=="extra" || name=="critical" || name=="hpLost" || name=="absorbed") && v.is_boolean()) continue;
            if ((name=="round" || name=="minMoxie" || name=="slot" || name=="previousSkill" || name=="nextSkill") && v.is_number_integer()) continue;
            throw std::runtime_error("INVALID_RULE_CONDITION");
        }
    }

    void Bind(const std::string& key,const Json& rows,const Passives& passives)
    {
        static const std::set<std::string> signals={"initialize","afterDamage","receivedDamage","hit","entry","roundStart","roundEnd","cast","critical","teamAttacked","kill","spent","beforeAction"};
        static const std::set<std::string> ops={"provider","halo","gain","restore","bank","nextAP","grant","cleanse","shield","refill","react","copy","create","burn"};
        for (const auto& row:rows)
        {
            if (row.contains("passive") && !passives.contains(row.at("passive").get<int>())) continue;
            if (row.contains("when")) ValidateWhen(row.at("when"));
            if (row.contains("perRound") && (!row.at("perRound").is_number_integer() || row.at("perRound")<=0))
                throw std::runtime_error("INVALID_ROUND_LIMIT");
            if (!signals.contains(row.at("on").get<std::string>()) ||
                !ops.contains(row.at("op").get<std::string>()) ||
                (row.contains("buff") && !BuffTable::Valid(row.at("buff"))) ||
                (row.at("on")=="spent" && row.contains("spend")))
                throw std::runtime_error("INVALID_BATTLE_RECIPE");
            if (row.at("op")=="provider")
            {
                const auto mode=row.at("mode").get<std::string>();
                if ((mode!="blood" && mode!="glow" && mode!="eye" && mode!="inspiration" &&
                     mode!="eureka" && mode!="field" && mode!="purification") ||
                    (row.at("on")!="entry" && row.at("on")!="initialize") || row.contains("when") ||
                    row.contains("skill") || row.value("entryAmount",0)<0 || row.value("entryAmount",0)>10000 ||
                    (row.contains("noteLimit") && (mode!="inspiration" || row.at("noteLimit")!=8)))
                    throw std::runtime_error("INVALID_TEAM_PROVIDER");
                auto& spec=providers_[key][mode];
                if (!spec.is_null() && spec!=row) throw std::runtime_error("AMBIGUOUS_TEAM_PROVIDER");
                if (spec.is_null()) requestOrder_[key].push_back(mode);
                spec=row;
                continue;
            }
            byOwner_[key].push_back(row);
        }
    }

    bool NeedsCard(const std::string& owner,std::int64_t skill) const
    {
        const auto found=byOwner_.find(owner);
        return found!=byOwner_.end() && std::any_of(found->second.begin(),found->second.end(),[&](const Json& row) {
            return row.value("skill",std::int64_t{})==skill && row.value("select","")=="ordinary";
        });
    }

    static bool Matches(const Json& conditions,const World& w,const EntityRuntime& owner,const Action& action,const DamageResult* damage)
    {
        if (!conditions.is_object()) throw std::runtime_error("INVALID_RULE_CONDITION");
        for (const auto& [name,value]:conditions.items())
        {
            if (name=="not") { if (Matches(value,w,owner,action,damage)) return false; }
            else if (name=="all" || name=="any")
            {
                const bool any=name=="any";
                if (std::any_of(value.begin(),value.end(),[&](const Json& child){
                    return Matches(child,w,owner,action,damage)==any;
                })!=any) return false;
            }
            else if (name=="charges")
            {
                const auto& data=w.mechanics;
                int available=0;
                if (data.contains("charges") && data.at("charges").contains(owner.entityId))
                    available=data.at("charges").at(owner.entityId).value(value.at("resource").get<std::string>(),0);
                if (available<value.at("min")) return false;
            }
            else if (name=="status")
            {
                const auto& unit=value.value("unit","owner")=="target"?action.target:owner.entityId;
                if (unit.empty() || !w.mechanics.contains("timed")) return false;
                int layers=0;
                for (const auto& mark:w.mechanics.at("timed"))
                {
                    if (mark.at("target")!=unit || (value.value("mine",false) && mark.value("source","")!=owner.entityId) ||
                        (value.contains("group") && mark.value("buffGroup",0)!=value.at("group")) ||
                        (value.contains("category") && value.at("category")!=mark.value("category",""))) continue;
                    ++layers;
                }
                if (layers<value.value("min",1)) return false;
            }
            else if (name=="ultimate") { if (value!=action.ultimate) return false; }
            else if (name=="extra") { if (value!=action.payload.value("extraAction",false)) return false; }
            else if (name=="round") { if (value!=w.battle.round) return false; }
            else if (name=="minMoxie") { if (value>owner.exPoint) return false; }
            else if (name=="feature") { if (!Buffs::Has(w,owner,value.get<std::string>())) return false; }
            else if (name=="damageKind") { if (!damage || value!=damage->kind) return false; }
            else if (name=="damageType") { if (!damage || value!=damage->category) return false; }
            else if (name=="critical") { if (!damage || value!=damage->critical) return false; }
            else if (name=="hpLost") { if (!damage || value!=(damage->hpLoss>0)) return false; }
            else if (name=="absorbed") { if (!damage || value!=(damage->absorbed>0)) return false; }
            else if (name=="slot")
            {
                if (!w.mechanics.contains("actionArea") || w.mechanics.at("actionArea").at("cursor")!=value)
                    return false;
            }
            else if (name=="previousSkill" || name=="nextSkill")
            {
                if (!w.mechanics.contains("actionArea")) return false;
                const auto& area=w.mechanics.at("actionArea");
                const int index=area.at("cursor").get<int>()+(name=="previousSkill"?-1:1);
                const auto& queue=area.at("actions");
                if (index<0 || static_cast<std::size_t>(index)>=queue.size() || queue.at(index).at("skill")!=value)
                    return false;
            }
            else throw std::runtime_error("UNKNOWN_RULE_CONDITION");
        }
        return true;
    }

    bool Run(const std::string& signal,Context ctx,EntityRuntime& owner,const Action& action,
             double power=0,double chance=0,double outgoing=0,
             const std::function<double(const std::string&)>& received={},const std::string& spentKey="",const DamageResult* damage=nullptr) const
    {
        const auto found=byOwner_.find(owner.characterId);
        if (found==byOwner_.end()) return false;
        auto& w=ctx.world;
        auto& data=w.mechanics;
        const auto& id=owner.entityId;
        bool ran=false;
        for (std::size_t indexOfRule=0;indexOfRule<found->second.size();++indexOfRule)
        {
            const auto& row=found->second[indexOfRule];
            if (row.at("on")!=signal || (row.contains("skill") && row.at("skill")!=action.skill) ||
                (signal=="spent" && row.value("resource","")!=spentKey)) continue;
            if (row.contains("when") && !Matches(row.at("when"),w,owner,action,damage)) continue;
            const auto op=row.at("op").get<std::string>();
            std::optional<CardState> copied;
            if (op=="copy")
            {
                if (row.value("select","")=="ordinary")
                {
                    if (!action.selected) continue;
                    copied=action.selected;
                }
                else if (row.contains("offset"))
                {
                    if (!data.contains("actionArea")) continue;
                    auto index=data.at("actionArea").at("cursor").get<std::int64_t>()+row.at("offset").get<int>();
                    if (index<0 || static_cast<std::size_t>(index)>=w.actionCards.size()) continue;
                    copied=w.actionCards.at(static_cast<std::size_t>(index));
                    if (!copied) continue;
                }
                else
                {
                    const auto index=row.at("index").get<std::size_t>();
                    if (index>=w.battle.hand.size()) continue;
                    copied=w.battle.hand.at(index);
                }
            }
            const auto key=row.value("resource","");
            if (row.value("requireSpend",false))
            {
                if (signal=="cast" && action.payload.value("extraAction",false)) continue;
                if (!data.contains("charges") || !data.at("charges").contains(id) ||
                    data.at("charges").at(id).value(row.at("spend").get<std::string>(),0)<=0) continue;
            }
            if (row.contains("perRound"))
            {
                const auto bucket=row.value("counter",key);
                auto& counter=bucket.empty()?data["ruleCounts"][id][std::to_string(indexOfRule)]
                                            :data["triggerCounts"][id][bucket];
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
            if (op=="nextAP")
            {
                auto& pending=data["nextAP"][id];
                pending=(pending.is_null()?0:pending.get<int>())+row.at("amount").get<int>();
            }
            else if (op=="bank") data["bankLimit"][id]=row.at("cap");
            else if (op=="gain") Moxie::Gain(w,owner,row.at("limit").get<int>());
            else if (op=="restore") Moxie::Restore(ctx,owner,row.at("limit").get<int>());
            else if (op=="refill") data["charges"][id][key]=row.at("amount");
            else if (op=="react")
                w.reactions.push_back({id,row.at("cast").get<int>(),"",false,{{"extraAction",true},{"autoTarget",true},{"source",key}}});
            else if (op=="copy" || op=="create")
            {
                CardState card;
                if (copied)
                {
                    card=*copied;
                    if (!row.value("keepEnchants",true)) card.enchants.clear();
                    if (!row.value("keepEnergy",true)) card.energy=0;
                    if (!row.value("keepExtras",true)) card.extraInfos.clear();
                }
                else { card.uid=id; card.skillId=row.at("card").get<int>(); }
                card.tempCard=row.value("temporary",card.tempCard);
                if (row.contains("enchant")) card.enchants={row.at("enchant").get<int>()};
                const int copies=row.value("copies",1);
                if (copies<1 || copies>64 || w.nextHand.size()+copies>128) throw std::runtime_error("CARD_QUEUE_LIMIT");
                for (int n=0;n<copies;++n) w.nextHand.push_back(card);
                ctx.events.push_back({{"type","cardsPrepared"},{"actor",id},{"skill",card.skillId},{"count",copies}});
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
                    Glow::Apply(w,signal=="hit"?action:grant,target,power,row.at("layers").get<int>(),op=="halo");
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
