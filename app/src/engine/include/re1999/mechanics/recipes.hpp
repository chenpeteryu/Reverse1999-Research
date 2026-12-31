#pragma once
#include "resources.hpp"
#include "glow.hpp"
#include "eureka.hpp"
#include "re1999/package_logic.hpp"

namespace re1999::battle::local::mechanics
{
// Definitions are immutable. Counters, cards and reactions belong to the copied World.
class Recipes
{
    std::map<std::string,std::vector<Json>> byOwner_;
    std::map<std::string,Json> providers_;
    std::map<std::string,std::vector<std::string>> requestOrder_;
    mutable Json programs_=Json::object();
    Json shared_=Json::object();
    std::map<std::string,std::set<std::int64_t>> allowedSkills_;
    std::string counterPrefix_;
public:
    void Shared(const Json& catalog) { shared_=catalog; }
    void Attach(const CharacterDef& c)
    {
        if (c.definition.contains("program")) programs_["unit/"+c.id]=c.definition.at("program");
        for (const auto& skill:c.skills)
            if (skill.raw.contains("effect")) allowedSkills_[c.id].insert(skill.id);
    }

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
        for (const auto& key:requestOrder_.at(u.characterId)) {
            if (key.starts_with("ext_")) {
                std::set<std::string> visiting,done;
                std::vector<std::string> ordered;
                std::function<bool(const std::string&)> visit=[&](const std::string& name) {
                    if (done.contains(name)) return true;
                    if (visiting.size()>=32 || !visiting.insert(name).second || !shared_.contains(name) ||
                        !shared_.at(name).at("enabled").get<bool>() ||
                        (d.contains("disabledModules") && d.at("disabledModules").contains(name))) return false;
                    const auto& spec=shared_.at(name);
                    for (const auto& dep:spec.at("requires")) if (!visit(dep.get<std::string>())) return false;
                    visiting.erase(name);
                    done.insert(name);
                    ordered.push_back(name);
                    return true;
                };
                if (!visit(key)) {
                    d["moduleConflicts"].push_back({{"type","moduleUnavailable"},{"actor",u.entityId},{"module",key}});
                    continue;
                }
                for (const auto& name:ordered) {
                    const auto& spec=shared_.at(name);
                    if (!d["teamProviders"][u.entityId].contains(name))
                        d["teamProviders"][u.entityId][name]=Json::object();
                    d["extensionExcludes"][name]=spec.at("excludes");
                    d["moduleRequests"].push_back({{"actor",u.entityId},{"mode",name},{"requires",spec.at("requires")}});
                }
            } else d["moduleRequests"].push_back({{"actor",u.entityId},{"mode",key}});
        }
    }

    static void ValidateWhen(const Json& condition,int depth=0)
    {
        if (!condition.is_object() || depth>12) throw std::runtime_error("INVALID_RULE_CONDITION");
        for (const auto& [name,v]:condition.items())
        {
            if (name=="position" && v.is_number_integer() && v>0) continue;
            if (name=="shielded" && v.is_boolean()) continue;
            if (name=="not") { ValidateWhen(v,depth+1); continue; }
            if ((name=="all" || name=="any") && v.is_array() && !v.empty())
            {
                for (const auto& child:v) ValidateWhen(child,depth+1);
                continue;
            }
            if (name=="status" && v.is_object() && !v.empty() &&
                (v.value("unit","owner")=="owner" || v.value("unit","owner")=="target") &&
                (!v.contains("group") || v.at("group").is_number_integer()) &&
                (!v.contains("category") || v.at("category").is_string()) &&
                (!v.contains("min") || (v.at("min").is_number_integer() && v.at("min")>0)) &&
                (!v.contains("mine") || v.at("mine").is_boolean()))
            {
                for (const auto& field:v.items())
                    if (field.key()!="unit" && field.key()!="group" && field.key()!="category" &&
                        field.key()!="min" && field.key()!="mine" && field.key()!="typeId" &&
                        field.key()!="buffId" && field.key()!="featureId" && field.key()!="layers") throw std::runtime_error("INVALID_STATUS_FIELD");
                continue;
            }
            if (name=="charges" && v.is_object() && (v.size()==2 || (v.size()==3 && v.value("scope","")=="team")) && v.contains("resource") &&
                v.at("resource").is_string() && v.contains("min") && v.at("min").is_number_integer() && v.at("min")>=0) continue;
            if ((name=="feature" || name=="damageKind" || name=="damageType") && v.is_string()) continue;
            if ((name=="ultimate" || name=="extra" || name=="critical" || name=="hpLost" || name=="absorbed") && v.is_boolean()) continue;
            if ((name=="round" || name=="minMoxie" || name=="slot" || name=="previousSkill" || name=="nextSkill") && v.is_number_integer()) continue;
            if ((name=="hpBelow" || name=="hpAbove" || name=="targetHpBelow") && v.is_number() && v>=0 && v<=1) continue;
            if ((name=="minPower" || name=="historySkill" || name=="eventBuff" || name=="eventTypeId") && v.is_number_integer()) continue;
            if ((name=="eventResource" || name=="object" || name=="origin" || name=="team") && v.is_string()) continue;
            throw std::runtime_error("INVALID_RULE_CONDITION");
        }
    }

    void Bind(const std::string& key,const Json& rows,const Passives& passives)
    {
        static const std::set<std::string> signals={"afterHit","afterAction","death","exit","allyDeath","buffAdded","buffRemoved","buffRefreshed",
            "buffDispelled","resourceChanged","overflow","resourceSpent","objectTick","objectRemoved","initialize","afterDamage","receivedDamage","hit","entry","roundStart","roundEnd","cast","critical","teamAttacked","kill","spent","beforeAction"};
        static const std::set<std::string> ops={"invoke","extraSelection","resource","lock","summon","device","field","tool","removeObject","directUse","enchant",
            "heal","damage","hpLoss","lifesteal","stripShield","settleDot","modifyHit","provider","halo","gain","restore","bank","nextAP","grant","cleanse","shield","refill","react","copy","create","burn"};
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
                     mode!="eureka" && mode!="field" && mode!="purification" &&
                     !(mode.starts_with("ext_") && packages::ValidKey(mode))) ||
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
            const auto op=row.at("op").get<std::string>();
            if (op=="invoke" && (!packages::ValidKey(row.at("method").get<std::string>()) ||
                (row.contains("module") && !row.at("module").get<std::string>().starts_with("ext_"))))
                throw std::runtime_error("INVALID_CALL");
            if (op=="extraSelection" && (row.at("on")!="afterAction" || !row.at("ap").is_number_integer() ||
                row.at("ap")<1 || row.at("ap")>16)) throw std::runtime_error("INVALID_EXTRA_SELECTION");
            if (row.value("project",false) && (op!="grant" || !row.contains("buff") || !row.contains("skill") ||
                row.at("on")!="cast" || row.contains("when") || row.contains("perRound") || row.contains("spend") ||
                (row.value("target","self")!="self" && row.value("target","self")!="team")))
                throw std::runtime_error("INVALID_PROJECTION");
            if ((op=="directUse" || op=="react") && (!row.at("cast").is_number_integer() || row.at("cast")<=0))
                throw std::runtime_error("INVALID_DIRECT_SKILL");
            if (op=="settleDot" && ((row.at("resource")!="burn" && row.at("resource")!="halo") ||
                !row.at("rate").is_number() || row.at("rate")<0)) throw std::runtime_error("INVALID_DOT");
            if (row.contains("formula")) {
                if (!row.at("formula").is_object()) throw std::runtime_error("INVALID_FORMULA");
                const std::set<std::string> keys={"attack","defense","mdefense","maxHp","targetMaxHp","missing","hp","gauge","power","lost"};
                for (const auto& [term,rate]:row.at("formula").items())
                    if ((!keys.contains(term) && !term.starts_with("resource.")) || !rate.is_number())
                        throw std::runtime_error("INVALID_FORMULA");
            }
            if (op=="shield" && row.value("shared",false) && row.at("poolCap").get<double>()<=0)
                throw std::runtime_error("INVALID_POOL_CAP");
            if (op=="modifyHit" && ((row.at("on")!="beforeAction" && row.at("on")!="cast") ||
                !row.at("factor").is_number() || row.at("factor")<0)) throw std::runtime_error("INVALID_HIT_SCALE");
            if (op=="lock" && (row.at("on")!="cast" || !row.contains("skill") || row.contains("when") ||
                row.contains("spend") || row.contains("perRound") ||
                (row.value("scope","self")!="self" && row.value("scope","self")!="team")))
                throw std::runtime_error("INVALID_LOCK");
            if ((op=="resource" || op=="removeObject" || op=="device" || op=="tool" || op=="field" || op=="summon")
                && row.value("resource","").empty()) throw std::runtime_error("MISSING_RESOURCE");
            if (op=="resource" && (!row.at("amount").is_number_integer() || row.value("cap",1)<1 ||
                (row.at("resource")!="power" && row.at("resource")!="gauge" && !row.contains("cap"))))
                throw std::runtime_error("INVALID_AMOUNT");
            if ((op=="device" || op=="tool" || op=="field" || op=="summon") &&
                (row.value("turns",1)<1 || row.value("interval",1)<1)) throw std::runtime_error("INVALID_LIFETIME");
            byOwner_[key].push_back(row);
        }
    }

    void ProjectLocks(World& w,const EntityRuntime& owner,const Action& action,bool preview=true) const
    {
        const auto found=byOwner_.find(owner.characterId);
        if (found==byOwner_.end()) return;
        for (const auto& row:found->second)
        {
            if (preview && row.value("project",false) && row.at("skill")==action.skill) {
                Events ignored;
                for (auto& unit:w.battle.entities)
                    if (Active(unit) && (unit.entityId==owner.entityId ||
                        (row.value("target","self")=="team" && unit.team==owner.team)))
                        Buffs::Apply({w,ignored},action,unit,row.at("buff"));
            }
            if (row.at("op")=="lock" && row.at("skill")==action.skill)
                for (const auto& u:w.battle.entities)
                    if (u.entityId==owner.entityId || (row.value("scope","self")=="team" && owner.team==u.team))
                        w.mechanics["cardLocks"][u.entityId]=w.battle.round;
        }
    }
    static bool Locked(const World& w,const std::string& actor)
    {
        return w.mechanics.contains("cardLocks") &&
            w.mechanics.at("cardLocks").value(actor,-1)==w.battle.round;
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
                const auto pool=value.value("scope","self")=="team"?owner.team:owner.entityId;
                if (data.contains("charges") && data.at("charges").contains(pool))
                    available=data.at("charges").at(pool).value(value.at("resource").get<std::string>(),0);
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
                    if ((value.contains("typeId") && mark.value("typeId",Json())!=value.at("typeId")) ||
                        (value.contains("buffId") && mark.value("id",0)!=value.at("buffId"))) continue;
                    if (value.contains("featureId")) {
                        const auto ids=mark.value("featureIds",Json::array());
                        if (std::find(ids.begin(),ids.end(),value.at("featureId"))==ids.end()) continue;
                    }
                    ++layers;
                }
                if (layers<value.value("layers",value.value("min",1))) return false;
            }
            else if (name=="hpBelow" || name=="hpAbove" || name=="targetHpBelow") {
                const auto& id=name=="targetHpBelow"?action.target:owner.entityId;
                auto it=std::find_if(w.battle.entities.begin(),w.battle.entities.end(),[&](const auto& u){return u.entityId==id;});
                if (it==w.battle.entities.end() || it->maxHp<=0) return false;
                double hp=static_cast<double>(it->currentHp);
                if (w.mechanics.contains("hp")) hp=w.mechanics.at("hp").value(id,hp);
                if (name=="hpAbove"?hp/it->maxHp<=value:hp/it->maxHp>=value) return false;
            }
            else if (name=="position") { if (value!=owner.position) return false; }
            else if (name=="shielded") { if (value!=(owner.shieldValue>0)) return false; }
            else if (name=="team") { if (value!=owner.team) return false; }
            else if (name=="minPower") { if (Eureka(owner)<value) return false; }
            else if (name=="eventBuff" || name=="eventTypeId" || name=="eventResource" || name=="origin") {
                if (action.payload.value(name,Json())!=value) return false;
            }
            else if (name=="object" || name=="historySkill") {
                const auto key=name=="object"?"objects":"history";
                if (!w.mechanics.contains(key)) return false;
                const auto& list=w.mechanics.at(key);
                if (!std::any_of(list.begin(),list.end(),[&](const Json& item){
                    return item.at("owner")==owner.entityId && item.at(name=="object"?"key":"skill")==value;
                })) return false;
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
        auto& w=ctx.world;
        auto& data=w.mechanics;
        const auto& id=owner.entityId;
        bool ran=false;
        for (std::size_t indexOfRule=0;found!=byOwner_.end() && indexOfRule<found->second.size();++indexOfRule)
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
                else if (row.value("select","")=="area") {
                    const auto slot=row.at("index").get<std::size_t>();
                    if (slot>=w.actionCards.size() || !w.actionCards[slot]) continue;
                    copied=w.actionCards[slot];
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
                const auto bucket=row.value("counterKey",row.contains("counter") && row.at("counter").is_string()?row.at("counter").get<std::string>():key);
                auto& counter=bucket.empty()?data["ruleCounts"][id][counterPrefix_+std::to_string(indexOfRule)]
                                            :data["triggerCounts"][id][counterPrefix_+bucket];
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
            if (op=="invoke") {
                Dispatch(row.value("module",""),row.at("method").get<std::string>(),signal,ctx,owner,action,
                    power,chance,outgoing,received,spentKey,damage);
            }
            else if (op=="extraSelection") {
                if (!data.contains("actionArea") || data.at("actionArea").value("side","")!="ally" ||
                    owner.team!="ally" || !Active(owner) || signal!="afterAction" ||
                    data.contains("extraSelection") || data.contains("pendingSelection") ||
                    data.value("selectionRound",-1)==w.battle.round || action.payload.value("extraAction",false)) continue;
                data["pendingSelection"]={{"actor",id},{"ap",row.at("ap")},{"card",row.value("card",0)}};
            }
            else if (op=="lock") ProjectLocks(w,owner,action,false);
            else if (op=="resource")
            {
                const bool team=row.value("scope","self")=="team";
                const int delta=row.at("amount").get<int>();
                auto& recipient=row.value("target","self")=="target" && !action.target.empty()?Unit(w,action.target):owner;
                const auto& recipientId=recipient.entityId;
                if (key=="power") { ChangeEureka(w,recipient,delta,ctx.events,"rule"); continue; }
                const auto pool=team?recipient.team:recipientId;
                auto& bank=data["charges"][pool];
                if (bank.is_null()) bank=Json::object();
                const int before=key=="gauge"?static_cast<int>(recipient.exPoint):bank.value(key,0);
                const int cap=key=="gauge"?data.at("moxieLimits").at(recipientId).get<int>():row.at("cap").get<int>();
                const auto requested=static_cast<std::int64_t>(before)+delta;
                if (requested<0) continue;
                const int after=static_cast<int>(std::min<std::int64_t>(requested,cap));
                if (key=="gauge") recipient.exPoint=after;
                else bank[key]=after;
                ctx.events.push_back({{"type","resourceChanged"},{"actor",recipientId},{"pool",pool},{"resource",key},
                    {"before",before},{"after",after},{"overflow",std::max<std::int64_t>(requested-cap,0)}});
            }
            else if (op=="summon" || op=="device" || op=="field" || op=="tool" || op=="removeObject")
            {
                if (op=="field" && data.contains("circle")) {
                    ctx.events.push_back({{"type","fieldReplaced"},{"field",data.at("circle")}});
                    data.erase("circle");
                }
                auto& objects=data["objects"];
                if (objects.is_null()) objects=Json::array();
                for (auto it=objects.begin();it!=objects.end();)
                {
                    if ((op=="field" && it->at("kind")=="field") ||
                        (it->at("owner")==id && it->at("key")==key)) {
                        ctx.events.push_back({{"type","objectRemoved"},{"actor",it->at("owner")},{"resource",it->at("key")}});
                        it=objects.erase(it);
                    } else ++it;
                }
                if (op=="removeObject") continue;
                if (objects.size()>=64) throw std::runtime_error("OBJECT_LIMIT");
                Json recipients=Json::array();
                const auto side=row.value("target","self");
                for (const auto& unit:w.battle.entities)
                    if (side=="team"?unit.team==owner.team:side=="enemies"?unit.team!=owner.team:unit.entityId==id)
                        recipients.push_back(unit.entityId);
                objects.push_back({{"recipients",recipients},{"modifiers",row.value("modifiers",Json::object())},{"kind",op},{"owner",id},{"key",key},{"left",row.value("turns",1)},
                    {"interval",row.value("interval",1)},{"age",0},{"cast",row.value("cast",0)},{"born",w.battle.round}});
                ctx.events.push_back({{"type","objectAdded"},{"actor",id},{"resource",key},{"kind",op}});
            }
            else if (op=="directUse")
                w.reactions.push_back({id,row.at("cast").get<int>(),row.value("counterTarget",false)?action.actor:row.value("sameTarget",false)?action.target:"",
                    row.value("ultimate",false),{{"extraAction",true},{"autoTarget",true},{"origin",row.value("origin","direct")}}});
            else if (op=="enchant") {
                for (auto& card:w.battle.hand) if (card.uid==id && (!row.contains("card") || row.at("card")==card.skillId)) {
                    const int tag=row.at("enchant").get<int>();
                    if (std::find(card.enchants.begin(),card.enchants.end(),tag)==card.enchants.end()) card.enchants.push_back(tag);
                }
            }
            else if (op=="modifyHit") data["hitScale"]=data.value("hitScale",1.0)*row.at("factor").get<double>();
            else if (op=="nextAP")
            {
                auto& pending=data["nextAP"][id];
                pending=(pending.is_null()?0:pending.get<int>())+row.at("amount").get<int>();
            }
            else if (op=="shield" && row.value("shared",false)) {
                const auto value=power*row.at("rate").get<double>()*std::max(0.0,1+outgoing);
                if (value>0) Shields::Shared(ctx,grant,owner,row,value);
            }
            else if (op=="bank") data["bankLimit"][id]=row.at("cap");
            else if (op=="gain") Moxie::Gain(w,owner,row.at("limit").get<int>());
            else if (op=="restore") Moxie::Restore(ctx,owner,row.at("limit").get<int>());
            else if (op=="refill") data["charges"][id][key]=row.at("amount");
            else if (op=="react")
                w.reactions.push_back({id,row.at("cast").get<int>(),row.value("sameTarget",false)?action.target:"",false,
                    {{"extraAction",true},{"autoTarget",true},{"source",key},{"origin","followUp"}}});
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
                if ((signal=="hit" && side!="selfOnly") || side=="target")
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
                if (op=="stripShield") Shields::Absorb(w,target,1e100);
                if (op=="heal" || op=="damage" || op=="hpLoss" || op=="lifesteal" || op=="settleDot")
                    data["effectQueue"].push_back({{"owner",id},{"target",to},{"skill",action.skill},{"rule",row},
                        {"lost",damage?damage->hpLoss:0.0}});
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
        if (!counterPrefix_.empty()) return ran;
        // Dispatch once for the entity whose signal is being processed, never per provider.
        if (!shared_.empty() && owner.team=="ally" && data.contains("moduleOrder"))
            for (const auto& mod:data.at("moduleOrder")) {
                const auto key=mod.get<std::string>();
                if (shared_.contains(key))
                    ran=Dispatch(key,"",signal,ctx,owner,action,power,chance,outgoing,received,spentKey,damage) || ran;
            }
        if (programs_.contains("unit/"+owner.characterId))
            ran=Dispatch("","",signal,ctx,owner,action,power,chance,outgoing,received,spentKey,damage) || ran;
        return ran;
    }

private:
    bool Dispatch(const std::string& module,const std::string& method,const std::string& signal,Context ctx,
                  EntityRuntime& owner,const Action& action,double power,double chance,double outgoing,
                  const std::function<double(const std::string&)>& received,const std::string& spentKey,
                  const DamageResult* damage) const
    {
        auto& w=ctx.world;
        auto& data=w.mechanics;
        const bool shared=!module.empty();
        if (shared && (owner.team!="ally" || !shared_.contains(module) || !data.contains("teamModules") ||
                       !data.at("teamModules").contains(module))) return false;
        const auto cacheKey=shared?module:"unit/"+owner.characterId;
        const auto key=shared?"shared/"+module:"entity/"+owner.entityId;
        if (data.contains("scriptFaults") && data.at("scriptFaults").contains(key)) return false;
        try {
            Json rows=Json::array();
            if (shared) {
                const auto& spec=shared_.at(module);
                if (method.empty()) for (const auto& row:spec.at("rules"))
                    if (row.at("on")==signal) rows.push_back(row);
                if (spec.contains("program") && !programs_.contains(cacheKey)) programs_[cacheKey]=spec.at("program");
            }
            bool invoke=!method.empty();
            if (programs_.contains(cacheKey)) {
                const auto& signals=programs_.at(cacheKey).at("signals");
                invoke=invoke || std::find(signals.begin(),signals.end(),signal)!=signals.end();
            }
            if (!invoke && rows.empty()) return false;
            Json state=Json::object();
            if (data.contains("packageState") && data.at("packageState").contains(key))
                state=data.at("packageState").at(key);
            if (invoke) {
                if (!programs_.contains(cacheKey)) throw std::runtime_error("MISSING_PROGRAM");
                auto& program=programs_.at(cacheKey);
                packages::Materialize(program);
                Json context={{"signal",signal},{"method",method},{"module",module},{"owner",owner.entityId},
                    {"actor",action.actor},{"target",action.target},{"skill",action.skill},{"ultimate",action.ultimate},
                    {"extra",action.payload.value("extraAction",false)},{"origin",action.payload.value("origin","")},
                    {"eventResource",action.payload.value("eventResource","")},{"eventBuff",action.payload.value("eventBuff",0)},
                    {"round",w.battle.round},{"ap",w.battle.actPoint},{"attack",power},{"crit",chance},
                    {"units",Json::array()},{"hand",Json::array()}};
                if (shared) context["provider"]=data.at("extensionSource").at(module);
                if (damage) context["damage"]={{"amount",damage->amount},{"lost",damage->hpLoss},{"absorbed",damage->absorbed},
                    {"critical",damage->critical},{"kind",damage->kind},{"category",damage->category}};
                for (const auto& u:w.battle.entities)
                    context["units"].push_back({{"id",u.entityId},{"team",u.team},{"position",u.position},{"active",Active(u)},
                        {"hp",u.currentHp},{"maxHp",u.maxHp},{"shield",u.shieldValue},{"gauge",u.exPoint},{"power",Eureka(u)}});
                for (const auto& card:w.battle.hand)
                    context["hand"].push_back({{"actor",card.uid},{"skill",card.skillId}});
                for (const auto* field:{"charges","timed","actionArea","objects","extraSelection","moxieLimits"})
                    if (data.contains(field)) context[field]=data.at(field);
                const auto result=packages::Execute(program,context,state);
                if (result.contains("state")) {
                    state=result.at("state");
                    if (!state.is_object() || state.dump().size()>16384) throw std::runtime_error("INVALID_SCRIPT_STATE");
                }
                if (result.contains("ops") && !result.at("ops").empty()) {
                    const auto& actions=result.at("ops");
                    if (!actions.is_array() || actions.size()>32) throw std::runtime_error("SCRIPT_OP_LIMIT");
                    for (auto row:actions) {
                        if (!row.is_object() || row.contains("on") || row.contains("perRound"))
                            throw std::runtime_error("INVALID_SCRIPT_OP");
                        row["on"]=signal;
                        rows.push_back(std::move(row));
                    }
                }
            }
            bool ran=false;
            if (!rows.empty()) {
                Recipes batch;
                batch.counterPrefix_=key+"/";
                for (const auto& row:rows) {
                    const auto op=row.at("op").get<std::string>();
                    if (op=="invoke" || op=="provider" || op=="lock" || row.contains("passive") ||
                        row.value("project",false) || row.contains("spend"))
                        throw std::runtime_error("INVALID_PACKAGE_OP");
                    for (const auto* ref:{"cast","card"}) if (row.contains(ref) &&
                        (!allowedSkills_.contains(owner.characterId) ||
                         !allowedSkills_.at(owner.characterId).contains(row.at(ref).get<std::int64_t>())))
                        throw std::runtime_error("UNKNOWN_PACKAGE_SKILL");
                }
                batch.Bind(owner.characterId,rows,{});
                // Validate the complete set on a disposable copy before touching the live world.
                World trial=w;
                Events ignored;
                batch.Run(signal,{trial,ignored},Unit(trial,owner.entityId),action,power,chance,outgoing,received,spentKey,damage);
                ran=batch.Run(signal,ctx,owner,action,power,chance,outgoing,received,spentKey,damage);
            }
            if (invoke) {
                data["packageState"][key]=std::move(state);
                ctx.events.push_back({{"type","packageCall"},{"key",key},{"method",method},{"signal",signal}});
            }
            return ran || invoke;
        } catch (const std::exception& e) {
            data["scriptFaults"][key]=e.what();
            ctx.events.push_back({{"type","packageError"},{"key",key},{"signal",signal},{"reason",e.what()}});
            return false;
        }
    }
};
}
