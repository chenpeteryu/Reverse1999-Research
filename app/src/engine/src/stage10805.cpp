#include "re1999/stage10805.hpp"
#include "re1999/local_rules.hpp"
#include "re1999/support.hpp"
#include "re1999/mechanics/buffs.hpp"
#include "re1999/mechanics/registry.hpp"
#include "re1999/mechanics/recipes.hpp"
#include "re1999/mechanics/tuning.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace re1999::battle::local
{
bool mechanics::Moxie::Blocked(const World& w,const EntityRuntime& unit)
{
    const auto& d=w.mechanics;
    if (!d.contains("gainBlocks") || !d.at("gainBlocks").contains(unit.entityId) ||
        (d.contains("alternateGauge") && d.at("alternateGauge").contains(unit.entityId))) return false;
    for (const auto& condition:d.at("gainBlocks").at(unit.entityId))
        if (Recipes::Matches(condition,w,unit,{unit.entityId,0},nullptr)) return true;
    return false;
}

void Attributes::Add(const Json& modifiers,int layers)
{
    if (!modifiers.is_object()) return;
    for (const auto& [key,value]:modifiers.items())
    {
        if (!value.is_number()) continue;
        const double amount=value.get<double>();
        if (key=="independent") independent*=std::pow(std::max(0.0,1+amount),layers);
        else values[key]=values.value(key,0.0)+amount*layers;
    }
}

double Attributes::Stat(const Json& stats, const char* key) const
{
    return std::max(0.0,stats.value(key,0.0)*(1+Get(key))+values.value(std::string(key)+"Flat",0.0));
}

double Attributes::Power(bool ultimate, bool extra) const
{
    return Get("power")+Get(ultimate?"ritualPower":"spellPower")+(extra?Get("extraPower"):0);
}

bool Attributes::Advantage(std::int64_t from, std::int64_t to)
{
    return (from==1 && to==4) || (from>=2 && from<=4 && to==from-1)
        || ((from==5 || from==7) && to==6) || (from==6 && to==5);
}

void CriticalStats::Prepare(Json& stats)
{
    const auto technique=stats.value("technic",0.0);
    stats["crit"]=stats.value("crit",0.0)+technique/3.0;
    stats["critDmg"]=stats.value("critDmg",1000.0)+technique/2.0;
    stats.erase("technic");
}

CriticalStats CriticalStats::Panel(const Json& stats,const Attributes& mods,double teamBonus)
{
    return {stats.value("crit",0.0)/1000+mods.Get("crit")+teamBonus,
            stats.value("critDmg",1000.0)/1000+mods.Get("critDamage")};
}

CriticalStats CriticalStats::Against(const Json& target,const Attributes& defense,double actionBonus) const
{
    return {chance+actionBonus-target.value("recri",0.0)/1000-defense.Get("critResist"),
            multiplier-target.value("critDef",0.0)/1000-defense.Get("critDefense")};
}

double CriticalStats::Factor(double overflowRate) const
{
    return std::max(0.0,multiplier+std::max(0.0,chance-1)*overflowRate);
}

static double EffectiveDefense(const Hit& hit)
{
    return hit.genesis ? 0.0 : hit.defense*(1-hit.defenseDown)*(1-hit.penetration);
}

static double AttackTerm(const Hit& hit)
{
    return hit.genesis ? hit.attack : std::max(hit.attack-EffectiveDefense(hit),hit.attack*.1);
}

Json Hit::Trace() const
{
    Json trace={{"attack",attack},{"defense",EffectiveDefense(*this)},
        {"defenseDown",genesis?0.0:defenseDown},{"penetration",genesis?0.0:penetration},
        {"rate",rate},{"bonus",std::max(0.0,1+(genesis?genesisBonus:bonus))},{"power",genesis&&!useGenesisPower?1:std::max(0.0,1+power)},
        {"restraint",genesis?1:restraint},{"critical",critical},{"periodic",periodicFactor},
        {"final",finalFactor},{"amount",Calculate()}};
    if (!genesis) {
        trace["attackTerm"]=AttackTerm(*this);
        if (attack-EffectiveDefense(*this)<AttackTerm(*this)) trace["attackFloor"]=attack*.1;
    }
    return trace;
}

double Hit::Calculate() const
{
    const double base=AttackTerm(*this);
    const auto positive=[](double v){return std::max(0.0,v);};
    const double factors=genesis ? positive(1+genesisBonus)*(useGenesisPower?positive(1+power):1.0) :
        positive(1+bonus)*positive(1+power)*positive(restraint);
    return positive(base)*positive(rate)*factors*positive(critical)*positive(finalFactor)*positive(periodicFactor);
}

int HandLimit(int front, bool reserve)
{
    switch (front)
    {
    case 0: return 0;
    case 1: return 4;
    case 2: return 5;
    case 3: return reserve ? 7 : 6;
    case 4: return 8;
    case 5: return 10; // Training rule: two cards per active ally before merges.
    default: throw std::runtime_error("UNVERIFIED_HAND_LIMIT");
    }
}

namespace
{


using mechanics::Active;
using mechanics::Unit;
using mechanics::Pick;
using mechanics::Modules;

int Extra(const EntityRuntime& u)
{
    int extra = 0;
    for (const auto& [key, buff] : u.buffs)
    {
        (void)key;
        if (buff.is_object() && traits::Has("extraActionBuff",buff.value("buffId",0))) ++extra;
    }
    return extra;
}

double Hp(const World& w, const EntityRuntime& u)
{
    if (w.mechanics.contains("hp") && w.mechanics.at("hp").contains(u.entityId))
        return w.mechanics.at("hp").at(u.entityId).get<double>();
    return static_cast<double>(u.currentHp);
}

Attributes Effects(const World& w,const std::string& id)
{
    Attributes result;
    const auto& data=w.mechanics;
    if (data.contains("attributes") && data.at("attributes").contains(id))
        result.Add(data.at("attributes").at(id));
    if (data.contains("actionAttributes") && data.at("actionAttributes").contains(id))
        result.Add(data.at("actionAttributes").at(id));
    mechanics::Buffs::Collect(data,id,result);
    if (data.contains("circle") && data.at("circle").contains("policy")) {
        const auto& field=data.at("circle");
        const auto& policy=field.at("policy");
        for (const auto& u:w.battle.entities) if (u.entityId==id && field.at("team")==u.team && Active(u)) {
            if (policy.contains("modifiers")) result.Add(policy.at("modifiers"));
            if (policy.contains("familyModifiers") && policy.contains("family") && data.contains("damageFamilies") &&
                data.at("damageFamilies").value(id,0)==policy.at("family")) result.Add(policy.at("familyModifiers"));
            if (policy.contains("perMissingTenth") && u.maxHp>0) {
                const auto steps=std::clamp(static_cast<int>(std::floor(10.-10.*Hp(w,u)/static_cast<double>(u.maxHp))),0,10);
                for (int i=0;i<steps;++i) result.Add(policy.at("perMissingTenth"));
            }
        }
    }
    if (data.contains("timed")) for (const auto& mark:data.at("timed"))
        if (mark.contains("transferredAttack") && mark.at("source")==id)
            result.values["attackFlat"]=result.Get("attackFlat")+mark.at("transferredAttack").get<double>();
    if (data.contains("objects"))
        for (const auto& obj:data.at("objects")) {
            const auto& recipients=obj.at("recipients");
            if (std::find(recipients.begin(),recipients.end(),id)!=recipients.end())
                result.Add(obj.at("modifiers"));
        }
    return result;
}

double TeamCrit(const World& w,const EntityRuntime& actor)
{
    return Modules::Crit(w.mechanics,actor);
}

Hit Periodic(const World& w,const std::string& source,const std::string& target,double base,double rate)
{
    const auto out=Effects(w,source), in=Effects(w,target);
    Hit hit;
    hit.attack=base;
    hit.rate=rate;
    hit.genesis=true;
    hit.genesisBonus=out.Get("genesis")-in.Get("genesisReduction");
    hit.periodicFactor=std::max(0.0,1+out.Get("periodic")-in.Get("periodicReduction"));
    return hit;
}

double Modifier(const World& w, const std::string& unit, int id)
{
    double result=0;
    for (const auto& mark:w.mechanics.at("timed"))
        if (mark.at("target")==unit && mark.at("id")==id)
            result=std::max(result, mark.value("value",1.0));
    return result;
}

void ApplyMark(World& w, Events& events, const Action& a, const EntityRuntime& u, int id, int turns, double value)
{
    auto& marks=w.mechanics.at("timed");
    for (auto it=marks.begin(); it!=marks.end();)
        if (it->at("id")==id && it->at("target")==u.entityId && it->at("source")==a.actor)
            it=marks.erase(it);
        else ++it;
    marks.push_back({{"id",id},{"target",u.entityId},{"source",a.actor},{"left",turns},{"value",value}});
    events.push_back({{"type","status"},{"mark",marks.back()}});
}

void Heal(World& w, Events& events, const std::string& source, EntityRuntime& target,
          double base, double factor, bool critical, bool periodic=false)
{
    if (!Active(target)) return;
    const double before=Hp(w,target);
    const auto burning=[&](const char* key) {
        return w.mechanics.contains(key) && w.mechanics.at(key).contains(target.entityId) &&
            w.mechanics.at(key).at(target.entityId).value("layers",0)>0;
    };
    const auto out=Effects(w,source), in=Effects(w,target.entityId);
    double stepped=0;
    if (target.maxHp>0 && w.mechanics.contains("timed")) {
        const double cap=static_cast<double>(target.maxHp);
        for (const auto& m:w.mechanics.at("timed")) {
            if (m.at("target")!=target.entityId || !m.contains("receivedHealSteps")) continue;
            const auto& spec=m.at("receivedHealSteps");
            const double steps=std::floor(std::max(0.,cap-before)/(cap*spec.at("every").get<double>()));
            stepped+=std::min(steps,spec.value("limit",1e6))*spec.at("bonus").get<double>()*m.value("layers",1);
        }
    }
    const double received=1+stepped+in.Get("healingReceived")+in.Get("healingReceivedPerMissing")*(1-before/static_cast<double>(target.maxHp))-.5*Modifier(w,target.entityId,traits::One("ritualWound"))-(burning("burn")?.15:0)-(burning("halo")?.25:0);
    const double healing=std::max(0.0,1+out.Get("healing"));
    const double finalHeal=std::max(0.0,1+out.Get("finalHealing"));
    const double amount=base*std::max(0.0,factor)*std::max(0.0,received)*healing*finalHeal;
    const double hp=std::min(static_cast<double>(target.maxHp),before+amount);
    const double excess=std::clamp(amount-(hp-before),0.0,amount);
    w.mechanics["hp"][target.entityId]=hp;
    target.currentHp=static_cast<std::int64_t>(std::floor(hp));
    Amount{Amount::Kind::Healing,source,target.entityId,periodic?"periodic":"direct",
        static_cast<std::int64_t>(std::floor(amount)),0,static_cast<std::int64_t>(std::floor(excess))}.Emit(events);
    auto& event=events.back();
    event["critical"]=critical;
    event["calculation"]={{"base",base},{"critical",factor},{"healing",healing},
        {"received",std::max(0.0,received)},{"final",finalHeal},{"amount",amount}};
    event["rawAmount"]=amount;
    event["rawExcess"]=excess;
    event["rawEffective"]=hp-before;
}

void AddSturdy(World& w, const std::string& id, int amount)
{
    auto& counts=w.mechanics["sturdy"];
    if (counts.is_null()) counts=Json::object();
    counts[id]=counts.value(id,0)+amount;
}

// One eligible healing decision per healer and recipient for the whole action.
bool HealingCritical(World& w,Json& decisions,const std::string& source,const std::string& target,double chance)
{
    auto& result=decisions[source][target];
    if (result.is_null())
        result=std::generate_canonical<double,53>(w.random)<std::clamp(chance,0.,1.);
    return result.get<bool>();
}

void ApplySupport(World& w, Events& events, const Action& a, const Json& stats, const Support& s, Json& decisions)
{
    const auto& actor=Unit(w,a.actor);
    const double maxHp=static_cast<double>(actor.maxHp);
    const auto out=Effects(w,a.actor);
    const double attack=out.Stat(stats,"attack");
    const auto lowest=[&]() {
        EntityRuntime* best=nullptr;
        for (auto& u:w.battle.entities)
            if (Active(u) && u.team==actor.team && (!best ||
                Hp(w,u)*static_cast<double>(best->maxHp)<Hp(w,*best)*static_cast<double>(u.maxHp))) best=&u;
        return best;
    };
    const auto criticalPanel=CriticalStats::Panel(stats,out,TeamCrit(w,actor));
    const double chance=criticalPanel.chance+s.critBonus+out.Get("healCrit");
    auto* weakest=lowest();
    for (auto& u:w.battle.entities)
    {
        if (!Active(u)) continue;
        if (u.team!=actor.team || (s.target==Support::Lowest && &u!=weakest) ||
            (s.target==Support::Selected && u.entityId!=a.target) ||
            (s.target==Support::Self && u.entityId!=a.actor)) continue;
        if (s.regeneration>0) ApplyMark(w,events,a,u,600101,s.turns,attack*s.regeneration);
        else
        {
            const double missing=static_cast<double>(u.maxHp)-Hp(w,u);
            const double bonus=missing>static_cast<double>(u.maxHp)*.5 ? s.lowHpExtra : 0;
            const bool critical=!s.noCrit && !s.missing && HealingCritical(w,decisions,a.actor,u.entityId,chance);
            const double multiplier=critical ? criticalPanel.multiplier : 1;
            Heal(w,events,a.actor,u,attack*(s.attack+bonus)+maxHp*s.maxHp+missing*s.missing
                +out.Stat(stats,"defense")*s.defense+out.Stat(stats,"mdefense")*s.mdefense,
                multiplier,critical);
            if (s.sturdy) AddSturdy(w,u.entityId,1);
        }
    }
    if (s.secondHeal>0)
        if (auto* u=lowest())
        {
            const bool critical=!s.noCrit && HealingCritical(w,decisions,a.actor,u->entityId,chance);
            Heal(w,events,a.actor,*u,maxHp*s.secondHeal,critical?criticalPanel.multiplier:1,critical);
            if (s.secondSturdy) AddSturdy(w,u->entityId,1);
        }
}

class StageRules final : public LocalRulesBase
{
    struct Profile
    {
        Json stats;
        int limit=5;
        std::vector<int> ordinary, rituals;
        std::set<int> ritualLike,actionSkills;
        std::map<int,int> costs;
        int Cost(int id) const { return costs.contains(id)?costs.at(id):limit; }
        bool Ritual(int id) const { return std::find(rituals.begin(),rituals.end(),id)!=rituals.end(); }
        bool basicOnly=false;
        bool boss=false;
        bool alternateGauge=false;
        int damageFamily=0;
        int initial=-1;
        std::map<int,int> thresholds;
        std::set<int> automatic,manual,reset,exempt;
        Json adjustments=Json::array(),closing=Json::array();
        std::string gaugeLabel;
        bool CanDeal(int id,std::int64_t amount) const {
            if (thresholds.contains(id)) return amount>=thresholds.at(id) && amount>=Cost(id);
            return (!alternateGauge || costs.contains(id)) && amount>=Cost(id);
        }
    };
    std::map<std::string, Profile> units_;
    std::map<int, bool> mental_;
    std::set<int> dual_, all_, self_;
    std::map<std::int64_t,Json> targeting_;
    std::vector<std::string> requiredModules_;
    std::map<int, double> rates_;
    std::map<std::int64_t,bool> showTotal_;
    std::optional<bool> ShowTotal(const Action& a) const override
    {
        if (showTotal_.contains(a.skill)) return showTotal_.at(a.skill);
        return std::nullopt;
    }
    std::map<std::string,int> levels_;
    int Level(const std::string& id) const
    {
        const auto it=levels_.find(id);
        return it==levels_.end()?0:it->second;
    }


    std::map<std::string,std::set<int>> passive_;
    std::map<int,int> circles_;
    mechanics::Recipes recipes_;
    std::map<int,Json> buffs_;
    std::set<std::int64_t> selectedBuffs_;
    bool SelectAlly(std::int64_t skill) const
    {
        if (targeting_.contains(skill)) return targeting_.at(skill).at("mode")=="ally";
        return selectedBuffs_.contains(skill) || SupportFor(skill).target==Support::Selected;
    }

    void AfterEnemies(World& w,Events& events) const override {
        const auto first=events.size();
        for (auto& u:w.battle.entities) if (Active(u) && u.team=="ally")
            recipes_.Run("enemyPhaseEnd",{w,events},u,{u.entityId,0},recipes_.stat(w,u,"attack"));
        Drain(w,events,first);
    }
    void ObserveOpponent(World& w,Events& events,const EntityRuntime& actor,const Action& a) const {
        for (auto& peer:w.battle.entities) if (Active(peer) && peer.team!=actor.team)
            recipes_.Run("enemyAction",{w,events},peer,a,recipes_.stat(w,peer,"attack"));
    }

    void AfterAllies(World& w, Events& events) const override
    {
        mechanics::RefreshSources(w,events,passive_);
        Modules::AfterAllies({w,events},[&](Action action,int points,int count) {
            TeamAttack(w,events,action,points,count);
        });
    }

    // One decision per target and action, including repeated bounces and finishers.
    struct ActionCriticals {
        double firstRoll;
        std::map<std::string,bool> decisions{};
        bool Decide(World& world,const std::string& target,double chance) {
            if (const auto it=decisions.find(target);it!=decisions.end()) return it->second;
            const double roll=decisions.empty()?firstRoll:std::generate_canonical<double,53>(world.random);
            return decisions.emplace(target,roll<std::clamp(chance,0.,1.)).first->second;
        }
    };

    void TeamAttack(World& w,Events& events,const Action& action,int points,int count) const
    {
        const auto serial=w.mechanics.value("sharedSerial",0LL)+1;
        w.mechanics["sharedSerial"]=serial;
        w.mechanics.erase("sharedStats");
        for (auto& u:w.battle.entities) if (Active(u) && u.team=="ally")
            recipes_.Run("sharedPanel",{w,events},u,action);
        double members=0;
        Json panel=Json::object();
        Attributes average;
        average.independent=0;
        for (const auto& u:w.battle.entities)
        {
            if (!Active(u)||u.team!="ally") continue;
            ++members;
            const auto& stats=units_.at(u.characterId).stats;
            const auto bonuses=Effects(w,u.entityId);
            average.Add(bonuses.values);
            average.independent+=bonuses.independent;
            panel["attack"]=panel.value("attack",0.0)+bonuses.Stat(stats,"attack");
            for (auto key:{"crit","critDmg","addDmg"})
                panel[key]=panel.value(key,0.0)+stats.value(key,key==std::string("critDmg") ? 1000.0 : 0.0);
        }
        if (!members) return;
        for (auto& v:panel) v=v.get<double>()/members;
        for (auto& v:average.values) v=v.get<double>()/members;
        average.independent/=members;
        if (w.mechanics.contains("sharedStats")) {
            for (const auto& mods:w.mechanics.at("sharedStats")) average.Add(mods);
            w.mechanics.erase("sharedStats");
        }
        events.push_back({{"type","improvised"},{"actor",action.actor},{"skill",action.skill},{"points",points},{"hits",count},{"members",members},{"averagePanel",panel},{"averageModifiers",average.values}});
        ActionCriticals criticals{std::generate_canonical<double,53>(w.random)};
        const auto options=action.payload.value("sharedOptions",Json::object());
        const double chanceStep=options.value("critStep",0.),damageStep=options.value("critDamageStep",0.);
        average.Add({{"overflowToCritDamage",options.value("overflowToCritDamage",0.)}});
        int landed=0;
        for (int i=0;i<count;++i)
        {
            auto note=action;
            auto legal=Targets(w,note);
            if (legal.empty()) break;
            note.target=legal[Pick(w,legal.size())];
            bool ignoredCritical=false;
            auto current=average;
            if (landed && (chanceStep || damageStep)) {
                current.Add({{"crit",chanceStep*landed},{"critDamage",damageStep*landed}});
                criticals=ActionCriticals{std::generate_canonical<double,53>(w.random)};
            }
            const auto first=events.size();
            Attack(w,note,events,criticals,ignoredCritical,&panel,&current);
            auto impact=std::find_if(events.begin()+first,events.end(),[&](const Json& ev){
                return ev.value("type","")=="damage" && ev.value("kind","")=="primary" &&
                    ev.value("source","")==note.actor && ev.value("skill",0LL)==note.skill;
            });
            if (impact==events.end()) continue;
            ++landed;
            note.payload["sharedHit"]={{"instance",serial},{"index",landed},{"total",count},{"last",i+1==count},
                {"critical",impact->value("critical",false)},{"target",note.target},{"skill",note.skill}};
            const auto start=events.size();
            for (auto& u:w.battle.entities) if (Active(u) && u.team=="ally")
                recipes_.Run("sharedHit",{w,events},u,note,panel.at("attack").get<double>());
            if (w.mechanics.contains("sharedStrikes")) {
                auto requests=std::move(w.mechanics.at("sharedStrikes"));
                w.mechanics.erase("sharedStrikes");
                for (const auto& req:requests) for (const auto& target:w.battle.entities) {
                    if (!Active(target) || target.team!="enemy" || req.at("target")!=target.entityId) continue;
                    auto child=note;
                    child.target=target.entityId;
                    child.payload["sourceType"]="shared";
                    const auto& def=units_.at(target.characterId).stats;
                    const auto in=Effects(w,child.target);
                    const auto crit=CriticalStats::Panel(panel,current,TeamCrit(w,Unit(w,note.actor))).Against(def,in,0);
                    const bool critical=criticals.Decide(w,child.target,crit.chance);
                    Hit hit;
                    hit.attack=panel.at("attack").get<double>();
                    hit.rate=req.at("rate").get<double>();
                    hit.defense=in.Stat(def,"mdefense");
                    hit.defenseDown=std::min(1.,in.Get("mentalDown"));
                    hit.penetration=std::min(1.,current.Get("penetration"));
                    hit.power=current.Power(false,true);
                    hit.bonus=(panel.value("addDmg",0.)-def.value("dropDmg",0.))/1000+current.Get("damage")+
                        current.Get("mental")+in.Get("taken")-in.Get("reduction")+w.mechanics.value("improvBonus",0.);
                    hit.finalFactor=current.independent*in.independent*std::max(0.,1+current.Get("finalDamage")-in.Get("finalReduction"));
                    hit.critical=critical?crit.Factor(current.Get("overflowToCritDamage")):1.;
                    Deal(w,events,child,hit,"mental","segment",critical,true,false);
                }
            }
            Drain(w,events,start);
        }
    }

    struct GaugePolicy {
        int limit;
        int bonus=0;
        bool blockDeal=false,blockUse=false,discard=false;
    };
    GaugePolicy Policy(const World& w,const EntityRuntime& unit) const {
        const auto& profile=units_.at(unit.characterId);
        GaugePolicy policy{profile.limit};
        for (const auto& patch:profile.adjustments) {
            if (!mechanics::Recipes::Matches(patch.at("when"),w,unit,{unit.entityId,0},nullptr)) continue;
            policy.limit+=patch.value("limitDelta",0);
            policy.bonus+=patch.value("gainBonus",0);
            policy.blockDeal|=patch.value("blockDeal",false);
            policy.blockUse|=patch.value("blockUse",false);
            policy.discard|=patch.value("discard",false);
        }
        if (mechanics::Moxie::Linked(w,unit.entityId) && w.mechanics.at("contracts").contains(unit.entityId))
            policy.blockDeal=policy.blockUse=policy.discard=true;
        policy.limit=std::clamp(policy.limit,1,1000);
        return policy;
    }
    void SyncGauge(World& w) const {
        mechanics::Buffs::SyncHealth(w);
        for (auto& unit:w.battle.entities) {
            const auto policy=Policy(w,unit);
            auto& previous=w.mechanics["moxieLimits"][unit.entityId];
            if (previous.is_number_integer() && previous>policy.limit && unit.exPoint>policy.limit)
                unit.exPoint=policy.limit;
            previous=policy.limit;
            if (policy.discard) std::erase_if(w.battle.hand,[&](const auto& card){
                return card.uid==unit.entityId && units_.at(unit.characterId).Ritual(card.skillId);
            });
        }
    }
    void Gain(World& w,EntityRuntime& u,Events& events,const char* reason="merge") const
    {
        const auto policy=Policy(w,u);
        mechanics::Moxie::Award(w,u,policy.limit,1+policy.bonus,events,reason);
    }

public:
    StageRules(const WorldBuildResult& built, const ContentCatalog& content)
        : LocalRulesBase(built.cards)
    {
        recipes_.Definitions(content.buffDefinitions);
        recipes_.Shared(content.sharedRules);
        if (content.stages.contains(built.world.battle.stageId)) {
            const auto& stage=content.stages.at(built.world.battle.stageId).definition;
            requiredModules_=stage.value("requiredModules",std::vector<std::string>{});
            for (const auto& key:requiredModules_) {
                // A stage may request utilities, but cannot manufacture party passives.
                static const std::set<std::string> native={"field","eureka","purification"};
                if (!native.contains(key) && !(key.starts_with("ext_") && content.sharedRules.contains(key)))
                    throw std::runtime_error("UNKNOWN_STAGE_MODULE_"+key);
            }
        }
        recipes_.upgradeHand=[this](World& world,EntityRuntime& caster,Events& log,const Json& config) {
            const int limit=config.value("amount",1);
            const auto costs=config.value("powerCosts",std::vector<int>{0,0});
            if (limit<1 || limit>128 || costs.size()!=2 || costs[0]<0 || costs[1]<0)
                throw std::runtime_error("INVALID_UPGRADE");
            auto& hand=world.battle.hand;
            std::set<size_t> used;
            for (int draw=0;draw<limit;++draw) {
                std::vector<size_t> candidates;
                int lowest=3;
                std::map<size_t,int> ranks;
                for (size_t i=0;i<hand.size();++i) {
                    const auto& card=hand[i];
                    if (used.contains(i) || (config.value("selfOnly",false) && card.uid!=caster.entityId)) continue;
                    const auto& holder=Unit(world,card.uid);
                    if (!Active(holder) || holder.team!=caster.team) continue;
                    const auto* rule=Cards().Find(card.skillId);
                    if (!rule || rule->isBigSkill || !rule->playable || rule->nextSkillId<=0) continue;
                    int rank=0;
                    for (int first:units_.at(holder.characterId).ordinary) {
                        if (first==card.skillId) { rank=1; break; }
                        const auto* base=Cards().Find(first);
                        if (base && base->nextSkillId==card.skillId) rank=2;
                    }
                    if (!rank || costs[rank-1]>Eureka(caster)) continue;
                    if (config.value("lowFirst",false)) {
                        if (rank>lowest) continue;
                        if (rank<lowest) candidates.clear();
                        lowest=rank;
                    }
                    candidates.push_back(i);
                    ranks[i]=rank;
                }
                if (candidates.empty()) break;
                const auto index=config.value("rightmost",false)?candidates.back():candidates[Pick(world,candidates.size())];
                const int cost=costs[ranks.at(index)-1];
                if (cost && !ChangeEureka(world,caster,-cost,log,"upgradeHand")) break;
                auto& card=hand[index];
                const auto from=card.skillId;
                card.skillId=Cards().Find(from)->nextSkillId;
                if (!config.value("repeatCard",false)) used.insert(index);
                log.push_back({{"type","cardUpgraded"},{"actor",caster.entityId},{"owner",card.uid},
                    {"index",index},{"from",from},{"skill",card.skillId},{"powerSpent",cost}});
            }
        };
        recipes_.panelSnapshot=[this](const World& world,const EntityRuntime& unit) {
            const auto effects=Effects(world,unit.entityId);
            Json base=Json::object();
            for (const auto& [key,value]:units_.at(unit.characterId).stats.items())
                if (value.is_number()) base[key]=value;
            return Json{{"base",base},{"modifiers",effects.values},{"independent",effects.independent},
                        {"hp",Hp(world,unit)}};
        };
        recipes_.stat=[this](const World& world,const EntityRuntime& unit,const char* key) {
            const auto& panel=units_.at(unit.characterId).stats;
            const auto mods=Effects(world,unit.entityId);
            if (std::string_view(key)=="crit" || std::string_view(key)=="critDamage") {
                const auto critical=CriticalStats::Panel(panel,mods,TeamCrit(world,unit));
                return std::string_view(key)=="crit"?critical.chance:critical.multiplier;
            }
            return mods.Stat(panel,key);
        };
        for (const auto& u : built.world.battle.entities)
        {
            const auto& c = content.characters.at(u.characterId);
            if (units_.contains(c.id)) continue;
            passive_[c.id]=c.definition.value("passives",std::set<int>{});
            auto rows=c.definition.value("battleRules",Json::array());
            const auto rank=built.world.mechanics.value("portrays",Json::object()).value(c.id,0);
            for (auto it=rows.begin();it!=rows.end();) {
                const int low=it->value("minPortrait",0),high=it->value("maxPortrait",5);
                if (low<0 || high>5 || high<low) throw std::runtime_error("INVALID_PORTRAIT_RANGE");
                if (low>rank || high<rank) { it=rows.erase(it); continue; }
                if (it->contains("versions")) {
                    const auto key=std::to_string(it->at("skill").get<int>());
                    const auto map=built.world.mechanics.value("portraySkills",Json::object()).value(c.id,Json::object()).value("variants",Json::object());
                    const auto version=map.contains(key)?std::to_string(map.at(key).get<int>()):key;
                    const auto& versions=it->at("versions");
                    if (!versions.is_object() || !versions.contains(version) || !versions.at(version).is_object())
                        throw std::runtime_error("MISSING_PORTRAIT_VERSION");
                    Json resolved=versions.at(version);
                    resolved["skill"]=it->at("skill");
                    *it=std::move(resolved);
                }
                ++it;
            }
            recipes_.Attach(c);
            recipes_.Bind(c.id,rows,passive_.at(c.id));
            if (u.team=="ally" && u.position==1) recipes_.Prioritize(c.id,requiredModules_);
            for (const auto& row:rows)
                if (row.contains("cast") && (!row.contains("passive") || passive_.at(c.id).contains(row.at("passive").get<int>())) &&
                    !std::any_of(c.skills.begin(),c.skills.end(),[&](const auto& skill){
                        return row.at("cast")==skill.id && skill.raw.contains("effect");
                    })) throw std::runtime_error("UNBOUND_ACTION_SKILL");
            for (const auto& row:rows)
                if ((row.at("op")=="extraSelection" || row.at("op")=="create" || row.at("op")=="editHand") && row.contains("card") &&
                    !std::any_of(c.skills.begin(),c.skills.end(),[&](const auto& skill) {
                        return row.at("card")==skill.id && skill.raw.contains("effect");
                    })) throw std::runtime_error("UNBOUND_SELECTION_CARD");
            if (u.powerInfos.contains(1)) recipes_.RequireFeature(c.id,"eureka");
            for (const auto& skill:c.skills)
            {
                if (skill.raw.value("circle",0)) recipes_.RequireFeature(c.id,"field");
            }
            Profile profile{built.psychubePanels.contains(u.entityId)?built.psychubePanels.at(u.entityId):c.stats};
            if (built.psychubePrograms.contains(u.entityId))
                recipes_.Equip(u.entityId,built.psychubePrograms.at(u.entityId));
            CriticalStats::Prepare(profile.stats);
            const auto& def=c.definition;
            for (const auto& skill:c.skills)
                if (skill.group!="passive" && skill.raw.contains("effect")) profile.actionSkills.insert(static_cast<int>(skill.id));
            profile.boss=def.value("boss",false);
            if (def.contains("identity")) profile.damageFamily=def.at("identity").value("dmgType",0);
            if (def.contains("skillGroups") && def.at("skillGroups").contains("uniqueSkillPoint") &&
                def.at("skillGroups").at("uniqueSkillPoint").is_number_integer())
                profile.limit=def.at("skillGroups").at("uniqueSkillPoint").get<int>();
            else if (def.contains("identity") && def.at("identity").contains("uniqueSkillPoint"))
            {
                const auto raw=def.at("identity").value("uniqueSkillPoint","");
                if (raw.size()>2 && raw[1]=='#')
                {
                    profile.limit=std::stoi(raw.substr(2));
                    profile.alternateGauge=raw.front()!='0';
                }
            }
            if (c.battleLogicStatus == "local-v1")
            {
                profile.limit=c.definition.value("moxieLimit",5);
                profile.basicOnly = c.team=="enemy" && c.definition.value("ai","")=="random-basic";

            }
            else if (c.battleLogicStatus=="partial")
            {
                for (const auto& skill : c.skills)
                {
                    const auto id=static_cast<int>(skill.id);
                    if (skill.group=="passive" || !skill.raw.contains("effect")) continue;
                    const auto& effect=skill.raw.at("effect");
                    if (skill.raw.value("selectAlly",false)) selectedBuffs_.insert(id);
                    if (skill.raw.contains("numericBuffs")) buffs_[id]=skill.raw.at("numericBuffs");
                    if (skill.raw.value("circle",0)) circles_[id]=skill.raw.at("circle").get<int>();
                    if (effect.at("targetLimit")==2) self_.insert(id);
                    if (effect.at("logicTarget")=="201") dual_.insert(id);
                    if (effect.at("logicTarget")=="202") all_.insert(id);
                }
            }
            for (const auto& card:c.skills) if (card.raw.contains("targeting")) {
                const auto key=static_cast<int>(card.id);
                targeting_[key]=card.raw.at("targeting");
                self_.erase(key);
                dual_.erase(key);
                all_.erase(key);
                const auto mode=targeting_.at(key).at("mode").get<std::string>();
                if (mode=="all") all_.insert(key);
                if (mode=="self" || mode=="allyAll") self_.insert(key);
            }
            std::set<int> branchSkills;
            for (const auto& skill:c.skills)
                for (int branch:skill.raw.value("variants",std::vector<int>{})) branchSkills.insert(branch);
            if (profile.ordinary.empty())
                for (const auto& skill:c.skills)
                {
                    if (branchSkills.contains(static_cast<int>(skill.id))) continue;
                    if (skill.raw.value("isBigSkill",false)) profile.rituals.push_back(static_cast<int>(skill.id));
                    else if (skill.raw.value("drawRoot",skill.rank==1 && skill.group.starts_with("active_")))
                        profile.ordinary.push_back(static_cast<int>(skill.id));
                }
            if (profile.ordinary.empty()) throw std::runtime_error("EMPTY_SKILL_POOL");
            for (int id:branchSkills)
                if (const auto* rule=Cards().Find(id); rule && rule->isBigSkill && rule->bigSkillPoint>0)
                    profile.costs[id]=rule->bigSkillPoint;
            for (int id:profile.rituals)
            {
                const auto* info=Cards().Find(id);
                if (info && info->bigSkillPoint>0) profile.costs[id]=info->bigSkillPoint;
            }
            if (def.contains("gauge")) {
                const auto& spec=def.at("gauge");
                profile.ritualLike=spec.value("ritualLike",std::set<int>{});
                for (int entry:profile.ritualLike) if (profile.Ritual(entry) || !std::any_of(c.skills.begin(),c.skills.end(),
                    [&](const auto& sk){return sk.id==entry && sk.raw.contains("effect");}))
                    throw std::runtime_error("INVALID_RITUAL_LIKE");
                profile.limit=spec.value("limit",profile.limit);
                if (profile.limit<1 || profile.limit>1000) throw std::runtime_error("INVALID_GAUGE_LIMIT");
                for (const auto& patch:spec.value("adjustments",Json::array())) {
                    if (rank<patch.value("minPortrait",0) || rank>patch.value("maxPortrait",5)) continue;
                    mechanics::Recipes::ValidateWhen(patch.at("when"));
                    if ((patch.contains("blockGain") && !patch.at("blockGain").is_boolean()) ||
                        patch.value("gainBonus",0)<0 || patch.value("gainBonus",0)>100 ||
                        patch.value("limitDelta",0)< -1000 || patch.value("limitDelta",0)>1000 ||
                        profile.adjustments.size()>=32) throw std::runtime_error("INVALID_GAUGE_PATCH");
                    profile.adjustments.push_back(patch);
                }
                profile.initial=spec.value("initial",0);
                profile.gaugeLabel=spec.value("label","");
                if (profile.initial<0 || profile.initial>profile.limit) throw std::runtime_error("INVALID_GAUGE_INITIAL");
                for (const auto& rule:spec.value("rituals",Json::array())) {
                    if (rank<rule.value("minPortrait",0) || rank>rule.value("maxPortrait",5)) continue;
                    const auto skill=rule.at("skill").get<int>();
                    const auto cost=rule.at("cost").get<int>();
                    const auto threshold=rule.at("threshold").get<int>();
                    if (!profile.Ritual(skill) || cost<0 || cost>1000 || threshold<0 || threshold>1000 ||
                        profile.thresholds.contains(skill)) throw std::runtime_error("INVALID_GAUGE_RITUAL");
                    if (rule.contains("priorityMark")) {
                        const int mark=rule.at("priorityMark").get<int>();
                        if (mark<=0) throw std::runtime_error("INVALID_PRIORITY_MARK");
                    }
                    profile.costs[skill]=cost;
                    profile.thresholds[skill]=threshold;
                    const auto mode=rule.value("deal","hand");
                    if (rule.value("freeSlot",false)) profile.exempt.insert(skill);
                    if (mode=="roundEnd") {
                        const int repeat=rule.value("maxUses",1);
                        if (repeat<1 || repeat>64 || (repeat>1 && cost==0) || rule.value("minPlays",0)<0)
                            throw std::runtime_error("INVALID_END_RITUAL");
                        profile.closing.push_back(rule);
                        profile.manual.insert(skill);
                    }
                    else if (mode=="auto") profile.automatic.insert(skill);
                    else if (mode=="none") profile.manual.insert(skill);
                    else if (mode!="hand") throw std::runtime_error("INVALID_RITUAL_MODE");
                    if (rule.value("reset",false)) profile.reset.insert(skill);
                }
            }
            units_.emplace(c.id,profile);
            const auto& mechanics=built.world.mechanics;
            Json rates=Json::object();
            if (mechanics.contains("portrays") && mechanics.at("portrays").contains(c.id))
            {
                levels_[c.id]=mechanics.at("portrays").at(c.id).get<int>();
                if (mechanics.contains("portraySkills") && mechanics.at("portraySkills").contains(c.id))
                    rates=mechanics.at("portraySkills").at(c.id).value("rates",Json::object());
            }
            for (const auto& skill : c.skills)
            {
                if (!skill.raw.contains("effect")) continue;
                const auto& effect = skill.raw.at("effect");
                if (!effect.contains("damageRate") || !effect.at("damageRate").is_number()) continue;
                const int id=static_cast<int>(skill.id);
                if (skill.raw.contains("showTotal")) showTotal_[skill.id]=skill.raw.at("showTotal").get<bool>();
                const double base=effect.at("damageRate").get<double>();
                rates_[id]=(base>0 ? rates.value(std::to_string(id),base) : base)/1000;
                mental_[id]=effect.value("damageType",Json())=="mental";
            }
        }
        mental_[traits::One("improv")]=true;
    }

    void InitializeBattle(World& w, Events& events) const override
    {
        auto& b = w.battle;
        auto& data = w.mechanics;
        data["tuning"]=tuning::FirstMelody();
        for (const auto& u:b.entities)
        {
            const auto& stats=units_.at(u.characterId).stats;
            const auto& profile=units_.at(u.characterId);
            data["ritualIds"][u.entityId]=profile.rituals;
            const int only=profile.rituals.size()==1?profile.rituals.front():0;
            data["ritualInfo"][u.entityId]={{"skill",only},{"cost",only?profile.Cost(only):0},
                {"gaugeType",profile.alternateGauge?"alternate":"moxie"},
                {"canDelegate",only>0 && !profile.alternateGauge && !profile.automatic.contains(only) && !profile.manual.contains(only)}};
            for (int key:profile.rituals) {
                if (targeting_.contains(key)) data["targetShapes"][std::to_string(key)]=targeting_.at(key).value("mode","");
                else if (dual_.contains(key)||all_.contains(key)) data["targetShapes"][std::to_string(key)]="group";
            }
            data["damageFamilies"][u.entityId]=units_.at(u.characterId).damageFamily;
            if (units_.at(u.characterId).boss) data["bosses"][u.entityId]=true;
            if (units_.at(u.characterId).alternateGauge) data["alternateGauge"][u.entityId]=true;
            for (const auto& patch:units_.at(u.characterId).adjustments)
                if (patch.value("blockGain",false)) data["gainBlocks"][u.entityId].push_back(patch.at("when"));
            data["moxieLimits"][u.entityId]=Policy(w,u).limit;
            if (stats.contains("modifiers")) data["attributes"][u.entityId]=stats.at("modifiers");
        }
        if (!data.contains("timed")) data["timed"]=Json::array();
        Reinforcements(w,events);
        for (const auto& key:requiredModules_) if (!mechanics::Enabled(data,key.c_str()))
            throw std::runtime_error("REQUIRED_STAGE_MODULE_UNAVAILABLE_"+key);
    }

    void Reinforcements(World& w, Events& events) const override
    {
        SyncDeck(w);
        auto& entered=w.mechanics["entryRulesApplied"];
        for (auto* arriving:mechanics::EntryOrder(w))
        {
            auto& unit=*arriving;
            if (entered.contains(unit.entityId)) continue;
            entered[unit.entityId]=true;
            w.mechanics["entryOrder"].push_back(unit.entityId);
            const auto start=events.size();
            const auto& profile=units_.at(unit.characterId);
            if (profile.initial>=0) unit.exPoint=profile.initial;
            if (!profile.gaugeLabel.empty()) w.mechanics["gaugeLabels"][unit.entityId]=profile.gaugeLabel;
            recipes_.RequestModules(w,unit);
            mechanics::RefreshSources(w,events,passive_);
            const auto attack=Effects(w,unit.entityId).Stat(units_.at(unit.characterId).stats,"attack");
            if (!w.initialized)
                recipes_.Run("initialize",{w,events},unit,{unit.entityId,0},attack);
            recipes_.Run("entry",{w,events},unit,{unit.entityId,0},
                Effects(w,unit.entityId).Stat(units_.at(unit.characterId).stats,"attack"));
            mechanics::EnterUnit(w,events,passive_,unit);
            Drain(w,events,start);
        }
    }

    // Extension objects share their caster's combat panel and never occupy a team slot.
    void TickObjects(World& w,Events& events) const
    {
        if (!w.mechanics.contains("objects")) return;
        auto& objects=w.mechanics.at("objects");
        for (auto it=objects.begin();it!=objects.end();) {
            auto& obj=*it;
            const auto id=obj.at("owner").get<std::string>();
            if (obj.at("born")==w.battle.round) { ++it; continue; }
            if (obj.contains("tiers")) {
                const auto& teamId=Unit(w,id).team;
                const auto level=obj.at("level").get<std::size_t>();
                if (level<3 && w.mechanics.contains("charges") && w.mechanics.at("charges").contains(teamId)) {
                    const auto& next=obj.at("tiers").at(level);
                    const int meter=w.mechanics.at("charges").at(teamId).value(obj.at("meter").get<std::string>(),0);
                    if (meter>=next.at("threshold")) {
                        events.push_back({{"type","objectRemoved"},{"actor",id},{"resource",obj.at("key")},{"reason","upgrade"}});
                        obj["key"]=next.at("resource");
                        obj["modifiers"]=next.at("modifiers");
                        obj["level"]=level+1;
                        obj["age"]=0;
                        obj["born"]=w.battle.round;
                        events.push_back({{"type","objectAdded"},{"actor",id},{"resource",obj.at("key")},{"kind","field"},{"level",level+1}});
                        ++it;
                        continue;
                    }
                }
            }
            const auto age=obj.at("age").get<int>()+1;
            obj["age"]=age;
            const bool present=Active(Unit(w,id));
            if (present && age%obj.at("interval").get<int>()==0) {
                events.push_back({{"type","objectTick"},{"actor",id},{"resource",obj.at("key")}});
                if (obj.at("cast")>0) w.reactions.push_back({id,obj.at("cast").get<int>(),"",false,
                    {{"extraAction",true},{"autoTarget",true},{"origin",obj.at("kind")},{"source",obj.at("key")}}});
            }
            if (obj.at("left")>0) obj["left"]=obj.at("left").get<int>()-1;
            if (!present || obj.at("left")==0) {
                events.push_back({{"type","objectRemoved"},{"actor",id},{"resource",obj.at("key")}});
                it=objects.erase(it);
            } else ++it;
        }
    }

    // Snapshot before emitting events. Nested effects may add a new batch to the same target.
    void TickLayers(World& w,Events& events,EntityRuntime& target,const std::string& key,double rate,int keep) const
    {
        const auto to=target.entityId;
        auto& dot=w.mechanics.at(key).at(to);
        if (dot.at("layers")<=0) return;
        const auto policy=mechanics::LayeredDot::Rules(w,to,key);
        const int before=dot.at("layers").get<int>();
        if (policy.preserve) keep=-1;
        const auto batches=dot.contains("sources")?dot.at("sources"):Json::array({dot});
        if (keep>=0) {
            Json retained=Json::array();
            int remaining=keep;
            for (auto batch:batches) {
                if (remaining<=0) break;
                const int n=std::min(remaining,batch.at("layers").get<int>());
                batch["layers"]=n;
                retained.push_back(std::move(batch));
                remaining-=n;
            }
            if (!retained.empty()) dot=retained.front();
            dot["layers"]=keep;
            dot["sources"]=std::move(retained);
        }
        const int after=keep<0?before:keep;
        if (before!=after) {
            Action decay{to,0,to};
            decay.payload={{"eventResource",key},{"before",before},{"after",after},{"delta",after-before}};
            events.push_back({{"type","layersDecayed"},{"target",to},{"resource",key},{"before",before},{"after",after}});
            for (auto& watcher:w.battle.entities)
                if (Active(watcher)) recipes_.Run("layersDecayed",{w,events},watcher,decay);
        }
        if (policy.immune) return;
        const double attack=Effects(w,to).Stat(units_.at(target.characterId).stats,"attack");
        for (const auto& batch:batches) {
            const auto source=batch.at("source").get<std::string>();
            const double base=key=="halo"?batch.at("attack").get<double>():attack;
            auto hit=Periodic(w,source,to,base,rate*batch.at("layers").get<int>());
            hit.periodicFactor*=policy.settlementFactor;
            Deal(w,events,{source,batch.value("skill",0),to},hit,"genesis","periodic",false,false,false,policy.minHpRatio);
        }
    }

    static bool ShiftPoison(const Json& field,const EntityRuntime& target)
    {
        return field.contains("policy") && field.at("policy").value("shiftPoison",false) && field.at("team")!=target.team;
    }

    void FieldTick(World& w,Events& events,const Json& field) const
    {
        auto batch=mechanics::Poison::Collect(w,"");
        std::erase_if(batch.get_ref<Json::array_t&>(),[&](const Json& m){
            return !ShiftPoison(field,Unit(w,m.at("target").get<std::string>()));
        });
        TickPoison(w,events,batch,1,field.at("source").get<std::string>());
    }

    std::pair<bool,double> PoisonCritical(World& w,const std::string& source,const std::string& to) const
    {
        double multiplier=1;
        bool crit=false;
        if (w.mechanics.contains("poisonCritProviders")) {
            const auto& providers=w.mechanics.at("poisonCritProviders");
            const auto& caster=Unit(w,source);
            for (const auto& provider:w.battle.entities) {
                if (!Active(provider) || provider.team!=caster.team || !providers.contains(provider.entityId)) continue;
                const auto out=Effects(w,source);
                const auto panel=CriticalStats::Panel(units_.at(caster.characterId).stats,out,TeamCrit(w,caster))
                    .Against(units_.at(Unit(w,to).characterId).stats,Effects(w,to),0);
                crit=std::generate_canonical<double,53>(w.random)<std::clamp(panel.chance,0.,1.);
                if (crit) multiplier=std::max(0.,panel.Factor(out.Get("overflowToCritDamage")));
                break;
            }
        }
        return {crit,multiplier};
    }

    // The custom program owns its formula. Stamp only periodic rows it just queued.
    void SettleCustomPoison(World& w,Events& events,const Json& mark,const Json& dot,double factor) const
    {
        const auto first=w.mechanics.contains("effectQueue")?w.mechanics.at("effectQueue").size():0;
        recipes_.NotifyOne({w,events},mark,"settle",dot,factor);
        if (!w.mechanics.contains("effectQueue")) return;
        auto& queue=w.mechanics.at("effectQueue");
        std::map<std::string,std::pair<bool,double>> rolls;
        for (auto i=first;i<queue.size();++i) {
            auto& item=queue.at(i);
            if (!item.contains("rule") || item.at("rule").value("periodicInstance",0LL)!=mark.at("instance")) continue;
            const auto target=item.at("target").get<std::string>();
            if (!rolls.contains(target)) rolls[target]=PoisonCritical(w,mark.at("source").get<std::string>(),target);
            const auto [critical,multiplier]=rolls.at(target);
            item["poisonDot"]=dot;
            item["poisonCritical"]=critical;
            item["poisonMultiplier"]=multiplier;
        }
    }

    void TickPoison(World& w,Events& events,const Json& batch,double factor,const std::string& trigger={},std::int64_t skill=0) const
    {
        for (const auto& mark:batch) {
            const auto source=mark.at("source").get<std::string>();
            const auto to=mark.at("target").get<std::string>();
            const auto instance=mark.at("instance").get<std::int64_t>();
            const bool native=mark.contains("poison");
            if (trigger.empty()) {
                const auto& marks=w.mechanics.at("timed");
                if (std::none_of(marks.begin(),marks.end(),[&](const Json& live){
                    return mechanics::Poison::UsesClock(live) && live.at("instance")==instance;
                })) continue;
            }
            if (!native) {
                if (Active(Unit(w,to))) SettleCustomPoison(w,events,mark,
                    {{"resource","poison"},{"instance",instance},{"automatic",trigger.empty()},
                     {"trigger",trigger},{"triggerSkill",skill}},factor);
                if (trigger.empty() && !w.mechanics.value("extraSelection",Json::object()).value("fullTurn",false))
                    mechanics::Buffs::Adjust({w,events},instance,-1);
                continue;
            }
            const auto& poison=mark.at("poison");
            if (Active(Unit(w,to))) {
                auto hit=Periodic(w,source,to,poison.at("attack").get<double>(),poison.at("rate").get<double>()*factor);
                Action strike{source,mark.at("sourceSkill").get<std::int64_t>(),to};
                strike.payload["dot"]={{"resource","poison"},{"instance",instance},{"automatic",trigger.empty()},
                    {"trigger",trigger},{"triggerSkill",skill}};
                const auto [crit,multiplier]=PoisonCritical(w,source,to);
                hit.critical=multiplier;
                Deal(w,events,strike,hit,"genesis","periodic",crit,false,false);
            }
            if (trigger.empty() && !w.mechanics.value("extraSelection",Json::object()).value("fullTurn",false) && !poison.at("locked").get<bool>()) mechanics::Buffs::Adjust({w,events},instance,-1);
        }
    }

    static void RecordLoss(World& w,Events& events,const EntityRuntime& u,double loss,bool attacked) {
        const int old=w.mechanics.value("bloodEarned",0);
        Modules::Loss(w,loss,attacked);
        const int now=w.mechanics.value("bloodEarned",0);
        if (now>old) events.push_back({{"type","bloodGained"},{"actor",u.entityId},{"before",old},{"after",now},
            {"added",now-old},{"reason",attacked?"attack":"hpLoss"}});
    }
    void ActiveLoss(World& w,Events& events,EntityRuntime& target,const std::string& source,
                    std::int64_t skill,double loss,const std::string& reason) const
    {
        auto& data=w.mechanics;
        const auto serial=data.value("lossSerial",0LL)+1;
        data["lossSerial"]=serial;
        Json event={{"type","hpLoss"},{"eventId",serial},{"skill",skill},{"source",source},
            {"target",target.entityId},{"amount",loss},{"reason",reason},{"lethal",Hp(w,target)<=0}};
        events.push_back(event);
        if (loss>0) recipes_.Run("activeLoss",{w,events},target,{source,skill,target.entityId,false,
            {{"reason",reason},{"loss",event}}});
    }

    void ApplyLoss(World& w,Events& events,const Json& item) const
    {
        auto& d=w.mechanics;
        const auto& row=item.at("rule");
        auto& owner=Unit(w,item.at("owner").get<std::string>());
        auto& target=Unit(w,item.at("target").get<std::string>());
        const auto& from=owner.entityId;
        const auto& to=target.entityId;
        const auto hp=Hp(w,target);
        const double input=recipes_.Scale(w,owner,target,row,0,item.at("lost").get<double>());
        const double amount=std::max(0.0,row.value("flat",0.0)+input*row.value("rate",1.0));
        const double floor=std::max(row.value("floor",0.0),static_cast<double>(target.maxHp)*std::max(row.value("floorRatio",0.0),from==to?row.value("selfFloorRatio",0.0):0.0));
        const double cap=row.contains("sourceMaxRatio")?static_cast<double>(owner.maxHp)*row.at("sourceMaxRatio").get<double>():amount;
        const double loss=std::min({amount,cap,std::max(0.0,hp-floor)});
        if (target.team=="ally") RecordLoss(w,events,target,loss*(1+row.value("extraBloodRatio",0.0)),false);
        d["hp"][to]=hp-loss;
        target.currentHp=static_cast<std::int64_t>(std::floor(hp-loss));
        ActiveLoss(w,events,target,from,item.at("skill").get<int>(),loss,row.value("reason","hpLoss"));
        target.dead=hp<=loss;
    }

    void Drain(World& w,Events& events,std::size_t start,const Action* current=nullptr,Json* actionHeals=nullptr) const
    {
        Json standalone;
        auto& d=w.mechanics;
        mechanics::Buffs::SyncHealth(w);
        std::size_t steps=0;
        while (start<events.size() || (d.contains("effectQueue") && !d.at("effectQueue").empty())) {
            if (++steps>2048) throw std::runtime_error("RULE_CHAIN_LIMIT");
            if (start<events.size()) {
                Json ev=events[start++];
                if (ev.value("type","")=="powerChange") {
                    ev["type"]="resourceChanged";
                    ev["resource"]="power";
                }
                const auto kind=ev.value("type","");
                if (kind=="positionsSampled" && ev.contains("positions")) {
                    auto& source=Unit(w,ev.at("actor").get<std::string>());
                    recipes_.Run(kind,{w,events},source,{source.entityId,0,source.entityId,false,{{"positions",ev.at("positions")}}});
                }
                if ((kind=="positionMove" || kind=="positionSwap") && ev.contains("from")) {
                    const auto moved=[&](const std::string& uid,int from,int to) {
                        auto& unit=Unit(w,uid);
                        Json path=Json::array();
                        for (int i=from;i!=to;) {i+=from<to?1:-1;path.push_back(i);}
                        const Json movement={{"from",from},{"to",to},{"path",path},{"initiator",ev.at("actor")}};
                        recipes_.Run("positionChanged",{w,events},unit,{uid,0,uid,false,{{"movement",movement}}});
                    };
                    moved(ev.at("actor").get<std::string>(),ev.at("from"),ev.at("position"));
                    if (kind=="positionSwap") moved(ev.at("other").get<std::string>(),ev.at("position"),ev.at("from"));
                }
                if (kind=="fieldReplaced" && ev.contains("field") && ev.at("field").contains("policy") &&
                    ev.at("field").at("policy").value("shiftPoison",false)) {
                    FieldTick(w,events,ev.at("field"));
                }
                if (kind=="hpLoss" || kind=="healing" || kind=="damage") {
                    const auto holder=ev.at(kind=="hpLoss"?"target":"recipient").get<std::string>();
                    recipes_.Notify({w,events},holder,kind=="hpLoss"?"hpLoss":kind=="healing"?"receivedHeal":"afterDamage",ev);
                }
                if (ev.contains("mark") && ev.at("mark").contains("target")) {
                    const auto& mark=ev.at("mark");
                    auto& u=Unit(w,mark.at("target").get<std::string>());
                    Action trigger{u.entityId,0,u.entityId,false,{{"eventBuff",mark.value("id",0)},
                        {"eventFeatures",mark.value("featureIds",Json::array())},{"eventTypeId",mark.value("typeId",Json())},{"origin",kind}}};
                    if (mark.contains("definitionId")) {
                        if (kind=="status") recipes_.NotifyOne({w,events},mark,"apply",ev);
                        if (kind=="refreshed") recipes_.NotifyOne({w,events},mark,"refresh",ev);
                        if (kind=="buffTriggered") recipes_.NotifyOne({w,events},mark,"chargeChanged",ev);
                        if (kind=="buffStacksChanged") recipes_.NotifyOne({w,events},mark,"stackChanged",ev);
                        if (kind=="durationChanged") recipes_.NotifyOne({w,events},mark,"durationChanged",ev);
                        if (kind=="expired" || kind=="consumed" || kind=="dispelled" || kind=="replaced") {
                            if (kind!="replaced") recipes_.NotifyOne({w,events},mark,kind=="expired"?"expire":kind=="consumed"?"consume":"dispel",ev);
                            recipes_.NotifyOne({w,events},mark,"remove",ev);
                        }
                    }
                    if (mark.value("shield",false) && (kind=="dispelled" || kind=="expired" || kind=="consumed"))
                        mechanics::Shields::Absorb(w,u,0);
                    if (current && (kind=="status" || kind=="refreshed") && mark.value("negative",false)) {
                        const auto category=mark.value("category","");
                        const auto from=ev.value("applier",mark.value("source",""));
                        if ((category=="weakening" || category=="ailment" || category=="control") &&
                            !from.empty() && Unit(w,from).team==Unit(w,current->actor).team) {
                            Json info={{"source",from},{"target",u.entityId},{"category",category},{"actionActor",current->actor},
                                {"actionSkill",current->skill},{"sourceSkill",ev.value("appliedSkill",mark.value("sourceSkill",0))},
                                {"derived",ev.value("derived",false)},{"buffId",mark.at("id")},{"refresh",kind=="refreshed"}};
                            events.push_back({{"type","debuffApplied"},{"application",info}});
                            if (!info.at("derived").get<bool>()) {
                                auto notice=*current;
                                notice.actor=from;
                                notice.target=u.entityId;
                                notice.payload["application"]=info;
                                const auto first=events.size();
                                for (auto& peer:w.battle.entities)
                                    if (Active(peer) && peer.team==Unit(w,from).team)
                                        recipes_.Run("allyDebuffApplied",{w,events},peer,notice,recipes_.stat(w,peer,"attack"));
                                for (auto n=first;n<events.size();++n)
                                    if (events[n].value("type","")=="status" || events[n].value("type","")=="refreshed")
                                        events[n]["derived"]=true;
                            }
                        }
                    }
                    if (kind=="status") recipes_.Run("buffAdded",{w,events},u,trigger);
                    if (kind=="refreshed") recipes_.Run("buffRefreshed",{w,events},u,trigger);
                    if (kind=="dispelled") recipes_.Run("buffDispelled",{w,events},u,trigger);
                    if (kind=="consumed" || kind=="expired" || kind=="dispelled" || kind=="replaced")
                        recipes_.Run("buffRemoved",{w,events},u,trigger);
                }
                if (kind=="transfer") {
                    const auto id=ev.at("actor").get<std::string>();
                    auto& source=Unit(w,id);
                    Action transfer{id,0,id,false,ev};
                    transfer.payload["eventResource"]=ev.at("resource");
                    transfer.payload["reason"]=ev.at("direction");
                    for (auto& peer:w.battle.entities) if (Active(peer) && source.team==peer.team)
                        recipes_.Run(peer.entityId==id?"transfer":"allyTransfer",{w,events},peer,transfer,recipes_.stat(w,peer,"attack"));
                }
                if (kind=="healing" && ev.contains("rawEffective")) {
                    auto& patient=Unit(w,ev.at("recipient").get<std::string>());
                    const auto healer=ev.at("source").get<std::string>();
                    Action restored{healer,ev.value("skill",0),patient.entityId,false,{{"healing",ev}}};
                    recipes_.Run("receivedHeal",{w,events},patient,restored,recipes_.stat(w,patient,"attack"));
                }
                if (kind=="bloodGained") {
                    const auto id=ev.at("actor").get<std::string>();
                    for (auto& peer:w.battle.entities)
                        if (Active(peer) && peer.team=="ally")
                            recipes_.Run(kind,{w,events},peer,{id,0,id,false,ev},recipes_.stat(w,peer,"attack"));
                }
                if (kind=="layersApplied") {
                    auto& source=Unit(w,ev.at("actor").get<std::string>());
                    Action trigger{source.entityId,ev.at("skill").get<int>(),ev.at("target").get<std::string>(),false,ev};
                    trigger.payload["eventResource"]=ev.at("resource");
                    trigger.payload["extraAction"]=ev.at("extra");
                    recipes_.Run("layersApplied",{w,events},source,trigger,ev.at("attack").get<double>());
                    for (auto& peer:w.battle.entities)
                        if (Active(peer) && peer.team==source.team && peer.entityId!=source.entityId)
                            recipes_.Run("allyLayersApplied",{w,events},peer,trigger,recipes_.stat(w,peer,"attack"));
                }
                if ((kind=="objectTick" || kind=="objectRemoved" || kind=="resourceChanged" || kind=="resourceSpent") &&
                    ev.contains("actor") && ev.contains("resource")) {
                    auto& u=Unit(w,ev.at("actor").get<std::string>());
                    Action trigger{u.entityId,0,u.entityId,false,{{"eventResource",ev.at("resource")}}};
                    if (kind=="resourceChanged") {
                        trigger.payload["reason"]=ev.value("reason","");
                        if (ev.at("resource")=="gauge")
                            trigger.payload["gaugeType"]=d.contains("alternateGauge") && d.at("alternateGauge").contains(u.entityId)?"alternate":"moxie";
                        trigger.payload["spent"]=ev.value("spent",0);
                        trigger.payload["extraAction"]=ev.value("extra",false);
                        trigger.skill=ev.value("skill",0);
                        trigger.ultimate=ev.value("reason","")=="ritual";
                        trigger.payload["before"]=ev.at("before");
                        trigger.payload["after"]=ev.at("after");
                        trigger.payload["overflow"]=ev.value("overflow",0LL);
                        trigger.payload["delta"]=ev.at("after").get<double>()-ev.at("before").get<double>();
                    }
                    recipes_.Run(kind,{w,events},u,trigger);
                    if (kind=="resourceChanged" && ev.at("before")!=ev.at("after"))
                        for (auto& peer:w.battle.entities)
                            if (Active(peer) && peer.team==u.team && peer.entityId!=u.entityId)
                                recipes_.Run("allyResourceChanged",{w,events},peer,trigger,recipes_.stat(w,peer,"attack"));
                    if (ev.value("overflow",0LL)>0) recipes_.Run("overflow",{w,events},u,trigger);
                    if (kind=="resourceChanged" && ev.at("before")>ev.at("after"))
                        recipes_.Run("resourceSpent",{w,events},u,trigger);
                }
                continue;
            }
            const Json item=d.at("effectQueue").front();
            d.at("effectQueue").erase(0);
            if (item.contains("settleMark")) {
                const auto& m=item.at("settleMark");
                const auto factor=item.at("factor").get<double>();
                const auto native=m.value("native","");
                const auto to=m.at("target").get<std::string>();
                if (mechanics::Poison::UsesClock(m))
                    TickPoison(w,events,Json::array({m}),factor,item.at("trigger").get<std::string>(),item.at("triggerSkill").get<std::int64_t>());
                else if (native=="burn" || native=="halo") {
                    const auto from=m.at("source").get<std::string>();
                    const auto policy=mechanics::LayeredDot::Rules(w,to,native);
                    if (policy.immune) continue;
                    const auto panel=native=="halo"?m.at("attack").get<double>():recipes_.stat(w,Unit(w,to),"attack");
                    auto hit=Periodic(w,from,to,panel,.04*factor*m.at("layers").get<int>());
                    hit.periodicFactor*=policy.settlementFactor;
                    Deal(w,events,{from,m.value("skill",0),to},hit,"genesis","periodic",false,false,false,policy.minHpRatio);
                } else recipes_.NotifyOne({w,events},m,"settle",item,factor);
                continue;
            }
            const auto& row=item.at("rule");
            const auto op=row.at("op").get<std::string>();
            auto& owner=Unit(w,item.at("owner").get<std::string>());
            auto toId=item.at("target").get<std::string>();
            const auto selector=row.value("target","");
            if (op=="heal" && (selector=="lowestHp" || selector=="lowestHpRatio")) {
                toId.clear();
                double best=0;
                for (const auto& peer:w.battle.entities) {
                    if (peer.team!=owner.team || !Active(peer) || Hp(w,peer)<=0) continue;
                    const double score=Hp(w,peer)/(selector=="lowestHpRatio"?static_cast<double>(peer.maxHp):1.);
                    if (toId.empty() || score<best) { best=score; toId=peer.entityId; }
                }
                if (toId.empty()) continue;
            }
            auto& target=Unit(w,toId);
            const auto& from=owner.entityId;
            const auto& to=target.entityId;
            const auto& stats=units_.at(owner.characterId).stats;
            const auto out=Effects(w,from);
            if (op=="equalize") {
                double total=0,capacity=0;
                for (const auto& u:w.battle.entities) if (Active(u) && u.team==owner.team) {
                    total+=Hp(w,u);
                    capacity+=static_cast<double>(u.maxHp);
                }
                if (capacity>0) for (auto& u:w.battle.entities) if (Active(u) && u.team==owner.team) {
                    const double before=Hp(w,u);
                    const double after=total*static_cast<double>(u.maxHp)/capacity;
                    d["hp"][u.entityId]=after;
                    u.currentHp=static_cast<std::int64_t>(std::floor(after));
                    events.push_back({{"type","hpRedistributed"},{"source",from},{"target",u.entityId},{"before",before},{"after",after}});
                }
                continue;
            }
            if (op=="hpLoss") {
                ApplyLoss(w,events,item);
                continue;
            }
            const double input=recipes_.Scale(w,owner,target,row,0,item.at("lost").get<double>());
            const double amount=std::max(0.0,row.value("flat",0.0)+input*row.value("rate",1.0));
            if (op=="heal" || op=="lifesteal") {
                const bool canCrit=op=="heal" && !mechanics::Recipes::UsesMissing(row) && row.value("critical",true);
                const auto criticalPanel=CriticalStats::Panel(stats,out,TeamCrit(w,owner));
                const bool crit=canCrit && HealingCritical(w,actionHeals?*actionHeals:standalone[item.at("skill").dump()],
                    from,to,criticalPanel.chance+out.Get("healCrit"));
                const auto healStart=events.size();
                Heal(w,events,from,target,amount,crit?criticalPanel.multiplier:1,crit);
                if (events.size()>healStart && events.back().value("type","")=="healing") events.back()["skill"]=row.value("sourceSkill",item.at("skill").get<int>());
            } else if (op=="stableGenesis") {
                StableGenesis(w,events,{from,item.at("skill").get<int>(),to},amount);
            } else if (op=="damage" && row.contains("periodicInstance")) {
                Action periodic{from,item.at("skill").get<int>(),to};
                periodic.payload["dot"]={{"resource","buff"},{"instance",row.at("periodicInstance")},{"automatic",row.at("automatic")}};
                if (item.contains("poisonDot")) periodic.payload["dot"]=item.at("poisonDot");
                auto hit=Periodic(w,from,to,amount,1);
                hit.critical=item.value("poisonMultiplier",1.);
                Deal(w,events,periodic,hit,"genesis","periodic",item.value("poisonCritical",false),false,false);
            } else if (op=="damage") {
                Hit hit;
                hit.attack=amount;
                const auto category=row.value("kind","genesis");
                const auto& atk=units_.at(owner.characterId).stats;
                const auto& def=units_.at(target.characterId).stats;
                const auto in=Effects(w,to);
                hit.genesis=category=="genesis";
                hit.finalFactor=d.value("additionalScale",1.0)*row.value("factor",1.0);
                hit.genesisBonus=out.Get("genesis")-in.Get("genesisReduction");
                const bool advantage=!hit.genesis && Attributes::Advantage(owner.career,target.career);
                if (!hit.genesis) {
                    const bool mental=category=="mental";
                    if (!mental && category!="reality") throw std::runtime_error("INVALID_EXTRA_DAMAGE_KIND");
                    hit.defense=in.Stat(def,mental?"mdefense":"defense");
                    hit.defenseDown=std::min(1.0,in.Get(mental?"mentalDown":"realityDown"));
                    hit.penetration=std::min(1.0,out.Get("penetration"));
                    if (advantage) hit.restraint=std::max(0.0,1.30+out.Get("restraint")+in.Get("restraintTaken"));
                    hit.bonus=(atk.value("addDmg",0.0)-def.value("dropDmg",0.0))/1000+
                        out.Get("damage")-in.Get("reduction")+in.Get("taken")+out.Get(mental?"mental":"reality");
                    hit.finalFactor*=out.independent*in.independent*std::max(0.0,1+out.Get("finalDamage")-in.Get("finalReduction"));
                }
                bool critical=false;
                if (row.value("ritualPower",false)) {hit.useGenesisPower=true;hit.power=out.Power(true,false);}
                if (row.value("independentCrit",false)) {
                    auto criticalPanel=CriticalStats::Panel(atk,out,TeamCrit(w,owner)).Against(def,in);
                    const auto chance=row.value("critChance",criticalPanel.chance);
                    if (!(chance>=0 && chance<=1) && row.contains("critChance")) throw std::runtime_error("INVALID_CRIT_CHANCE");
                    criticalPanel.chance=chance;
                    critical=chance>=1 || (chance>0 && std::generate_canonical<double,53>(w.random)<chance);
                    if (critical) hit.critical=criticalPanel.Factor(out.Get("overflowToCritDamage"));
                }
                Deal(w,events,{from,row.value("sourceSkill",item.at("skill").get<int>()),to},hit,category,"extra",critical,false,advantage);
            } else throw std::runtime_error("UNKNOWN_QUEUED_EFFECT");
        }
    }

    // Inventory is a weight table. Only a successfully played natural card spends stock.
    void SyncDeck(World& w) const {
        auto& deck=w.mechanics["deck"];
        if (!deck.is_object()) deck=Json::object();
        std::set<std::string> active;
        for (const auto& u:w.battle.entities) if (Active(u) && u.team=="ally") {
            active.insert(u.entityId);
            if (!deck.contains(u.entityId))
                for (int root:units_.at(u.characterId).ordinary) deck[u.entityId][std::to_string(root)]=8;
        }
        for (auto it=deck.begin();it!=deck.end();)
            if (!active.contains(it.key())) it=deck.erase(it); else ++it;
        for (const auto& owner:deck) for (const auto& n:owner) if (n>0) return;
        for (auto& owner:deck) for (auto& n:owner) n=8;
    }

    static const CardState* Draw(World& w,const std::vector<CardState>& pool) {
        const auto& deck=w.mechanics.at("deck");
        auto weight=[&](const CardState& c) {return deck.at(c.uid).value(std::to_string(c.stockRoot),0);};
        int total=0;
        for (const auto& c:pool) total+=weight(c);
        if (!total) return nullptr;
        int index=static_cast<int>(Pick(w,total));
        for (const auto& c:pool) if ((index-=weight(c))<0) return &c;
        return nullptr;
    }

    void Begin(World& w, Events& events) const override { StartRound(w,events,{}); }
    void StartRound(World& w,Events& events,const std::function<bool()>& settle) const override
    {
        Initialize(w,events); // Direct rule simulations can also start here.
        const auto signalStart=events.size();
        auto& b=w.battle;
        auto& data=w.mechanics;
        if (data.contains("choices")) {
            auto& choices=data.at("choices");
            for (auto it=choices.begin();it!=choices.end();)
                if (it->value("expireRound",false) && it->at("issuedRound")!=b.round) it=choices.erase(it); else ++it;
            if (data.contains("requiredChoices")) {
                auto& queue=data.at("requiredChoices");
                for (auto it=queue.begin();it!=queue.end();)
                    if (!choices.contains(it->get<std::string>())) it=queue.erase(it); else ++it;
            }
        }
        SyncGauge(w);
        tuning::Gain(data.at("tuning"),0,0,0,true);
        if (data.contains("circle") && data.at("circle").contains("policy") &&
            data.at("circle").at("policy").value("shiftPoison",false)) {
            FieldTick(w,events,data.at("circle"));
        }
        mechanics::StartTeam(w,events,passive_);
        const bool full=data.value("extraSelection",Json::object()).value("fullTurn",false);
        const auto existing=data.value("nextBuffInstance",0LL);
        // Let the last live turn reach the callback before its duration expires.
        for (const auto& u:b.entities) if (Active(u)) recipes_.Notify({w,events},u.entityId,"roundStart");
        // Snapshot order is insertion order. Check the turn limit in Session before ticking.
        if (!data.contains("timed")) data["timed"] = Json::array();
        auto& timed = data.at("timed");
        Json keep = Json::array();
        for (auto mark : timed)
        {
            if (mark.value("instance",0LL)>existing) { keep.push_back(mark); continue; }
            if (mark.at("id")==5022)
            {
                std::vector<CardState*> choices;
                for (auto& card:b.hand)
                {
                    const auto* rule=Cards().Find(static_cast<int>(card.skillId));
                    if (mark.at("target")==card.uid && rule && rule->nextSkillId>0 && Active(Unit(w,card.uid)))
                        choices.push_back(&card);
                }
                if (!choices.empty())
                {
                    auto& card=*choices[Pick(w,choices.size())];
                    card.skillId=Cards().Find(static_cast<int>(card.skillId))->nextSkillId;
                    events.push_back({{"type","spellEnhanced"},{"actor",card.uid},{"skill",card.skillId}});
                }
            }
            if (mark.at("id")==600101)
            {
                const auto source=mark.at("source").get<std::string>();
                auto& patient=Unit(w,mark.at("target").get<std::string>());
                if (Active(patient))
                {
                    const auto& panel=units_.at(Unit(w,source).characterId).stats;
                    const auto mods=Effects(w,source);
                    const auto criticalPanel=CriticalStats::Panel(panel,mods,TeamCrit(w,Unit(w,source)));
                    const bool crit=std::generate_canonical<double,53>(w.random)<criticalPanel.chance+mods.Get("healCrit");
                    const auto factor=crit?criticalPanel.multiplier:1;
                    Heal(w,events,source,patient,mark.at("value").get<double>(),factor,crit,true);
                }
            }
            if (mark.value("roundHeal",0.0)>0) {
                auto& patient=Unit(w,mark.at("target").get<std::string>());
                Heal(w,events,mark.at("source").get<std::string>(),patient,
                    static_cast<double>(patient.maxHp)*mark.at("roundHeal").get<double>(),1,false,true);
            }
            if (full || mark.value("clock","round")!="round") { keep.push_back(mark); continue; }
            const int left=mark.at("left").get<int>();
            if (mechanics::Buffs::Permanent(mark)) { keep.push_back(mark); continue; }
            mark["left"]=std::max(0,left-1);
            if (left>1) keep.push_back(mark);
            else events.push_back({{"type", "expired"}, {"mark", mark}});
        }
        timed = std::move(keep);
        TickObjects(w,events);
        Drain(w,events,signalStart);
        const auto roundStart=events.size();
        for (const auto& u:b.entities) if (Active(u))
            mechanics::Buffs::Trigger({w,events},u.entityId,"roundStart");
        for (auto& u:b.entities) if (Active(u))
            recipes_.Run("roundStart",{w,events},u,{u.entityId,0});
        Drain(w,events,roundStart);
        SyncGauge(w);
        for (auto& u:b.entities) mechanics::Shields::Absorb(w,u,0);
        if (settle && !settle()) return;
        SyncDeck(w);
        b.actPoint = 0;
        int front = 0;
        bool reserve = false;
        std::vector<CardState> pool;
        std::vector<CardState> ultimates;
        for (auto& u : b.entities)
        {
            if (u.team != "ally") continue;
            if (u.isSub && !u.dead) reserve = true;
            if (!Active(u)) continue;
            ++front;
            b.actPoint += 1 + Extra(u);
            if (data.contains("nextAP")) b.actPoint+=data.at("nextAP").value(u.entityId,0);
            CardState card;
            card.uid = u.entityId;
            const auto& profile=units_.at(u.characterId);
            for (int skill : profile.ordinary)
            {
                card.skillId = card.stockRoot = skill;
                pool.push_back(card);
            }
            for (int id:profile.rituals)
                if (profile.CanDeal(id,u.exPoint) && !profile.manual.contains(id) && !Policy(w,u).blockDeal) {
                    if (profile.automatic.contains(id)) {
                        w.reactions.push_back({u.entityId,id,"",true,{{"extraAction",true},{"autoTarget",true},{"origin","autoRitual"}}});
                    } else { card.skillId=id; ultimates.push_back(card); }
                }
        }
        data.erase("nextAP");
        std::erase_if(b.hand, [&](const auto& c) {
            auto& u = Unit(w, c.uid);
            const auto& profile=units_.at(u.characterId);
            return !Active(u) || (profile.Ritual(c.skillId) && (Policy(w,u).blockDeal || profile.automatic.contains(c.skillId) || !profile.CanDeal(c.skillId,u.exPoint)));
        });
        const auto cap = static_cast<std::size_t>(HandLimit(front, reserve));
        const auto exempt=[&](const CardState& card) {
            return card.ignoreHandLimit || units_.at(Unit(w,card.uid).characterId).exempt.contains(card.skillId);
        };
        const auto used=[&]() { return static_cast<std::size_t>(std::count_if(b.hand.begin(),b.hand.end(),
            [&](const auto& card){return !exempt(card);})); };
        for (const auto& card : ultimates)
        {
            if (used()>=cap && !exempt(card)) continue;
            if (std::none_of(b.hand.begin(), b.hand.end(), [&](const auto& c) {
                    return c.uid == card.uid && c.skillId == card.skillId;
                })) b.hand.push_back(card);
        }
        for (const auto& copy:w.nextHand)
        {
            const auto* rule=Cards().Find(copy.skillId);
            const auto& owner=Unit(w,copy.uid);
            if (!Active(owner) || !rule || !rule->playable ||
                (rule->isBigSkill && (Policy(w,owner).blockDeal || owner.exPoint<units_.at(owner.characterId).Cost(copy.skillId)))) continue;
            b.hand.push_back(copy);
            events.push_back({{"type","cardCreated"},{"actor",copy.uid},{"skill",copy.skillId}});
        }
        w.nextHand.clear();
        const bool opening=!full && b.round==1 && !data.value("openingDealt",false);
        if (opening) {
            data["openingDealt"]=true;
            std::shuffle(pool.begin(),pool.end(),w.random);
            const auto slots=cap>used()?cap-used():0;
            for (size_t i=0;i<slots && !pool.empty();++i) b.hand.push_back(pool[i%pool.size()]);
        }
        for (int pass=0;pass<2;++pass) {
            const auto occupied=used();
            for (size_t i=occupied;i<cap && !pool.empty();++i) {
                auto* c=Draw(w,pool);
                if (!c) break;
                b.hand.push_back(*c);
            }
            std::vector<std::string> owners;
            CombineAdjacentCards(b.hand,Cards(),&owners);
            tuning::Gain(data.at("tuning"),0,0,static_cast<int>(owners.size()));
            const auto mergeStart=events.size();
            for (const auto& id:owners) Gain(w,Unit(w,id),events);
            Drain(w,events,mergeStart);
        }
        mechanics::RefreshSources(w,events,passive_);
        w.mechanics.erase("openingReplay");
        Modules::Deal(w,[&](const CardState& card) {
            return units_.at(Unit(w,card.uid).characterId).Ritual(card.skillId);
        },[&](const CardState& card) {
            const auto* info=Cards().Find(static_cast<int>(card.skillId));
            return info?info->effectTag:0;
        });
        const auto before=events.size();
        for (auto& u:b.entities) if (Active(u) && u.team=="ally")
            recipes_.Run("beforeSelect",{w,events},u,{u.entityId,0});
        Drain(w,events,before);
    }

    static bool PendingChoice(const World& w)
    {
        return w.mechanics.contains("requiredChoices") && !w.mechanics.at("requiredChoices").empty();
    }

    void Tune(World& w,const Json& request,Events& events) const override
    {
        auto& b=w.battle;
        if (PendingChoice(w)) {
            if (!request.is_object() || !request.contains("choice") ||
                request.at("choice")!=w.mechanics.at("requiredChoices").front())
                throw std::runtime_error("CHOICE_REQUIRED");
            for (const auto& [field,value]:request.items())
                if (field!="choice" && field!="counts" && field!="target")
                    throw std::runtime_error("INVALID_CHOICE");
        }
        if (request.contains("choice")) {
            auto& choices=w.mechanics.at("choices");
            const auto key=request.at("choice").get<std::string>();
            const auto spec=choices.at(key);
            if (!spec.value("enabled",true)) throw std::runtime_error("CHOICE_DISABLED");
            auto& owner=Unit(w,spec.at("owner").get<std::string>());
            const auto& counts=request.at("counts");
            if (!Active(owner) || owner.team!="ally" || !counts.is_object() || counts.size()!=spec.at("options").size())
                throw std::runtime_error("INVALID_CHOICE");
            int sum=0;
            for (const auto& option:spec.at("options")) {
                const auto& n=counts.at(option.at("id").get<std::string>());
                if (!n.is_number_integer() || n<0 || n>option.at("limit")) throw std::runtime_error("INVALID_CHOICE_COUNT");
                sum+=n.get<int>();
            }
            if (sum!=spec.at("total")) throw std::runtime_error("INVALID_CHOICE_TOTAL");
            const auto target=request.value("target","");
            if (spec.contains("targets")) {
                const auto& u=Unit(w,target);
                if (!Active(u) || (spec.value("excludeSelf",false) && target==owner.entityId) || u.team!=spec.at("targets").get<std::string>()) throw std::runtime_error("INVALID_CHOICE_TARGET");
            } else if (!target.empty()) throw std::runtime_error("INVALID_CHOICE_TARGET");
            Json receipt={{"type","choiceConfirmed"},{"id",key},{"owner",owner.entityId},{"counts",counts},{"target",target}};
            if (spec.contains("cost")) {
                const auto& cost=spec.at("cost");
                const auto resource=cost.at("resource").get<std::string>();
                if (resource.empty() || !cost.at("amount").is_number_integer() || cost.at("amount")<1 ||
                    cost.at("amount")>2147483647) throw std::runtime_error("INVALID_CHOICE_COST");
                auto& pool=w.mechanics["charges"][owner.team];
                int balance=pool.is_object()?pool.value(resource,0):0;
                int fee=cost.at("amount").get<int>();
                if (balance<fee) throw std::runtime_error("INSUFFICIENT_TEAM_RESOURCE");
                pool[resource]=balance-fee;
                events.push_back({{"type","teamPayment"},{"ok",true},{"key",key},{"resource",resource},{"before",balance},{"after",balance-fee}});
            }
            if (spec.value("required",false)) {
                auto& queue=w.mechanics.at("requiredChoices");
                queue.erase(queue.begin());
            }
            if (!spec.value("repeatable",false)) choices.erase(key);
            events.push_back(receipt);
            w.mechanics["resolvingChoice"]=true;
            recipes_.Run("choiceConfirmed",{w,events},owner,{owner.entityId,0,target,false,{{"choice",receipt}}});
            Drain(w,events,0);
            w.mechanics.erase("resolvingChoice");
            if (spec.value("layout","")=="turnButton" && !w.mechanics.contains("turnRequest"))
                throw std::runtime_error("TURN_NOT_GRANTED");
            if (w.mechanics.contains("turnRequest")) {
                auto& req=w.mechanics.at("turnRequest");
                if (req.at("actor")!=owner.entityId || w.mechanics.contains("extraSelection") ||
                    w.mechanics.contains("pendingSelection") || PendingChoice(w) ||
                    std::any_of(w.reactions.begin(),w.reactions.end(),[](const Action& a){return a.payload.value("immediateChoice",false);}))
                    throw std::runtime_error("TURN_CONFLICT");
                const auto& profile=units_.at(owner.characterId);
                const int tail=req.value("tailSkill",0);
                if (tail && (!profile.actionSkills.contains(tail) || !rates_.contains(tail))) throw std::runtime_error("INVALID_TAIL_SKILL");
                req["tailUltimate"]=profile.Ritual(tail);
                if (!req.value("fullTurn",false)) {
                    if (!req.value("inheritHand",true)) w.battle.hand.clear();
                    for (int skill:req.value("cards",std::vector<int>{})) {
                        if (!profile.actionSkills.contains(skill) || !Cards().Find(skill) || w.battle.hand.size()>=128)
                            throw std::runtime_error("INVALID_TURN_CARD");
                        CardState card;
                        card.uid=owner.entityId;
                        card.skillId=skill;
                        w.battle.hand.push_back(card);
                    }
                    const auto actors=req.value("actors",std::set<std::string>{});
                    const auto skills=req.value("skills",std::set<int>{});
                    std::erase_if(w.battle.hand,[&](const auto& card) {
                        return (!actors.empty() && !actors.contains(card.uid)) ||
                            (!skills.empty() && !skills.contains(static_cast<int>(card.skillId))) ||
                            !Active(Unit(w,card.uid));
                    });
                    if (w.battle.hand.empty() || std::none_of(w.battle.hand.begin(),w.battle.hand.end(),[&](const auto& card){
                        return !card.unnamedLocked && !Controlled(w,{card.uid,card.skillId,"",units_.at(Unit(w,card.uid).characterId).Ritual(card.skillId)});
                    })) throw std::runtime_error("NO_TURN_CARDS");
                }
            }
            SyncGauge(w);
            for (const auto& event:events) if (event.value("type","")=="packageError" ||
                (event.value("type","")=="teamPayment" && !event.value("ok",false))) throw std::runtime_error("CHOICE_EFFECT_FAILED");
            return;
        }
        auto& t=w.mechanics.at("tuning");
        const int id=request.at("id").get<int>();
        const auto& skill=tuning::Spend(t,id,static_cast<int>(b.round));
        if (skill.at("effect")=="upgrade")
        {
            CardState joker;
            joker.skillId=enum_value::kUniversalCard1;
            auto& card=b.hand.at(request.at("index").get<size_t>());
            if (!CanCombineWithUniversalCard(joker,card,Cards()))
                throw std::runtime_error("INVALID_UNIVERSAL_TARGET");
            CombineUniversalIntoCard(card,joker,Cards());
        }
        else if (skill.at("effect")=="reroll")
        {
            SyncDeck(w);
            std::map<int,std::vector<CardState>> pool;
            for (const auto& u:b.entities) if (u.team=="ally" && Active(u))
                for (int first:units_.at(u.characterId).ordinary)
                {
                    int next=first;
                    for (int rank=1;rank<=3 && next;++rank)
                    {
                        const auto* info=Cards().Find(next);
                        if (!info || info->isBigSkill || !info->playable) break;
                        CardState c;
                        c.uid=u.entityId;
                        c.skillId=next; c.stockRoot=first;
                        pool[info->skillLevel].push_back(c);
                        next=info->nextSkillId;
                    }
                }
            bool eligible=false;
            for (auto& c:b.hand)
            {
                const auto* info=Cards().Find(c.skillId);
                if (!info || info->isBigSkill || IsUniversalCard(c.skillId) ||
                    IsSpecialCardById(c.uid,c.skillId) || c.tempCard || c.energy || !c.enchants.empty() ||
                    !c.extraInfos.empty()) continue;
                const auto& choices=pool[info->skillLevel];
                if (choices.empty()) continue;
                auto* replacement=Draw(w,choices);
                if (!replacement) continue;
                c=*replacement;
                eligible=true;
            }
            if (!eligible) throw std::runtime_error("NO_REROLL_TARGET");
        }
        else throw std::runtime_error("UNKNOWN_TUNING_EFFECT");
        std::vector<std::string> owners;
        CombineAdjacentCards(b.hand,Cards(),&owners);
        const auto mergeStart=events.size();
        for (const auto& owner:owners) Gain(w,Unit(w,owner),events);
        Drain(w,events,mergeStart);
        tuning::Gain(t,0,0,static_cast<int>(owners.size()));
        events.push_back({{"type","tuning"},{"skill",id},{"power",t.at("power")}});
    }

    bool Controlled(const World& w,const Action& a) const override
    {
        if (a.payload.value("contractFinish",false) && a.payload.value("extraAction",false))
            return !mechanics::Moxie::Linked(w,a.actor);
        if (a.ultimate && a.payload.contains("contractSource"))
            return !mechanics::Moxie::Linked(w,a.actor) || w.mechanics.at("contracts").value(a.actor,"")!=a.payload.at("contractSource").get<std::string>();
        if (a.ultimate) for (const auto& u:w.battle.entities)
            if (u.entityId==a.actor && Policy(w,u).blockUse) return true;
        if (a.payload.value("extraAction",false) && a.payload.value("ignoreControl",false)) return false;
        return (!a.payload.value("extraAction",false) && mechanics::Recipes::Locked(w,a.actor)) ||
            LocalRulesBase::Controlled(w,a);
    }

    Draft Plan(World& w, const Json& ops) const override
    {
        if (PendingChoice(w)) throw std::runtime_error("CHOICE_REQUIRED");
        if (!ops.is_array()) throw std::runtime_error("INVALID_OPERATIONS");
        for (const auto& op : ops)
        {
            if (op.contains("tuning") || op.contains("param3") || op.contains("cardParam1") ||
                (op.contains("operType") && op.at("operType") == 2 && op.contains("param2")))
                throw std::runtime_error("UNSUPPORTED_STAGE_PAYLOAD");
        }
        std::vector<std::string> owners;
        auto draft = PlanCards(w, ops, Cards(), &owners);
        for (const auto& id : owners) Gain(w,Unit(w,id),draft.selectionEvents);
        Drain(w,draft.selectionEvents,0);
        draft.canSubmit = draft.remaining == 0 || w.battle.hand.empty();
        std::map<std::string,int> reserved;
        World projection;
        projection.battle=w.battle;
        for (const auto* key:{"timed","cardLocks","contracts","nextBuffInstance","charges","hp","portrays","history","damageFamilies"})
            if (w.mechanics.contains(key)) projection.mechanics[key]=w.mechanics.at(key);
        for (auto& a : draft.actions)
        {
            if (a.played && a.played->unnamedLocked) throw std::runtime_error("CARD_LOCKED");
            const auto& caster=Unit(w,a.actor);
            if (mechanics::Recipes::Locked(projection,a.actor) || (LocalRulesBase::Controlled(projection,a) && !LocalRulesBase::Controlled(w,a))) throw std::runtime_error("CARD_LOCKED");
            recipes_.ProjectLocks(projection,caster,a);
            if (recipes_.NeedsCard(caster.characterId,a.skill)!=a.selected.has_value())
                throw std::runtime_error("CARD_SELECTION_REQUIRED");
            if (a.ultimate)
            {
                const auto& owner=Unit(w,a.actor);
                const auto& profile=units_.at(owner.characterId);
                const auto skill=static_cast<int>(a.skill);
                if (Policy(w,owner).blockUse || !profile.CanDeal(skill,owner.exPoint-reserved[a.actor])) throw std::runtime_error("INSUFFICIENT_MOXIE");
                if (profile.reset.contains(skill)) reserved[a.actor]=static_cast<int>(owner.exPoint);
                else reserved[a.actor]+=profile.Cost(skill);
                if (reserved[a.actor]>owner.exPoint) throw std::runtime_error("INSUFFICIENT_MOXIE");
            }
            if (RandomTarget(a)) a.target.clear();
            else if (!SelectAlly(a.skill) && self_.contains(static_cast<int>(a.skill))) a.target=a.actor;
        }
        for (const auto& card:w.battle.hand)
        {
            const Action candidate{card.uid,card.skillId,"",units_.at(Unit(w,card.uid).characterId).Ritual(card.skillId)};
            draft.locked.push_back(card.unnamedLocked || Controlled(projection,candidate));
        }
        draft.canSubmit=draft.canSubmit || (!draft.actions.empty() && std::all_of(draft.locked.begin(),draft.locked.end(),[](bool v){return v;}));
        if (w.mechanics.contains("openingReplay") && !w.mechanics.contains("extraSelection")) {
            std::vector<Action> replay;
            for (const auto& row:w.mechanics.at("openingReplay")) {
                auto actor=row.at("owner").get<std::string>();
                if (Active(Unit(w,actor))) replay.push_back({actor,row.at("skill").get<int>(),row.at("target").get<std::string>(),
                    false,{{"replayed",true},{"autoTarget",true}}});
            }
            draft.actions.insert(draft.actions.begin(),replay.begin(),replay.end());
            w.mechanics.erase("openingReplay");
        }
        return draft;
    }

    std::vector<Action> EnemyChoices(const World& w, const std::vector<Action>& planned) const override
    {
        std::vector<Action> choices;
        for (const auto& u : w.battle.entities)
        {
            if (!Active(u) || u.team != "enemy") continue;
            const auto used = std::count_if(planned.begin(), planned.end(),
                [&](const auto& action) { return action.actor == u.entityId; });
            if (used >= 1 + Extra(u)) continue;
            const auto& profile=units_.at(u.characterId);
            if (profile.basicOnly)
            {
                choices.push_back({u.entityId,profile.ordinary.front(),"",false});
                continue;
            }
            std::vector<int> available;
            if (used==0)
                for (int id:profile.rituals) if (profile.CanDeal(id,u.exPoint)) available.push_back(id);
            for (const auto& victim : w.battle.entities)
            {
                if (!Active(victim) || victim.team != "ally") continue;
                if (!available.empty()) for (int id:available) choices.push_back({u.entityId,id,victim.entityId,true});
                else for (int id : profile.ordinary)
                    choices.push_back({u.entityId, id, victim.entityId, false});
            }
        }
        return choices;
    }

    bool RequiresTarget(const Action&) const override { return true; }
    bool RandomTarget(const Action& a) const override {
        return targeting_.contains(a.skill) && targeting_.at(a.skill).at("mode")=="bounce";
    }
    std::vector<std::string> Targets(const World& w, const Action& action) const override
    {
        if (SelectAlly(action.skill))
        {
            std::vector<std::string> allies;
            const auto caster=std::find_if(w.battle.entities.begin(),w.battle.entities.end(),[&](const auto& u){return u.entityId==action.actor;});
            if (caster!=w.battle.entities.end())
                for (const auto& u:w.battle.entities) if (Active(u) && u.team==caster->team &&
                    !mechanics::Buffs::Has(w,u,"CantSelect") && !mechanics::Buffs::Has(w,u,"CantSelectEx")) allies.push_back(u.entityId);
            return allies;
        }
        if (self_.contains(static_cast<int>(action.skill))) return {action.actor};
        const auto* actor = &w.battle.entities.front();
        for (const auto& u : w.battle.entities) if (u.entityId == action.actor) actor = &u;
        std::vector<std::string> result;
        for (const auto& unit : w.battle.entities)
            if (Active(unit) && unit.team != actor->team && !mechanics::Buffs::Has(w,unit, "CantSelect") &&
                !mechanics::Buffs::Has(w,unit, "CantSelectEx")) result.push_back(unit.entityId);
        const int group=action.payload.value("targetGroup",0);
        if (group>0 && action.payload.value("extraAction",false))
            std::erase_if(result,[&](const auto& candidate) {
                return !w.mechanics.contains("timed") || std::none_of(w.mechanics.at("timed").begin(),w.mechanics.at("timed").end(),
                    [&](const Json& mark){return mark.value("target","")==candidate && mark.value("buffGroup",0)==group;});
            });
        const auto skill=static_cast<int>(action.skill);
        if (!group && !action.payload.value("ignoreTaunt",false) && !action.payload.contains("contractSource") &&
            !RandomTarget(action) && !all_.contains(skill) && !dual_.contains(skill) &&
            (!targeting_.contains(skill) || targeting_.at(skill).value("mode","")!="group") &&
            (units_.at(actor->characterId).basicOnly || (rates_.contains(skill) && rates_.at(skill)>0))) {
            std::vector<std::string> preferred;
            for (const auto& unit:w.battle.entities)
                if (std::find(result.begin(),result.end(),unit.entityId)!=result.end() &&
                    mechanics::Buffs::Has(w,unit,"Taunt")) preferred.push_back(unit.entityId);
            if (!preferred.empty()) return preferred;
        }
        return result;
    }

    void StableGenesis(World& w,Events& events,const Action& strike,double amount) const
    {
        if (Unit(w,strike.actor).team==Unit(w,strike.target).team) return;
        Hit fixed;
        fixed.genesis=true;
        fixed.attack=amount;
        Deal(w,events,strike,fixed,"stableGenesis",strike.payload.contains("segmentId")?"segment":"extra",
             false,false,false);
    }

    void IndependentDamage(World& w,Events& events,const IndependentHit& request) const override
    {
        const auto& kind=request.category;
        if ((kind!="mental" && kind!="reality" && kind!="genesis") ||
            !std::isfinite(request.baseDamage) || !std::isfinite(request.rate) ||
            request.baseDamage<0 || request.rate<0 || !Active(Unit(w,request.target)))
            throw std::runtime_error("INVALID_INDEPENDENT_DAMAGE");
        if (!request.source.empty()) (void)Unit(w,request.source);
        const auto in=Effects(w,request.target);
        Hit hit;
        hit.attack=request.baseDamage;
        hit.rate=request.rate;
        hit.genesis=kind=="genesis";
        hit.genesisBonus=-in.Get("genesisReduction");
        hit.bonus=in.Get("taken")-in.Get("reduction")-
            units_.at(Unit(w,request.target).characterId).stats.value("dropDmg",0.0)/1000;
        hit.finalFactor=in.independent*std::max(0.0,1-in.Get("finalReduction"));
        if (!std::isfinite(hit.Calculate()) || hit.Calculate()>=0x1p63)
            throw std::runtime_error("INVALID_INDEPENDENT_DAMAGE");
        const auto start=events.size();
        Deal(w,events,{request.source,request.skill,request.target},hit,kind,"independent",false,false,false);
        Drain(w,events,start);
    }

    static void InterceptLethal(World& w,Events& events,EntityRuntime& target,const Action& strike)
    {
        auto& data=w.mechanics;
        if (!data.contains("timed")) return;
        auto& marks=data.at("timed");
        const auto found=std::find_if(marks.begin(),marks.end(),[&](const Json& m){
            return m.contains("lethalGuard") && m.at("target")==target.entityId;
        });
        if (found==marks.end()) return;
        const Json guard=*found;
        marks.erase(found);
        const auto& id=target.entityId;
        events.push_back({{"type","consumed"},{"reason","lethalGuard"},{"mark",guard}});
        if (guard.at("lethalGuard").value("cleanse",false)) {
            for (auto it=marks.begin();it!=marks.end();) {
                if (it->at("target")==id && it->value("negative",false) && it->value("dispellable",true)) {
                    events.push_back({{"type","dispelled"},{"source",id},{"target",id},{"mark",*it}});
                    it=marks.erase(it);
                } else ++it;
            }
        }
        const auto& spec=guard.at("lethalGuard");
        const auto& basis=spec.value("restoreBasis","targetMaxHp")=="sourceMaxHp" ?
            Unit(w,guard.at("source").get<std::string>()) : target;
        const double gross=static_cast<double>(basis.maxHp)*spec.at("restore").get<double>();
        const double restored=std::min(gross,static_cast<double>(target.maxHp));
        data["hp"][id]=restored;
        target.currentHp=static_cast<std::int64_t>(std::floor(restored));
        target.dead=false;
        events.push_back({{"type","lethalPrevented"},{"actor",id},{"source",strike.actor},{"skill",strike.skill},
                          {"instance",guard.at("instance")},{"restored",restored}});
        Amount{Amount::Kind::Healing,id,id,"direct",static_cast<std::int64_t>(gross),0,static_cast<std::int64_t>(gross)-target.currentHp}.Emit(events);
        events.back().update(Json{{"skill",guard.value("sourceSkill",0)},{"rawAmount",gross},{"rawEffective",restored},
            {"rawExcess",gross-restored},{"critical",false},{"calculation",{{"base",gross},{"amount",gross}}}});
    }

    void Deal(World& w,Events& events,const Action& strike,const Hit& hit,const std::string& category,
              const std::string& kind,bool critical,bool shared,bool advantage,double minHpRatio=0) const
    {
        const double amount=hit.Calculate();
        auto& victim=Unit(w,strike.target);
        double remaining=amount;
        std::vector<std::pair<std::string,double>> portions;
        if (amount>0 && Hp(w,victim)>0 && (kind=="primary" || kind=="segment") && !strike.actor.empty() &&
            Unit(w,strike.actor).team!=victim.team) {
            auto query=strike;
            query.payload["incoming"]={{"amount",amount},{"category",category},{"kind",kind},{"critical",critical}};
            for (auto& guard:w.battle.entities) {
                if (remaining<=0) break;
                if (guard.team!=victim.team || guard.entityId==strike.target || !Active(guard) || Hp(w,guard)<=0) continue;
                Events requests;
                recipes_.Run("shareIncoming",{w,requests},guard,query);
                bool accepted=false;
                for (const auto& request:requests) {
                    if (request.value("type","")!="shareRequest") { events.push_back(request); continue; }
                    if (accepted) continue;
                    const double part=std::min(remaining,amount*request.at("ratio").get<double>());
                    portions.emplace_back(guard.entityId,part);
                    remaining-=part;
                    accepted=true;
                }
            }
        }
        Deliver(w,events,strike,hit,category,kind,critical,shared,advantage,remaining,minHpRatio);
        for (const auto& [id,part]:portions) {
            auto split=strike;
            split.payload["sharedFrom"]=strike.target;
            split.target=id;
            Deliver(w,events,split,hit,category,"sharedDamage",critical,true,advantage,part,0);
        }
    }

    void Deliver(World& w,Events& events,const Action& strike,const Hit& hit,const std::string& category,
                 const std::string& kind,bool critical,bool shared,bool advantage,double amount,double minHpRatio) const
    {
        auto& target=Unit(w,strike.target);
        const double hp=Hp(w,target);
        recipes_.Notify({w,events},target.entityId,"beforeDamage",{{"skill",strike.skill},{"source",strike.actor},{"category",category},{"kind",kind},{"amount",amount}});
        Json shieldHits=Json::array();
        if (amount>0 && w.mechanics.contains("timed"))
            for (const auto& mark:w.mechanics.at("timed"))
                if (mark.value("shield",false) && mark.at("target")==target.entityId)
                    shieldHits.push_back({{"instance",mark.value("instance",0LL)},{"source",mark.value("source","")},
                        {"skill",mark.value("sourceSkill",0)},{"before",mark.at("value")},{"broken",mark.at("value")<=amount}});
        const double absorbed=mechanics::Shields::Absorb(w,target,amount);
        const double lost=std::min(std::max(0.,hp-target.maxHp*minHpRatio),amount-absorbed);
        const double excess=amount-absorbed-lost;
        if (target.team=="ally") RecordLoss(w,events,target,lost,true);
        w.mechanics["hp"][strike.target]=hp-lost;
        target.currentHp=static_cast<std::int64_t>(std::floor(hp-lost));
        target.dead=hp<=lost;
        Amount{Amount::Kind::Damage,strike.actor,strike.target,category,static_cast<std::int64_t>(amount),
               static_cast<std::int64_t>(absorbed),static_cast<std::int64_t>(excess),kind=="independent" && strike.actor.empty()}.Emit(events);
        events.back().update(Json{{"skill",strike.skill},{"kind",kind},{"periodic",kind=="periodic"},
            {"critical",critical},{"advantage",advantage},{"calculation",hit.Trace()},
            {"rawAmount",amount},{"rawLoss",lost},{"rawExcess",excess},{"rawAbsorbed",absorbed}});
        if (strike.payload.contains("sharedFrom")) events.back()["sharedFrom"]=strike.payload.at("sharedFrom");
        if (amount!=hit.Calculate()) events.back()["calculation"]["allocated"]=amount;
        if (!shieldHits.empty()) events.back()["shields"]=shieldHits;
        if (strike.payload.contains("dot")) events.back()["dot"]=strike.payload.at("dot");
        for (const auto* key:{"segmentId","attackPrimary","attackPhase","phaseIndex","hitIndex","baseRank","effectiveRank","rank"})
            if (strike.payload.contains(key)) events.back()[key]=strike.payload.at(key);
        if (target.dead && hp>0 && (kind=="primary" || kind=="segment" || kind=="extra" || kind=="sharedDamage") && !strike.actor.empty() &&
            Unit(w,strike.actor).team!=target.team) InterceptLethal(w,events,target,strike);
        if (kind=="independent") {
            events.back()["calculation"]["baseDamage"]=hit.attack;
            if (lost>0) mechanics::Buffs::Trigger({w,events},target.entityId,"damaged");
            return;
        }
        auto& actor=Unit(w,strike.actor);
        auto observed=strike;
        if (!shieldHits.empty()) observed.payload["shields"]=shieldHits;
        const mechanics::DamageResult result{observed,actor,target,amount,absorbed,lost,critical,shared,category,kind};
        Modules::AfterDamage({w,events},result);
        if (lost>0) mechanics::Buffs::Trigger({w,events},target.entityId,"damaged");
        if (!shared) recipes_.Run("afterDamage",{w,events},actor,observed,0,0,0,{},"",&result);
        if (!shared) recipes_.Run("afterHit",{w,events},actor,observed,strike.payload.value("sourcePanel",recipes_.stat(w,actor,"attack")),0,0,{},"",&result);
        if (kind=="primary" || (kind=="segment" && strike.payload.value("attackPhase","")=="finishAll"))
            for (auto& peer:w.battle.entities)
                if (Active(peer) && peer.team==actor.team && peer.entityId!=actor.entityId)
                    recipes_.Run("allyHit",{w,events},peer,observed,recipes_.stat(w,peer,"attack"),0,0,{},"",&result);
        recipes_.Run("receivedDamage",{w,events},target,observed,0,0,0,{},"",&result);
    }

    void Attack(World& w, const Action& a, Events& events, ActionCriticals& criticals, bool& anyCritical, const Json* shared=nullptr, const Attributes* team=nullptr) const
    {
        auto& data = w.mechanics;
        auto& actor = Unit(w, a.actor);

        const auto& atk = shared ? *shared : units_.at(actor.characterId).stats;
        const auto lost=1-Hp(w,actor)/static_cast<double>(actor.maxHp);
        const bool mental = mental_.at(static_cast<int>(a.skill));
        auto targets = Targets(w, a);
        const auto policy=targeting_.contains(a.skill)?targeting_.at(a.skill):Json::object();
        const bool bounce=RandomTarget(a);
        bool finishAll=false;
        auto countOverride=std::size_t{0};
        if (!shared && data.contains("segments") && data.at("segments").contains(a.actor))
            for (const auto& part:data.at("segments").at(a.actor)) if (part.value("finishAll",false)) {
                if (finishAll || part.value("primaryOnly",false)) throw std::runtime_error("INVALID_FINISH_ALL");
                finishAll=true;
                if (part.contains("bounceCount")) {
                    if (!bounce || countOverride) throw std::runtime_error("INVALID_BOUNCE_MODE");
                    countOverride=part.at("bounceCount").get<std::size_t>();
                }
            }
        const bool dual = dual_.contains(static_cast<int>(a.skill)) || policy.value("mode","")=="group";
        const bool all = all_.contains(static_cast<int>(a.skill));
        if (targets.empty()) return;
        if (bounce) {
            const auto choices=targets;
            targets.clear();
            while (targets.size()<(countOverride?countOverride:policy.at("count").get<size_t>()))
                targets.push_back(choices[Pick(w,choices.size())]);
        } else if (!all) {
            auto choices=targets;
            const auto primary=std::find(choices.begin(),choices.end(),a.target)!=choices.end()?a.target:choices[Pick(w,choices.size())];
            targets={primary};
            std::erase(choices,primary);
            auto limit=dual?policy.value("count",size_t{2}):size_t{1};
            if (dual && !shared && data.contains("groupLimits"))
                limit=data.at("groupLimits").value(a.actor,limit);
            while (targets.size()<limit && !choices.empty()) {
                const auto next=choices[Pick(w,choices.size())];
                targets.push_back(next);
                std::erase(choices,next);
            }
        }

        const auto shot=shared?Json::object():mechanics::Armament::Fire({w,events},a,targets);
        if (!shot.empty()) {
            data["shot"]=shot;
            recipes_.AmmoEffects(shot,"ammoStart",{w,events},actor,a);
            recipes_.Run("ammoStart",{w,events},actor,a);
        }
        const auto attackPanel=team ? *team : Effects(w,a.actor);
        const auto skill = static_cast<int>(a.skill);
        const auto castIndex=events.size();
        events.push_back({{"type","cast"},{"actor",a.actor},{"skill",skill}});
        const auto primaryCount=targets.size();
        std::vector<std::string> contacted;
        Json contactGrants=Json::array();
        const auto actionId=data.value("attackSerial",0LL)+1;
        data["attackSerial"]=actionId;
        std::size_t hitCount=0;
        for (std::size_t index=0;index<targets.size() || (finishAll && index==primaryCount);++index)
        {
            if (index==primaryCount) {
                for (const auto& candidate:Targets(w,a)) {
                    const auto& unit=Unit(w,candidate);
                    if (Active(unit) && Hp(w,unit)>0) targets.push_back(candidate);
                }
                if (index==targets.size()) break;
            }
            const bool finishing=index>=primaryCount;
            if (finishAll && bounce && !finishing) {
                auto legal=Targets(w,a);
                std::erase_if(legal,[&](const auto& candidate){return Hp(w,Unit(w,candidate))<=0;});
                if (legal.empty()) break;
                if (std::find(legal.begin(),legal.end(),targets[index])==legal.end())
                    targets[index]=legal[Pick(w,legal.size())];
            }
            const auto& target=targets[index];
            auto& victim = Unit(w, target);
            auto strike=a;
            strike.target=target;
            strike.payload["attackPrimary"]=targets.front();
            strike.payload["attackPhase"]=finishing?"finishAll":bounce?"bounce":"primary";
            strike.payload["phaseIndex"]=finishing?index-primaryCount+1:index+1;
            strike.payload["hitIndex"]=hitCount+1;
            if (!strike.payload.contains("baseRank")) StampRanks(w,strike);
            strike.payload["targetCount"]=finishing?targets.size()-primaryCount:primaryCount;
            auto out=attackPanel;
            strike.payload["hitFamily"]=mental?2:1;
            strike.payload["sourceType"]=shared?"shared":a.ultimate?"ritual":
                units_.at(actor.characterId).basicOnly?"basic":"skill";
            const auto responseStart=events.size();
            recipes_.Run("beforeReceiveHit",{w,events},victim,strike,recipes_.stat(w,victim,"attack"));
            if (std::any_of(events.begin()+responseStart,events.end(),[](const Json& e){
                    return e.value("type","")=="hitSkipped";
                })) continue;
            ++hitCount;
            if (std::find(contacted.begin(),contacted.end(),target)==contacted.end()) {
                if (!shared && contacted.empty())
                    recipes_.Notify({w,events},a.actor,"holderBeforeHit",{{"target",target},{"actionId",actionId},
                        {"skill",skill},{"ultimate",a.ultimate},{"extra",a.payload.value("extraAction",false)},
                        {"baseRank",strike.payload.at("baseRank")},{"effectiveRank",strike.payload.at("effectiveRank")},
                        {"sourceType",strike.payload.at("sourceType")},{"hitFamily",strike.payload.at("hitFamily")}},&contactGrants);
                if (!contactGrants.empty()) {
                    mechanics::Recipes grants;
                    grants.stat=recipes_.stat;
                    grants.Bind(actor.characterId,contactGrants,{});
                    grants.Run("cast",{w,events},actor,strike,recipes_.stat(w,actor,"attack"));
                }
                contacted.push_back(target);
            }
            data.erase("hitPower");
            data.erase("primaryHit");
            if (!shared) recipes_.Run("beforeHit",{w,events},actor,strike,out.Stat(atk,"attack"));
            const auto& def=units_.at(victim.characterId).stats;
            auto in=Effects(w,target);
            if (data.contains("hitAttributes")) {
                const auto& values=data.at("hitAttributes");
                if (values.contains(a.actor)) out.Add(values.at(a.actor));
                if (values.contains(target)) in.Add(values.at(target));
                data.erase("hitAttributes");
            }
            const auto career=shared?a.payload.value("sharedOptions",Json::object()).value("career",0LL):actor.career;
            const bool advantage=(!shared && data.value("forceAdvantage","")==a.actor) ||
                (career>0 && Attributes::Advantage(career,victim.career));
            const auto criticalPanel=CriticalStats::Panel(atk,out,TeamCrit(w,actor))
                .Against(def,in,shared?0:Modules::ActionCrit(data,a));
            const bool crit=(shared || !units_.at(actor.characterId).basicOnly) && criticals.Decide(w,target,criticalPanel.chance);
            events.at(castIndex)["criticalByTarget"][target]=crit;
            const double critFactor=crit?criticalPanel.Factor(out.Get("overflowToCritDamage")):1;
            if (index==0) events.at(castIndex)["critical"]=crit;
            const bool sturdy = data.contains("sturdy") && data.at("sturdy").value(victim.entityId,0)>0;
            const auto& id = victim.entityId;
            const double panel = shared ? atk.at("attack").get<double>() : out.Stat(atk,"attack");
            Hit hit;
            hit.attack = panel;
            hit.defense = in.Stat(def,mental ? "mdefense" : "defense");
            hit.rate = shared ? 0.0 : rates_.at(skill);
            const auto scale=[&](const char* part) {
                if (shared || !data.contains("hitBasis") || !data.at("hitBasis").contains(a.actor)) return;
                const auto& parts=data.at("hitBasis").at(a.actor);
                if (!parts.contains(part)) return;
                const auto& spec=parts.at(part);
                hit.attack=std::max(0.0,recipes_.Scale(w,actor,victim,spec,panel)+spec.value("flat",0.0));
                hit.rate=spec.value("rate",hit.rate);
            };
            scale("primary");
            hit.defenseDown=std::min(1.0,in.Get(mental?"mentalDown":"realityDown"));
            hit.penetration=std::min(1.0,out.Get("penetration"));
            hit.power=out.Power(a.ultimate,a.payload.value("extraAction",false) || shared!=nullptr)+data.value("hitPower",0.0);
            data.erase("hitPower");
            if (advantage) hit.restraint=std::max(0.0,1.30+out.Get("restraint")+in.Get("restraintTaken"));
            hit.finalFactor=out.independent*in.independent*std::max(0.0,1+out.Get("finalDamage")-in.Get("finalReduction"));
            hit.bonus = (atk.value("addDmg", 0.0) - def.value("dropDmg", 0.0)) / 1000
                - (sturdy ? 0.25 : 0)
                +out.Get("damage")-in.Get("reduction")+in.Get("taken")+out.Get(mental?"mental":"reality");
            hit.bonus+=out.Get((dual || all)?"groupDamage":"singleDamage");
            hit.finalFactor*=std::max(0.0,1+out.Get(a.ultimate?"ritualDamage":"spellDamage"));
            const auto baseScale=data.value("hitScale",1.0);
            const auto extraScale=data.value("additionalScale",1.0);
            Modules::Modify({data,actor,victim,a,lost,mental,shared!=nullptr},hit);
            hit.critical = std::max(0.0,critFactor);

            if (!shared) Modules::OnHit(w,a,victim,panel);
            strike.payload["sourcePanel"]=panel;
            if (!shared) recipes_.Run("hit",{w,events},actor,strike,panel);
            hit.finalFactor*=data.value("hitScale",1.0);
            std::vector<std::pair<int,double>> counters;
            std::set<int> counterGroups;
            Json marksOnHit=Json::array();
            for (const auto& mark:data.at("timed")) {
                if (mark.at("target")!=id) continue;
                if (mark.value("onHitGenesis",0.0)>0) marksOnHit.push_back(mark);
                if (mark.value("rebound",0.0)<=0) continue;
                if (mark.value("onePerHit",false) && !counterGroups.insert(mark.value("buffGroup",0)).second) continue;
                const double basis=mark.value("reboundSource",false)?
                    recipes_.stat(w,Unit(w,mark.at("source").get<std::string>()),"attack"):in.Stat(def,"attack");
                counters.emplace_back(mark.at("id").get<int>(),basis*mark.at("rebound").get<double>());
            }
            if (!finishing) {
                auto mainHit=hit;
                if (data.contains("primaryHit")) {
                    const auto& mod=data.at("primaryHit");
                    mainHit.rate=std::max(0.,mainHit.rate+mod.at("rate").get<double>());
                    mainHit.bonus+=mod.at("bonus").get<double>();
                    mainHit.power*=mod.at("powerFactor").get<double>();
                }
                anyCritical |= crit;
                Deal(w,events,strike,mainHit,mental?"mental":"reality","primary",crit,shared!=nullptr,advantage);
            }
            data.erase("primaryHit");
            if (!shared && data.contains("segments") && data.at("segments").contains(a.actor)) {
                const Json parts=data.at("segments").at(a.actor);
                for (const auto& spec:parts) {
                    if (spec.value("finishAll",false)!=finishing) continue;
                    if (spec.value("primaryOnly",false) && target!=a.target) continue;
                    const auto kind=spec.at("kind").get<std::string>();
                    const bool magic=kind=="mental";
                    Hit part;
                    const double basis=recipes_.Scale(w,actor,victim,spec,panel);
                    part.attack=std::max(0.0,basis+spec.value("flat",0.0));
                    part.rate=spec.value("rate",1.0);
                    if (kind=="stableGenesis") {
                        auto direct=strike;
                        direct.payload["segmentId"]=spec.at("segmentId");
                        StableGenesis(w,events,direct,std::max(0.0,basis*part.rate+spec.value("flat",0.0)));
                        continue;
                    }
                    part.genesis=kind=="genesis";
                    part.genesisBonus=out.Get("genesis")-in.Get("genesisReduction");
                    part.defense=in.Stat(def,magic?"mdefense":"defense");
                    part.defenseDown=std::min(1.0,in.Get(magic?"mentalDown":"realityDown"));
                    part.penetration=hit.penetration;
                    part.power=hit.power;
                    part.restraint=hit.restraint;
                    part.bonus=hit.bonus-out.Get(mental?"mental":"reality")+out.Get(magic?"mental":"reality");
                    part.finalFactor=data.value("additionalScale",1.0);
                    if (!part.genesis) part.finalFactor*=std::max(0.0,1+out.Get(a.ultimate?"ritualDamage":"spellDamage"))*out.independent*in.independent*std::max(0.0,1+out.Get("finalDamage")-in.Get("finalReduction"));
                    const bool critical=crit && spec.value("critical",!part.genesis);
                    part.critical=critical?std::max(0.0,critFactor):1;
                    auto child=strike;
                    child.payload["segmentId"]=spec.at("segmentId");
                    child.payload["hitFamily"]=part.genesis?0:magic?2:1;
                    anyCritical |= critical;
                    Deal(w,events,child,part,kind,"segment",critical,false,advantage && !part.genesis);
                }
            }
            for (const auto& mark:marksOnHit) {
                const auto source=mark.at("source").get<std::string>();
                auto proc=Periodic(w,source,id,recipes_.stat(w,Unit(w,source),"attack"),mark.at("onHitGenesis").get<double>());
                proc.periodicFactor=1;
                Deal(w,events,{source,mark.value("sourceSkill",0),id},proc,"genesis","statusHit",false,false,false);
            }
            recipes_.Run("targetHitComplete",{w,events},victim,strike,recipes_.stat(w,victim,"attack"));
            for (auto& peer:w.battle.entities) if (peer.team==victim.team && peer.entityId!=id && Active(peer))
                recipes_.Run("allyReceivedHit",{w,events},peer,strike,recipes_.stat(w,peer,"attack"));
            data["hitScale"]=baseScale;
            data["additionalScale"]=extraScale;
            if (sturdy) AddSturdy(w,id,-1);
            if (actor.team == "enemy")
            {
                const auto marks = data.at("timed");
                const auto wounds = std::count_if(marks.begin(), marks.end(), [&](const auto& mark) {
                    return mark.at("id") == traits::One("wound") && mark.at("target") == id;
                });
                for (const auto& mark : marks)
                    if (mark.at("id") == traits::One("wound") && mark.at("target") == id)
                    {
                        const auto source=mark.at("source").get<std::string>();
                        Deal(w,events,{source,traits::One("wound"),id},Periodic(w,source,id,in.Stat(def,"attack"),
                            .20*(1+.10*static_cast<double>(wounds))),"genesis","periodic",false,false,false);
                    }
                if (traits::Match("woundPassive",passive_.at(actor.characterId))) data.at("timed").push_back({{"id", a.ultimate ? traits::One("ritualWound") : traits::One("wound")}, {"target", id},
                                             {"source", a.actor}, {"left", 2}, {"category","ailment"}, {"negative",true}});
            }
            mechanics::Buffs::Trigger({w,events},id,"attacked");
            for (const auto& [buffId,base]:counters)
            {
                auto reflected=Periodic(w,id,a.actor,base,1);
                reflected.periodicFactor=1;
                Deal(w,events,{id,buffId,a.actor},reflected,"genesis","reflection",false,false,false);
            }
            if (crit && !shared) mechanics::Buffs::Trigger({w,events},actor.entityId,"critical");
            if (buffs_.contains(skill))
                for (const auto& row:buffs_.at(skill))
                    if (row.at("targetCode")=="0" || row.at("targetCode")=="999")
                        mechanics::Buffs::Apply({w,events},a,victim,row);
        }
        if (!contacted.empty()) {
            events.at(castIndex)["attackPrimary"]=contacted.front();
            events.at(castIndex)["attackTargets"]=contacted;
            events.at(castIndex)["hitCount"]=hitCount;
            // Snapshot listeners before callbacks can mutate the mark list. One delivery per source and target.
            std::vector<std::pair<std::string,std::string>> listeners;
            for (const auto& target:contacted) {
                std::set<std::string> seen;
                for (const auto& mark:data.at("timed")) {
                    const auto source=mark.value("source","");
                    if (mark.value("target","")==target && !source.empty() && seen.insert(source).second)
                        listeners.emplace_back(source,target);
                }
            }
            for (const auto& [source,target]:listeners) {
                auto it=std::find_if(w.battle.entities.begin(),w.battle.entities.end(),
                    [&](const auto& unit){return unit.entityId==source;});
                if (it==w.battle.entities.end() || !Active(*it)) continue;
                auto attack=a;
                attack.target=target;
                attack.payload["attackTargets"]=contacted;
                attack.payload["hitCount"]=hitCount;
                recipes_.Run("sourceHitComplete",{w,events},*it,attack,recipes_.stat(w,*it,"attack"));
            }
        }
        if (!contacted.empty() && !shared)
        {
            if (std::any_of(events.begin()+castIndex,events.end(),[](const Json& event){
                return event.value("type","")=="damage" && event.value("critical",false);
            })) recipes_.Run("critical",{w,events},actor,a);
            if (data.contains("actionArea"))
                for (auto& u:w.battle.entities) if (Active(u) && u.team!=actor.team)
                    recipes_.Run("teamAttacked",{w,events},u,a);
        }
        if (!shot.empty()) {
            recipes_.AmmoEffects(shot,"ammoEnd",{w,events},actor,a);
            recipes_.Run("ammoEnd",{w,events},actor,a);
            data.erase("shot");
        }
    }

    // Statistics only. Never change card identity, upgrade paths, costs or skill coefficients.
    void StampRanks(World& w, Action& action) const {
        const auto assign=[&](Json& dst,const std::string& id,int skill,bool ultimate) {
            const auto* card=Cards().Find(skill);
            const int base=card && !ultimate ? card->skillLevel : 0;
            int rank=base;
            if (base>=1 && base<=3 && w.mechanics.contains("timed")) {
                for (const auto& mark:w.mechanics.at("timed"))
                    if (mark.contains("rankShift") && mark.at("target")==id)
                        rank+=mark.at("rankShift").get<int>();
                rank=std::clamp(rank,1,3);
            }
            if (base>0 && base<3 && card->nextSkillId>0 && dst.contains("handPosition") &&
                !dst.value("extra",false) && !dst.value("extraAction",false) && !dst.value("replayed",false)) {
                for (const auto& mark:w.mechanics.at("timed"))
                    if (mark.contains("handArea") && mark.at("target")==id &&
                        dst.at("handPosition").at("right")<=mark.at("handArea").at("width"))
                        rank=std::min(3,rank+mark.at("handArea").value("rightRank",0));
            }
            dst["baseRank"]=base;
            dst["rank"]=dst["effectiveRank"]=rank;
        };
        assign(action.payload,action.actor,static_cast<int>(action.skill),action.ultimate);
        if (action.played && action.payload.contains("handPosition") && !action.ultimate &&
            !action.payload.value("extraAction",false) && !action.payload.value("replayed",false)) {
            int steps=0;
            for (const auto& mark:w.mechanics.at("timed")) {
                if (!mark.contains("handArea") || mark.at("target")!=action.actor) continue;
                const auto& area=mark.at("handArea");
                const auto& pos=action.payload.at("handPosition");
                if (pos.at("right")<=area.at("width")) steps+=area.value("rightRank",0);
                if (pos.at("left")<=area.at("width") && area.contains("categories")) {
                    for (const auto& category:area.at("categories")) {
                        auto& turns=action.payload["areaDuration"][category.get<std::string>()];
                        turns=(turns.is_number_integer()?turns.get<int>():0)+area.value("leftTurns",0);
                    }
                }
            }
            while (steps-->0) {
                const auto* card=Cards().Find(static_cast<int>(action.skill));
                if (!card || !card->nextSkillId || card->skillLevel<1 || card->skillLevel>=3 ||
                    !Cards().Find(card->nextSkillId) || !rates_.contains(card->nextSkillId)) break;
                action.skill=card->nextSkillId;
            }
        }
        if (!w.mechanics.contains("actionArea")) return;
        auto& area=w.mechanics.at("actionArea");
        if (!area.contains("actions")) return;
        for (auto& item:area.at("actions")) {
            if (!item.contains("actor") || !item.contains("skill")) continue;
            const auto id=item.at("actor").get<std::string>();
            const int key=item.at("skill").get<int>();
            assign(item,id,key,item.value("ultimate",false) ||
                std::any_of(w.battle.entities.begin(),w.battle.entities.end(),[&](const auto& u){
                    return u.entityId==id && units_.at(u.characterId).ritualLike.contains(key);
                }));
        }
    }

    void DescribeArea(World& w) const override {
        Action unused;
        StampRanks(w,unused);
    }
    std::vector<Action> CommittedActions(World& w,Events& events) const override {
        const auto first=events.size();
        // All subscribers read the same committed queue, before any tail is published.
        for (auto& owner:w.battle.entities) {
            if (owner.team!="ally" || !Active(owner) || Hp(w,owner)<=0) continue;
            recipes_.Run("areaCommitted",{w,events},owner,{owner.entityId,0,""});
        }
        std::vector<Action> tail;
        for (auto i=first;i<events.size();++i) {
            const auto& event=events[i];
            if (event.value("type","")!="committedTail") continue;
            tail.push_back({event.at("actor").get<std::string>(),event.at("skill").get<int>(),"",false,
                {{"extraAction",true},{"origin","committedTail"},{"autoTarget",true},{"priorityMark",event.at("priorityMark")}}});
        }
        return tail;
    }

    bool Resolve(World& w, const Action& input, std::size_t, Events& events) const override
    {
        auto a=input;
        const bool specialCard=units_.at(Unit(w,a.actor).characterId).ritualLike.contains(static_cast<int>(a.skill));
        if (specialCard) a.ultimate=true;
        StampRanks(w,a);
        struct ScopedAction {
            Json& state;
            ~ScopedAction() { state.erase("forceAdvantage"); state.erase("groupLimits"); state.erase("segments"); state.erase("hitBasis"); state.erase("actionAttributes"); state.erase("actionTags"); state.erase("additionalScale"); state.erase("hitScale"); }
        } cleanup{w.mechanics};
        const auto signalStart=events.size();
        const auto lastInstance=w.mechanics.value("nextBuffInstance",std::int64_t{0});
        const auto expireOwnerMarks=[&]{
            auto& timed=w.mechanics.at("timed");
            for (auto it=timed.begin();it!=timed.end();) {
                if (it->at("target")==a.actor && it->value("instance",std::int64_t{0})<=lastInstance &&
                    mechanics::Status::Has(*it,"expire_after_action")) {
                    events.push_back({{"type","expired"},{"mark",*it}});
                    it=timed.erase(it);
                } else ++it;
            }
        };
        bool anyCritical=false;
        Json actionHeals;
        if (w.mechanics.contains("pendingHealCriticals")) {
            actionHeals=std::move(w.mechanics["pendingHealCriticals"]);
            w.mechanics.erase("pendingHealCriticals");
        }
        auto& actor = Unit(w, a.actor);
        if (units_.at(actor.characterId).basicOnly)
        {
            const auto legal=Targets(w,a);
            if (legal.empty()) {
                events.push_back({{"type","cancelled"},{"actor",a.actor},{"skill",a.skill}});
                return true;
            }
            auto basic=a;
            if (std::find(legal.begin(),legal.end(),a.target)==legal.end()) basic.target=legal[Pick(w,legal.size())];
            ActionCriticals criticals{1.0};
            Attack(w,basic,events,criticals,anyCritical);
            const auto observedStart=events.size();
            ObserveOpponent(w,events,actor,basic);
            Drain(w,events,observedStart);
            mechanics::Buffs::Trigger({w,events},a.actor,"afterAttack");
            expireOwnerMarks();
            recipes_.Notify({w,events},a.actor,"afterAction",{{"baseRank",a.payload.at("baseRank")},{"effectiveRank",a.payload.at("effectiveRank")},{"anyCritical",anyCritical},{"ultimate",a.ultimate},{"skill",a.skill},{"target",basic.target},{"extra",a.payload.value("extraAction",false)}});
            return true;
        }
        auto& data = w.mechanics;
        mechanics::RefreshSources(w,events,passive_);
        const bool contracted=a.ultimate && a.payload.contains("contractSource") && a.payload.value("extraAction",false) &&
            units_.at(actor.characterId).Ritual(static_cast<int>(a.skill)) && !Controlled(w,a);
        const bool delegated=a.ultimate && a.payload.value("delegatedRitual",false) && data.at("ritualInfo").at(a.actor).at("skill")==a.skill;
        const bool waive=specialCard || delegated || (contracted && a.payload.value("waiveCost",false));
        if (!specialCard && a.ultimate && actor.team=="ally" && ((!contracted && Policy(w,actor).blockUse) ||
            (!waive && !units_.at(actor.characterId).CanDeal(static_cast<int>(a.skill),actor.exPoint)))) {
            events.push_back({{"type","cancelled"},{"actor",a.actor},{"skill",a.skill}});
            return true;
        }
        if (a.payload.value("extraAction",false) && !a.payload.value("fee","").empty()) {
            const auto key=a.payload.at("fee").get<std::string>();
            const int cost=a.payload.at("feeAmount").get<int>();
            if (!data.contains("charges") || !data.at("charges").contains(a.actor) || data.at("charges").at(a.actor).value(key,0)<cost) {
                events.push_back({{"type","cancelled"},{"actor",a.actor},{"skill",a.skill},{"reason","fee"}});
                return true;
            }
            auto& slot=data.at("charges").at(a.actor).at(key);
            slot=slot.get<int>()-cost;
            events.push_back({{"type","resourceSpent"},{"actor",a.actor},{"resource",key},{"remaining",slot}});
        }
        if (a.payload.value("extraAction",false)) events.push_back({{"type","actionExecuting"},{"actor",a.actor},{"skill",a.skill},{"target",a.target}});
        Modules::Cast({w,events},actor,a);
        std::int64_t refund=0;
        if (a.ultimate && (!waive || delegated))
        {
            const int cost = units_.at(actor.characterId).Cost(static_cast<int>(a.skill));
            if (!delegated && actor.exPoint < cost)
            {
                events.push_back({{"type","cancelled"},{"actor",a.actor},{"skill",a.skill}});
                return true;
            }
            const auto before=actor.exPoint;
            if (delegated) { refund=std::min<std::int64_t>(before,cost); actor.exPoint=0; }
            else if (units_.at(actor.characterId).reset.contains(static_cast<int>(a.skill))) actor.exPoint=0;
            else actor.exPoint -= cost;
            events.push_back({{"type","resourceChanged"},{"actor",a.actor},{"resource","gauge"},{"before",before},{"after",actor.exPoint},{"reason","ritual"},{"skill",a.skill},{"spent",before-actor.exPoint},{"extra",a.payload.value("extraAction",false)}});
        }
        else if (!a.ultimate && !a.payload.value("extraAction",false) &&
                 !a.payload.value("replayed",false) && (!a.played || !HasEnchant(*a.played,enum_value::kEnchantLorenz))) Gain(w,actor,events,"play");
        mechanics::Buffs::Trigger({w,events},a.actor,"cast");
        // Resolve only this phase's losses. Drain still owns the original cast
        // events and listener responses, so no notification is delivered twice.
        recipes_.Run("afterPayment",{w,events},actor,a);
        if (data.contains("paymentLosses")) {
            auto losses=std::move(data.at("paymentLosses"));
            data.erase("paymentLosses");
            for (const auto& item:losses) ApplyLoss(w,events,item);
        }
        if (!a.ultimate && a.played && a.played->stockRoot && !a.payload.value("extraAction",false) &&
            !a.payload.value("replayed",false) && data.contains("deck") && data.at("deck").contains(a.actor)) {
            auto& stock=data.at("deck").at(a.actor);
            const auto key=std::to_string(a.played->stockRoot);
            if (stock.value(key,0)>0) stock[key]=stock.at(key).get<int>()-1;
            SyncDeck(w);
        }
        auto support=SupportFor(a.skill);
        const int skill=static_cast<int>(a.skill);
        const auto out=Effects(w,a.actor);
        const auto& stats=units_.at(actor.characterId).stats;
        const double chance=CriticalStats::Panel(stats,out,TeamCrit(w,actor)).chance;
        auto cast=a;
        if (a.ultimate) {
            for (std::size_t i=signalStart;i<events.size();++i)
                if (events[i].value("reason","")=="ritual" && events[i].value("actor","")==a.actor)
                    cast.payload["ritualSpent"]=events[i].at("spent");
        }
        const bool configured=recipes_.Run("cast",{w,events},actor,cast,out.Stat(stats,"attack"),chance,
            out.Get("shield"),[&](const auto& id){return Effects(w,id).Get("shieldReceived");});
        const int circle=circles_.contains(skill) ? circles_.at(skill) : 0;
        const bool attack=rates_.at(skill)>0;
        if (attack) {
            ActionCriticals criticals{std::generate_canonical<double,53>(w.random)};
            Attack(w,a,events,criticals,anyCritical);
        }
        else if (buffs_.contains(skill) || circle || configured || support.target!=Support::None)
            events.push_back({{"type","cast"},{"actor",a.actor},{"skill",a.skill}});
        else events.push_back({{"type","unverified"},{"actor",a.actor},{"skill",a.skill},{"reason","EFFECT_NOT_IMPLEMENTED"}});
        if (!attack && buffs_.contains(skill)) mechanics::Buffs::Cast({w,events},a,actor,buffs_.at(skill));
        if (circle && mechanics::Enabled(data,"field")) mechanics::Field::Place({w,events},a,actor,circle);
        if (support.target!=Support::None) ApplySupport(w,events,a,units_.at(actor.characterId).stats,support,actionHeals);
        Drain(w,events,signalStart,&a,&actionHeals);
        const auto afterStart=events.size();
        if (attack) mechanics::Buffs::Trigger({w,events},a.actor,"afterAttack");
        expireOwnerMarks();
        recipes_.Notify({w,events},a.actor,"afterAction",{{"baseRank",a.payload.at("baseRank")},{"effectiveRank",a.payload.at("effectiveRank")},{"anyCritical",anyCritical},{"ultimate",a.ultimate},{"extra",a.payload.value("extraAction",false)},{"skill",a.skill},{"target",a.target}});
        auto completed=a;
        completed.payload.erase("placedCircle");
        completed.payload["removedCards"]=Json::array();
        for (auto i=signalStart;i<afterStart;++i)
            if (events[i].value("type","")=="handDiscarded" && events[i].at("actor")==a.actor)
                for (const auto& card:events[i].at("cards")) completed.payload["removedCards"].push_back(card);
        for (auto i=signalStart;i<afterStart;++i)
            if (events[i].value("type","")=="field" && events[i].contains("field") && events[i].at("field").value("source","")==a.actor)
                completed.payload["placedCircle"]=events[i].at("field").value("id",0);
        for (auto i=signalStart;i<afterStart;++i) {
            const auto& entry=events[i];
            if (entry.value("type","")!="cast" || entry.value("actor","")!=a.actor ||
                entry.value("skill",0)!=skill || !entry.contains("attackTargets")) continue;
            for (const auto* key:{"attackTargets","attackPrimary","hitCount"}) completed.payload[key]=entry.at(key);
            break;
        }
        if (refund && Active(actor)) {
            const auto before=actor.exPoint;
            actor.exPoint=std::min<std::int64_t>(before+refund,data.at("moxieLimits").at(a.actor).get<int>());
            events.push_back({{"type","resourceChanged"},{"actor",a.actor},{"resource","gauge"},{"before",before},{"after",actor.exPoint},{"reason","refund"},{"skill",a.skill}});
        }
        recipes_.Run("afterAction",{w,events},actor,completed);
        ObserveOpponent(w,events,actor,completed);
        for (auto& peer:w.battle.entities)
            if (peer.team==actor.team && peer.entityId!=actor.entityId && Active(peer))
                recipes_.Run("allyAction",{w,events},peer,completed);
        for (auto i=signalStart;i<afterStart;++i)
            if (events[i].value("type","")=="cast" && events[i].value("actor","")==a.actor && events[i].value("skill",0LL)==a.skill)
                for (const auto* key:{"baseRank","effectiveRank","rank"}) events[i][key]=a.payload.at(key);
        data["history"].push_back({{"baseRank",a.payload.at("baseRank")},{"effectiveRank",a.payload.at("effectiveRank")},{"rank",a.payload.at("rank")},{"owner",a.actor},{"skill",a.skill},{"round",w.battle.round},{"target",a.target},
            {"extra",a.payload.value("extraAction",false)},{"ultimate",a.ultimate},{"played",a.played.has_value()},
            {"original",a.played?a.played->skillId:0},{"enchants",a.played?a.played->enchants:std::vector<int>{}}});
        data.erase("hitScale");
        Modules::Finish({w,events},actor,a,passive_.at(actor.characterId),Level(actor.characterId));
        Drain(w,events,afterStart,&a,&actionHeals);
        SyncGauge(w);
        mechanics::RefreshSources(w,events,passive_);
        std::erase_if(w.battle.hand, [&](const auto& card) { return Unit(w, card.uid).dead; });
        return true;
    }

    void BeforeAction(World& w,const Action& input,Events& events) const override
    {
        auto action=input;
        if (units_.at(Unit(w,action.actor).characterId).ritualLike.contains(static_cast<int>(action.skill))) action.ultimate=true;
        StampRanks(w,action);
        w.mechanics.erase("hitScale");
        const auto start=events.size();
        auto& actor=Unit(w,action.actor);
        recipes_.Notify({w,events},actor.entityId,"beforeAction",{{"baseRank",action.payload.at("baseRank")},{"effectiveRank",action.payload.at("effectiveRank")},{"ultimate",action.ultimate},{"extra",action.payload.value("extraAction",false)},{"skill",action.skill},{"target",action.target}});
        recipes_.Run("beforeAction",{w,events},actor,action);
        for (auto& peer:w.battle.entities)
            if (Active(peer) && peer.team==actor.team && peer.entityId!=actor.entityId)
                recipes_.Run("allyBeforeAction",{w,events},peer,action,recipes_.stat(w,peer,"attack"));
        Json pending;
        Drain(w,events,start,&action,&pending);
        if (!pending.is_null()) w.mechanics["pendingHealCriticals"]=std::move(pending);
        SyncGauge(w);
    }

    void Depart(World& w,EntityRuntime& lost,Events& events) const override
    {
        const auto start=events.size();
        if (w.mechanics.contains("contracts")) {
            auto& links=w.mechanics.at("contracts");
            for (auto it=links.begin();it!=links.end();)
                if (it.key()==lost.entityId || it.value()==lost.entityId) it=links.erase(it);else ++it;
        }
        SyncDeck(w);
        const Action departure{lost.entityId,0,lost.entityId};
        if (lost.dead) {
            recipes_.Notify({w,events},lost.entityId,"death");
            recipes_.Run("death",{w,events},lost,departure);
            for (auto& other:w.battle.entities)
                if (Active(other)) recipes_.Run(other.team==lost.team?"allyDeath":"enemyDeath",{w,events},other,departure);
        }
        auto exiting=departure;
        exiting.payload["origin"]=lost.dead?"death":"leave";
        recipes_.Run("exit",{w,events},lost,exiting);
        if (w.mechanics.contains("objects")) {
            auto& objects=w.mechanics.at("objects");
            for (auto it=objects.begin();it!=objects.end();) {
                if (it->at("owner")!=lost.entityId) { ++it; continue; }
                events.push_back({{"type","objectRemoved"},{"actor",lost.entityId},{"resource",it->at("key")},{"reason","exit"}});
                it=objects.erase(it);
            }
        }
        Drain(w,events,start);
        const auto cleanup=events.size();
        mechanics::Buffs::OnExit({w,events},lost.entityId);
        Drain(w,events,cleanup);
        if (w.mechanics.contains("choices")) {
            auto& choices=w.mechanics.at("choices");
            for (auto it=choices.begin();it!=choices.end();)
                if (it->at("owner")==lost.entityId) it=choices.erase(it); else ++it;
            if (w.mechanics.contains("requiredChoices")) {
                auto& queue=w.mechanics.at("requiredChoices");
                for (auto it=queue.begin();it!=queue.end();)
                    if (!choices.contains(it->get<std::string>())) it=queue.erase(it); else ++it;
            }
        }
        events.push_back({{"type","unitExit"},{"actor",lost.entityId},{"characterId",lost.characterId},
            {"team",lost.team},{"position",lost.position},{"reason",lost.dead?"death":"leave"}});
    }

    void Killed(World& w,const std::string& source,const std::string& target,std::int64_t skill,Events& events) const override
    {
        const auto start=events.size();
        mechanics::Buffs::Trigger({w,events},source,"kill");
        recipes_.Run("kill",{w,events},Unit(w,source),{source,skill,target});
        Drain(w,events,start);
    }

    void ResumeHand(World& w,Events& events) const override
    {
        auto& hand=w.battle.hand;
        std::erase_if(hand,[&](const CardState& card) {
            const auto& actor=Unit(w,card.uid);
            const auto& profile=units_.at(actor.characterId);
            return !Active(actor) || (profile.Ritual(card.skillId) &&
                (!profile.CanDeal(card.skillId,actor.exPoint) || Policy(w,actor).blockDeal || profile.automatic.contains(card.skillId)));
        });
        // No second round-start payout. If the extra turn exhausted the hand, allow ordinary play.
        if (!hand.empty()) return;
        for (const auto& u:w.battle.entities) if (u.team=="ally" && Active(u)) {
            const auto& pool=units_.at(u.characterId).ordinary;
            CardState c;
            c.uid=u.entityId;
            c.skillId=c.stockRoot=pool.at(Pick(w,pool.size()));
            hand.push_back(c);
            events.push_back({{"type","cardCreated"},{"actor",c.uid},{"skill",c.skillId}});
        }
    }

    void End(World& w, Events& events) const override
    {
        const auto start=events.size();
        Modules::End({w,events},passive_);
        for (auto& u:w.battle.entities) if (Active(u))
            recipes_.Run("roundEnd",{w,events},u,{u.entityId,0});
        auto& d=w.mechanics;
        for (const auto& u:w.battle.entities) if (Active(u)) recipes_.Notify({w,events},u.entityId,"roundEnd");
        auto poisons=mechanics::Poison::Collect(w,"");
        if (d.contains("circle")) std::erase_if(poisons.get_ref<Json::array_t&>(),[&](const Json& m){
            return ShiftPoison(d.at("circle"),Unit(w,m.at("target").get<std::string>()));
        });
        TickPoison(w,events,poisons,1);
        for (const auto key:{"burn","halo"})
        {
            if (!d.contains(key)) continue;
            for (auto& u:w.battle.entities)
            {
                if (!Active(u)||!d.at(key).contains(u.entityId)) continue;
                TickLayers(w,events,u,key,.04,d.at(key).at(u.entityId).at("layers").get<int>()/2);
            }
        }
        Drain(w,events,start);
        SyncGauge(w);
        for (const auto& u:w.battle.entities) if (Active(u) && u.team=="ally" && !Policy(w,u).blockUse) {
            const auto& profile=units_.at(u.characterId);
            auto balance=u.exPoint;
            for (const auto& rule:profile.closing) {
                const auto skill=rule.at("skill").get<int>();
                int plays=0;
                if (d.contains("history")) for (const auto& record:d.at("history")) {
                    if (record.at("round")!=w.battle.round || record.at("owner")!=u.entityId ||
                        !record.value("played",false) || record.value("extra",false)) continue;
                    if (rule.contains("original") && record.at("original")!=rule.at("original")) continue;
                    const auto& tags=record.at("enchants");
                    if (rule.contains("enchant") && std::find(tags.begin(),tags.end(),rule.at("enchant"))==tags.end()) continue;
                    ++plays;
                }
                if (plays<rule.value("minPlays",0)) continue;
                for (int n=0;n<rule.value("maxUses",1) && profile.CanDeal(skill,balance);++n) {
                    w.reactions.push_back({u.entityId,skill,"",true,{{"origin","roundEndRitual"},{"extraAction",true},
                        {"autoTarget",true},{"priorityMark",rule.value("priorityMark",0)},{"ignoreControl",rule.value("ignoreControl",false)}}});
                    balance=profile.reset.contains(skill)?0:balance-profile.Cost(skill);
                }
            }
        }
        // A passive marks a card. Discard trigger timing has not been verified.
        for (const auto& u : w.battle.entities)
        {
            if (!Active(u) || !traits::Match("woundPassive",passive_.at(u.characterId)) || w.battle.hand.empty()) continue;
            auto& card = w.battle.hand[Pick(w, w.battle.hand.size())];
            if (!HasEnchant(card, 10004)) card.enchants.push_back(10004);
            events.push_back({{"type","unverified"},{"actor",u.entityId},{"skill",traits::Match("woundPassive",passive_.at(u.characterId))},
                              {"reason","DISCARD_TIMING_UNVERIFIED"}});
        }
    }
};
}

std::unique_ptr<Rules> CreateStage10805(const WorldBuildResult& built, const ContentCatalog& content)
{
    if (!built.ok) return nullptr;
    for (const auto& u : built.world.battle.entities)
    {
        const auto& c = content.characters.at(u.characterId);
        if (c.battleLogicStatus!="partial" &&
            !(c.battleLogicStatus=="local-v1" && c.definition.contains("skillBase"))) return nullptr;
    }
    return std::make_unique<StageRules>(built,content);
}
}
