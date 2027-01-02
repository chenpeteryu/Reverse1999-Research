#pragma once
#include <cmath>
#include <random>
#include "resources.hpp"
#include "armament.hpp"
#include "poison.hpp"
#include "glow.hpp"
#include "inspiration.hpp"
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
    mutable Json definitions_=Json::object();
    std::map<std::string,std::set<std::int64_t>> allowedSkills_;
    std::map<std::int64_t,std::int64_t> ranks_;
    std::string counterPrefix_;
public:
    std::function<void(World&,EntityRuntime&,Events&,const Json&)> upgradeHand;
    // The host supplies effective panel stats. Resolve against the actual world, including script trial copies.
    std::function<double(const World&,const EntityRuntime&,const char*)> stat;
    std::function<Json(const World&,const EntityRuntime&)> panelSnapshot;
    // Relocate existing instances without granting them again or counting fresh applications.
    static void Focus(Context ctx,const EntityRuntime& dest) {
        auto& w=ctx.world;
        auto& d=w.mechanics;
        const auto& to=dest.entityId;
        for (const auto& peer:w.battle.entities) {
            const auto& from=peer.entityId;
            if (!Active(peer) || peer.team!=dest.team || from==to) continue;
            if (d.contains("timed")) {
                auto& timed=d.at("timed");
                for (auto& mark:timed) {
                    if (mark.at("target")!=from || mark.value("category","")!="ailment" ||
                        !mark.value("dispellable",true)) continue;
                    const auto group=mark.value("buffGroup",mark.at("id").get<int>());
                    const auto seen=std::count_if(timed.begin(),timed.end(),[&](const Json& other) {
                        return other.at("target")==to && other.value("buffGroup",other.at("id").get<int>())==group;
                    });
                    const int cap=mark.value("cap",0);
                    if (seen && (mark.value("stacking","replace")!="independent" || (cap>0 && seen>=cap))) continue;
                    mark["target"]=to;
                    ctx.events.push_back({{"type","buffFocused"},{"from",from},{"target",to},{"mark",mark}});
                }
            }
            for (const std::string kind:{"burn","halo"}) {
                if (!d.contains(kind) || !d.at(kind).contains(from) ||
                    LayeredDot::Rules(w,from,kind).protectedLayers || LayeredDot::Rules(w,to,kind).immune) continue;
                auto& pool=d.at(kind);
                auto& stock=pool.at(from);
                if (stock.is_null() || stock.value("layers",0)<=0) continue;
                auto batches=stock.contains("sources")?stock.at("sources"):Json::array({stock});
                Json remain=Json::array();
                int moved=0;
                for (auto batch:batches) {
                    Action source{batch.at("source").get<std::string>(),batch.value("skill",0)};
                    const int count=batch.at("layers").get<int>();
                    const int added=LayeredDot::Apply(w,source,dest,batch.at("attack").get<double>(),count,kind=="halo",true);
                    moved+=added;
                    if (added<count) { batch["layers"]=count-added; remain.push_back(batch); }
                }
                if (!moved) continue;
                if (remain.empty()) pool.erase(from);
                else {
                    const int left=stock.at("layers").get<int>()-moved;
                    stock=remain.front();
                    stock["layers"]=left;
                    stock["sources"]=remain;
                }
                ctx.events.push_back({{"type","buffFocused"},{"from",from},{"target",to},{"resource",kind},{"layers",moved}});
            }
        }
    }
    static bool ValidBasis(const std::string& key)
    {
        static const std::set<std::string> keys={"attack","defense","mdefense","targetAttack","targetDefense","targetMdefense",
            "maxHp","selfMaxHp","targetMaxHp","selfHp","hp","targetHp","selfMissing","missing","targetMissing",
            "shield","targetShield","gauge","power","lost"};
        return keys.contains(key) || (key.starts_with("resource.") && key.size()>9);
    }
    static bool UsesMissing(const Json& row)
    {
        for (const auto* term:{"missing","selfMissing","targetMissing"})
            if (row.value("basis","")==term || (row.contains("formula") && row.at("formula").contains(term))) return true;
        return false;
    }
    double Basis(const World& w,const EntityRuntime& owner,const EntityRuntime& target,const Json& row,
                 const std::string& key,double lost=0) const
    {
        const auto& d=w.mechanics;
        const auto& unit=(key.starts_with("target") || key=="hp" || key=="missing")?target:owner;
        if (key=="gauge") return static_cast<double>(owner.exPoint);
        if (key=="power") return Eureka(owner);
        if (key=="lost") return lost;
        if (key=="shield" || key=="targetShield") return static_cast<double>(unit.shieldValue);
        if (key=="maxHp" || key=="selfMaxHp" || key=="targetMaxHp") return static_cast<double>(unit.maxHp);
        if (key=="selfHp" || key=="hp" || key=="targetHp" || key=="selfMissing" || key=="missing" || key=="targetMissing") {
            const double hp=d.contains("hp")?d.at("hp").value(unit.entityId,static_cast<double>(unit.currentHp)):static_cast<double>(unit.currentHp);
            return key=="selfMissing" || key=="missing" || key=="targetMissing"?std::max(0.0,static_cast<double>(unit.maxHp)-hp):hp;
        }
        if (key.starts_with("resource.")) {
            const auto pool=row.value("scope","self")=="team"?owner.team:owner.entityId;
            return d.contains("charges") && d.at("charges").contains(pool)?d.at("charges").at(pool).value(key.substr(9),0.0):0;
        }
        if (!stat || !ValidBasis(key)) throw std::runtime_error("INVALID_FORMULA_BASIS");
        return stat(w,unit,key=="targetAttack"?"attack":key=="targetDefense"?"defense":key=="targetMdefense"?"mdefense":key.c_str());
    }
    double Scale(const World& w,const EntityRuntime& owner,const EntityRuntime& target,const Json& row,
                 double fallback,double lost=0) const
    {
        if (row.contains("basis")) return Basis(w,owner,target,row,row.at("basis").get<std::string>(),lost);
        if (!row.contains("formula")) return fallback;
        double sum=0;
        for (const auto& [key,rate]:row.at("formula").items())
            sum+=Basis(w,owner,target,row,key,lost)*rate.get<double>();
        if (!std::isfinite(sum)) throw std::runtime_error("FORMULA_OVERFLOW");
        return sum;
    }
    void Definitions(const Json& catalog) { definitions_=catalog; }
    void Shared(const Json& catalog) { shared_=catalog; }
    void Equip(const std::string& uid,const Json& program) { programs_["equipment/"+uid]=program; }
    void Attach(const CharacterDef& c)
    {
        if (c.definition.contains("program")) programs_["unit/"+c.id]=c.definition.at("program");
        for (const auto& skill:c.skills)
        {
            ranks_[skill.id]=skill.rank;
            if (skill.raw.contains("effect")) allowedSkills_[c.id].insert(skill.id);
        }
    }

    void RequireFeature(const std::string& owner,const std::string& key)
    {
        if (!providers_[owner].contains(key))
        {
            requestOrder_[owner].push_back(key);
            providers_[owner][key]=Json::object();
        }
    }
    void Prioritize(const std::string& owner,const std::vector<std::string>& required)
    {
        for (auto it=required.rbegin();it!=required.rend();++it) {
            RequireFeature(owner,*it);
            auto& order=requestOrder_[owner];
            std::erase(order,*it);
            order.insert(order.begin(),*it);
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
            if ((name=="tag" || name=="eventFeature") && (name=="tag"?v.is_string():v.is_number_integer())) continue;
            if ((name=="minAdded" || name=="damageFamily" || name=="hitFamily") && v.is_number_integer() && v>=0) continue;
            if (name=="reason" && v.is_string()) continue;
            if (name=="targetCount" && v.is_number_integer() && v>0) continue;
            if (name=="compare" && v.is_object() && v.at("value").is_number()) {
                static const std::set<std::string> fields={"round","gauge","power","position","hpRatio","resource","portrait","actions","delta"};
                static const std::set<std::string> tests={"eq","ne","gt","ge","lt","le"};
                if (!fields.contains(v.at("field").get<std::string>()) || !tests.contains(v.at("test").get<std::string>()) ||
                    (v.at("field")=="resource" && !v.at("resource").is_string())) throw std::runtime_error("INVALID_COMPARISON");
                continue;
            }
            if (name=="position" && v.is_number_integer() && v>0) continue;
            if (name=="shielded" && v.is_boolean()) continue;
            if (name=="not") { ValidateWhen(v,depth+1); continue; }
            if ((name=="all" || name=="any") && v.is_array() && !v.empty())
            {
                for (const auto& child:v) ValidateWhen(child,depth+1);
                continue;
            }
            if (name=="buffs" && v.is_object()) { Status::Validate(v,true); continue; }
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
        static const std::set<std::string> signals={"enemyAction","enemyPhaseEnd","sharedPanel","sharedHit","areaCommitted","shareIncoming","layersDecayed","allyDebuffApplied","receivedHeal","ammoStart","ammoEnd","transfer","allyTransfer","enemyDeath","allyBeforeAction","positionChanged","positionsSampled","beforeReceiveHit","sourceHitComplete","targetHitComplete","allyReceivedHit","bloodGained","beforeHit","allyHit","layersApplied","allyLayersApplied","allyResourceChanged","allyAction","afterHit","afterAction","death","exit","allyDeath","buffAdded","buffRemoved","buffRefreshed",
            "buffDispelled","resourceChanged","overflow","resourceSpent","objectTick","objectRemoved","initialize","afterDamage","receivedDamage","activeLoss","beforeSelect","choiceConfirmed","hit","entry","roundStart","roundEnd","cast","critical","teamAttacked","kill","spent","beforeAction","afterPayment"};
        static const std::set<std::string> ops={"delegateRitual","sharedStrike","sharedStats","noteWeight","improvise","eurekaLimit","appendAction","shareDamage","samplePositions","skipHit","discardSkills","groupLimit","enablePoisonCrit","buffStacks","addBuff","settleBuffs","removeBuffs","consumeBuffs","convertBuffs","copyBuffs","poison","lockPoison","convertPoison","bloodGain","ammo","stableGenesis","sturdy","layerLimit","transfer","segment","eye","adjustDuration","scaleHit","tag","move","equalize","temporary","convert","consume","pool","invoke","extraSelection","resource","lock","summon","device","field","tool","removeObject","directUse","enchant",
            "heal","damage","hpLoss","lifesteal","stripShield","settleDot","modifyHit","primaryHit","fieldPolicy","provider","halo","gain","restore","bank","nextAP","grant","cleanse","shield","refill","react","copy","create","forceAdvantage","focusAilments","upgradeHand","editHand","replay","choice","burn","hitPower","fieldDuration","contract","contractRitual","endContract","passBuff"};
        for (const auto& row:rows)
        {
            if (row.contains("passive") && !passives.contains(row.at("passive").get<int>())) continue;
            if (row.contains("when")) ValidateWhen(row.at("when"));
            if (row.contains("perRound") && (!row.at("perRound").is_number_integer() || row.at("perRound")<=0))
                throw std::runtime_error("INVALID_ROUND_LIMIT");
            if (!signals.contains(row.at("on").get<std::string>()) ||
                !ops.contains(row.at("op").get<std::string>()) ||
                (row.contains("buff") && !BuffTable::Valid(row.at("buff"))) ||
                (row.contains("selectedBuff") && (!row.contains("buff") || !BuffTable::Valid(row.at("selectedBuff")))) ||
                (row.at("on")=="afterPayment" && (row.at("op")!="hpLoss" || row.contains("spend"))) ||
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
            if (op=="modifyHit" && row.contains("part") && row.at("part")!="primary" && row.at("part")!="additional" && row.at("part")!="both")
                throw std::runtime_error("INVALID_HIT_PART");
            if ((op=="burn" || op=="halo") && (row.at("layers").get<int>()<1 || row.at("layers")>100000))
                throw std::runtime_error("INVALID_LAYER_COUNT");
            if (op=="damage" && row.contains("factor") && (!row.at("factor").is_number() || row.at("factor")<0))
                throw std::runtime_error("INVALID_DAMAGE_FACTOR");
            if (op=="noteWeight" || op=="improvise") Inspiration::Validate(row);
            if (op=="delegateRitual" && (row.at("on")!="afterAction" || row.value("caster","").empty())) throw std::runtime_error("INVALID_DELEGATE");
            if (op=="sharedStrike" && (row.at("on")!="sharedHit" || row.value("victim","").empty() ||
                !row.at("rate").is_number() || row.at("rate")<=0 || row.at("rate")>1000)) throw std::runtime_error("INVALID_SHARED_STRIKE");
            if (op=="sharedStats" && (row.at("on")!="sharedPanel" || !row.at("modifiers").is_object())) throw std::runtime_error("INVALID_SHARED_STATS");
            if (op=="eurekaLimit" && (!row.at("bonus").is_number_integer() || row.at("bonus")<0 || row.at("bonus")>10000))
                throw std::runtime_error("INVALID_EUREKA_LIMIT");
            if (op=="pool") {
                if (row.contains("exclude")) (void)row.at("exclude").get<std::set<int>>();
                const auto& pool=row.at("candidates");
                if (!pool.is_array() || pool.size()>256 || row.value("count",1)<1 || row.value("count",1)>64)
                    throw std::runtime_error("INVALID_POOL");
                for (const auto& item:pool)
                    if (!item.at("buff").at("id").is_number_integer() || !BuffTable::Valid(item.at("buff")) || item.value("weight",1)<1 || item.value("weight",1)>1000000)
                        throw std::runtime_error("INVALID_POOL_MEMBER");
            }
            if (row.contains("priority")) {
                static const std::set<std::string> valid={"lowestHp","lowestHpRatio","boss","highestLayers"};
                if (!valid.contains(row.at("priority").get<std::string>()) ||
                    (row.at("priority")=="highestLayers" && !row.contains("layerKey") && !row.contains("buffId")))
                    throw std::runtime_error("INVALID_PRIORITY");
            }
            if (op=="tag" && (!row.at("tag").is_string() || row.at("on")!="beforeAction")) throw std::runtime_error("INVALID_TAG");
            if (op=="temporary") {
                if ((row.at("on")!="ammoStart" && row.at("on")!="beforeAction" && row.at("on")!="cast" && row.at("on")!="beforeHit") || !row.at("modifiers").is_object())
                    throw std::runtime_error("INVALID_TEMPORARY");
                if (row.contains("entityId") && (!row.at("entityId").is_string() || row.at("entityId")==""))
                    throw std::runtime_error("INVALID_TEMPORARY_ENTITY");
                for (const auto& v:row.at("modifiers")) if (!v.is_number()) throw std::runtime_error("INVALID_MODIFIER");
            }
            if (op=="samplePositions" && (row.at("on")=="positionsSampled" || !row.at("count").is_number_integer() ||
                row.at("count")<1 || row.at("count")>5)) throw std::runtime_error("INVALID_POSITION_SAMPLE");
            if (op=="move" && row.contains("entityId") && (!row.at("entityId").is_string() || row.at("entityId")==""))
                throw std::runtime_error("INVALID_MOVE_ENTITY");
            if (op=="move" && ((row.value("target","self")=="team" && !row.contains("entityId")) || row.value("target","self")=="enemies" || !row.at("position").is_number_integer() || row.at("position")<1 || row.at("position")>5))
                throw std::runtime_error("INVALID_POSITION");
            if (op=="adjustDuration" && ((!row.contains("instance") && !row.contains("buffId") && !row.contains("group") && !row.contains("tags") && !row.contains("anyTags") && !row.contains("excludeTags")) ||
                !row.at("delta").is_number_integer() || row.at("delta")==0 || row.at("delta")>100000 || row.at("delta")< -100000))
                throw std::runtime_error("INVALID_DURATION_CHANGE");
            if (op=="consume" && ((!row.contains("group") && !row.contains("typeId") && !row.contains("buffId") && !row.contains("category")) ||
                row.value("layers",1)<1)) throw std::runtime_error("INVALID_CONSUMPTION");
            if (op=="convert") {
                const auto from=row.at("from").get<std::string>(),to=row.at("resource").get<std::string>();
                if (from==to || from.empty() || to.empty() || from=="power" || from=="gauge" || to=="power" || to=="gauge" ||
                    row.at("cost").get<int>()<=0 || row.at("amount").get<int>()<=0 || row.at("cap").get<int>()<=0)
                    throw std::runtime_error("INVALID_CONVERSION");
            }
            if (op=="invoke" && (!packages::ValidKey(row.at("method").get<std::string>()) ||
                (row.contains("module") && !row.at("module").get<std::string>().starts_with("ext_"))))
                throw std::runtime_error("INVALID_CALL");
            if (op=="extraSelection" && row.value("fullTurn",false) && row.at("on")!="choiceConfirmed") throw std::runtime_error("INVALID_FULL_TURN");
            if (op=="extraSelection" && !row.value("fullTurn",false) && ((row.at("on")!="afterAction" && row.at("on")!="choiceConfirmed") || !row.at("ap").is_number_integer() ||
                row.at("ap")<1 || row.at("ap")>16)) throw std::runtime_error("INVALID_EXTRA_SELECTION");
            if (row.value("project",false) && (op!="grant" || !row.contains("buff") || !row.contains("skill") ||
                row.at("on")!="cast" || row.contains("when") || row.contains("perRound") || row.contains("spend") ||
                (row.value("target","self")!="self" && row.value("target","self")!="team")))
                throw std::runtime_error("INVALID_PROJECTION");
            if ((op=="directUse" || op=="react") && (row.value("feeAmount",1)<1 || !row.at("cast").is_number_integer() || row.at("cast")<=0))
                throw std::runtime_error("INVALID_DIRECT_SKILL");
            if (row.contains("rankByBuffs")) {
                const auto& selector=row.at("rankByBuffs");
                Status::Validate(selector,true);
                const auto side=row.value("target","");
                if ((side!="enemies" && side!="team" && side!="all") || !selector.at("take").is_number_integer() ||
                    selector.at("take")<1 || selector.at("take")>64 || row.at("on")=="hit" ||
                    (op!="buffStacks" && op!="addBuff" && op!="grant" && op!="poison" && op!="settleBuffs" && op!="consumeBuffs" &&
                     op!="convertBuffs" && op!="removeBuffs" && op!="burn" && op!="halo" && op!="sturdy"))
                    throw std::runtime_error("INVALID_BUFF_RANKING");
            }
            if (row.contains("sourceSkill") && (!row.at("sourceSkill").is_number_integer() ||
                row.at("sourceSkill")<=0 || row.at("sourceSkill")>2147483647)) throw std::runtime_error("INVALID_SOURCE_SKILL");
            if (op=="buffStacks") {
                const auto mode=row.value("mode","");
                if (mode!="set" && mode!="add" && mode!="consume" && mode!="clear") throw std::runtime_error("INVALID_STACK_MODE");
                if (mode!="clear" && (!row.at("layers").is_number_integer() || row.at("layers")<(mode=="set"?0:1) ||
                    row.at("layers")>2147483647)) throw std::runtime_error("INVALID_STACK_COUNT");
            }
            if (op=="buffStacks" || op=="addBuff" || op=="convertBuffs") {
                const auto id=std::to_string(row.at(op=="convertBuffs"?"into":"buffId").get<int>());
                if (!definitions_.contains(id)) throw std::runtime_error("UNKNOWN_BUFF_"+id);
                if (op=="buffStacks" && (row.at("mode")=="add" || row.at("mode")=="set") &&
                    definitions_.at(id).value("stacking","")!="refresh" && row.at("layers")>128)
                    throw std::runtime_error("STACK_BATCH_TOO_LARGE");
                if (row.contains("params") && (!row.at("params").is_object() || row.at("params").dump().size()>4096))
                    throw std::runtime_error("INVALID_BUFF_PARAMS");
                if (row.contains("rate") && (!row.at("rate").is_number() || row.at("rate")<0))
                    throw std::runtime_error("INVALID_BUFF_RATE");
                if (row.contains("turns") && (!row.at("turns").is_number_integer() || row.at("turns")<0 || row.at("turns")>100000))
                    throw std::runtime_error("INVALID_BUFF_DURATION");
                if (row.value("applications",1)<1 || row.value("applications",1)>128) throw std::runtime_error("INVALID_APPLICATIONS");
            }
            if (op=="settleBuffs" || op=="removeBuffs" || op=="consumeBuffs" || op=="convertBuffs" || op=="copyBuffs") {
                Status::Validate(row,true);
                if (row.contains("consumeUndispellable") && (!row.at("consumeUndispellable").is_boolean() ||
                    (row.at("consumeUndispellable")==true && (op!="settleBuffs" || !row.value("consume",false) ||
                    !row.contains("instance") || !row.at("instance").is_number_integer() || row.at("instance")<=0))))
                    throw std::runtime_error("INVALID_SETTLE_INSTANCE");
                if (row.value("limit",1)<1 || row.value("factor",1.0)<0) throw std::runtime_error("INVALID_BUFF_OPERATION");
            }
            if (op=="adjustDuration" && (row.contains("tags") || row.contains("anyTags") || row.contains("excludeTags")))
                Status::Validate(row,true);
            if (op=="poison" || op=="lockPoison" || op=="convertPoison" || row.contains("minPoison") ||
                row.contains("maxPoison") || (op=="settleDot" && row.at("resource")=="poison")) Poison::Validate(row);
            if (op=="settleDot" && ((row.at("resource")!="poison" && row.at("resource")!="burn" && row.at("resource")!="halo") ||
                !row.at("rate").is_number() || row.at("rate")<0)) throw std::runtime_error("INVALID_DOT");
            if (op=="layerLimit" && (row.at("on")!="entry" || (row.at("resource")!="burn" && row.at("resource")!="halo") ||
                row.at("bonus").get<int>()<0 || row.at("bonus").get<int>()>970 || (row.value("target","self")!="self" && row.at("target")!="enemies")))
                throw std::runtime_error("INVALID_LAYER_LIMIT");
            if (op=="transfer") {
                const auto from=row.at("from").get<std::string>(),to=row.at("resource").get<std::string>();
                const auto dir=row.at("direction").get<std::string>();
                if (from.empty() || to.empty() || from=="power" || from=="gauge" || to=="power" || to=="gauge" ||
                    (dir!="deposit" && dir!="withdraw") || row.at("amount").get<int>()<1 || row.at("cap").get<int>()<1)
                    throw std::runtime_error("INVALID_TRANSFER");
            }
            if (op=="discardSkills") {
                const auto& ids=row.at("skills");
                if (row.at("on")!="cast" || !ids.is_array() || ids.empty() || ids.size()>64)
                    throw std::runtime_error("INVALID_DISCARD_SKILLS");
                for (const auto& skill:ids) if (!skill.is_number_integer() || skill<=0)
                    throw std::runtime_error("INVALID_DISCARD_ID");
            }
            if ((op=="appendAction" || row.at("on")=="areaCommitted") &&
                (op!="appendAction" || row.at("on")!="areaCommitted" || !row.at("cast").is_number_integer() ||
                 row.at("cast")<=0 || row.value("priorityMark",0)<0))
                throw std::runtime_error("INVALID_COMMIT_ACTION");
            if ((op=="shareDamage" || row.at("on")=="shareIncoming") &&
                (op!="shareDamage" || row.at("on")!="shareIncoming" || !row.contains("ratio") ||
                 !row.at("ratio").is_number() || row.at("ratio")<=0 || row.at("ratio")>1))
                throw std::runtime_error("INVALID_DAMAGE_SHARE");
            if (op=="skipHit" && row.at("on")!="beforeReceiveHit")
                throw std::runtime_error("INVALID_SKIP_HIT_PHASE");
            if (op=="groupLimit" && (row.at("on")!="cast" || !row.at("count").is_number_integer() ||
                row.at("count")<1 || row.at("count")>64)) throw std::runtime_error("INVALID_GROUP_LIMIT");
            if (op=="segment") {
                if ((row.contains("finishAll") && !row.at("finishAll").is_boolean()) ||
                    (row.contains("bounceCount") && (!row.value("finishAll",false) || !row.at("bounceCount").is_number_integer() ||
                     row.at("bounceCount")<1 || row.at("bounceCount")>64))) throw std::runtime_error("INVALID_BOUNCE_COUNT");
                const auto kind=row.at("kind").get<std::string>();
                if ((row.at("on")!="ammoStart" && row.at("on")!="cast" && row.at("on")!="beforeAction") ||
                    (kind!="mental" && kind!="reality" && kind!="genesis" && kind!="stableGenesis") ||
                    !row.at("segmentId").is_string() || row.at("segmentId").empty() ||
                    (row.contains("critical") && !row.at("critical").is_boolean()))
                    throw std::runtime_error("INVALID_SEGMENT");
            }
            if (op=="eye" && (!row.at("amount").is_number_integer() || row.at("amount")< -15 || row.at("amount")>15))
                throw std::runtime_error("INVALID_EYE_CHANGE");
            if (op=="field" && row.contains("tiers")) {
                const auto& tiers=row.at("tiers");
                if (!tiers.is_array() || tiers.size()!=3 || row.value("meter","").empty())
                    throw std::runtime_error("INVALID_TIERS");
                std::set<std::string> names;
                int previous=-1;
                for (const auto& tier:tiers) {
                    const auto name=tier.value("resource","");
                    if (name.empty() || !names.insert(name).second || !tier.at("threshold").is_number_integer() ||
                        tier.at("threshold")<=previous || (previous<0 && tier.at("threshold")!=0) ||
                        !tier.at("modifiers").is_object()) throw std::runtime_error("INVALID_TIER");
                    for (const auto& value:tier.at("modifiers")) if (!value.is_number()) throw std::runtime_error("INVALID_MODIFIER");
                    previous=tier.at("threshold").get<int>();
                }
                if (row.at("resource")!=tiers.front().at("resource")) throw std::runtime_error("INVALID_FIRST_FIELD");
            }
            if (op=="resource" && row.value("target","")=="otherAllies" &&
                ((row.at("resource")!="gauge" && row.at("resource")!="power") || row.at("amount")<1 || row.at("amount")>1000))
                throw std::runtime_error("INVALID_ALLY_GAUGE");
            if (op=="enablePoisonCrit" && row.at("on")!="entry") throw std::runtime_error("INVALID_POISON_PROVIDER");
            if (row.contains("chancePermille") && ((op!="react" && op!="poison" && op!="resource") || !row.at("chancePermille").is_number_integer() ||
                row.at("chancePermille")<0 || row.at("chancePermille")>1000)) throw std::runtime_error("INVALID_REACT_CHANCE");
            if (row.contains("targetGroup") && (op!="react" || !row.at("targetGroup").is_number_integer() ||
                row.at("targetGroup")<1 || row.at("targetGroup")>2147483647)) throw std::runtime_error("INVALID_TARGET_GROUP");
            if (op=="fieldPolicy") {
                if (row.at("on")!="afterAction" || !row.at("policy").is_object()) throw std::runtime_error("INVALID_FIELD_POLICY");
                const auto& policy=row.at("policy");
                for (const auto& [k,v]:policy.items()) {
                    if (k=="protectLast" || k=="shiftPoison") {
                        if (!v.is_boolean()) throw std::runtime_error("INVALID_FIELD_FLAG");
                    } else if (k=="family") {
                        if (!v.is_number_integer()) throw std::runtime_error("INVALID_FIELD_FAMILY");
                    } else {
                        if ((k!="modifiers" && k!="familyModifiers" && k!="perMissingTenth") || !v.is_object())
                            throw std::runtime_error("INVALID_FIELD_ATTRIBUTE");
                        for (const auto& n:v) if (!n.is_number()) throw std::runtime_error("INVALID_FIELD_VALUE");
                    }
                }
            }
            if (op=="primaryHit") {
                if (row.at("on")!="beforeHit") throw std::runtime_error("INVALID_PRIMARY_HIT");
                for (auto k:{"rate","bonus","powerFactor"})
                    if (row.contains(k) && (!row.at(k).is_number() || !std::isfinite(row.at(k).get<double>()) ||
                        (std::string(k)=="powerFactor" && row.at(k)<0))) throw std::runtime_error("INVALID_PRIMARY_HIT");
            }
            if (op=="hitPower" && (row.at("on")!="beforeHit" || !row.at("amount").is_number() ||
                !std::isfinite(row.at("amount").get<double>()))) throw std::runtime_error("INVALID_HIT_POWER");
            if (op=="fieldDuration" && (row.at("on")!="afterAction" || !row.at("turns").is_number_integer() ||
                row.at("turns")<1 || row.at("turns")>1000)) throw std::runtime_error("INVALID_FIELD_DURATION");
            if (op=="ammo") Armament::Validate(row);
            if (op=="bloodGain" && (!row.at("amount").is_number_integer() || row.at("amount")<1 || row.at("amount")>10000))
                throw std::runtime_error("INVALID_BLOOD_GAIN");
            if (op=="sturdy" && (!row.at("amount").is_number_integer() || row.at("amount")<1 || row.at("amount")>1000000))
                throw std::runtime_error("INVALID_STURDY");
            if (op=="hpLoss") for (const auto* field:{"floorRatio","selfFloorRatio","sourceMaxRatio","extraBloodRatio"})
                if (row.contains(field) && (!row.at(field).is_number() || row.at(field)<0 ||
                    !std::isfinite(row.at(field).get<double>()) ||
                    (std::string_view(field)!="sourceMaxRatio" && row.at(field)>1)))
                    throw std::runtime_error("INVALID_LOSS_RATIO");
            const bool scalable=op=="stableGenesis" || op=="segment" || op=="scaleHit" || op=="shield" || op=="heal" || op=="damage" || op=="hpLoss" || op=="lifesteal";
            if (op=="scaleHit" && ((row.at("on")!="ammoStart" && row.at("on")!="cast" && row.at("on")!="beforeAction") ||
                (!row.contains("basis") && !row.contains("formula")) ||
                (row.contains("part") && row.at("part")!="primary" && row.at("part")!="additional" && row.at("part")!="both")))
                throw std::runtime_error("INVALID_HIT_BASIS");
            if (row.contains("basis") && (!scalable || row.contains("formula"))) throw std::runtime_error("AMBIGUOUS_BASIS");
            if (scalable && ((row.contains("rate") && (!row.at("rate").is_number() || row.at("rate")<0)) ||
                (row.contains("flat") && !row.at("flat").is_number()))) throw std::runtime_error("INVALID_SCALE");
            if (op=="shield" && !row.value("shared",false) && row.contains("ceiling") && row.at("ceiling").get<double>()<=0)
                throw std::runtime_error("INVALID_SHIELD_CEILING");
            const auto checkTerm=[&](const std::string& term){
                if (!ValidBasis(term) || (op=="scaleHit" && term=="lost") ||
                    (op=="shield" && row.value("shared",false) && (term.starts_with("target") || term=="hp" || term=="missing")))
                    throw std::runtime_error("INVALID_FORMULA");
            };
            for (const auto* field:{"basis","ceilingBasis","poolCapBasis"})
                if (row.contains(field)) checkTerm(row.at(field).get<std::string>());
            if (row.contains("formula")) {
                if (!row.at("formula").is_object()) throw std::runtime_error("INVALID_FORMULA");
                for (const auto& [term,rate]:row.at("formula").items()) {
                    checkTerm(term);
                    if (!rate.is_number()) throw std::runtime_error("INVALID_FORMULA");
                }
            }
            if (op=="shield" && row.value("controlUses",0)<0) throw std::runtime_error("INVALID_CONTROL_USES");
            if (op=="shield") for (auto flag:{"refreshDuration","dispellable"})
                if (row.contains(flag) && !row.at(flag).is_boolean()) throw std::runtime_error("INVALID_SHIELD_FLAG");
            if (op=="shield" && row.contains("stack") && row.at("stack")!="sum" && row.at("stack")!="max" && row.at("stack")!="replace")
                throw std::runtime_error("INVALID_SHIELD_STACK");
            if (op=="shield" && row.value("shared",false) && row.at("poolCap").get<double>()<=0)
                throw std::runtime_error("INVALID_POOL_CAP");
            if (op=="modifyHit" && ((row.at("on")!="ammoStart" && row.at("on")!="beforeAction" && row.at("on")!="cast" && row.at("on")!="hit") ||
                !row.at("factor").is_number() || row.at("factor")<0)) throw std::runtime_error("INVALID_HIT_SCALE");
            if (op=="lock" && (row.at("on")!="cast" || !row.contains("skill") || row.contains("when") ||
                row.contains("spend") || row.contains("perRound") ||
                (row.value("scope","self")!="self" && row.value("scope","self")!="team" && row.value("scope","self")!="contractPair")))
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
            if (row.at("op")=="lock" && row.at("skill")==action.skill) {
                const auto scope=row.value("scope","self");
                const auto links=w.mechanics.value("contracts",Json::object());
                for (const auto& u:w.battle.entities) {
                    const bool paired=scope=="contractPair" && Active(owner) && Active(u) && owner.team==u.team &&
                        (links.value(owner.entityId,"")==u.entityId || links.value(u.entityId,"")==owner.entityId);
                    if (u.entityId==owner.entityId || (scope=="team" && owner.team==u.team) || paired)
                        w.mechanics["cardLocks"][u.entityId]=w.battle.round;
                }
            }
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
            else if (name=="tag" || name=="eventFeature") {
                const auto list=name=="tag"?w.mechanics.value("actionTags",Json::array()):action.payload.value("eventFeatures",Json::array());
                if (std::find(list.begin(),list.end(),value)==list.end()) return false;
            }
            else if (name=="minAdded") { if (action.payload.value("added",-1)<value) return false; }
            else if (name=="damageFamily") { if (w.mechanics.value("damageFamilies",Json::object()).value(owner.entityId,0)!=value) return false; }
            else if (name=="hitFamily") { if (action.payload.value("hitFamily",-1)!=value) return false; }
            else if (name=="reason") { if (action.payload.value("reason","")!=value.get<std::string>()) return false; }
            else if (name=="targetCount") { if (action.payload.value("targetCount",0)!=value) return false; }
            else if (name=="compare") {
                const auto& d=w.mechanics;
                const auto& f=value.at("field");
                const auto& test=value.at("test");
                const auto n=value.at("value").get<double>();
                double x=0;
                if (f=="round") x=static_cast<double>(w.battle.round);
                else if (f=="position") x=static_cast<double>(owner.position);
                else if (f=="gauge") x=static_cast<double>(owner.exPoint);
                else if (f=="power") x=Eureka(owner);
                else if (f=="portrait") x=d.value("portrays",Json::object()).value(owner.characterId,0);
                else if (f=="hpRatio") x=d.value("hp",Json::object()).value(owner.entityId,static_cast<double>(owner.currentHp))/static_cast<double>(std::max<std::int64_t>(1,owner.maxHp));
                else if (f=="delta") {
                    if (!action.payload.contains("delta")) return false;
                    x=action.payload.at("delta").get<double>();
                } else if (f=="actions") {
                    if (d.contains("history")) for (const auto& a:d.at("history"))
                        if (a.at("owner")==owner.entityId && a.at("round")==w.battle.round) ++x;
                } else {
                    const auto pool=value.value("scope","self")=="team"?owner.team:owner.entityId;
                    if (d.contains("charges") && d.at("charges").contains(pool))
                        x=d.at("charges").at(pool).value(value.at("resource").get<std::string>(),0);
                }
                if (!(test=="eq"?x==n:test=="ne"?x!=n:test=="gt"?x>n:test=="ge"?x>=n:test=="lt"?x<n:x<=n)) return false;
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
            else if (name=="buffs") {
                const auto id=value.value("unit","owner")=="target"?action.target:owner.entityId;
                if (id.empty()) return false;
                const int count=Status::Count(Status::View(w,id,value,owner.entityId),value.value("countLayers",false));
                if (count<value.value("min",1) || count>value.value("max",2147483647)) return false;
            }
            else if (name=="status")
            {
                const auto& unit=value.value("unit","owner")=="target"?action.target:owner.entityId;
                if (unit.empty() || !w.mechanics.contains("timed")) return false;
                std::int64_t layers=0;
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
                    layers+=mark.value("layers",1);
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

    void AddDefinition(Context ctx,const Action& grant,const EntityRuntime& owner,const EntityRuntime& target,
                       const Json& row,int id,double power,int amount=1,bool renew=true) const {
        auto spec=definitions_.at(std::to_string(id));
        spec["definitionId"]=id;
        spec["snapshotAttack"]=stat?stat(ctx.world,owner,"attack"):power;
        if (row.contains("turns")) spec["turns"]=row.at("turns");
        if (row.contains("rate")) spec["buffRate"]=row.at("rate");
        if (row.contains("params")) spec["params"]=row.at("params");
        if (spec.contains("script") && !spec.contains("program")) throw std::runtime_error("MISSING_BUFF_PROGRAM");
        Buffs::Apply(ctx,grant,target,spec,amount,renew);
    }

    void EditStacks(Context ctx,const Action& grant,const EntityRuntime& owner,const EntityRuntime& target,
                    const Json& row,double power) const {
        const int buff=row.at("buffId").get<int>();
        const auto mode=row.at("mode").get<std::string>();
        const auto& spec=definitions_.at(std::to_string(buff));
        auto& marks=ctx.world.mechanics["timed"];
        if (marks.is_null()) marks=Json::array();
        auto matches=[&](const Json& m){return m.at("target")==target.entityId && m.value("definitionId",0)==buff;};
        std::int64_t current=0;
        for (const auto& m:marks) if (matches(m)) current+=m.value("layers",1);
        const int n=mode=="clear"?0:row.at("layers").get<int>();
        std::int64_t delta=mode=="add"?n:mode=="consume"?-n:n-current;
        if (delta>0) {
            const auto kind=spec.value("stacking",spec.value("independent",false)?"independent":"replace");
            if (kind=="refresh") AddDefinition(ctx,grant,owner,target,row,buff,power,static_cast<int>(delta),false);
            else if (kind=="independent" || !current) {
                const int times=kind=="replace"?1:static_cast<int>(delta);
                for (int i=0;i<times;++i) AddDefinition(ctx,grant,owner,target,row,buff,power);
            }
            return;
        }
        for (auto it=marks.begin();it!=marks.end() && delta<0;) {
            if (!matches(*it)) { ++it; continue; }
            const int old=it->value("layers",1);
            const int spent=static_cast<int>(std::min<std::int64_t>(old,-delta));
            delta+=spent;
            const auto prior=*it;
            Buffs::Layers(ctx,*it,old-spent);
            if (spent<old) break;
            ctx.events.push_back({{"type","consumed"},{"source",owner.entityId},{"target",target.entityId},{"mark",prior}});
            it=marks.erase(it);
        }
    }

    void SelectBuffs(Context ctx,const Action& grant,EntityRuntime& owner,EntityRuntime& target,
                     const Json& row,const std::string& op,double power) const {
        auto& w=ctx.world;
        auto& d=w.mechanics;
        const auto& to=target.entityId;
        const auto selected=Status::View(w,to,row,owner.entityId);
        int limit=row.value("limit",2147483647);
        for (const auto& m:selected) {
            if (limit<=0) break;
            const auto native=m.value("native","");
            const bool settle=op=="settleBuffs";
            const bool remove=!settle || row.value("consume",false);
            if (op=="removeBuffs" && (native=="burn" || native=="halo") && LayeredDot::Rules(w,to,native).protectedLayers) continue;
            if (remove && op!="copyBuffs" && !m.value("dispellable",true)) {
                // Explicit settlement consumes one timed instance. Never broaden dispel or tag selection.
                if (!settle || !row.value("consumeUndispellable",false) || !native.empty() ||
                    !m.contains("instance") || !row.contains("instance") || m.at("instance")!=row.at("instance")) continue;
                if (!m.contains("poison")) {
                    if (!m.contains("definitionId")) continue;
                    const auto& def=definitions_.at(std::to_string(m.at("definitionId").get<int>()));
                    const auto signals=def.value("program",Json::object()).value("signals",Json::array());
                    bool supported=std::find(signals.begin(),signals.end(),"settle")!=signals.end();
                    for (const auto& effect:def.value("effects",Json::array()))
                        supported |= effect.at("trigger")=="settle" || effect.value("settle",effect.value("periodic",false));
                    if (!supported) continue;
                }
            }
            if (op=="copyBuffs") {
                if (native=="ammo") {
                    auto copy=d.at("ammo").at(to).at(m.at("ammoType").get<std::string>());
                    copy["mode"]="load";
                    Armament::Apply(ctx,grant.actor,owner.entityId,copy);
                    --limit; continue;
                }
                if (native=="sturdy") {
                    auto& stock=d["sturdy"][owner.entityId];
                    stock=std::min(1000000,(stock.is_null()?0:stock.get<int>())+m.at("layers").get<int>());
                    --limit; continue;
                }
                if (native=="burn" || native=="halo") {
                    const int layers=m.at("layers").get<int>();
                    const double panel=stat?stat(w,owner,"attack"):power;
                    const int added=LayeredDot::Apply(w,grant,owner,panel,layers,native=="halo");
                    if (added>=0 && Enabled(d,Glow::Id)) Glow::Observe(w,owner,owner,layers);
                    --limit; continue;
                }
                if (m.value("shield",false)) {
                    Shields::Grant(ctx,grant,owner,m.at("id").get<int>(),m.at("buffGroup").get<int>(),
                        m.at("left").get<int>(),m.at("value").get<double>(),1e100,m.at("modifiers").value("reduction",0.0),"replace");
                    --limit; continue;
                }
                if (!m.contains("definitionId")) {
                    if (!m.contains("buffGroup") || !m.contains("modifiers")) continue;
                    auto copy=m;
                    copy["group"]=m.at("buffGroup");
                    copy["turns"]=m.at("left");
                    Buffs::Apply(ctx,grant,owner,copy,m.value("layers",1));
                    --limit; continue;
                }
                Json patch={{"turns",m.at("left")}};
                if (m.contains("buffRate")) patch["rate"]=m.at("buffRate");
                if (m.contains("params")) patch["params"]=m.at("params");
                AddDefinition(ctx,grant,owner,owner,patch,m.at("definitionId").get<int>(),power,m.value("layers",1));
                --limit;
                continue;
            }
            if (settle) {
                if (!m.contains("definitionId") && !m.contains("poison") && native!="burn" && native!="halo") continue;
                d["effectQueue"].push_back({{"settleMark",m},{"factor",row.value("factor",1.0)},
                    {"trigger",owner.entityId},{"triggerSkill",grant.skill}});
            }
            --limit;
            if (!remove) continue;
            if (native=="ammo") d.at("ammo").at(to).erase(m.at("ammoType").get<std::string>());
            else if (native=="sturdy") d.at("sturdy")[to]=0;
            else if (native=="burn" || native=="halo") {
                auto& pool=d.at(native).at(to);
                const auto remaining=pool.at("layers").get<int>()-m.at("layers").get<int>();
                auto batches=pool.contains("sources")?pool.at("sources"):Json::array({pool});
                const auto match=std::find_if(batches.begin(),batches.end(),[&](const Json& b){
                    return b.at("source")==m.at("source") && b.at("layers")==m.at("layers") && b.value("skill",0)==m.value("skill",0);
                });
                if (match==batches.end()) continue;
                batches.erase(match);
                if (batches.empty()) d.at(native).erase(to);
                else {pool=batches.front(); pool["layers"]=remaining;pool["sources"]=batches;}
            } else {
                if (!m.contains("instance")) continue;
                auto& marks=d.at("timed");
                auto it=std::find_if(marks.begin(),marks.end(),[&](const Json& current){
                    return current.contains("instance") && current.at("instance")==m.at("instance");
                });
                if (it==marks.end()) continue;
                marks.erase(it);
                if (m.value("shield",false)) Shields::Absorb(w,target,0);
            }
            ctx.events.push_back({{"type",op=="removeBuffs"?"dispelled":"consumed"},{"mark",m},{"target",to},{"source",owner.entityId}});
            if (op=="convertBuffs") AddDefinition(ctx,grant,owner,target,row,row.at("into").get<int>(),power);
        }
    }

    void PassInstance(Context ctx,const Json& mark) const {
        auto& w=ctx.world;
        const auto from=mark.at("target").get<std::string>();
        const auto& holder=Unit(w,from);
        std::string best;
        double top=-1;
        for (const auto& u:w.battle.entities) {
            if (u.entityId==from || u.team!=holder.team || !Active(u) || u.currentHp<=0) continue;
            const double attack=stat(w,u,"attack");
            if (attack>top) {top=attack;best=u.entityId;}
        }
        if (best.empty()) return;
        auto& marks=w.mechanics.at("timed");
        auto moving=std::find_if(marks.begin(),marks.end(),[&](const Json& m){
            return m.value("instance",-1LL)==mark.at("instance") && m.at("target")==from;
        });
        if (moving==marks.end()) return;
        auto merged=-1LL;
        if (mark.value("stacking","")=="refresh") {
            for (const auto& m:marks) {
                if (m.at("target")!=best || m.value("buffGroup",0)!=mark.at("buffGroup") ||
                    m.at("source")!=mark.at("source") || m.value("stacking","")!="refresh") continue;
                const auto cap=mark.value("cap",0);
                const int sum=m.value("layers",1)+mark.value("layers",1);
                Buffs::Layers(ctx,*moving,cap>0?std::min(cap,sum):sum);
                merged=m.at("instance").get<long long>();
                break;
            }
        }
        (*moving)["target"]=best;
        ctx.events.push_back({{"type","buffPassed"},{"from",from},{"target",best},{"mark",*moving}});
        if (merged>=0) {
            marks.erase(std::remove_if(marks.begin(),marks.end(),[&](const Json& m){
                return m.value("instance",-1LL)==merged;
            }),marks.end());
            if (w.mechanics.contains("buffState")) w.mechanics.at("buffState").erase(std::to_string(merged));
        }
    }

    void NotifyOne(Context ctx,const Json& mark,const std::string& signal,const Json& event,double factor=1,Json* onContact=nullptr) const {
        if (!mark.contains("definitionId")) return;
        const auto key=std::to_string(mark.at("definitionId").get<int>());
        if (!definitions_.contains(key)) return;
        auto& spec=definitions_.at(key);
        auto& w=ctx.world;
        const auto target=mark.at("target").get<std::string>();
        const auto source=mark.at("source").get<std::string>();
        const auto instance=std::to_string(mark.at("instance").get<std::int64_t>());
        auto& actor=Unit(w,source);
        const Action origin{source,mark.at("sourceSkill").get<std::int64_t>(),target};
        Json actions=Json::array();
        for (const auto& rule:spec.value("effects",Json::array())) {
            const auto trigger=rule.at("trigger").get<std::string>();
            if (trigger==signal || (signal=="settle" && trigger!="settle" && rule.value("settle",rule.value("periodic",false)))) actions.push_back(rule);
        }
        const bool scripted=spec.contains("program") && spec.at("program").contains("signals");
        auto& data=w.mechanics;
        Json nextState;
        try {
            if (scripted) {
                auto& program=spec.at("program");
                const auto& signals=program.at("signals");
                if (std::find(signals.begin(),signals.end(),signal)!=signals.end()) {
                    packages::Materialize(program);
                    const Json state=data.contains("buffState")?data.at("buffState").value(instance,Json::object()):Json::object();
                    const Json input={{"signal",signal},{"owner",target},{"source",source},{"buff",mark},{"event",event},
                        {"round",w.battle.round},{"factor",factor},{"buffs",Status::View(w,target)}};
                    const auto reply=packages::Execute(program,input,state);
                    if (reply.contains("state")) {
                        nextState=reply.at("state");
                        if (!nextState.is_object() || nextState.dump().size()>16384) throw std::runtime_error("INVALID_BUFF_STATE");
                    }
                    if (reply.contains("ops") && !reply.at("ops").empty()) {
                        if (!reply.at("ops").is_array() || reply.at("ops").size()>32) throw std::runtime_error("INVALID_BUFF_OPS");
                        for (const auto& op:reply.at("ops")) actions.push_back(op);
                    }
                }
            }
            // Freeze per-contact grants before the holder consumes the originating buff.
            Json grants=Json::array();
            if (onContact) {
                Json once=Json::array();
                for (auto op:actions) {
                    if (op.value("target","")!="hitTarget") { once.push_back(op); continue; }
                    if (op.at("op")!="burn" && op.at("op")!="halo") throw std::runtime_error("INVALID_CONTACT_GRANT");
                    const int n=op.at("layers").get<int>();
                    if (n<1 || n>100000) throw std::runtime_error("INVALID_CONTACT_COUNT");
                    grants.push_back({{"op",op.at("op")},{"layers",n},{"on","cast"},{"target","target"}});
                }
                actions=std::move(once);
            }
            if (actions.size()==1 && actions.front().value("op","")=="passBuff") {
                if (signal!="death" || actions.front().at("group")!=mark.at("buffGroup"))
                    throw std::runtime_error("INVALID_PASS_PHASE");
                PassInstance(ctx,mark);
                actions.clear();
            }
            if (!actions.empty()) {
                Recipes batch;

                batch.stat=stat;
                batch.Definitions(definitions_);
                batch.counterPrefix_="buff/"+instance+"/";
                for (auto& rule:actions) {
                    const auto op=rule.at("op").get<std::string>();
                    static const std::set<std::string> allowed={"damage","heal","hpLoss","stableGenesis","shield","buffStacks","addBuff",
                        "grant","cleanse","resource","sturdy","burn","halo","poison","removeBuffs","consumeBuffs","adjustDuration","temporary"};
                    if (!allowed.contains(op) || rule.contains("spend") || rule.contains("passive") || rule.contains("invoke"))
                        throw std::runtime_error("INVALID_BUFF_OPERATION");
                    if (!rule.contains("target")) rule["target"]="target";
                    rule["on"]=signal=="beforeAction"?"beforeAction":"cast";
                    if (op=="damage" || op=="heal" || op=="hpLoss" || op=="stableGenesis") {
                        const double scale=factor*(rule.value("perStack",false)?mark.value("layers",1):1);
                        const double rate=mark.value("buffRate",rule.value("rate",1.0))*scale;
                        double flat=rule.value("flat",0.0)*scale;
                        if (rule.value("snapshot",false)) {
                            flat+=mark.at("snapshotAttack").get<double>()*rate;
                            rule.erase("basis"); rule.erase("formula");rule["rate"]=0;
                        } else rule["rate"]=rate;
                        rule["flat"]=flat;
                        if (op=="damage" && rule.value("periodic",false)) {
                            rule["periodicInstance"]=mark.at("instance");
                            rule["automatic"]=signal!="settle";
                        }
                    }
                }
                batch.Bind(actor.characterId,actions,{});
                const auto run=signal=="beforeAction"?"beforeAction":"cast";
                const double panel=stat?stat(w,actor,"attack"):0;
                World trial=w;
                Events ignored;
                batch.Run(run,{trial,ignored},Unit(trial,source),origin,panel);
                batch.Run(run,ctx,actor,origin,panel);
            }
            if (onContact) for (const auto& grant:grants) onContact->push_back(grant);
            if (!nextState.is_null()) data["buffState"][instance]=nextState;
        } catch (const std::exception& e) {
            ctx.events.push_back({{"type","buffError"},{"instance",mark.at("instance")},{"signal",signal},{"reason",e.what()}});
        }
        if (signal=="remove" && data.contains("buffState")) data.at("buffState").erase(instance);
    }
    void Notify(Context ctx,const std::string& target,const std::string& signal,const Json& event=Json::object(),Json* onContact=nullptr) const {
        if (!ctx.world.mechanics.contains("timed")) return;
        Json snapshot=Json::array();
        for (const auto& m:ctx.world.mechanics.at("timed"))
            if ((m.contains("definitionId") || m.contains("timers")) && m.at("target")==target) snapshot.push_back(m);
        for (const auto& m:snapshot) {
            const auto& active=ctx.world.mechanics.at("timed");
            auto found=std::find_if(active.begin(),active.end(),[&](const Json& item){
                return item.contains("instance") && item.at("instance")==m.at("instance");
            });
            if (found==active.end()) continue;
            const Json current=*found;
            NotifyOne(ctx,current,signal,event,1,onContact);
            Buffs::Tick(ctx,current,signal,event);
        }
    }

    void AmmoEffects(const Json& shot,const std::string& phase,Context ctx,EntityRuntime& owner,const Action& action) const
    {
        Recipes effects;
        effects.stat=stat;
        Json rows=Json::array();
        for (const auto& [type,spent]:shot.at("shots").items()) {
            const auto& ammo=shot.at("stock").at(type);
            for (auto effect:ammo.value(phase,Json::array())) {
                effect["on"]=phase;
                rows.push_back(std::move(effect));
            }
        }
        if (rows.empty()) return;
        effects.Bind(owner.characterId,rows,{});
        effects.Run(phase,ctx,owner,action,stat(ctx.world,owner,"attack"));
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
            if (op=="convert") {
                const auto source=row.at("from").get<std::string>();
                const auto pool=row.value("scope","self")=="team"?owner.team:id;
                if (!data.contains("charges") || !data.at("charges").contains(pool)) continue;
                const auto& bank=data.at("charges").at(pool);
                if (bank.value(source,0)<row.at("cost") || row.at("cap").get<int>()-bank.value(key,0)<row.at("amount")) continue;
            }
            if ((op=="react" || op=="directUse") && row.contains("fee")) {
                if (!data.contains("charges") || !data.at("charges").contains(id) ||
                    data.at("charges").at(id).value(row.at("fee").get<std::string>(),0)<row.value("feeAmount",1)) continue;
            }
            if (row.value("requireSpend",false))
            {
                if (signal=="cast" && action.payload.value("extraAction",false)) continue;
                if (!data.contains("charges") || !data.at("charges").contains(id) ||
                    data.at("charges").at(id).value(row.at("spend").get<std::string>(),0)<=0) continue;
            }
            if ((op=="react" || op=="poison" || op=="resource") && row.contains("chancePermille")) {
                const int odds=row.at("chancePermille").get<int>();
                if (!odds || (odds<1000 && std::uniform_int_distribution<int>(0,999)(w.random)>=odds)) continue;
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
            Action grant{id,row.value("sourceSkill",row.value("passive",action.skill))};
            if (action.actor==id && action.payload.contains("areaDuration") && !row.contains("passive") &&
                (signal=="cast" || signal=="hit" || signal=="beforeHit" || signal=="afterHit" || signal=="afterAction" || signal=="beforeAction"))
                grant.payload["areaDuration"]=action.payload.at("areaDuration");
            std::set<std::string> chosen;
            if (row.contains("rankByBuffs")) {
                const auto& filter=row.at("rankByBuffs");
                const auto side=row.at("target").get<std::string>();
                auto left=filter.at("take").get<std::size_t>();
                std::map<int,std::vector<std::string>,std::greater<int>> scores;
                for (const auto& candidate:w.battle.entities) {
                    if (!Active(candidate) || (side=="enemies" && candidate.team==owner.team) ||
                        (side=="team" && candidate.team!=owner.team)) continue;
                    const int score=Status::Count(Status::View(w,candidate.entityId,filter,id),filter.value("countLayers",false));
                    scores[score].push_back(candidate.entityId);
                }
                for (auto& group:scores) {
                    auto& peers=group.second;
                    if (peers.size()>left) {
                        std::shuffle(peers.begin(),peers.end(),w.random);
                        peers.resize(left);
                    }
                    chosen.insert(peers.begin(),peers.end());
                    left-=peers.size();
                    if (!left) break;
                }
            }
            Json frozen=Json::object();
            if (row.contains("snapshot")) {
                const auto& snapshot=row.at("snapshot");
                for (const auto& [field,spec]:snapshot.items()) {
                    if ((field!="attackFlat" && field!="maxHpFlat") || !spec.is_object() || !spec.contains("basis"))
                        throw std::runtime_error("INVALID_SNAPSHOT");
                    const double amount=Scale(w,owner,owner,spec,0)*spec.at("rate").get<double>();
                    if (!std::isfinite(amount)) throw std::runtime_error("INVALID_SNAPSHOT");
                    frozen[field]=amount;
                }
            }
            if (op=="invoke") {
                Dispatch(row.value("module",""),row.at("method").get<std::string>(),signal,ctx,owner,action,
                    power,chance,outgoing,received,spentKey,damage);
            }
            else if (op=="extraSelection") {
                if (signal=="choiceConfirmed") {
                    if (!data.value("resolvingChoice",false) || data.contains("extraSelection") ||
                        data.contains("turnRequest") || owner.team!="ally" || !Active(owner))
                        throw std::runtime_error("INVALID_TURN_REQUEST");
                    data["turnRequest"]=row;
                    data["turnRequest"]["actor"]=id;
                    continue;
                }
                if (!data.contains("actionArea") || data.at("actionArea").value("side","")!="ally" ||
                    owner.team!="ally" || !Active(owner) || signal!="afterAction" ||
                    data.contains("extraSelection") || data.contains("pendingSelection") ||
                    data.value("selectionRound",-1)==w.battle.round || action.payload.value("extraAction",false)) continue;
                data["pendingSelection"]={{"actor",id},{"ap",row.at("ap")},{"card",row.value("card",0)}};
            }
            else if (op=="lock") ProjectLocks(w,owner,action,false);
            else if (op=="tag") data["actionTags"].push_back(row.at("tag"));
            else if (op=="equalize") data["effectQueue"].push_back({{"owner",id},{"target",id},{"skill",action.skill},{"rule",row}});
            else if (op=="convert") {
                const auto pool=row.value("scope","self")=="team"?owner.team:id;
                const auto from=row.at("from").get<std::string>();
                if (!data.contains("charges") || !data.at("charges").contains(pool)) continue;
                auto& bank=data.at("charges").at(pool);
                const int before=bank.value(from,0),dest=bank.value(key,0),cost=row.at("cost").get<int>(),amount=row.at("amount").get<int>();
                if (before<cost || row.at("cap").get<int>()-dest<amount) continue;
                bank[from]=before-cost;
                bank[key]=dest+amount;
                for (const auto& slot:{from,key})
                    ctx.events.push_back({{"type","resourceChanged"},{"actor",id},{"pool",pool},{"resource",slot},
                        {"before",slot==from?before:dest},{"after",bank.at(slot)}});
            }
            else if (op=="resource")
            {
                const bool team=row.value("scope","self")=="team";
                const int delta=row.at("amount").get<int>();
                if (row.value("target","")=="otherAllies") {
                    for (auto& peer:w.battle.entities) {
                        if (!Active(peer) || peer.team!=owner.team || peer.entityId==id) continue;
                        if (key=="power") {
                            if (peer.powerInfos.contains(1)) ChangeEureka(w,peer,delta,ctx.events,"rule");
                            continue;
                        }
                        if (data.contains("alternateGauge") && data.at("alternateGauge").contains(peer.entityId)) continue;
                        if (Moxie::Blocked(w,peer)) continue;
                        auto& payee=Moxie::Receiver(w,peer);
                        if (Moxie::Blocked(w,payee)) continue;
                        const auto beforeGrant=payee.exPoint;
                        const int limit=data.at("moxieLimits").at(payee.entityId).get<int>();
                        for (int n=0;n<delta;++n) Moxie::Gain(w,peer,limit);
                        ctx.events.push_back({{"type","resourceChanged"},{"actor",payee.entityId},{"resource","gauge"},
                            {"source",id},{"before",beforeGrant},{"after",payee.exPoint},{"reason","grant"},
                            {"overflow",std::max<std::int64_t>(0,beforeGrant+delta-limit)}});
                    }
                    continue;
                }
                auto& original=row.value("target","self")=="target" && !action.target.empty()?Unit(w,action.target):owner;
                const bool steal=key=="gauge" && delta<0 && row.value("steal",false);
                if (steal && (&original==&owner || original.team==owner.team)) continue;
                if (key=="gauge" && delta<0 && &original!=&owner && Buffs::Has(w,original,"GaugeLossImmune")) {
                    ctx.events.push_back({{"type","immune"},{"resource","gauge"},{"source",id},{"target",original.entityId}});
                    continue;
                }
                if (key=="gauge" && delta>0 && Moxie::Blocked(w,original)) continue;
                auto& recipient=key=="gauge" && delta>0?Moxie::Receiver(w,original):original;
                const auto& recipientId=recipient.entityId;
                if (key=="power") { ChangeEureka(w,recipient,delta,ctx.events,"rule"); continue; }
                if (key=="gauge" && delta>0 && Moxie::Blocked(w,recipient)) continue;
                const auto pool=team?recipient.team:recipientId;
                auto& bank=data["charges"][pool];
                if (bank.is_null()) bank=Json::object();
                const int before=key=="gauge"?static_cast<int>(recipient.exPoint):bank.value(key,0);
                const int cap=key=="gauge"?data.at("moxieLimits").at(recipientId).get<int>():row.at("cap").get<int>();
                const auto requested=static_cast<std::int64_t>(before)+delta;
                if (requested<0 && !steal && !row.value("upTo",false)) continue;
                const int after=static_cast<int>(std::clamp<std::int64_t>(requested,0,cap));
                if (delta<0 && before==after) continue;
                if (key=="gauge" && &original!=&recipient && requested>cap && data.contains("bankLimit") &&
                    data.at("bankLimit").contains(recipientId)) {
                    auto& overflow=data["bank"][recipientId];
                    overflow=std::min<std::int64_t>(data.at("bankLimit").at(recipientId).get<int>(),
                        (overflow.is_null()?0:overflow.get<int>())+requested-cap);
                }
                if (key=="gauge") recipient.exPoint=after;
                else bank[key]=after;
                ctx.events.push_back({{"type","resourceChanged"},{"actor",recipientId},{"pool",pool},{"resource",key},
                    {"before",before},{"after",after},{"reason",row.value("reason",delta<0?"reduction":"grant")},
                    {"spent",std::max(0,before-after)},{"overflow",std::max<std::int64_t>(requested-cap,0)}});
                if (steal && before>after) Moxie::Award(w,owner,data.at("moxieLimits").at(id).get<int>(),before-after,ctx.events,"steal");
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
                        (it->at("owner")==id && (it->at("key")==key || (row.contains("objectSlot") && !row.at("objectSlot").empty() && it->value("slot","")==row.at("objectSlot").get<std::string>())))) {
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
                    {"level",row.value("level",1)},{"slot",row.value("objectSlot","")},{"interval",row.value("interval",1)},{"age",0},{"cast",row.value("cast",0)},{"born",w.battle.round}});
                if (op=="field" && row.contains("tiers")) {
                    auto& first=objects.back();
                    first["tiers"]=row.at("tiers");
                    first["meter"]=row.at("meter");
                    first["level"]=1;
                    first["modifiers"]=row.at("tiers").front().at("modifiers");
                    first["left"]=-1;
                }
                ctx.events.push_back({{"type","objectAdded"},{"actor",id},{"resource",key},{"kind",op}});
            }
            else if (op=="sharedStats") {
                data["sharedStats"].push_back(row.at("modifiers"));
            }
            else if (op=="sharedStrike") {
                data["sharedStrikes"].push_back({{"target",row.at("victim")},{"rate",row.at("rate")}});
            }
            else if (op=="delegateRitual") {
                for (const auto& caster:w.battle.entities) {
                    if (!Active(caster) || caster.team!=owner.team || row.at("caster")!=caster.entityId) continue;
                    const auto& spec=data.at("ritualInfo").at(caster.entityId);
                    if (!spec.at("canDelegate").get<bool>()) continue;
                    const int skill=spec.at("skill").get<int>();
                    w.reactions.push_back({caster.entityId,skill,"",true,{{"delegatedRitual",true},{"origin","delegatedRitual"},{"autoTarget",true}}});
                    ctx.events.push_back({{"type","actionQueued"},{"actor",caster.entityId},{"skill",skill},{"extra",false}});
                }
            }
            else if (op=="directUse" || op=="react") {
                const bool finish=row.value("contractFinish",false);
                if (finish && (signal!="allyAction" || action.payload.value("contractSource","")!=id ||
                    !Moxie::Linked(w,action.actor))) continue;
                const auto repeat=row.value("times",1);
                if (repeat<1 || repeat>64 || w.reactions.size()+repeat>64) throw std::runtime_error("ACTION_CHAIN_LIMIT");
                for (int n=0;n<repeat;++n)
                {
                    w.reactions.push_back({id,row.at("cast").get<int>(),row.value("counterTarget",false)?action.actor:row.value("sameTarget",false)?action.target:"",
                    row.value("ultimate",false),{{"extraAction",true},{"autoTarget",true},{"origin",row.value("origin",op=="react"?"followUp":"direct")},
                        {"source",key},{"fee",row.value("fee","")},{"feeAmount",row.value("feeAmount",1)},
                        {"immediateChoice",data.value("resolvingChoice",false) && row.value("immediate",false)},
                        {"ignoreTaunt",row.value("ignoreTaunt",false)},{"contractFinish",finish},{"targetGroup",row.value("targetGroup",0)},{"priority",row.value("priority","")},{"layerKey",row.value("layerKey","")},{"buffId",row.value("buffId",0)},{"priorityMark",row.value("priorityMark",0)}}});
                    ctx.events.push_back({{"type","actionQueued"},{"actor",id},{"skill",row.at("cast")},{"extra",true}});
                }
            }
            else if (op=="passBuff") {
                if (signal!="exit" && signal!="death") throw std::runtime_error("INVALID_PASS_PHASE");
                const auto recipient=row.value("recipient","");
                std::string best;
                double top=-1;
                for (const auto& u:w.battle.entities) {
                    if (u.team!=owner.team || !Active(u) || u.entityId==id || (!recipient.empty() && u.entityId!=recipient)) continue;
                    const double value=stat(w,u,"attack");
                    if (value>top) { top=value; best=u.entityId; }
                }
                if (best.empty() || !data.contains("timed")) continue;
                const int group=row.at("group").get<int>();
                if (group<=0) throw std::runtime_error("INVALID_PASS_GROUP");
                for (auto& m:data.at("timed")) if (m.at("target")==id && m.value("buffGroup",0)==group) {
                    m["target"]=best;
                    ctx.events.push_back({{"type","buffPassed"},{"from",id},{"target",best},{"mark",m}});
                }
            }
            else if (op=="contract") {
                if (signal!="choiceConfirmed" || action.target.empty() || action.target==id ||
                    !Active(owner) || !Active(Unit(w,action.target)) || Unit(w,action.target).team!=owner.team ||
                    Moxie::Linked(w,id) || Moxie::Linked(w,action.target)) throw std::runtime_error("INVALID_CONTRACT");
                data["contracts"][action.target]=id;
                ctx.events.push_back({{"type","contract"},{"actor",id},{"target",action.target}});
            }
            else if (op=="endContract") {
                if (data.contains("contracts")) {
                    auto& links=data.at("contracts");
                    for (auto it=links.begin();it!=links.end();)
                        if (it.key()==id || it.value()==id) it=links.erase(it);else ++it;
                }
            }
            else if (op=="contractRitual") {
                if (signal!="roundStart" || !Moxie::Linked(w,id) || !data.at("contracts").contains(id)) continue;
                const auto& list=data.at("ritualIds").at(id);
                if (list.empty()) continue;
                const int skill=row.value("ritual",list.at(0).get<int>());
                if (std::find(list.begin(),list.end(),skill)==list.end()) throw std::runtime_error("INVALID_CONTRACT_RITUAL");
                const bool special=data.contains("alternateGauge") && data.at("alternateGauge").contains(id);
                const auto costMode=row.value("specialCost","skip");
                if (special && costMode=="skip") continue;
                if (special && costMode!="pay" && costMode!="waive") throw std::runtime_error("INVALID_SPECIAL_COST");
                if (data.contains("contractRound") && data.at("contractRound").value(id,-1)==w.battle.round) continue;
                if (w.reactions.size()>=64) throw std::runtime_error("ACTION_CHAIN_LIMIT");
                data["contractRound"][id]=w.battle.round;
                w.reactions.push_back({id,skill,"",true,{{"extraAction",true},{"autoTarget",true},{"origin","contract"},
                    {"contractSource",data.at("contracts").at(id)},{"waiveCost",!special || costMode=="waive"}}});
                ctx.events.push_back({{"type","actionQueued"},{"actor",id},{"skill",skill},{"extra",true}});
            }
            else if (op=="choice") {
                if (row.value("layout","")=="turnButton" && data.contains("extraSelection")) continue;
                const auto choiceKey=id+"/"+row.at("key").get<std::string>();
                Json spec=row;
                spec["owner"]=id;
                spec["id"]=choiceKey;
                spec["issuedRound"]=w.battle.round;
                if (row.value("layout","")=="turnButton") {
                    if (row.value("required",false) || row.value("repeatable",false) || row.contains("targets") ||
                        row.at("options").size()!=1 || row.at("total")!=1) throw std::runtime_error("INVALID_TURN_BUTTON");
                    spec["expireRound"]=true;
                }
                std::set<std::string> keys;
                int capacity=0;
                for (const auto& option:row.at("options")) {
                    if (!keys.insert(option.at("id").get<std::string>()).second || keys.size()>32 ||
                        !option.at("limit").is_number_integer() || option.at("limit")<1 || option.at("limit")>100)
                        throw std::runtime_error("INVALID_CHOICE");
                    capacity+=option.at("limit").get<int>();
                }
                if (!row.at("options").is_array() || !row.at("total").is_number_integer() ||
                    row.at("total")<1 || row.at("total")>capacity) throw std::runtime_error("INVALID_CHOICE");
                const bool required=row.value("required",false);
                if (required && (owner.team!="ally" || !Active(owner) || row.value("repeatable",false)))
                    throw std::runtime_error("INVALID_REQUIRED_CHOICE");
                if (required || data.contains("requiredChoices")) {
                    auto& queue=data["requiredChoices"];
                    if (queue.is_null()) queue=Json::array();
                    const auto existing=std::find(queue.begin(),queue.end(),choiceKey);
                    if (existing==queue.end()) {
                        if (required) queue.push_back(choiceKey);
                    } else if (!required) throw std::runtime_error("REQUIRED_CHOICE_CONFLICT");
                }
                data["choices"][choiceKey]=spec;
            }
            else if (op=="replay") {
                if (signal!="beforeSelect") throw std::runtime_error("INVALID_REPLAY_PHASE");
                int left=row.value("count",2);
                if (data.contains("history")) for (const auto& record:data.at("history")) {
                    if (left<=0) break;
                    if (record.at("round")!=w.battle.round-1 || record.at("extra")==true ||
                        record.at("ultimate")==true || record.at("played")!=true ||
                        Unit(w,record.at("owner").get<std::string>()).team!=owner.team) continue;
                    data["openingReplay"].push_back(record);
                    --left;
                }
            }
            else if (op=="discardSkills") {
                const auto& ids=row.at("skills");
                Json removed=Json::array();
                std::erase_if(w.battle.hand,[&](const auto& card){
                    if (card.uid!=id || std::find(ids.begin(),ids.end(),card.skillId)==ids.end()) return false;
                    removed.push_back({{"skill",card.skillId},{"rank",ranks_.at(card.skillId)}});
                    return true;
                });
                if (!removed.empty()) ctx.events.push_back({{"type","handDiscarded"},{"actor",id},{"cards",removed}});
            }
            else if (op=="forceAdvantage") {
                if (signal!="cast") throw std::runtime_error("INVALID_ADVANTAGE_PHASE");
                data["forceAdvantage"]=id;
            }
            else if (op=="focusAilments") {
                const auto dest=row.value("entityId",action.target);
                for (const auto& unit:w.battle.entities)
                    if (unit.entityId==dest && unit.team!=owner.team && Active(unit))
                        Focus(ctx,unit);
            }
            else if (op=="upgradeHand") {
                if (signal!="beforeSelect" || !upgradeHand) throw std::runtime_error("INVALID_HAND_PHASE");
                upgradeHand(w,owner,ctx.events,row);
            }
            else if (op=="editHand") {
                if (signal!="beforeSelect") throw std::runtime_error("INVALID_HAND_PHASE");
                int left=row.value("count",1);
                for (auto& card:w.battle.hand) if (left>0 && card.uid==id && card.skillId==row.at("fromSkill")) {
                    --left;
                    card.skillId=row.value("card",card.skillId);
                    card.stockRoot=row.value("consumeStock",false)?static_cast<int>(card.skillId):0;
                card.ignoreHandLimit=row.value("ignoreHandLimit",card.ignoreHandLimit);
                    card.unnamedLocked=row.value("locked",card.unnamedLocked);
                    if (row.value("freeAP",false)) card.extraInfos.push_back(enum_value::kExtraNotUseActPoint);
                }
            }
            else if (op=="enchant") {
                for (auto& card:w.battle.hand) if (card.uid==id && (!row.contains("card") || row.at("card")==card.skillId)) {
                    const int tag=row.at("enchant").get<int>();
                    if (std::find(card.enchants.begin(),card.enchants.end(),tag)==card.enchants.end()) card.enchants.push_back(tag);
                }
            }
            else if (op=="layerLimit") {
                for (const auto& unit:w.battle.entities) {
                    if (row.value("target","self")=="enemies"?unit.team==owner.team:unit.entityId!=id) continue;
                    auto& limit=data["layerLimits"][unit.entityId][key];
                    limit=std::min(1000,(limit.is_null()?30:limit.get<int>())+row.at("bonus").get<int>());
                }
            }
            else if (op=="bloodGain") {
                if (owner.team!="ally" || data.value("mode","")!="blood") continue;
                const int old=data.value("bloodEarned",0);
                const int gain=row.at("amount").get<int>();
                if (old>2147483647-gain) throw std::runtime_error("BLOOD_LIMIT");
                data["bloodEarned"]=old+gain;
                ctx.events.push_back({{"type","bloodGained"},{"actor",id},{"before",old},{"after",old+gain},{"added",gain},{"reason","direct"}});
            }
            else if (op=="transfer") {
                const auto source=row.at("from").get<std::string>();
                const bool deposit=row.at("direction")=="deposit";
                const auto& fromPool=deposit?id:owner.team;
                const auto& toPool=deposit?owner.team:id;
                auto& banks=data["charges"];
                if (!banks.contains(fromPool)) continue;
                const int stock=banks.at(fromPool).value(source,0);
                const int before=banks.contains(toPool)?banks.at(toPool).value(key,0):0;
                const int requested=row.at("amount").get<int>();
                const int moved=std::min({stock,requested,row.at("cap").get<int>()-before});
                if (moved<=0 || (moved<requested && row.value("exact",false))) continue;
                banks[fromPool][source]=stock-moved;
                banks[toPool][key]=before+moved;
                ctx.events.push_back({{"type","transfer"},{"actor",id},{"resource",key},{"from",source},
                    {"direction",row.at("direction")},{"requested",requested},{"added",moved},{"before",before},
                    {"after",before+moved},{"remaining",stock-moved}});
            }
            else if (op=="eye") {
                if (owner.team!="ally" || data.value("mode","")!="eye") continue;
                const int before=data.value("eye",0);
                const int after=std::clamp(before+row.at("amount").get<int>(),0,15);
                if (before==after) continue;
                data["eye"]=after;
                ctx.events.push_back({{"type","resourceChanged"},{"actor",id},{"resource","eye"},{"before",before},{"after",after}});
            }
            else if (op=="samplePositions") {
                const int capacity=owner.team=="ally"?w.allyCapacity:w.enemyCapacity;
                std::vector<int> slots;
                for (int pos=1;pos<=capacity;++pos)
                    if (!row.value("excludeSelf",false) || pos!=owner.position) slots.push_back(pos);
                std::shuffle(slots.begin(),slots.end(),w.random);
                if (slots.size()>row.at("count").get<size_t>()) slots.resize(row.at("count").get<size_t>());
                ctx.events.push_back({{"type","positionsSampled"},{"actor",id},{"positions",slots}});
            }
            else if (op=="noteWeight" || op=="improvise") Inspiration::Apply(ctx,owner,row);
            else if (op=="eurekaLimit") Power::Limit(ctx,owner,row.at("bonus").get<int>());
            else if (op=="appendAction") {
                ctx.events.push_back({{"type","committedTail"},{"actor",id},{"skill",row.at("cast")},
                    {"extra",true},{"priorityMark",row.value("priorityMark",0)}});
            }
            else if (op=="shareDamage") {
                ctx.events.push_back({{"type","shareRequest"},{"actor",id},{"ratio",row.at("ratio")}});
            }
            else if (op=="skipHit") {
                if (id==action.target) ctx.events.push_back({{"type","hitSkipped"},{"actor",action.actor},
                    {"target",id},{"skill",action.skill}});
            }
            else if (op=="groupLimit") data["groupLimits"][id]=row.at("count");
            else if (op=="segment") {
                auto& list=data["segments"][id];
                if (list.size()>=32) throw std::runtime_error("SEGMENT_LIMIT");
                list.push_back(row);
            }
            else if (op=="scaleHit") {
                const auto part=row.value("part","primary");
                if (part!="additional") data["hitBasis"][id]["primary"]=row;
                if (part!="primary") data["hitBasis"][id]["additional"]=row;
            }
            else if (op=="enablePoisonCrit") data["poisonCritProviders"][id]=true;
            else if (op=="primaryHit") {
                auto& mod=data["primaryHit"];
                if (mod.is_null()) mod=Json::object();
                mod["rate"]=mod.value("rate",0.)+row.value("rate",0.);
                mod["bonus"]=mod.value("bonus",0.)+row.value("bonus",0.);
                mod["powerFactor"]=mod.value("powerFactor",1.)*row.value("powerFactor",1.);
            }
            else if (op=="hitPower") data["hitPower"]=data.value("hitPower",0.0)+row.at("amount").get<double>();
            else if (op=="fieldPolicy") {
                if (data.contains("circle") && data.at("circle").at("source")==id &&
                    action.payload.value("placedCircle",0)==data.at("circle").at("id"))
                    data["circle"]["policy"]=row.at("policy");
            }
            else if (op=="fieldDuration") {
                if (data.contains("circle") && data.at("circle").at("source")==id &&
                    action.payload.value("placedCircle",0)==data.at("circle").at("id")) {
                    data["circle"]["left"]=row.at("turns");
                    ctx.events.push_back({{"type","fieldDuration"},{"field",data.at("circle")}});
                }
            }
            else if (op=="modifyHit") {
                const auto part=row.value("part","primary");
                if (part=="primary" || part=="both") data["hitScale"]=data.value("hitScale",1.0)*row.at("factor").get<double>();
                if (part=="additional" || part=="both") data["additionalScale"]=data.value("additionalScale",1.0)*row.at("factor").get<double>();
            }
            else if (op=="nextAP")
            {
                auto& pending=data["nextAP"][id];
                pending=(pending.is_null()?0:pending.get<int>())+row.at("amount").get<int>();
            }
            else if (op=="shield" && row.value("shared",false)) {
                const double lost=damage?damage->hpLoss:0;
                const auto value=(Scale(w,owner,owner,row,power,lost)*row.value("rate",1.0)+row.value("flat",0.0))*std::max(0.0,1+outgoing);
                auto spec=row;
                if (row.contains("poolCapBasis")) spec["poolCap"]=row.at("poolCap").get<double>()*
                    Basis(w,owner,owner,row,row.at("poolCapBasis").get<std::string>(),lost);
                if (value>0 && spec.at("poolCap")>0) Shields::Shared(ctx,grant,owner,spec,value);
            }
            else if (op=="bank") data["bankLimit"][id]=row.at("cap");
            else if (op=="gain") Moxie::Award(w,owner,row.at("limit").get<int>(),1,ctx.events,"rule");
            else if (op=="restore") Moxie::Restore(ctx,owner,row.at("limit").get<int>());
            else if (op=="refill") data["charges"][id][key]=row.at("amount");
            else if (op=="copy" || op=="create")
            {
                CardState card;
                if (copied)
                {
                    card=*copied;
                    if (row.value("keepBranch",false) && data.contains("actionArea") && row.value("select","")!="ordinary" &&
                        (row.contains("offset") || row.value("select","")=="area")) {
                        const auto& area=data.at("actionArea");
                        const auto slot=row.contains("offset")?area.at("cursor").get<int>()+row.at("offset").get<int>():row.at("index").get<int>();
                        if (area.contains("actions") && slot>=0 && static_cast<std::size_t>(slot)<area.at("actions").size())
                            card.skillId=area.at("actions").at(slot).at("skill").get<int>();
                    }
                    if (!row.value("keepEnchants",true)) card.enchants.clear();
                    if (!row.value("keepEnergy",true)) card.energy=0;
                    if (!row.value("keepExtras",true)) card.extraInfos.clear();
                }
                else { card.uid=id; card.skillId=row.at("card").get<int>(); }
                card.stockRoot=row.value("consumeStock",false)?static_cast<int>(card.skillId):0;
                card.ignoreHandLimit=row.value("ignoreHandLimit",card.ignoreHandLimit);
                card.unnamedLocked=row.value("locked",card.unnamedLocked);
                if (row.value("freeAP",false)) card.extraInfos.push_back(enum_value::kExtraNotUseActPoint);
                card.tempCard=row.value("temporary",card.tempCard);
                if (row.contains("enchant")) card.enchants={row.at("enchant").get<int>()};
                const int copies=row.value("copies",1);
                const bool instant=row.value("immediate",false) && data.value("resolvingChoice",false);
                auto& destination=instant?w.battle.hand:w.nextHand;
                if (copies<1 || copies>64 || destination.size()+copies>128) throw std::runtime_error("CARD_QUEUE_LIMIT");
                for (int n=0;n<copies;++n) destination.push_back(card);
                ctx.events.push_back({{"type",instant?"cardsGranted":"cardsPrepared"},{"actor",id},{"skill",card.skillId},{"count",copies}});
            }
            else for (auto& target:w.battle.entities)
            {
                if ((op=="grant" || op=="addBuff") && row.contains("entityId") && row.at("entityId")!=target.entityId) continue;
                if (row.contains("rankByBuffs") && !chosen.contains(target.entityId)) continue;
                const auto side=row.value("target","self");
                if (op=="heal" && (side=="lowestHp" || side=="lowestHpRatio")) {
                    if (target.entityId!=id) continue; // defer selection until the queued heal resolves
                }
                else if ((signal=="hit" && side!="selfOnly" && !row.value("spread",false)) || side=="target")
                {
                    if (target.entityId!=action.target) continue;
                }
                else if (!Active(target) || (side=="team"?target.team!=owner.team:
                    side=="enemies"?target.team==owner.team:side=="all"?false:
                    side=="actor"?target.entityId!=action.actor:target.entityId!=id)) continue;
                if (row.value("excludePrimary",false) && target.entityId==action.target) continue;
                if (row.contains("targetFamily") && data.value("damageFamilies",Json::object()).value(target.entityId,0)!=row.at("targetFamily")) continue;
                const auto& to=target.entityId;
                if (row.contains("minPoison") || row.contains("maxPoison")) {
                    const auto count=Status::View(w,to,{{"tags",Json::array({"poison"})}}).size();
                    if (count<row.value("minPoison",std::size_t{0}) || count>row.value("maxPoison",std::size_t{100000})) continue;
                }
                if (op=="buffStacks") { EditStacks(ctx,grant,owner,target,row,power); continue; }
                if (op=="addBuff") {
                    for (int n=0;n<row.value("applications",1);++n) AddDefinition(ctx,grant,owner,target,row,row.at("buffId").get<int>(),power);
                    continue;
                }
                if (op=="settleBuffs" || op=="removeBuffs" || op=="consumeBuffs" || op=="convertBuffs" || op=="copyBuffs") {
                    SelectBuffs(ctx,grant,owner,target,row,op,power);
                    continue;
                }
                if (op=="poison") {
                    Poison::Apply(ctx,grant,target,row,stat?stat(w,owner,"attack"):power);
                    continue;
                }
                if (op=="settleDot") {
                    Json query={{"tags",Json::array({row.at("resource")})},{"mine",row.value("mine",false)},
                        {"factor",row.at("rate").get<double>()/(row.at("resource")=="poison"?1.0:.04)},
                        {"consume",row.value("consume",false)}};
                    if (row.contains("layers")) query["limit"]=row.at("layers");
                    SelectBuffs(ctx,grant,owner,target,query,"settleBuffs",power);
                    continue;
                }
                if (op=="convertPoison" || op=="lockPoison") {
                    Poison::Select(ctx,grant,target,row);
                    continue;
                }
                if (op=="temporary") {
                    if (row.contains("entityId") && row.at("entityId")!=to) continue;
                    if (signal=="beforeHit" && to!=action.actor && to!=action.target) continue;
                    auto& mods=data[signal=="beforeHit"?"hitAttributes":"actionAttributes"][to];
                    if (mods.is_null()) mods=Json::object();
                    for (const auto& [attribute,val]:row.at("modifiers").items()) mods[attribute]=mods.value(attribute,0.0)+val.get<double>();
                }
                if (op=="move" && Active(target)) {
                    if (row.contains("entityId") && row.at("entityId")!=to) continue;
                    const auto originSlot=target.position;
                    const int dest=row.at("position").get<int>();
                    if (dest>(target.team=="ally"?w.allyCapacity:w.enemyCapacity) || dest==target.position) continue;
                    auto slot=std::find_if(w.battle.entities.begin(),w.battle.entities.end(),[&](const auto& u){
                        return u.inList && u.listType=="normal" && u.team==target.team && u.position==dest;
                    });
                    if (slot==w.battle.entities.end()) {
                        target.position=dest;
                        ctx.events.push_back({{"type","positionMove"},{"from",originSlot},{"actor",to},{"position",dest}});
                    } else if (Active(*slot) && row.value("swap",true)) {
                        auto& other=*slot;
                        std::swap(target.position,other.position);
                        ctx.events.push_back({{"type","positionSwap"},{"from",originSlot},{"actor",to},{"other",other.entityId},{"position",target.position}});
                    }
                }
                if (op=="consume" && data.contains("timed")) {
                    auto& marks=data.at("timed");
                    int left=row.value("layers",1);
                    for (auto it=marks.begin();it!=marks.end() && left>0;) {
                        if (it->at("target")!=to || !it->value("dispellable",true) ||
                            (row.contains("group") && it->value("buffGroup",0)!=row.at("group")) ||
                            (row.contains("typeId") && it->value("typeId",Json())!=row.at("typeId")) ||
                            (row.contains("buffId") && it->at("id")!=row.at("buffId")) ||
                            (row.contains("category") && it->value("category","")!=row.at("category").get<std::string>()) ||
                            (row.value("mine",false) && it->value("source","")!=id)) { ++it; continue; }
                        const int available=it->value("layers",1);
                        if (left<available) { Buffs::Layers(ctx,*it,available-left); break; }
                        ctx.events.push_back({{"type","consumed"},{"source",id},{"target",to},{"mark",*it}});
                        it=marks.erase(it);
                        left-=available;
                    }
                }
                if (op=="pool") {
                    auto pool=row.at("candidates");
                    const auto excluded=row.value("exclude",std::set<int>{});
                    for (auto it=pool.begin();it!=pool.end();) {
                        const int buff=it->at("buff").at("id").get<int>();
                        bool skip=excluded.contains(buff);
                        if (row.value("excludeActive",false) && data.contains("timed"))
                            for (const auto& m:data.at("timed")) if (m.at("target")==to && m.at("id")==buff) skip=true;
                        if (skip) it=pool.erase(it); else ++it;
                    }
                    for (int i=0;i<row.value("count",1) && !pool.empty();++i) {
                        int sum=0;
                        for (const auto& item:pool) sum+=item.value("weight",1);
                        int roll=std::uniform_int_distribution<int>(1,sum)(w.random);
                        std::size_t n=0;
                        while ((roll-=pool.at(n).value("weight",1))>0) ++n;
                        const Json buff=pool.at(n).at("buff");
                        Buffs::Apply(ctx,grant,target,buff);
                        ctx.events.push_back({{"type","poolDraw"},{"skill",action.skill},{"actor",id},{"target",to},{"buff",buff.at("id")}});
                        if (!row.value("repeat",false))
                            for (auto it=pool.begin();it!=pool.end();) {
                                if (it->at("buff").at("id")==buff.at("id")) it=pool.erase(it); else ++it;
                            }
                    }
                }
                if (op=="adjustDuration" && data.contains("timed")) {
                    std::vector<std::int64_t> matches;
                    for (const auto& m:data.at("timed")) {
                        if (!Status::Match(m,row,id) || m.at("target")!=to || !m.contains("instance") || m.value("left",0)<=0 ||
                            (row.contains("instance") && m.at("instance")!=row.at("instance")) ||
                            (row.contains("buffId") && m.at("id")!=row.at("buffId")) ||
                            (row.contains("group") && m.value("buffGroup",0)!=row.at("group")) ||
                            (row.value("mine",false) && m.value("source","")!=id)) continue;
                        matches.push_back(m.at("instance").get<std::int64_t>());
                    }
                    for (auto instance:matches) Buffs::Adjust(ctx,instance,row.at("delta").get<int>());
                }
                if (op=="burn" || op=="halo") {
                    const int requested=row.at("layers").get<int>();
                    const double panel=power!=0 || !stat?power:stat(w,owner,"attack");
                    const int added=LayeredDot::Apply(w,grant,target,panel,requested,op=="halo",row.value("allowAtThreshold",false));
                    if (added<0) {
                        ctx.events.push_back({{"type","layersRejected"},{"actor",id},{"target",to},{"resource",op},
                            {"skill",grant.skill},{"requested",requested},{"reason",requested<=0?"invalidAmount":"multiTargetThreshold"}});
                        continue;
                    }
                    if (Enabled(data,Glow::Id)) Glow::Observe(w,owner,target,requested);
                    ctx.events.push_back({{"type","layersApplied"},{"actor",id},{"target",to},{"resource",op},
                        {"skill",grant.skill},{"requested",requested},{"added",added},{"reason",added?"":"cap"},{"overflow",requested-added},
                        {"total",data.at(op).at(to).at("layers")},{"attack",panel},{"extra",action.payload.value("extraAction",false)}});
                }
                if ((op=="cleanse" || spent) && row.contains("categories"))
                {
                    const auto types=row.at("categories").get<std::set<std::string>>();
                    if (Buffs::PurifyKinds(ctx,to,id,row.value("kinds",1),types) && op=="cleanse") continue;
                }
                if (row.contains("buff")) {
                    auto mark=row.contains("selectedBuff") && to==action.target?row.at("selectedBuff"):row.at("buff");
                    if (!frozen.empty()) {
                        for (const auto& [field,value]:frozen.items()) mark["modifiers"][field]=value;
                        mark["renewSnapshot"]=true;
                    }
                    const bool transfer=row.value("transferAttack",false);
                    if (transfer && (!stat || mark.value("stacking","replace")!="replace" || !mark.value("negative",false)))
                        throw std::runtime_error("INVALID_ATTACK_TRANSFER");
                    const auto last=data.value("nextBuffInstance",0LL);
                    Buffs::Apply(ctx,grant,target,mark);
                    if (transfer && data.value("nextBuffInstance",0LL)>last) {
                        auto& applied=data.at("timed").back();
                        const auto mods=applied.at("modifiers");
                        const double after=stat(w,target,"attack");
                        applied["modifiers"]=Json::object();
                        const double before=stat(w,target,"attack");
                        applied["modifiers"]=mods;
                        applied["transferredAttack"]=std::max(0.0,before-after);
                    }
                    Buffs::SyncHealth(w);
                }
                if (op=="stripShield") {
                    SelectBuffs(ctx,grant,owner,target,{{"tags",Json::array({"shield"})}},"removeBuffs",power);
                }
                if (op=="ammo") Armament::Apply(ctx,id,to,row);
                if (op=="sturdy") {
                    auto& stock=data["sturdy"][to];
                    const int count=stock.is_null()?0:stock.get<int>();
                    stock=std::min(1000000,count+row.at("amount").get<int>());
                    ctx.events.push_back({{"type","sturdy"},{"actor",id},{"target",to},{"total",stock}});
                }
                if (op=="stableGenesis" || op=="heal" || op=="damage" || op=="hpLoss" || op=="lifesteal")
                    data[signal=="afterPayment"?"paymentLosses":"effectQueue"].push_back({{"owner",id},{"target",to},{"skill",action.skill},{"rule",row},
                        {"lost",damage?damage->hpLoss:0.0}});
                if (op!="shield") continue;
                const double lost=damage?damage->hpLoss:0;
                const double input=Scale(w,owner,target,row,power,lost);
                const double cap=row.contains("ceilingBasis")?Basis(w,owner,target,row,row.at("ceilingBasis").get<std::string>(),lost):input;
                const double factor=row.value("rate",1.0)+(spent?chance*row.value("critScale",0.0):0);
                const double base=factor*input+row.value("flat",0.0);
                const auto bonus=std::max(0.0,1+outgoing);
                const auto incoming=std::max(0.0,1+(received?received(to):0));
                const auto amount=base*bonus*incoming;
                if (amount<=0 || cap<=0) continue;
                Shields::Grant(ctx,grant,target,row.at("id").get<int>(),row.at("group").get<int>(),
                    row.at("turns").get<int>(),amount,row.contains("ceiling")?cap*row.at("ceiling").get<double>():1e100,
                    row.value("reduction",0.0),row.value("stack","sum"),row.value("refreshDuration",true),row.value("dispellable",true));
                ctx.events.back()["calculation"]={{"input",input},{"rate",factor},{"base",base},{"shield",bonus},{"received",incoming},{"amount",amount}};
            }
        }
        if (ran) Buffs::SyncHealth(w);
        if (!counterPrefix_.empty()) return ran;
        // Dispatch once for the entity whose signal is being processed, never per provider.
        if (!shared_.empty() && owner.team=="ally" && data.contains("moduleOrder"))
            for (const auto& mod:data.at("moduleOrder")) {
                const auto key=mod.get<std::string>();
                if (shared_.contains(key))
                    ran=Dispatch(key,"",signal,ctx,owner,action,power,chance,outgoing,received,spentKey,damage) || ran;
            }
        if (programs_.contains("equipment/"+owner.entityId))
            ran=Dispatch("","",signal,ctx,owner,action,power,chance,outgoing,received,spentKey,damage,true) || ran;
        if (programs_.contains("unit/"+owner.characterId))
            ran=Dispatch("","",signal,ctx,owner,action,power,chance,outgoing,received,spentKey,damage) || ran;
        return ran;
    }

private:
    bool Dispatch(const std::string& module,const std::string& method,const std::string& signal,Context ctx,
                  EntityRuntime& owner,const Action& action,double power,double chance,double outgoing,
                  const std::function<double(const std::string&)>& received,const std::string& spentKey,
                  const DamageResult* damage,bool equipment=false) const
    {
        auto& w=ctx.world;
        auto& data=w.mechanics;
        const bool shared=!module.empty();
        if (shared && (owner.team!="ally" || !shared_.contains(module) || !data.contains("teamModules") ||
                       !data.at("teamModules").contains(module))) return false;
        const auto cacheKey=equipment?"equipment/"+owner.entityId:shared?module:"unit/"+owner.characterId;
        const auto key=equipment?cacheKey:shared?"shared/"+module:"entity/"+owner.entityId;
        if (data.contains("scriptFaults") && data.at("scriptFaults").contains(key)) return false;
        try {
            Json rows=Json::array();
            if (shared) {
                const auto& spec=shared_.at(module);
                if (method.empty()) for (const auto& row:spec.at("rules"))
                    if (row.at("on")==signal) rows.push_back(row);
                if (spec.contains("program") && !programs_.contains(cacheKey)) programs_[cacheKey]=spec.at("program");
            }
            Json payment;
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
                for (const auto* keyName:{"requested","added","overflow","total","before","after","delta","targetCount","hitFamily","spent","rank","baseRank","effectiveRank","ritualSpent"})
                    if (action.payload.contains(keyName) && action.payload.at(keyName).is_number())
                        context[keyName]=action.payload.at(keyName);
                for (const auto* attackField:{"attackPhase","attackPrimary","phaseIndex","hitIndex","attackTargets","hitCount","segmentId"})
                    if (action.payload.contains(attackField)) context[attackField]=action.payload.at(attackField);
                for (const auto* keyName:{"pool","used","roundPool","dealPool","extraNotes","improvBonus"})
                    context[keyName]=data.value(keyName,0.);
                if (action.payload.contains("sharedFrom")) context["sharedFrom"]=action.payload.at("sharedFrom");
                if (signal=="shareIncoming") context["incoming"]=action.payload.at("incoming");
                if (signal=="beforeReceiveHit" || signal=="beforeHit" || signal=="shareIncoming" || damage)
                    context["sourceType"]=action.payload.value("sourceType",damage?damage->kind:std::string("skill"));
                if (signal=="afterAction") context["removedCards"]=action.payload.value("removedCards",Json::array());
                context["replayed"]=action.payload.value("replayed",false);
                context["capacity"]=owner.team=="ally"?w.allyCapacity:w.enemyCapacity;
                if (signal=="positionChanged") context["movement"]=action.payload.at("movement");
                if (signal=="positionsSampled") context["positions"]=action.payload.at("positions");
                if (signal=="choiceConfirmed") context["choice"]=action.payload.at("choice");
                if (signal=="activeLoss") context["loss"]=action.payload.at("loss");
                if (signal=="allyDebuffApplied") context["application"]=action.payload.at("application");
                if (signal=="receivedHeal") context["healing"]=action.payload.at("healing");
                context["gaugeType"]=action.payload.value("gaugeType","");
                context["reason"]=action.payload.value("reason","");
                if (signal=="transfer" || signal=="allyTransfer") {
                    context["direction"]=action.payload.at("direction");
                    context["from"]=action.payload.at("from");
                    context["remaining"]=action.payload.at("remaining");
                }
                if (damage && action.payload.contains("shields")) context["shields"]=action.payload.at("shields");
                if (damage && action.payload.contains("segmentId")) context["segmentId"]=action.payload.at("segmentId");
                context["poisonCounts"]=Json::object();
                if (data.contains("timed")) for (const auto& mark:data.at("timed")) if (Status::Has(mark,"poison")) {
                    auto& counts=context["poisonCounts"];
                    const auto victim=mark.at("target").get<std::string>();
                    counts[victim]=counts.value(victim,0)+1;
                }
                context["buffs"]=Status::View(w);
                context["ammo"]=Armament::Stock(w,owner.entityId);
                if (data.contains("shot") && data.at("shot").at("actor")==action.actor) context["shot"]=data.at("shot");
                context["eye"]=data.value("eye",0);
                if (data.contains("history")) {
                    context["history"]=Json::array();
                    for (const auto& entry:data.at("history"))
                        if (entry.at("round")==w.battle.round) context["history"].push_back(entry);
                }
                context["glow"]=data.value("glow",0.0);
                context["bloodEarned"]=data.value("bloodEarned",0);
                for (const auto* field:{"handPosition","sharedHit","replayed","delegatedRitual"})
                    if (action.payload.contains(field)) context[field]=action.payload.at(field);
                if (data.contains("targetShapes") && data.at("targetShapes").contains(std::to_string(action.skill)))
                    context["targetShape"]=data.at("targetShapes").at(std::to_string(action.skill));
                if (action.played) {
                    context["original"]=action.played->skillId;
                    context["enchants"]=action.played->enchants;
                }
                if (shared) context["provider"]=data.at("extensionSource").at(module);
                if (damage) context["damage"]={{"amount",damage->amount},{"lost",damage->hpLoss},{"absorbed",damage->absorbed},
                    {"critical",damage->critical},{"kind",damage->kind},{"category",damage->category}};
                for (const auto& u:w.battle.entities)
                    context["units"].push_back({{"panel",panelSnapshot?panelSnapshot(w,u):Json::object()},{"id",u.entityId},{"team",u.team},{"position",u.position},{"active",Active(u)},
                        {"boss",data.contains("bosses") && data.at("bosses").value(u.entityId,false)},
                        {"variants",data.contains("portraySkills") && data.at("portraySkills").contains(u.characterId)?
                            data.at("portraySkills").at(u.characterId).value("variants",Json::object()):Json::object()},
                        {"psychubeBase",data.value("psychubeBase",Json::object()).value(u.entityId,Json::object())},
                        {"psychubeBonus",data.contains("psychubeBonus") && data.at("psychubeBonus").contains(u.entityId)
                            ? data.at("psychubeBonus").at(u.entityId) : Json::object()},
                        {"ritualInfo",data.contains("ritualInfo")?data.at("ritualInfo").value(u.entityId,Json::object()):Json::object()},{"career",u.career},{"rituals",data.contains("ritualIds")?data.at("ritualIds").value(u.entityId,Json::array()):Json::array()},
                        {"crit",stat?stat(w,u,"crit"):0},{"critDamage",stat?stat(w,u,"critDamage"):1},
                        {"attack",stat?stat(w,u,"attack"):0},{"defense",stat?stat(w,u,"defense"):0},{"mdefense",stat?stat(w,u,"mdefense"):0},
                        {"damageFamily",data.value("damageFamilies",Json::object()).value(u.entityId,0)},
                        {"burn",data.contains("burn") && data.at("burn").contains(u.entityId)?data.at("burn").at(u.entityId).value("layers",0):0},
                        {"halo",data.contains("halo") && data.at("halo").contains(u.entityId)?data.at("halo").at(u.entityId).value("layers",0):0},
                        {"hp",u.currentHp},{"maxHp",u.maxHp},{"shield",u.shieldValue},{"gauge",u.exPoint},{"power",Eureka(u)},{"eurekaLimit",u.powerInfos.contains(1)?u.powerInfos.at(1).max:0}});
                for (const auto& card:w.battle.hand)
                    context["hand"].push_back({{"actor",card.uid},{"skill",card.skillId},{"energy",card.energy},{"extraInfos",card.extraInfos},{"ignoreHandLimit",card.ignoreHandLimit}});
                for (const auto* field:{"deck","circle","contracts","charges","timed","actionArea","objects","extraSelection","moxieLimits","layerLimits"})
                    if (data.contains(field)) context[field]=data.at(field);
                if (data.contains("payments") && data.at("payments").contains(key)) context["lastPayment"]=data.at("payments").at(key);
                if (equipment) {
                    context["psychube"]=data.at("psychubes").at(owner.entityId);
                    context["bonus"]=data.at("psychubeBonus").at(owner.entityId);
                    context["base"]=data.at("psychubeBase").at(owner.entityId);
                }
                const auto result=packages::Execute(program,context,state);
                if (result.contains("payment")) {
                    const auto& spec=result.at("payment");
                    const auto resource=spec.at("resource").get<std::string>();
                    if (resource.empty() || resource=="gauge" || resource=="power" ||
                        !spec.at("amount").is_number_integer() || spec.at("amount")<1 || spec.at("amount")>2147483647)
                        throw std::runtime_error("INVALID_TEAM_PAYMENT");
                    const int cost=spec.at("amount").get<int>();
                    const int balance=data.contains("charges") && data.at("charges").contains(owner.team)?
                        data.at("charges").at(owner.team).value(resource,0):0;
                    payment={{"type","teamPayment"},{"actor",owner.entityId},{"pool",owner.team},{"key",key},
                        {"resource",resource},{"amount",cost},{"before",balance},{"ok",balance>=cost},
                        {"after",balance>=cost?balance-cost:balance},{"request",spec.value("request","")}};
                    if (balance<cost) {
                        data["payments"][key]=payment;
                        ctx.events.push_back(payment);
                        return false;
                    }
                }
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
            const auto debit=[&](World& dest) {
                if (!payment.is_null()) dest.mechanics["charges"][owner.team][payment.at("resource").get<std::string>()]=payment.at("after");
            };
            bool ran=false;
            if (!rows.empty()) {
                Recipes batch;
                batch.counterPrefix_=key+"/"+signal+"/";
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
                for (const auto& row:rows) if (row.at("op")=="discardSkills") { batch.ranks_=ranks_; break; }
                batch.stat=stat;
                batch.Definitions(definitions_);
                batch.Bind(owner.characterId,rows,{});
                // Validate the complete set on a disposable copy before touching the live world.
                World trial=w;
                debit(trial);
                Events ignored;
                const bool applied=batch.Run(signal,{trial,ignored},Unit(trial,owner.entityId),action,power,chance,outgoing,received,spentKey,damage);
                if (!applied && !payment.is_null() && rows.size()==1 && rows.front().contains("chancePermille")) {
                    w.random=trial.random;
                    return false;
                }
                debit(w);
                ran=batch.Run(signal,ctx,owner,action,power,chance,outgoing,received,spentKey,damage);
            } else debit(w);
            if (!payment.is_null()) {
                data["payments"][key]=payment;
                ctx.events.push_back(payment);
            }
            if (invoke) {
                if (!shared && !equipment) {
                    const auto& stored=data["packageState"][key];
                    const Json oldPanel=stored.contains("hudPanel")?stored.at("hudPanel"):Json(nullptr);
                    const Json panel=state.contains("hudPanel")?state.at("hudPanel"):Json(nullptr);
                    if (panel!=oldPanel)
                        ctx.events.push_back({{"type","entityPanel"},{"actor",owner.entityId},{"panel",panel}});
                }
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
