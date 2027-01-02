#pragma once
#include "interface.hpp"
#include "status.hpp"

namespace re1999::battle::local::mechanics
{
// Bind once during content loading. Combat never reads client text or files.
struct BuffTable
{
    Json rows=Json::object();

    static bool Valid(const Json& row)
    {
        for (const auto* flag:{"removeOnSourceExit","removeOnHolderExit"})
            if (row.contains(flag) && !row.at(flag).is_boolean()) return false;
        if (row.contains("receivedHealSteps")) {
            const auto& spec=row.at("receivedHealSteps");
            if (!spec.is_object() || !spec.contains("every") || !spec.at("every").is_number() ||
                !(spec.at("every")>0 && spec.at("every")<=1) || !spec.contains("bonus") ||
                !spec.at("bonus").is_number() || (spec.contains("limit") &&
                (!spec.at("limit").is_number_integer() || spec.at("limit")<1 || spec.at("limit")>1000000))) return false;
        }
        if (row.contains("lethalGuard")) {
            const auto& guard=row.at("lethalGuard");
            if (!guard.is_object() || (guard.contains("restoreBasis") && guard.at("restoreBasis")!="targetMaxHp" &&
                guard.at("restoreBasis")!="sourceMaxHp") || !guard.contains("restore") || !guard.at("restore").is_number() ||
                !(guard.at("restore")>0 && guard.at("restore")<=1) ||
                (guard.contains("cleanse") && !guard.at("cleanse").is_boolean()) ||
                row.value("stacking","replace")!="replace" || row.value("independent",false)) return false;
        }
        if (row.contains("handArea")) {
            const auto& area=row.at("handArea");
            if (!area.is_object() || area.value("width",0)<1 || area.value("width",0)>128 ||
                area.value("rightRank",0)<0 || area.value("rightRank",0)>2 ||
                area.value("leftTurns",0)<0 || area.value("leftTurns",0)>100 ||
                !area.value("categories",Json::array()).is_array()) return false;
        }
        if (row.contains("rankShift") && (!row.at("rankShift").is_number_integer() ||
            row.at("rankShift") < -2 || row.at("rankShift") > 2)) return false;
        if (row.contains("layerPolicy")) {
            const auto& policy=row.at("layerPolicy");
            if (!policy.is_object() || (policy.value("resource","")!="burn" && policy.value("resource","")!="halo")) return false;
            for (const auto* flag:{"immune","preserve","protected"}) if (policy.contains(flag) && !policy.at(flag).is_boolean()) return false;
            for (const auto* key:{"settlementFactor","minHpRatio"})
                if (policy.contains(key) && (!policy.at(key).is_number() || policy.at(key)<0 || policy.at(key)>1)) return false;
            if (policy.contains("bonus") && (!policy.at("bonus").is_number_integer() || policy.at("bonus")<0 || policy.at("bonus")>970)) return false;
        }
        if (row.contains("tags")) Status::Validate(row);
        if (row.contains("definitionId") || row.contains("poison")) return false; // Internal instance data only.
        if (!row.is_object() || !row.contains("modifiers") || !row.at("modifiers").is_object() ||
            (row.at("modifiers").empty() && !row.contains("receivedHealSteps") && !row.contains("lethalGuard") && !row.contains("handArea") && !row.contains("rankShift") && !row.contains("layerPolicy") && !row.contains("tags") && !row.contains("immuneGroups") && !row.contains("immuneCategories") && !row.contains("roundHeal") && !row.contains("onHitGenesis") && !row.contains("featureTypes") && !row.contains("featureIds") &&
             !row.contains("typeId") && !row.contains("rebound"))) return false;
        if (row.contains("clock") && row.at("clock")!="round" && row.at("clock")!="manual" && row.at("clock")!="event" && row.at("clock")!="poison") return false;
        if (row.value("clock","round")=="poison" && (!Status::Has(row,"poison") || row.contains("timers"))) return false;
        if (row.value("clock","round")=="event" && !row.contains("timers")) return false;
        if (row.contains("timers")) {
            const auto& timers=row.at("timers");
            if (!timers.is_array() || timers.empty() || timers.size()>32 || row.value("clock","round")=="manual") return false;
            for (const auto& rule:timers) {
                static const std::set<std::string> events={"beforeAction","afterAction","beforeDamage","afterDamage","hpLoss","receivedHeal","roundStart","roundEnd"};
                if (!rule.is_object() || !rule.contains("event") || !rule.at("event").is_string() ||
                    !events.contains(rule.at("event").get<std::string>()) || !rule.contains("delta") ||
                    !rule.at("delta").is_number_integer() || rule.at("delta")==0 || rule.at("delta") < -100000 || rule.at("delta")>100000) return false;
                for (const auto& [key,v]:rule.items()) {
                    if (key=="event" || key=="delta") continue;
                    if (rule.at("event")!="beforeAction" && rule.at("event")!="afterAction") return false;
                    if (key=="extra" && v.is_boolean()) continue;
                    if (key!="skills" || !v.is_array() || v.empty()) return false;
                    for (const auto& skill:v) if (!skill.is_number_integer() || skill<=0 || skill>2147483647) return false;
                }
            }
        }
        if (row.contains("immuneGroups")) {
            const auto& groups=row.at("immuneGroups");
            if (!groups.is_array() || groups.empty()) return false;
            for (const auto& n:groups) if (!n.is_number_integer() || n<=0) return false;
        }
        if (row.contains("immuneCategories")) {
            if (!row.at("immuneCategories").is_array() || row.at("immuneCategories").empty()) return false;
            for (const auto& kind:row.at("immuneCategories"))
                if (kind!="poison" && kind!="ailment" && kind!="weakening" && kind!="control") return false;
        }
        for (const auto* key:{"roundHeal","onHitGenesis"})
            if (row.contains(key) && (!row.at(key).is_number() || row.at(key)<=0)) return false;
        if (row.contains("featureIds") && (!row.at("featureIds").is_array() || row.at("featureIds").empty() ||
            !std::all_of(row.at("featureIds").begin(),row.at("featureIds").end(),
                [](const Json& v){return v.is_number_integer();}))) return false;
        if (row.contains("rebound") && (!row.at("rebound").is_number() || row.at("rebound")<=0 ||
            row.value("category","")!="counter" || row.value("trigger","")!="attacked")) return false;
        if (row.contains("refreshDuration") && !row.at("refreshDuration").is_boolean()) return false;
        if (row.contains("dispellable") && !row.at("dispellable").is_boolean()) return false;
        if (row.contains("typeId") && !row.at("typeId").is_number_integer()) return false;
        if (row.contains("category"))
        {
            const auto& c=row.at("category");
            if (c!="control" && c!="ailment" && c!="weakening" &&
                c!="enhancement" && c!="benefit" && c!="counter") return false;
            if (row.value("negative",Json())!=(c=="control" || c=="ailment" || c=="weakening")) return false;
        }
        if (row.contains("featureTypes"))
        {
            const auto& features=row.at("featureTypes");
            if (!features.is_array() || features.empty()) return false;
            for (const auto& feature:features)
            {
                if (feature=="CantSelect" || feature=="CantSelectEx" || feature=="ControlImmune" ||
                    feature=="Taunt" || feature=="GaugeLossImmune" || feature=="SkillNoUseActPoint" ||
                    feature=="BigSkillNoUseActPoint" || feature=="NotBigSkillNoUseActPoint") continue;
                if (row.value("category",Json())!="control" ||
                    (feature!="Dizzy" && feature!="Charm" && feature!="Petrified" &&
                     feature!="Sleep" && feature!="Frozen" && feature!="Freeze" &&
                     feature!="CastChannel" && feature!="Disarm" && feature!="Forbid" && feature!="Seal")) return false;
            }
        }
        for (auto key:{"group","turns"})
            if (!row.contains(key) || !row.at(key).is_number_integer() ||
                row.at(key)<(std::string(key)=="turns"?0:1) || row.at(key)>2147483647) return false;
        if (!row.contains("negative") || !row.at("negative").is_boolean() ||
            (row.contains("independent") && !row.at("independent").is_boolean())) return false;
        if (row.contains("stacking") && row["stacking"]!="replace" && row["stacking"]!="refresh" &&
            row["stacking"]!="independent") return false;
        if (row.contains("cap") && (!row["cap"].is_number_integer() || row["cap"]<0 || row["cap"]>2147483647)) return false;
        if (row.contains("count") && (!row.at("count").is_number_integer() ||
            row.at("count")<0 || row.at("count")>2147483647)) return false;
        if (row.contains("trigger"))
        {
            const auto& t=row.at("trigger");
            if (!t.is_string() || (t!="controlBlocked" && t!="cast" && t!="critical" &&
                t!="afterAttack" && t!="attacked" && t!="damaged" && t!="roundStart" && t!="kill")) return false;
            if (t=="controlBlocked" && (!row.contains("featureTypes") ||
                std::find(row.at("featureTypes").begin(),row.at("featureTypes").end(),"ControlImmune")==row.at("featureTypes").end())) return false;
        }
        else if (row.value("count",0)>0) return false;
        if (row.contains("name") && !row["name"].is_string()) return false;
        for (const auto& [key,value]:row.at("modifiers").items())
        {
            static const std::set<std::string> allowed={"maxHpFlat","maxHp","healingReceivedPerMissing","attackFlat","defenseFlat","mdefenseFlat","attack","defense","mdefense","crit","critResist",
                "critDamage","critDefense","damage","reduction","penetration","spellPower","ritualPower",
                "singleDamage","groupDamage","ritualDamage","spellDamage","overflowToCritDamage","extraPower","genesis","genesisReduction","restraint","healing","healingReceived",
                "shield","shieldReceived","finalDamage","finalReduction","power","taken"};
            if (!allowed.contains(key) || !value.is_number() || !std::isfinite(value.get<double>())) return false;
        }
        return true;
    }

    void Merge(const Json& table)
    {
        if (!table.is_object()) return;
        for (const auto& [key,row]:table.items()) if (Valid(row)) rows[key]=row;
    }

    Json Bind(const Json& effect,std::int64_t,bool hit) const
    {
        Json calls=Json::array();
        if (!effect.value("numericBuffs",false)) return calls;
        for (int i=1;i<=18;++i)
        {
            auto field=[&](const char* prefix) {
                const auto key=prefix+std::to_string(i);
                return effect.contains(key) && effect.at(key).is_string()?effect.at(key).get<std::string>():std::string{};
            };
            const auto action=field("behavior");
            const auto when=field("condition");
            const auto target=field("behaviorTarget");
            if (!action.starts_with("1#") || (when!="208" && when!="210")) continue;
            if (hit ? (target!="999" && target!="0") :
                (target!="101" && target!="202" && target!="103" && target!="0")) continue;
            const auto key=action.substr(2);
            if (key.empty() || key.size()>10 || (key.size()==10 && key>"2147483647") || key.find_first_not_of("0123456789")!=std::string::npos ||
                !rows.contains(key)) continue;
            auto row=rows.at(key);
            row["id"]=std::stoi(key);
            row["targetCode"]=target;
            calls.push_back(std::move(row));
        }
        return calls;
    }
};

struct Buffs
{
    static void SyncHealth(World& w)
    {
        auto& d=w.mechanics;
        if (!d.contains("timed")) return;
        for (auto& unit:w.battle.entities) {
            const auto& id=unit.entityId;
            double flat=0,rate=0;
            for (const auto& mark:d.at("timed")) {
                if (mark.value("target","")!=id || !mark.contains("modifiers") ||
                    (mark.value("left",1)<=0 && !Permanent(mark))) continue;
                const auto& m=mark.at("modifiers");
                const int factor=mark.value("trigger","")=="afterAttack"?1:mark.value("layers",1);
                flat+=m.value("maxHpFlat",0.0)*factor;
                rate+=m.value("maxHp",0.0)*factor;
            }
            if (flat==0 && rate==0 && (!d.contains("baseMaxHp") || !d.at("baseMaxHp").contains(id))) continue;
            auto& base=d["baseMaxHp"][id];
            if (base.is_null()) base=unit.maxHp;
            const double result=base.get<double>()*(1+rate)+flat;
            if (!std::isfinite(result) || result>=0x1p63) throw std::runtime_error("INVALID_MAX_HP");
            unit.maxHp=std::max<std::int64_t>(1,static_cast<std::int64_t>(std::floor(result)));
            unit.currentHp=std::min(unit.currentHp,unit.maxHp);
            if (d.contains("hp") && d.at("hp").contains(id) && d.at("hp").at(id)>unit.maxHp)
                d["hp"][id]=unit.maxHp;
            if (flat==0 && rate==0) d["baseMaxHp"].erase(id);
        }
    }
    static bool Matches(const Json& mark,const std::string& feature)
    {
        if (!mark.is_object() || !mark.contains("featureTypes")) return false;
        const auto& values=mark.at("featureTypes");
        return values.is_array() && std::find(values.begin(),values.end(),feature)!=values.end();
    }

    static bool HasEntity(const EntityRuntime& target,const std::string& feature)
    {
        for (const auto& entry:target.buffs) if (Matches(entry.second,feature)) return true;
        return false;
    }

    static bool Has(const World& w,const EntityRuntime& target,const std::string& feature)
    {
        if (HasEntity(target,feature)) return true;
        if (w.mechanics.contains("timed"))
            for (const auto& mark:w.mechanics.at("timed"))
                if (mark.at("target")==target.entityId && Matches(mark,feature) &&
                    (mark.value("left",1)>0 || Permanent(mark))) return true;
        return false;
    }

    static void OnExit(Context ctx,const std::string& id)
    {
        auto& data=ctx.world.mechanics;
        if (!data.contains("timed")) return;
        auto& marks=data.at("timed");
        for (auto it=marks.begin();it!=marks.end();) {
            if ((it->value("removeOnSourceExit",false) && it->at("source")==id) ||
                (it->value("removeOnHolderExit",false) && it->at("target")==id)) {
                ctx.events.push_back({{"type","expired"},{"reason","exit"},{"actor",id},{"mark",*it}});
                it=marks.erase(it);
            } else ++it;
        }
    }

    static int Dispel(Context ctx,const std::string& target,const std::set<std::string>& categories,
                      const std::string& source,int limit=0)
    {
        if (!ctx.world.mechanics.contains("timed")) return 0;
        auto& marks=ctx.world.mechanics.at("timed");
        int removed=0;
        for (auto it=marks.begin();it!=marks.end() && (!limit || removed<limit);)
        {
            if (it->at("target")!=target || !it->value("dispellable",true) ||
                !categories.contains(it->value("category",""))) { ++it; continue; }
            ctx.events.push_back({{"type","dispelled"},{"source",source},{"target",target},{"mark",*it}});
            it=marks.erase(it);
            ++removed;
        }
        return removed;
    }

    // Match the owner and event before spending a charge. Zero means unlimited.
    static void Trigger(Context ctx,const std::string& owner,const std::string& event)
    {
        if (!ctx.world.mechanics.contains("timed")) return;
        auto& marks=ctx.world.mechanics.at("timed");
        std::set<int> spentGroups;
        for (auto it=marks.begin();it!=marks.end();)
        {
            if (it->at("target")!=owner || it->value("trigger","")!=event) { ++it; continue; }
            if (event=="attacked" && it->value("onePerHit",false) && !spentGroups.insert(it->value("buffGroup",0)).second) { ++it; continue; }
            if (event=="afterAttack") {
                const int remaining=it->value("layers",1)-1;
                ctx.events.push_back({{"type","buffTriggered"},{"condition",event},{"mark",*it}});
                if (remaining>0) { Layers(ctx,*it,remaining); ++it; }
                else { ctx.events.push_back({{"type","expired"},{"mark",*it}}); it=marks.erase(it); }
                continue;
            }
            const int n=it->value("count",0);
            if (n>0) (*it)["count"]=n-1;
            ctx.events.push_back({{"type","buffTriggered"},{"condition",event},{"mark",*it}});
            if (n==1)
            {
                ctx.events.push_back({{"type","expired"},{"mark",*it}});
                it=marks.erase(it);
            }
            else ++it;
            if (event=="controlBlocked") break;
        }
    }

    static int PurifyKinds(Context ctx,const std::string& target,const std::string& source,int limit,
                            const std::set<std::string>& categories)
    {
        auto& marks=ctx.world.mechanics.at("timed");
        std::vector<int> kinds;
        for (const auto& mark:marks)
        {
            if (mark.at("target")!=target || !mark.value("dispellable",true) ||
                !categories.contains(mark.value("category",""))) continue;
            const int id=mark.value("buffGroup",mark.at("id").get<int>());
            if (std::find(kinds.begin(),kinds.end(),id)==kinds.end()) kinds.push_back(id);
        }
        if (kinds.size()>static_cast<std::size_t>(limit))
        {
            std::shuffle(kinds.begin(),kinds.end(),ctx.world.random);
            kinds.resize(limit);
        }
        for (auto it=marks.begin();it!=marks.end();)
        {
            const int id=it->value("buffGroup",it->at("id").get<int>());
            if (it->at("target")!=target || !it->value("dispellable",true) ||
                !categories.contains(it->value("category","")) ||
                std::find(kinds.begin(),kinds.end(),id)==kinds.end()) { ++it; continue; }
            ctx.events.push_back({{"type","dispelled"},{"source",source},{"target",target},{"mark",*it}});
            it=marks.erase(it);
        }
        return static_cast<int>(kinds.size());
    }

    static void Layers(Context ctx,Json& mark,int next)
    {
        const int before=mark.value("layers",1);
        if (before==next) return;
        mark["layers"]=next;
        ctx.events.push_back({{"type","buffStacksChanged"},{"before",before},{"after",next},{"delta",next-before},{"mark",mark}});
    }

    static void Apply(Context ctx,const Action& action,const EntityRuntime& target,const Json& row,int amount=1,bool renew=true)
    {
        if (!Active(target)) return;
        auto& marks=ctx.world.mechanics["timed"];
        if (marks.is_null()) marks=Json::array();
        const bool negative=row.at("negative").get<bool>();
        const auto category=row.value("category",negative?"weakening":"enhancement");
        for (const auto& mark:marks) {
            if (mark.at("target")!=target.entityId || !mark.contains("immuneGroups")) continue;
            const auto& groups=mark.at("immuneGroups");
            if (std::find(groups.begin(),groups.end(),row.at("group"))==groups.end()) continue;
            ctx.events.push_back({{"type","immune"},{"source",action.actor},{"target",target.entityId},{"id",row.at("id")},{"group",row.at("group")}});
            return;
        }
        if (negative) for (const auto& mark:marks) {
            if (mark.at("target")!=target.entityId || !mark.contains("immuneCategories")) continue;
            const auto& categories=mark.at("immuneCategories");
            if (std::find(categories.begin(),categories.end(),category)==categories.end() &&
                (!row.contains("poison") || std::find(categories.begin(),categories.end(),"poison")==categories.end())) continue;
            ctx.events.push_back({{"type","immune"},{"source",action.actor},{"target",target.entityId},{"id",row.at("id")}});
            return;
        }
        if (category=="control" && Has(ctx.world,target,"ControlImmune"))
        {
            Trigger(ctx,target.entityId,"controlBlocked");
            ctx.events.push_back({{"type","immune"},{"source",action.actor},{"target",target.entityId},{"id",row.at("id")}});
            return;
        }
        if (category=="control") for (const auto& mark:marks) {
            if (mark.at("target")!=target.entityId || !mark.contains("pool") || mark.value("value",0.0)<=0 ||
                mark.value("controlUses",0)<=0) continue;
            const auto key=mark.at("pool").get<std::string>();
            auto& uses=ctx.world.mechanics["poolImmunity"][key];
            if (uses.is_null() || uses.at("round")!=ctx.world.battle.round) uses={{"round",ctx.world.battle.round},{"count",0}};
            if (uses.at("count")>=mark.at("controlUses")) continue;
            uses["count"]=uses.at("count").get<int>()+1;
            ctx.events.push_back({{"type","immune"},{"source",action.actor},{"target",target.entityId},{"id",row.at("id")},{"pool",key},{"used",uses.at("count")}});
            return;
        }
        const int group=row.at("group").get<int>();
        int turns=row.at("turns").get<int>();
        if (turns>0 && action.payload.contains("areaDuration"))
            turns+=action.payload.at("areaDuration").value(category,0);
        const int cap=row.value("cap",0);
        const auto mode=row.value("stacking",row.value("independent",false)?"independent":"replace");
        int count=0;
        for (auto it=marks.begin();it!=marks.end();)
        {
            if (it->value("buffGroup",0)!=group || it->at("target")!=target.entityId) { ++it; continue; }
            if (mode=="replace") {
                if (!row.value("refreshDuration",true)) {
                    ctx.events.push_back({{"type","buffRetained"},{"mark",*it}});
                    return;
                }
                ctx.events.push_back({{"type","replaced"},{"mark",*it}});
                it=marks.erase(it); continue;
            }
            if (mode=="refresh") {
                const int before=it->value("layers",1);
                const int limit=cap?cap:2147483647;
                if (renew && row.value("refreshDuration",true)) (*it)["left"]=turns;
                if (renew && row.value("renewSnapshot",false)) {
                    (*it)["modifiers"]=row.at("modifiers");
                    (*it)["source"]=action.actor;
                    (*it)["targetMaxHpAtApply"]=target.maxHp;
                }
                Layers(ctx,*it,std::min(before,limit)+std::min(amount,std::max(0,limit-before)));
                if (renew) ctx.events.push_back({{"type","refreshed"},{"mark",*it},{"applier",action.actor},{"appliedSkill",action.skill}});
                if (before>=limit) ctx.events.push_back({{"type","buffCapped"},{"target",target.entityId},{"group",group},{"refreshed",renew}});
                return;
            }
            ++count;
            ++it;
        }
        if (cap && count>=cap)
        {
            ctx.events.push_back({{"type","buffCapped"},{"target",target.entityId},{"group",group},
                {"refreshed",mode=="refresh"}});
            return;
        }
        const auto instance=ctx.world.mechanics.value("nextBuffInstance",std::int64_t{0})+1;
        ctx.world.mechanics["nextBuffInstance"]=instance;
        marks.push_back({{"id",row.at("id")},{"buffGroup",group},{"source",action.actor},
            {"layers",mode=="refresh" && amount>1?(cap?std::min(cap,amount):amount):1},{"cap",cap},{"instance",instance},{"name",row.value("name","")},{"stacking",mode},
            {"target",target.entityId},{"left",turns},{"count",row.value("count",0)},{"trigger",row.value("trigger","")},{"positive",!negative},
            {"category",category},{"dispellable",row.value("dispellable",true)},
            {"featureIds",row.value("featureIds",Json::array())},{"featureTypes",row.value("featureTypes",Json::array())},{"typeId",row.value("typeId",Json())},{"rebound",row.value("rebound",0.0)},
            {"negative",negative},{"modifiers",row.at("modifiers")}});
        for (const auto* key:{"receivedHealSteps","removeOnSourceExit","removeOnHolderExit","lethalGuard","layerPolicy","handArea","rankShift","definitionId","params","refreshDuration","iconId","description","snapshotAttack","buffRate","tags","poison","clock","timers","immuneGroups","immuneCategories","roundHeal","onHitGenesis","reboundSource","onePerHit"})
            if (row.contains(key)) marks.back()[key]=row.at(key);
        Status::Describe(marks.back());
        marks.back()["targetMaxHpAtApply"]=target.maxHp;
        marks.back()["sourceSkill"]=action.skill;
        ctx.events.push_back({{"type","status"},{"mark",marks.back()}});
    }

    static bool Adjust(Context ctx,std::int64_t instance,int delta)
    {
        if (!delta || instance<=0 || !ctx.world.mechanics.contains("timed")) return false;
        auto& marks=ctx.world.mechanics.at("timed");
        for (auto it=marks.begin();it!=marks.end();++it)
        {
            if (it->value("instance",std::int64_t{0})!=instance) continue;
            if (it->at("left")==0) return false;
            const auto left=it->at("left").get<std::int64_t>()+delta;
            (*it)["left"]=std::clamp<std::int64_t>(left,0,2147483647);
            ctx.events.push_back({{"type",left>0?"durationChanged":"expired"},{"mark",*it}});
            if (left<=0) marks.erase(it);
            return true;
        }
        return false;
    }

    static void Tick(Context ctx,const Json& mark,const std::string& signal,const Json& event)
    {
        if (!mark.contains("timers")) return;
        for (const auto& rule:mark.at("timers")) {
            if (rule.at("event")!=signal || (rule.contains("extra") && rule.at("extra")!=event.value("extra",false))) continue;
            if (rule.contains("skills")) {
                const auto& skills=rule.at("skills");
                if (std::find(skills.begin(),skills.end(),event.value("skill",0))==skills.end()) continue;
            }
            Adjust(ctx,mark.at("instance").get<std::int64_t>(),rule.at("delta").get<int>());
            break;
        }
    }

    static void ExtendTeam(Context ctx,const std::string& team,int id,int delta)
    {
        std::vector<std::int64_t> instances;
        for (const auto& mark:ctx.world.mechanics.at("timed"))
            if (mark.at("id")==id && mark.contains("instance") &&
                Unit(ctx.world,mark.at("target").get<std::string>()).team==team)
                instances.push_back(mark.at("instance").get<std::int64_t>());
        for (auto instance:instances) Adjust(ctx,instance,delta);
    }

    static void Cast(Context ctx,const Action& a,const EntityRuntime& actor,const Json& calls)
    {
        for (const auto& row:calls)
        {
            const auto& code=row.at("targetCode");
            for (const auto& u:ctx.world.battle.entities)
            {
                const bool ally=u.team==actor.team;
                if ((code=="101" && ally) || (code=="202" && !ally) ||
                    (code=="103" && u.entityId==a.actor) || (code=="0" && ally && u.entityId==a.target))
                    for (int n=0;n<row.value("applications",1);++n) Apply(ctx,a,u,row);
            }
        }
    }

    // No turn clock. A separate trigger can still spend charges.
    // A finite record reaching zero is removed in the same tick.
    static bool Permanent(const Json& mark)
    {
        return mark.value("left",1)==0 && mark.value("count",-1)>=0;
    }

    static void Collect(const Json& data,const std::string& id,Attributes& result)
    {
        if (!data.contains("timed")) return;
        for (const auto& mark:data.at("timed"))
            if (mark.at("target")==id && mark.contains("modifiers") && (mark.value("left",1)>0 || Permanent(mark)))
                result.Add(mark.at("modifiers"),mark.value("trigger","")=="afterAttack"?1:mark.value("layers",1));
    }
};
}
