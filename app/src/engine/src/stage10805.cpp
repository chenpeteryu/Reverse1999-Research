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
void Attributes::Add(const Json& modifiers)
{
    if (!modifiers.is_object()) return;
    for (const auto& [key,value]:modifiers.items())
    {
        if (!value.is_number()) continue;
        const double amount=value.get<double>();
        if (key=="independent") independent*=std::max(0.0,1+amount);
        else values[key]=values.value(key,0.0)+amount;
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

Json Hit::Trace() const
{
    return {{"attack",attack},{"defense",genesis?0.0:defense*(1-defenseDown)*(1-penetration)},
        {"defenseDown",genesis?0.0:defenseDown},{"penetration",genesis?0.0:penetration},
        {"rate",rate},{"bonus",std::max(0.0,1+(genesis?genesisBonus:bonus))},{"power",genesis?1:std::max(0.0,1+power)},
        {"restraint",genesis?1:restraint},{"critical",critical},{"periodic",periodicFactor},
        {"final",finalFactor},{"amount",Calculate()}};
}

double Hit::Calculate() const
{
    const double base = genesis ? attack :
        attack - defense * (1 - defenseDown) * (1 - penetration);
    const auto positive=[](double v){return std::max(0.0,v);};
    const double factors=genesis ? positive(1+genesisBonus) :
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
    mechanics::Buffs::Collect(data,id,result);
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
    const double received=1+in.Get("healingReceived")-.5*Modifier(w,target.entityId,traits::One("ritualWound"))-(burning("burn")?.15:0)-(burning("halo")?.25:0);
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

void ApplySupport(World& w, Events& events, const Action& a, const Json& stats, const Support& s, double roll)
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
    const double chance=stats.value("crit",0.0)/1000 + stats.value("technic",0.0)/3000 + s.critBonus+TeamCrit(w,actor)+out.Get("crit")+out.Get("healCrit");
    const bool critical=!s.noCrit && !s.missing && roll<std::clamp(chance,0.0,1.0);
    const double multiplier=critical ? (stats.value("critDmg",1000.0)/1000+
        stats.value("technic",0.0)/2000+out.Get("critDamage")) : 1;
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
            Heal(w,events,a.actor,u,attack*(s.attack+bonus)+maxHp*s.maxHp+missing*s.missing
                +out.Stat(stats,"defense")*s.defense+out.Stat(stats,"mdefense")*s.mdefense,
                multiplier,critical);
            if (s.sturdy) AddSturdy(w,u.entityId,1);
        }
    }
    if (s.secondHeal>0)
        if (auto* u=lowest())
        {
            Heal(w,events,a.actor,*u,maxHp*s.secondHeal,multiplier,critical);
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
        std::map<int,int> costs;
        int Cost(int id) const { return costs.contains(id)?costs.at(id):limit; }
        bool Ritual(int id) const { return std::find(rituals.begin(),rituals.end(),id)!=rituals.end(); }
        bool basicOnly=false;
        bool alternateGauge=false;
    };
    std::map<std::string, Profile> units_;
    std::map<int, bool> mental_;
    std::set<int> dual_, all_, self_;
    std::map<int, double> rates_;
    std::map<std::string,int> levels_;
    int Level(const std::string& id) const
    {
        const auto it=levels_.find(id);
        return it==levels_.end()?0:it->second;
    }


    const int follow=traits::One("geometryFollow");
    std::map<std::string,std::set<int>> passive_;
    std::map<int,int> circles_;
    mechanics::Recipes recipes_;
    std::map<int,Json> buffs_;
    std::set<std::int64_t> selectedBuffs_;
    bool SelectAlly(std::int64_t skill) const
    {
        return selectedBuffs_.contains(skill) || SupportFor(skill).target==Support::Selected;
    }

    void AfterAllies(World& w, Events& events) const override
    {
        mechanics::RefreshSources(w,events,passive_);
        Modules::AfterAllies({w,events},[&](Action action,int points,int count) {
            TeamAttack(w,events,action,points,count);
        });
    }

    void TeamAttack(World& w,Events& events,const Action& action,int points,int count) const
    {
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
            for (auto key:{"crit","critDmg","technic","addDmg"})
                panel[key]=panel.value(key,0.0)+stats.value(key,key==std::string("critDmg") ? 1000.0 : 0.0);
        }
        if (!members) return;
        for (auto& v:panel) v=v.get<double>()/members;
        for (auto& v:average.values) v=v.get<double>()/members;
        average.independent/=members;
        events.push_back({{"type","improvised"},{"points",points},{"hits",count}});
        const double roll=std::generate_canonical<double,53>(w.random);
        for (int i=0;i<count;++i)
        {
            auto note=action;
            auto legal=Targets(w,note);
            if (legal.empty()) break;
            note.target=legal[Pick(w,legal.size())];
            Attack(w,note,events,roll,&panel,&average);
        }
    }

    void Gain(World& w,EntityRuntime& u) const
    {
        const auto cap = units_.at(u.characterId).limit;
        mechanics::Moxie::Gain(w,u,cap);
    }

public:
    StageRules(const WorldBuildResult& built, const ContentCatalog& content)
        : LocalRulesBase(built.cards)
    {
        for (const auto& u : built.world.battle.entities)
        {
            const auto& c = content.characters.at(u.characterId);
            if (units_.contains(c.id)) continue;
            passive_[c.id]=c.definition.value("passives",std::set<int>{});
            const auto rows=c.definition.value("battleRules",Json::array());
            recipes_.Bind(c.id,rows,passive_.at(c.id));
            if (u.powerInfos.contains(1)) recipes_.RequireFeature(c.id,"eureka");
            for (const auto& skill:c.skills)
            {
                if (skill.raw.value("circle",0)) recipes_.RequireFeature(c.id,"field");
                if (traits::Has("criticalCleanse",skill.id)) recipes_.RequireFeature(c.id,"purification");
            }
            Profile profile{c.stats};
            // Older local packages may lack some permanent entry modifiers.
            // A matching rule owns that attribute even when its value changes.
            auto legacyEntry=[&](int passive,const std::string& stat,double amount) {
                if (!passive_.at(c.id).contains(passive)) return;
                for (const auto& row:rows)
                    if (row.value("passive",0)==passive && row.at("on")=="entry" && row.at("op")=="grant" &&
                        row.value("target","self")=="self" && row.at("buff").at("modifiers").contains(stat)) return;
                auto& value=profile.stats["modifiers"][stat];
                value=(value.is_null()?0.0:value.get<double>())+amount;
            };
            for (const auto& entry:traits::Rules().entry)
                legacyEntry(entry.at(0).get<int>(),entry.at(1).get<std::string>(),entry.at(2).get<double>());
            const auto& def=c.definition;
            if (def.contains("skillGroups") && def.at("skillGroups").contains("uniqueSkillPoint") &&
                def.at("skillGroups").at("uniqueSkillPoint").is_number_integer())
                profile.limit=def.at("skillGroups").at("uniqueSkillPoint").get<int>();
            else if (def.contains("identity") && def.at("identity").contains("uniqueSkillPoint"))
            {
                const auto raw=def.at("identity").value("uniqueSkillPoint","");
                if (raw.starts_with("0#") || raw.starts_with("1#"))
                {
                    profile.limit=std::stoi(raw.substr(2));
                    profile.alternateGauge=raw.starts_with("1#");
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
            std::set<int> branchSkills;
            for (const auto& skill:c.skills)
                for (int branch:skill.raw.value("variants",std::vector<int>{})) branchSkills.insert(branch);
            if (profile.ordinary.empty())
                for (const auto& skill:c.skills)
                {
                    if (branchSkills.contains(static_cast<int>(skill.id))) continue;
                    if (skill.raw.value("isBigSkill",false)) profile.rituals.push_back(static_cast<int>(skill.id));
                    else if (skill.rank==1 && skill.group.starts_with("active_"))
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
                const double base=effect.at("damageRate").get<double>();
                rates_[id]=(base>0 ? rates.value(std::to_string(id),base) : base)/1000;
                mental_[id]=effect.value("damageType",Json())=="mental";
            }
        }
        for (const auto& [id,passives]:passive_)
            if (traits::Match("geometry",passives))
                rates_[follow]=Level(id)>=4?2.40:Level(id)>=2?1.80:1.20;
        mental_[follow] = true;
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
            if (traits::Match("geometry",passive_.at(u.characterId))) data["geometryActors"][u.entityId]=true;
            if (units_.at(u.characterId).alternateGauge) data["alternateGauge"][u.entityId]=true;
            data["moxieLimits"][u.entityId]=units_.at(u.characterId).limit;
            if (stats.contains("modifiers")) data["attributes"][u.entityId]=stats.at("modifiers");
        }
        if (!data.contains("timed")) data["timed"]=Json::array();
        Reinforcements(w,events);
    }

    void Reinforcements(World& w, Events& events) const override
    {
        auto& entered=w.mechanics["entryRulesApplied"];
        for (auto* arriving:mechanics::EntryOrder(w))
        {
            auto& unit=*arriving;
            if (entered.contains(unit.entityId)) continue;
            entered[unit.entityId]=true;
            w.mechanics["entryOrder"].push_back(unit.entityId);
            recipes_.RequestModules(w,unit);
            mechanics::RefreshSources(w,events,passive_);
            const auto attack=Effects(w,unit.entityId).Stat(units_.at(unit.characterId).stats,"attack");
            if (!w.initialized)
                recipes_.Run("initialize",{w,events},unit,{unit.entityId,0},attack);
            recipes_.Run("entry",{w,events},unit,{unit.entityId,0},
                Effects(w,unit.entityId).Stat(units_.at(unit.characterId).stats,"attack"));
            mechanics::Moxie::Enter({w,events},unit);
            mechanics::EnterUnit(w,events,passive_,unit);
        }
    }

    void Begin(World& w, Events& events) const override
    {
        Initialize(w,events); // Direct rule simulations can also start here.
        auto& b=w.battle;
        auto& data=w.mechanics;
        tuning::Gain(data.at("tuning"),0,0,0,true);
        mechanics::StartTeam(w,events,passive_);
        // Snapshot order is insertion order. Check the turn limit in Session before ticking.
        if (!data.contains("timed")) data["timed"] = Json::array();
        auto& timed = data.at("timed");
        Json keep = Json::array();
        for (auto mark : timed)
        {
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
                    const bool crit=std::generate_canonical<double,53>(w.random) <
                        panel.value("crit",0.0)/1000+panel.value("technic",0.0)/3000+Effects(w,source).Get("crit")+Effects(w,source).Get("healCrit")+TeamCrit(w,Unit(w,source));
                    const auto factor=crit ? panel.value("critDmg",1000.0)/1000+panel.value("technic",0.0)/2000+Effects(w,source).Get("critDamage") : 1;
                    Heal(w,events,source,patient,mark.at("value").get<double>(),factor,crit,true);
                }
            }
            const int left=mark.at("left").get<int>();
            if (mechanics::Buffs::Permanent(mark)) { keep.push_back(mark); continue; }
            mark["left"]=std::max(0,left-1);
            if (left>1) keep.push_back(mark);
            else events.push_back({{"type", "expired"}, {"mark", mark}});
        }
        timed = std::move(keep);
        for (const auto& u:b.entities) if (Active(u))
            mechanics::Buffs::Trigger({w,events},u.entityId,"roundStart");
        for (auto& u:b.entities) if (Active(u))
            recipes_.Run("roundStart",{w,events},u,{u.entityId,0});
        for (auto& u:b.entities) mechanics::Shields::Absorb(w,u,0);
        CheckFollow(w,events);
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
                card.skillId = skill;
                pool.push_back(card);
            }
            for (int id:profile.rituals)
                if (u.exPoint>=profile.Cost(id)) { card.skillId=id; ultimates.push_back(card); }
        }
        data.erase("nextAP");
        std::erase_if(b.hand, [&](const auto& c) {
            auto& u = Unit(w, c.uid);
            return !Active(u) || (units_.at(u.characterId).Ritual(c.skillId) && u.exPoint < units_.at(u.characterId).Cost(c.skillId));
        });
        const auto cap = static_cast<std::size_t>(b.round == 1 ? front * 2 : HandLimit(front, reserve));
        for (const auto& card : ultimates)
        {
            if (b.hand.size() >= cap) break;
            if (std::none_of(b.hand.begin(), b.hand.end(), [&](const auto& c) {
                    return c.uid == card.uid && c.skillId == card.skillId;
                })) b.hand.push_back(card);
        }
        for (const auto& copy:w.nextHand)
        {
            const auto* rule=Cards().Find(copy.skillId);
            const auto& owner=Unit(w,copy.uid);
            if (!Active(owner) || !rule || !rule->playable ||
                (rule->isBigSkill && owner.exPoint<units_.at(owner.characterId).Cost(copy.skillId))) continue;
            b.hand.push_back(copy);
            events.push_back({{"type","cardCreated"},{"actor",copy.uid},{"skill",copy.skillId}});
        }
        w.nextHand.clear();
        if (b.round == 1 && front > 1)
        {
            for (std::size_t i=0; i<pool.size();)
            {
                auto count=std::count_if(b.hand.begin(), b.hand.end(), [&](const auto& c){return c.uid==pool[i].uid;});
                std::size_t end=i+1;
                while (end<pool.size() && pool[end].uid==pool[i].uid) ++end;
                for (; count<2 && b.hand.size()<cap; ++count) b.hand.push_back(pool[i+Pick(w,end-i)]);
                i=end;
            }
        }
        while (b.hand.size() < cap) b.hand.push_back(pool[Pick(w, pool.size())]);
        std::vector<std::string> owners;
        CombineAdjacentCards(b.hand, Cards(), &owners);
        tuning::Gain(data.at("tuning"),0,0,static_cast<int>(owners.size()));
        for (const auto& id : owners) Gain(w,Unit(w, id));
        mechanics::RefreshSources(w,events,passive_);
        Modules::Deal(w,[&](const CardState& card) {
            return units_.at(Unit(w,card.uid).characterId).Ritual(card.skillId);
        });
    }

    void Tune(World& w,const Json& request,Events& events) const override
    {
        auto& b=w.battle;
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
                        c.skillId=next;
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
                c=choices[Pick(w,choices.size())];
                eligible=true;
            }
            if (!eligible) throw std::runtime_error("NO_REROLL_TARGET");
        }
        else throw std::runtime_error("UNKNOWN_TUNING_EFFECT");
        std::vector<std::string> owners;
        CombineAdjacentCards(b.hand,Cards(),&owners);
        for (const auto& owner:owners) Gain(w,Unit(w,owner));
        tuning::Gain(t,0,0,static_cast<int>(owners.size()));
        events.push_back({{"type","tuning"},{"skill",id},{"power",t.at("power")}});
    }

    Draft Plan(World& w, const Json& ops) const override
    {
        if (!ops.is_array()) throw std::runtime_error("INVALID_OPERATIONS");
        for (const auto& op : ops)
        {
            if (op.contains("tuning") || op.contains("param3") || op.contains("cardParam1") ||
                (op.contains("operType") && op.at("operType") == 2 && op.contains("param2")))
                throw std::runtime_error("UNSUPPORTED_STAGE_PAYLOAD");
        }
        std::vector<std::string> owners;
        auto draft = PlanCards(w, ops, Cards(), &owners);
        for (const auto& id : owners) Gain(w,Unit(w, id));
        draft.canSubmit = draft.remaining == 0 || w.battle.hand.empty();
        std::map<std::string,int> reserved;
        for (auto& a : draft.actions)
        {
            const auto& caster=Unit(w,a.actor);
            if (recipes_.NeedsCard(caster.characterId,a.skill)!=a.selected.has_value())
                throw std::runtime_error("CARD_SELECTION_REQUIRED");
            if (a.ultimate)
            {
                const auto& owner=Unit(w,a.actor);
                reserved[a.actor]+=units_.at(owner.characterId).Cost(static_cast<int>(a.skill));
                if (reserved[a.actor]>owner.exPoint) throw std::runtime_error("INSUFFICIENT_MOXIE");
            }
            if (SelectAlly(a.skill) && !a.target.empty()) continue;
            if (self_.contains(static_cast<int>(a.skill))) a.target = a.actor;
            else if (a.target.empty()) throw std::runtime_error("MISSING_TARGET");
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
                for (int id:profile.rituals) if (u.exPoint>=profile.Cost(id)) available.push_back(id);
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

    std::vector<std::string> Targets(const World& w, const Action& action) const override
    {
        if (SelectAlly(action.skill))
        {
            std::vector<std::string> allies;
            for (const auto& u:w.battle.entities) if (Active(u) && u.team=="ally") allies.push_back(u.entityId);
            return allies;
        }
        if (self_.contains(static_cast<int>(action.skill))) return {action.actor};
        const auto* actor = &w.battle.entities.front();
        for (const auto& u : w.battle.entities) if (u.entityId == action.actor) actor = &u;
        std::vector<std::string> result;
        for (const auto& unit : w.battle.entities)
            if (Active(unit) && unit.team != actor->team && !mechanics::Buffs::Has(w,unit, "CantSelect") &&
                !mechanics::Buffs::Has(w,unit, "CantSelectEx")) result.push_back(unit.entityId);
        return result;
    }

    void Deal(World& w,Events& events,const Action& strike,const Hit& hit,const std::string& category,
              const std::string& kind,bool critical,bool shared,bool advantage) const
    {
        auto& actor=Unit(w,strike.actor);
        auto& target=Unit(w,strike.target);
        const double hp=Hp(w,target);
        const double amount=hit.Calculate();
        const double absorbed=mechanics::Shields::Absorb(w,target,amount);
        const double lost=std::min(hp,amount-absorbed);
        const double excess=amount-absorbed-lost;
        if (target.team=="ally") Modules::Loss(w,lost,true);
        w.mechanics["hp"][strike.target]=hp-lost;
        target.currentHp=static_cast<std::int64_t>(std::floor(hp-lost));
        target.dead=hp<=lost;
        Amount{Amount::Kind::Damage,strike.actor,strike.target,category,static_cast<std::int64_t>(amount),
               static_cast<std::int64_t>(absorbed),static_cast<std::int64_t>(excess)}.Emit(events);
        events.back().update(Json{{"skill",strike.skill},{"kind",kind},{"periodic",kind=="periodic"},
            {"critical",critical},{"advantage",advantage},{"calculation",hit.Trace()},
            {"rawAmount",amount},{"rawLoss",lost},{"rawExcess",excess},{"rawAbsorbed",absorbed}});
        const mechanics::DamageResult result{strike,actor,target,amount,absorbed,lost,critical,shared,category,kind};
        Modules::AfterDamage({w,events},result);
        if (lost>0) mechanics::Buffs::Trigger({w,events},target.entityId,"damaged");
        recipes_.Run("afterDamage",{w,events},actor,strike,0,0,0,{},"",&result);
        recipes_.Run("receivedDamage",{w,events},target,strike,0,0,0,{},"",&result);
    }

    void Attack(World& w, const Action& a, Events& events, double roll, const Json* shared=nullptr, const Attributes* team=nullptr) const
    {
        auto& data = w.mechanics;
        auto& actor = Unit(w, a.actor);
        const bool hero = !shared && traits::Match("geometry",passive_.at(actor.characterId));
        const auto out=team ? *team : Effects(w,a.actor);
        const auto& atk = shared ? *shared : units_.at(actor.characterId).stats;
        const auto lost=1-Hp(w,actor)/static_cast<double>(actor.maxHp);
        const bool mental = mental_.at(static_cast<int>(a.skill));
        auto targets = Targets(w, a);
        const bool dual = dual_.contains(static_cast<int>(a.skill));
        const bool all = a.skill == follow || all_.contains(static_cast<int>(a.skill));
        if (!all)
        {
            std::erase(targets, a.target);
            if (dual && !targets.empty()) targets = {a.target, targets[Pick(w, targets.size())]};
            else targets = {a.target};
        }

        const bool boost = !shared && data.contains("insight") && data.at("insight").value(a.actor,0)>0;
        const bool amplify = hero && data.value("enlighten", 0) > 0;
        const auto skill = static_cast<int>(a.skill);
        const auto castIndex=events.size();
        events.push_back({{"type","cast"},{"actor",a.actor},{"skill",skill}});
        for (const auto& target : targets)
        {
            auto& victim = Unit(w, target);
            const auto& def=units_.at(victim.characterId).stats;
            const auto in=Effects(w,target);
            const bool advantage=!shared && Attributes::Advantage(actor.career,victim.career);
            const double chance = out.Get("crit")-in.Get("critResist")+(atk.value("crit", 0.0) - def.value("recri", 0.0)) / 1000
                + atk.value("technic", 0.0) / 3000 + (hero && Level(actor.characterId)>=1 ? .20 : 0)
                + TeamCrit(w,actor) + (shared ? 0 : Modules::ActionCrit(data,a));
            const bool crit = !units_.at(actor.characterId).basicOnly && roll < std::clamp(chance, 0.0, 1.0);
            const double critFactor = crit ? (atk.value("critDmg", 1000.0) - def.value("critDef", 0.0)) / 1000
                + atk.value("technic", 0.0) / 2000 + out.Get("critDamage")-in.Get("critDefense")
                +std::max(0.0,chance-1)*out.Get("overflowToCritDamage") : 1;
            if (target == targets.front()) events.at(castIndex)["critical"]=crit;
            const bool sturdy = data.contains("sturdy") && data.at("sturdy").value(victim.entityId,0)>0;
            const auto& id = victim.entityId;
            const double panel = shared ? atk.at("attack").get<double>() : out.Stat(atk,"attack") * (boost ? 1.10 : 1);
            Hit hit;
            hit.attack = panel;
            hit.defense = in.Stat(def,mental ? "mdefense" : "defense");
            hit.rate = shared ? 0.0 : rates_.at(skill);
            hit.defenseDown=std::min(1.0,in.Get(mental?"mentalDown":"realityDown"));
            hit.penetration=std::min(1.0,out.Get("penetration"));
            hit.power=out.Power(a.ultimate,skill==follow || shared!=nullptr);
            if (advantage) hit.restraint=std::max(0.0,1.30+out.Get("restraint")+in.Get("restraintTaken"));
            hit.finalFactor=out.independent*in.independent*std::max(0.0,1+out.Get("finalDamage")-in.Get("finalReduction"));
            hit.bonus = (atk.value("addDmg", 0.0) - def.value("dropDmg", 0.0)) / 1000
                - (sturdy ? 0.25 : 0)
                +out.Get("damage")-in.Get("reduction")+in.Get("taken")+out.Get(mental?"mental":"reality");
            Modules::Modify({data,actor,victim,a,lost,mental,shared!=nullptr},hit);
            if (traits::Has("fewTargets",skill) && targets.size()<3)
                hit.rate+=(3-targets.size())*(Level(actor.characterId)>=1?1.5:1.0);
            if (!shared && traits::Match("debuffCount",passive_.at(actor.characterId)))
            {
                std::set<int> kinds;
                for (const auto& mark:data.at("timed"))
                    if (mark.at("target")==id && (mark.value("negative",false) ||
                        mark.at("id")==traits::One("ritualWound") || mark.at("id")==traits::One("wound")))
                        kinds.insert(mark.value("buffGroup",mark.at("id").get<int>()));
                for (const auto key:{"burn","halo"})
                    if (data.contains(key) && data.at(key).contains(id) && data.at(key).at(id).value("layers",0)>0)
                        kinds.insert(key[0]=='b' ? -1 : -2);
                const int level=Level(actor.characterId);
                if (!kinds.empty())
                    hit.bonus+=level>=2?.24:.16;
                if (mechanics::Enabled(data,"eureka") && traits::Has("debuffRitual",skill) && Eureka(actor)>=mechanics::Power::SixCost(level))
                    hit.rate+=(level>=4?1.25:level>=1?1.0:.75)*
                        static_cast<double>(std::min<std::size_t>(level>=5?6:4,kinds.size()));
            }
            hit.critical = std::max(0.0,critFactor);

            Modules::OnHit(w,a,victim,panel);
            auto strike=a;
            strike.target=id;
            recipes_.Run("hit",{w,events},actor,strike,panel);
            std::vector<std::pair<int,double>> counters;
            for (const auto& mark:data.at("timed"))
                if (mark.at("target")==id && mark.value("rebound",0.0)>0)
                    counters.emplace_back(mark.at("id").get<int>(),mark.at("rebound").get<double>());
            Deal(w,events,strike,hit,mental?"mental":"reality","primary",crit,shared!=nullptr,advantage);
            if (hero)
            {
                // Same target even if the main hit already consumed all HP.
                hit.genesis = true;
                hit.rate = skill == follow ? rates_.at(follow)/3 : skill % 10 == 3 ? 1.00 : skill % 10 == 2 ? 0.60 : 0.40;
                hit.genesisBonus = (amplify ? 1.0 : 0)+out.Get("genesis")-in.Get("genesisReduction");
                hit.finalFactor=1;
                Deal(w,events,strike,hit,"genesis","additional",crit,shared!=nullptr,false);
            }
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
            for (const auto& [buffId,rate]:counters)
            {
                auto reflected=Periodic(w,id,a.actor,in.Stat(def,"attack"),rate);
                reflected.periodicFactor=1;
                Deal(w,events,{id,buffId,a.actor},reflected,"genesis","reflection",false,false,false);
            }
            if (crit) mechanics::Buffs::Trigger({w,events},actor.entityId,"critical");
            if (buffs_.contains(skill))
                for (const auto& row:buffs_.at(skill))
                    if (row.at("targetCode")=="0" || row.at("targetCode")=="999")
                        mechanics::Buffs::Apply({w,events},a,victim,row);
        }
        if (!targets.empty() && !shared)
        {
            if (std::any_of(events.begin()+castIndex,events.end(),[](const Json& event){
                return event.value("type","")=="damage" && event.value("critical",false);
            })) recipes_.Run("critical",{w,events},actor,a);
            if (data.contains("actionArea"))
                for (auto& u:w.battle.entities) if (Active(u) && u.team!=actor.team)
                    recipes_.Run("teamAttacked",{w,events},u,a);
        }
        if (boost) data["insight"][a.actor]=data.at("insight").at(a.actor).get<int>()-1;
        if (amplify) data["enlighten"] = data.at("enlighten").get<int>() - 1;
        if (hero && dual) AddSturdy(w,a.actor,traits::Has("sturdyTwo",skill) ? 2 : 1);
    }

    void CheckFollow(World& w,Events& events) const
    {
        for (auto& u:w.battle.entities)
        {
            if (!Active(u)||!traits::Match("geometry",passive_.at(u.characterId))||Eureka(u)<5) continue;
            const Action extra{u.entityId,follow,"",false};
            if (Targets(w,extra).empty() || Controlled(w,extra)) continue;
            if (ChangeEureka(w,u,-5,events,"follow"))
                Attack(w,extra,events,std::generate_canonical<double,53>(w.random));
        }
    }

    bool Resolve(World& w, const Action& a, std::size_t, Events& events) const override
    {
        auto& actor = Unit(w, a.actor);
        if (units_.at(actor.characterId).basicOnly)
        {
            const auto legal=Targets(w,a);
            if (legal.empty()) {
                events.push_back({{"type","cancelled"},{"actor",a.actor},{"skill",a.skill}});
                return true;
            }
            auto basic=a;
            basic.target=legal[Pick(w,legal.size())];
            Attack(w,basic,events,1.0);
            return true;
        }
        auto& data = w.mechanics;
        mechanics::RefreshSources(w,events,passive_);
        Modules::Cast({w,events},actor,a);
        if (a.ultimate)
        {
            const int cost = units_.at(actor.characterId).Cost(static_cast<int>(a.skill));
            if (actor.exPoint < cost)
            {
                events.push_back({{"type","cancelled"},{"actor",a.actor},{"skill",a.skill}});
                return true;
            }
            actor.exPoint -= cost;
        }
        else if (!a.payload.value("extraAction",false) &&
                 (!a.played || !HasEnchant(*a.played,enum_value::kEnchantLorenz))) Gain(w,actor);
        mechanics::Buffs::Trigger({w,events},a.actor,"cast");
        if (traits::Has("geometryRitual",a.skill))
        {
            for (const auto& u:w.battle.entities)
                if (Active(u) && u.team==actor.team)
                {
                    auto& stacks=data["insight"][u.entityId];
                    stacks=(stacks.is_number_integer()?stacks.get<int>():0)+(Level(actor.characterId)>=5?3:2);
                }
            data["enlighten"] = data.value("enlighten", 0) + (Level(actor.characterId)>=3?3:2);
            events.push_back({{"type","cast"},{"actor",a.actor},{"skill",a.skill}});
        }
        else
        {
            auto support=SupportFor(a.skill);
            if (traits::Has("healPortray",a.skill/10) && Level(actor.characterId)>=4)
                support.attack=a.skill%10==1?.90:a.skill%10==2?1.35:2.25;
            const int skill=static_cast<int>(a.skill);
            if (traits::Has("selfLoss",skill/10) || traits::Has("partyLoss",skill))
                for (auto& u:w.battle.entities)
                {
                    if (!Active(u)||u.team!=actor.team||(!traits::Has("partyLoss",skill) && u.entityId!=a.actor)) continue;
                    const double hp=Hp(w,u);
                    const double loss=hp*(traits::Has("partyLoss",skill)?.2:.1);
                    Modules::Loss(w,loss,false);
                    data["hp"][u.entityId]=hp-loss;
                    u.currentHp=static_cast<std::int64_t>(std::floor(hp-loss));
                    events.push_back({{"type","hpLoss"},{"target",u.entityId},{"amount",loss}});
                }
            const auto out=Effects(w,a.actor);
            const auto& stats=units_.at(actor.characterId).stats;
            const double chance=out.Get("crit")+stats.value("crit",0.0)/1000+
                stats.value("technic",0.0)/3000+TeamCrit(w,actor);
            const bool configured=recipes_.Run("cast",{w,events},actor,a,out.Stat(stats,"attack"),chance,
                out.Get("shield"),[&](const auto& id){return Effects(w,id).Get("shieldReceived");});
            const int circle=circles_.contains(skill) ? circles_.at(skill) : 0;
            if (traits::Has("powerScaling",skill)) ChangeEureka(w,actor,2,events,"beforeRitual");
            const bool attack=rates_.at(static_cast<int>(a.skill))>0;
            const double roll=std::generate_canonical<double,53>(w.random);
            if (attack) Attack(w,a,events,roll);
            else if (buffs_.contains(skill) || circle || configured || support.target!=Support::None || traits::Has("noteSpend",skill/10))
                events.push_back({{"type","cast"},{"actor",a.actor},{"skill",a.skill}});
            else events.push_back({{"type","unverified"},{"actor",a.actor},{"skill",a.skill},{"reason","EFFECT_NOT_IMPLEMENTED"}});
            if (buffs_.contains(skill) && (!attack || traits::Has("repeatRitual",skill)))
            {
                auto calls=buffs_.at(skill);
                if (traits::Has("repeatRitual",skill) && Level(actor.characterId)>=3) calls.at(0)["applications"]=12;
                mechanics::Buffs::Cast({w,events},a,actor,calls);
            }
            if (traits::Has("extendGroup",skill/10)) mechanics::Buffs::ExtendTeam({w,events},actor.team,traits::One("repeatMark"),1);
            if (circle && mechanics::Enabled(data,"field")) mechanics::Field::Place({w,events},a,actor,circle);
            const int group=skill/10;
            if (traits::Has("law",group) && Eureka(actor)<=4) ChangeEureka(w,actor,skill%10,events,"law");
            if (traits::Has("empower",group))
            {
                mechanics::Buffs::PurifyKinds({w,events},a.target,a.actor,2*(skill%10),{"weakening","ailment","control"});
                if (ChangeEureka(w,actor,-5,events,"empower"))
                    ApplyMark(w,events,a,Unit(w,a.target),5022,skill%10==3?3:2,1);
                events.push_back({{"type","unverified"},{"reason","BUFF_POOL_PENDING"},{"skill",skill}});
            }
            else if (support.target!=Support::None)
                ApplySupport(w,events,a,units_.at(actor.characterId).stats,support,roll);
        }
        Modules::Finish({w,events},actor,a,passive_.at(actor.characterId),Level(actor.characterId));
        CheckFollow(w,events);
        mechanics::RefreshSources(w,events,passive_);
        std::erase_if(w.battle.hand, [&](const auto& card) { return Unit(w, card.uid).dead; });
        return true;
    }

    void BeforeAction(World& w,const Action& action,Events& events) const override
    {
        recipes_.Run("beforeAction",{w,events},Unit(w,action.actor),action);
    }

    void Killed(World& w,const std::string& source,const std::string& target,std::int64_t skill,Events& events) const override
    {
        mechanics::Buffs::Trigger({w,events},source,"kill");
        recipes_.Run("kill",{w,events},Unit(w,source),{source,skill,target});
    }

    void End(World& w, Events& events) const override
    {
        Modules::End({w,events},passive_);
        for (auto& u:w.battle.entities) if (Active(u))
            recipes_.Run("roundEnd",{w,events},u,{u.entityId,0});
        auto& d=w.mechanics;
        for (const auto key:{"burn","halo"})
        {
            if (!d.contains(key)) continue;
            for (auto& u:w.battle.entities)
            {
                if (!Active(u)||!d.at(key).contains(u.entityId)) continue;
                auto& dot=d[key][u.entityId];
                const int layers=dot.at("layers").get<int>();
                if (!layers) continue;
                const auto base=std::string(key)=="halo"?dot.at("attack").get<double>():
                    Effects(w,u.entityId).Stat(units_.at(u.characterId).stats,"attack");
                const auto tick=Periodic(w,dot.at("source").get<std::string>(),u.entityId,base,.04*layers);
                const auto source=dot.at("source").get<std::string>();
                Deal(w,events,{source,dot.value("skill",0),u.entityId},tick,"genesis","periodic",false,false,false);
                dot["layers"]=layers/2;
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
