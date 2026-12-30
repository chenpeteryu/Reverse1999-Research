#include "re1999/stage10805.hpp"
#include "re1999/local_rules.hpp"
#include "re1999/support.hpp"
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

int Eureka(const EntityRuntime& u)
{
    auto it=u.powerInfos.find(1);
    return it==u.powerInfos.end()?0:static_cast<int>(it->second.num);
}

bool ChangeEureka(World& w,EntityRuntime& u,int delta,Events& events,const char* reason)
{
    if (!delta || !u.powerInfos.contains(1) || u.dead || !u.inList || u.listType!="normal") return false;
    auto& p=u.powerInfos.at(1);
    const auto before=p.num;
    if (before+delta<0) return false;
    p.num=std::min(p.max,before+delta);
    const auto spent=std::max<std::int64_t>(0,before-p.num);
    auto& d=w.mechanics;
    const bool convert=spent>0 && u.team=="ally" && d.value("inspire",false);
    if (convert) d["pool"]=d.value("pool",0)+spent;
    events.push_back({{"type","powerChange"},{"powerId",1},{"actor",u.entityId},{"reason",reason},
        {"before",before},{"after",p.num},{"max",p.max},{"delta",p.num-before},
        {"overflow",before+delta-p.num},{"inspiration",convert?spent:0}});
    return p.num!=before;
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
    default: throw std::runtime_error("UNVERIFIED_HAND_LIMIT");
    }
}

namespace
{
constexpr int ritual = 30660131;
constexpr int enemyRitual = 222000331;
constexpr int follow = 30660181;

bool Active(const EntityRuntime& u)
{
    return u.inList && !u.dead && u.listType == "normal";
}

EntityRuntime& Unit(World& w, const std::string& id)
{
    for (auto& u : w.battle.entities) if (u.entityId == id) return u;
    throw std::runtime_error("MISSING_UNIT");
}

std::size_t Pick(World& w, std::size_t count)
{
    if (!count) throw std::runtime_error("EMPTY_POOL");
    return std::uniform_int_distribution<std::size_t>(0, count - 1)(w.random);
}

int Extra(const EntityRuntime& u)
{
    int extra = 0;
    for (const auto& [key, buff] : u.buffs)
    {
        (void)key;
        if (buff.is_object() && buff.value("buffId", 0) == 306600021) ++extra;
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
    if (data.contains("timed"))
        for (const auto& mark:data.at("timed"))
            if (mark.at("target")==id && mark.contains("modifiers") && mark.value("left",1)>0)
                result.Add(mark.at("modifiers"));
    return result;
}

double TeamCrit(const World& w,const EntityRuntime& actor)
{
    const auto& data=w.mechanics;
    const auto field=data.value("circle",Json::object());
    const bool active=field.value("team","")==actor.team && field.value("id",0)==10006;
    const double glow=actor.team=="ally" && data.value("mode","")=="glow" ?
        std::min(.375,std::floor(data.value("glowBeforeDecay",0.0)*.5)/1000) : 0;
    return (active ? .40 : 0)+glow;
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

void Blood(World& w, double lost, bool attacked)
{
    auto& d=w.mechanics;
    if (d.value("mode","")!="blood") return;
    const double total=d.value("bloodRemainder",0.0)+lost*(attacked ? .30 : 1);
    const int gain=static_cast<int>(total/3000);
    d["bloodRemainder"]=total-3000.0*gain;
    d["bloodEarned"]=d.value("bloodEarned",0)+gain;
}

double Shield(World& w, EntityRuntime& u, double damage)
{
    double best=0, remaining=0;
    for (auto& mark:w.mechanics.at("timed"))
    {
        if (mark.at("id")!=31270001 || mark.at("target")!=u.entityId) continue;
        const double value=mark.at("value").get<double>();
        best=std::max(best,value);
        mark["value"]=std::max(0.0,value-damage);
        remaining=std::max(remaining,value-damage);
    }
    u.shieldValue=static_cast<std::int64_t>(std::floor(remaining));
    return std::min(best,damage);
}

void Ignite(World& w, const Action& action, const EntityRuntime& target, double panel)
{
    auto& d=w.mechanics;
    const auto group=action.skill/10;
    const auto rank=action.skill%10;
    const bool halo=group==3134011;
    const int layers=group==3127011 ? (rank==1?3:rank==2?5:8) : group==3127013 ? 4 :
        group==3139011 ? (rank==3?3:2) : group==3158011 ? (rank==1?8:rank==2?10:12) :
        halo ? (rank==1?4:rank==2?6:10) : 0;
    if (!layers || target.team!="enemy") return;
    auto& status=d[halo?"halo":"burn"][target.entityId];
    const int old=status.is_null()?0:status.value("layers",0);
    const auto count=std::count_if(w.battle.entities.begin(),w.battle.entities.end(),
        [](const auto& u){return Active(u)&&u.team=="enemy";});
    if (halo && old>=20 && count>1) return;
    if (!old) status={{"source",action.actor},{"attack",panel}};
    status["layers"]=std::min(30,old+layers);
    if (d.value("mode","")=="glow" && count>0)
        d["glow"]=d.value("glow",0.0)+5.0*layers/static_cast<double>(count);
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
    const double received=1+in.Get("healingReceived")-.5*Modifier(w,target.entityId,5112)-(burning("burn")?.15:0)-(burning("halo")?.25:0);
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
        if (s.target==Support::Opponents)
        {
            if (u.team!=actor.team) ApplyMark(w,events,a,u,30209000,s.turns,s.debilitate);
            continue;
        }
        if (u.team!=actor.team || (s.target==Support::Lowest && &u!=weakest) ||
            (s.target==Support::Selected && u.entityId!=a.target) ||
            (s.target==Support::Self && u.entityId!=a.actor)) continue;
        if (s.regeneration>0) ApplyMark(w,events,a,u,600101,s.turns,attack*s.regeneration);
        else if (s.inspiration>0)
        {
            ApplyMark(w,events,a,u,30239000,s.turns,s.inspiration);
            if (u.entityId==a.actor) ApplyMark(w,events,a,u,30239006,s.turns,.10);
        }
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
        int first, second, ultimate, limit;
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
    int SixCost() const
    {
        const int level=Level("character.3079");
        return level>=5?4:level>=1?5:6;
    }


    std::map<std::string,std::set<int>> passive_;
    std::map<int,int> circles_;

    void RefreshSources(World& w, Events& events) const
    {
        auto& d=w.mechanics;
        std::set<std::string> modes;
        // Activation belongs to this battle. Re-scan for new unlocks and live bonuses only.
        const auto unlocked=d.value("mode","");
        bool inspire=d.value("inspire",false), extended=false;
        double teamMax=0;
        for (const auto& u:w.battle.entities)
        {
            if (!Active(u) || u.team!="ally") continue;
            teamMax+=static_cast<double>(u.maxHp);
            const auto& p=passive_.at(u.characterId);
            if (p.contains(31200142)||p.contains(31250141)||p.contains(31260141)||p.contains(31610140)||p.contains(31670140))
                modes.insert("blood");
            if (p.contains(31270141)||p.contains(31340140)||p.contains(31390140)||p.contains(31580141))
                modes.insert("glow");
            if (p.contains(31550140)||p.contains(31590140)) modes.insert("eye");
            if (p.contains(31080141)||p.contains(31130141)||p.contains(31170141)||p.contains(31410141)) inspire=true;
            extended |= p.contains(31410141);
        }
        if (!unlocked.empty()) modes.insert(unlocked);
        const bool conflict=modes.size()>1;
        if (conflict && !d.value("resourceConflict",false))
            events.push_back({{"type","unverified"},{"reason","EXCLUSIVE_TEAM_RESOURCES"}});
        d["resourceConflict"]=conflict;
        if (unlocked.empty()) d["mode"]=modes.size()==1 ? *modes.begin() : "";
        d["inspire"]=inspire;
        d["noteLimit"]=extended ? 8 : 5;
        if (d["mode"]=="blood") d["teamMaxHp"]=teamMax;
        if (!inspire)
        {
            for (auto& card:w.battle.hand) card.energy=0;
            d.erase("pool");
            d.erase("lastPlayer");
            d["used"]=0;
            d["extraNotes"]=0;
        }
    }

    void StartTeam(World& w, Events& events) const
    {
        RefreshSources(w,events);
        auto& d=w.mechanics;
        for (auto& u:w.battle.entities)
        {
            if (!Active(u)||u.team!="ally") continue;
            const auto& p=passive_.at(u.characterId);
            if (!d["entered"].contains(u.entityId))
            {
                d["entered"][u.entityId]=true;
                if (u.powerInfos.contains(1))
                {
                    auto& power=u.powerInfos.at(1);
                    int bonus=0;
                    if (p.contains(30790141)||p.contains(30650141)||p.contains(31080141)) bonus=1;
                    if (p.contains(31050143)||p.contains(31130141)) bonus=2;
                    if (p.contains(31410142)) bonus=5;
                    if (bonus)
                    {
                        power.max+=bonus;
                        events.push_back({{"type","powerMaxAdd"},{"actor",u.entityId},{"powerId",1},{"delta",bonus},{"max",power.max}});
                    }
                    if (p.contains(30650161)) ChangeEureka(w,u,1,events,"entry");
                    if (p.contains(30740141)) ChangeEureka(w,u,2,events,"entry");
                    if (p.contains(31170143)) ChangeEureka(w,u,4,events,"entry");
                }
                if (d["mode"]=="eye" && p.contains(31550140)) d["eye"]=std::min(15,d.value("eye",0)+4);
                if (p.contains(31080141)) d["pool"]=d.value("pool",0)+3;
            }
            if (p.contains(31130141)||p.contains(31080141)) ChangeEureka(w,u,4,events,"roundStart");
            if (p.contains(30650161)) ChangeEureka(w,u,1,events,"roundStart");
            if (p.contains(31410141) && u.powerInfos.contains(1))
                ChangeEureka(w,u,static_cast<int>(u.powerInfos.at(1).max)-Eureka(u),events,"roundStart");
        }
        d["used"]=0;
        d["extraNotes"]=0;
        d["improvBonus"]=0.0;
        if (d["mode"]=="glow")
        {
            d["glowBeforeDecay"]=d.value("glow",0.0);
            d["glow"]=std::floor(d.value("glow",0.0)*.5);
        }
        if (d.contains("circle"))
        {
            const int left=d.at("circle").at("left").get<int>()-1;
            if (left>0) d["circle"]["left"]=left;
            else { events.push_back({{"type","fieldExpired"},{"field",d.at("circle")}}); d.erase("circle"); }
        }
    }

    void Distribute(World& w) const
    {
        auto& d=w.mechanics;
        std::vector<CardState*> choices;
        for (auto& card:w.battle.hand)
        {
            card.energy=0;
            if (card.skillId!=units_.at(Unit(w,card.uid).characterId).ultimate) choices.push_back(&card);
        }
        if (!d.value("inspire",false)) return;
        int points=d.value("pool",0);
        while (points>0 && !choices.empty())
        {
            auto& card=*choices[Pick(w,choices.size())];
            ++card.energy;
            --points;
            if (card.energy>=d.value("noteLimit",5)) std::erase(choices,&card);
        }
        d["pool"]=points;
    }

    void AfterAllies(World& w, Events& events) const override
    {
        auto& d=w.mechanics;
        RefreshSources(w,events);
        if (!d.value("inspire",false)) return;
        const int points=d.value("used",0);
        if (!points) return;
        const int count=1+(points>=20 ? 5 : points>=12 ? 3 : points>=6 ? 2 : points>=3 ? 1 : 0)+d.value("extraNotes",0);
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
            Action note{d.at("lastPlayer").get<std::string>(),2240002,"",false};
            auto legal=Targets(w,note);
            if (legal.empty()) break;
            note.target=legal[Pick(w,legal.size())];
            Attack(w,note,events,roll,&panel,&average);
        }
    }

    void Gain(EntityRuntime& u) const
    {
        const auto cap = units_.at(u.characterId).limit;
        if (u.exPoint < cap) ++u.exPoint;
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
            Profile profile{c.stats,0,0,0,5};
            if (c.id == "character.37")
                profile.limit = std::stoi(c.definition.at("identity").at("uniqueSkillPoint").get<std::string>().substr(2));
            if (c.id == "enemy.180201")
                profile.limit = c.definition.at("skillGroups").at("uniqueSkillPoint").get<int>();
            if (c.battleLogicStatus == "local-v1")
            {
                const int base = c.definition.at("skillBase").get<int>();
                profile.first = base; profile.second = base+3; profile.ultimate = base+6;
            }
            else if (c.battleLogicStatus=="partial")
            {
                for (const auto& skill : c.skills)
                {
                    const auto id=static_cast<int>(skill.id);
                    if (skill.rank==1 && skill.group=="active_1") profile.first=id;
                    if (skill.rank==1 && skill.group=="active_2") profile.second=id;
                    if (skill.group=="unique") profile.ultimate=id;
                    const auto& effect=skill.raw.at("effect");
                    if (skill.raw.value("circle",0)) circles_[id]=skill.raw.at("circle").get<int>();
                    if (effect.at("targetLimit")==2) self_.insert(id);
                    if (effect.at("logicTarget")=="201") dual_.insert(id);
                    if (effect.at("logicTarget")=="202") all_.insert(id);
                }
            }
            else if (c.id=="character.37")
            {
                profile.first=30660111; profile.second=30660121; profile.ultimate=ritual;
            }
            else
            {
                profile.first=222000311; profile.second=222000321; profile.ultimate=enemyRitual;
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
                mental_[id]=c.id=="character.37" || effect.value("damageType",Json())=="mental";
            }
        }
        rates_[follow] = Level("character.37")>=4?2.40:Level("character.37")>=2?1.80:1.20;
        mental_[follow] = true;
        mental_[2240002]=true;
    }

    void Begin(World& w, Events& events) const override
    {
        auto& b = w.battle;
        auto& data = w.mechanics;
        for (const auto& u:b.entities)
        {
            const auto& stats=units_.at(u.characterId).stats;
            if (stats.contains("modifiers")) data["attributes"][u.entityId]=stats.at("modifiers");
        }
        StartTeam(w,events);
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
            const int left = mark.at("left").get<int>() - 1;
            if (left > 0)
            {
                mark["left"] = left;
                keep.push_back(mark);
            }
            else events.push_back({{"type", "expired"}, {"mark", mark}});
        }
        timed = std::move(keep);
        for (auto& u:b.entities) Shield(w,u,0);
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
            CardState card;
            card.uid = u.entityId;
            const auto& profile=units_.at(u.characterId);
            for (int skill : {profile.first, profile.second})
            {
                card.skillId = skill;
                pool.push_back(card);
            }
            if (u.exPoint >= profile.limit)
            {
                card.skillId = profile.ultimate;
                ultimates.push_back(card);
            }
        }
        std::erase_if(b.hand, [&](const auto& c) {
            auto& u = Unit(w, c.uid);
            return !Active(u) || (c.skillId == units_.at(u.characterId).ultimate && u.exPoint < units_.at(u.characterId).limit);
        });
        const auto cap = static_cast<std::size_t>(b.round == 1 ? front * 2 : HandLimit(front, reserve));
        for (const auto& card : ultimates)
        {
            if (b.hand.size() >= cap) break;
            if (std::none_of(b.hand.begin(), b.hand.end(), [&](const auto& c) {
                    return c.uid == card.uid && c.skillId == card.skillId;
                })) b.hand.push_back(card);
        }
        if (b.round == 1 && front > 1)
        {
            for (std::size_t i=0; i<pool.size(); i+=2)
            {
                auto count=std::count_if(b.hand.begin(), b.hand.end(), [&](const auto& c){return c.uid==pool[i].uid;});
                for (; count<2 && b.hand.size()<cap; ++count) b.hand.push_back(pool[i+Pick(w,2)]);
            }
        }
        while (b.hand.size() < cap) b.hand.push_back(pool[Pick(w, pool.size())]);
        std::vector<std::string> owners;
        CombineAdjacentCards(b.hand, Cards(), &owners);
        for (const auto& id : owners) Gain(Unit(w, id));
        RefreshSources(w,events);
        Distribute(w);
    }

    Draft Plan(World& w, const Json& ops) const override
    {
        if (!ops.is_array()) throw std::runtime_error("INVALID_OPERATIONS");
        for (const auto& op : ops)
        {
            if (op.contains("param3") || op.contains("cardParam1") ||
                (op.contains("operType") && op.at("operType") == 2 && op.contains("param2")))
                throw std::runtime_error("UNSUPPORTED_STAGE_PAYLOAD");
        }
        std::vector<std::string> owners;
        auto draft = PlanCards(w, ops, Cards(), &owners);
        for (const auto& id : owners) Gain(Unit(w, id));
        draft.canSubmit = draft.remaining == 0 || w.battle.hand.empty();
        for (auto& a : draft.actions)
        {
            if (SupportFor(a.skill).target==Support::Selected && !a.target.empty()) continue;
            if (a.skill == ritual || self_.contains(static_cast<int>(a.skill))) a.target = a.actor;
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
            const bool big = used == 0 && u.exPoint >= profile.limit;
            for (const auto& victim : w.battle.entities)
            {
                if (!Active(victim) || victim.team != "ally") continue;
                if (big) choices.push_back({u.entityId, profile.ultimate, victim.entityId, true});
                else for (int id : {profile.first, profile.second})
                    choices.push_back({u.entityId, id, victim.entityId, false});
            }
        }
        return choices;
    }

    std::vector<std::string> Targets(const World& w, const Action& action) const override
    {
        if (SupportFor(action.skill).target==Support::Selected)
        {
            std::vector<std::string> allies;
            for (const auto& u:w.battle.entities) if (Active(u) && u.team=="ally") allies.push_back(u.entityId);
            return allies;
        }
        if (action.skill == ritual || self_.contains(static_cast<int>(action.skill))) return {action.actor};
        const auto* actor = &w.battle.entities.front();
        for (const auto& u : w.battle.entities) if (u.entityId == action.actor) actor = &u;
        std::vector<std::string> result;
        for (const auto& unit : w.battle.entities)
            if (Active(unit) && unit.team != actor->team && !HasBuffFeature(unit, "CantSelect") &&
                !HasBuffFeature(unit, "CantSelectEx")) result.push_back(unit.entityId);
        return result;
    }

    void Attack(World& w, const Action& a, Events& events, double roll, const Json* shared=nullptr, const Attributes* team=nullptr) const
    {
        auto& data = w.mechanics;
        auto& actor = Unit(w, a.actor);
        const bool hero = !shared && actor.characterId == "character.37";
        const auto out=team ? *team : Effects(w,a.actor);
        const auto& atk = shared ? *shared : units_.at(actor.characterId).stats;
        const auto field=data.value("circle",Json::object());
        const int friendly=field.value("team","")==actor.team ? field.value("id",0) : 0;
        const auto lost=1-Hp(w,actor)/static_cast<double>(actor.maxHp);
        const double bloodBonus=friendly==10004 ? std::min(8.0,std::floor(lost*10))*.05 : 0.0;
        const bool mental = mental_.at(static_cast<int>(a.skill));
        auto targets = Targets(w, a);
        const bool dual = (a.skill >= 30660121 && a.skill <= 30660123) || dual_.contains(static_cast<int>(a.skill));
        const bool all = a.skill == follow || a.skill == enemyRitual || all_.contains(static_cast<int>(a.skill));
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
                + atk.value("technic", 0.0) / 3000 + (hero ? (Level(actor.characterId)>=1?.40:.20) : 0)
                + TeamCrit(w,actor);
            const bool crit = roll < std::clamp(chance, 0.0, 1.0);
            const double critFactor = crit ? (atk.value("critDmg", 1000.0) - def.value("critDef", 0.0)) / 1000
                + atk.value("technic", 0.0) / 2000 + (hero ? 0.15 : 0)+out.Get("critDamage")-in.Get("critDefense")
                +std::max(0.0,chance-1)*out.Get("overflowToCritDamage") : 1;
            if (target == targets.front()) events.at(castIndex)["critical"]=crit;
            const bool sturdy = data.contains("sturdy") && data.at("sturdy").value(victim.entityId,0)>0;
            const auto& id = victim.entityId;
            const double panel = shared ? atk.at("attack").get<double>() : out.Stat(atk,"attack") * (boost ? 1.10 : 1);
            Hit hit;
            hit.attack = panel;
            hit.defense = in.Stat(def,mental ? "mdefense" : "defense");
            hit.rate = shared ? 2.0+.15*data.value("used",0) : rates_.at(skill);
            hit.defenseDown=std::min(1.0,in.Get(mental?"mentalDown":"realityDown")+(mental ? 0 : Modifier(w,id,30209000)));
            hit.penetration=std::min(1.0,out.Get("penetration")+Modifier(w,a.actor,30239006));
            hit.power=out.Power(a.ultimate,skill==follow || shared!=nullptr);
            if (advantage) hit.restraint=std::max(0.0,1.30+out.Get("restraint")+in.Get("restraintTaken"));
            hit.finalFactor=out.independent*in.independent*std::max(0.0,1+out.Get("finalDamage")-in.Get("finalReduction"));
            hit.bonus = (atk.value("addDmg", 0.0) - def.value("dropDmg", 0.0)) / 1000
                + (friendly==10002 ? (mental ? .2 : .4) : 0)+bloodBonus
                - (field.value("team","")==victim.team && field.value("id",0)==10004 ? .2 : 0)
                + Modifier(w,a.actor,30239000) - Modifier(w,id,30239000)
                + Modifier(w,id,30209000) - (sturdy ? 0.25 : 0)
                +out.Get("damage")-in.Get("reduction")+in.Get("taken")+out.Get(mental?"mental":"reality");
            if (shared) hit.bonus+=data.value("improvBonus",0.0);
            if (skill==31410131) hit.power+=.15*Eureka(actor);
            if (skill==30830131 && targets.size()<3)
                hit.rate+=(3-targets.size())*(Level(actor.characterId)>=1?1.5:1.0);
            if (!shared && actor.characterId=="character.3079")
            {
                std::set<int> kinds;
                for (const auto& mark:data.at("timed"))
                    if (mark.at("target")==id && (mark.value("negative",false) ||
                        mark.at("id")==30209000 || mark.at("id")==5112 || mark.at("id")==2220004))
                        kinds.insert(mark.at("id").get<int>());
                for (const auto key:{"burn","halo"})
                    if (data.contains(key) && data.at(key).contains(id) && data.at(key).at(id).value("layers",0)>0)
                        kinds.insert(key[0]=='b' ? -1 : -2);
                const int level=Level(actor.characterId);
                if (passive_.at(actor.characterId).contains(30790142)) hit.bonus+=.08;
                if (!kinds.empty() && passive_.at(actor.characterId).contains(30790141))
                    hit.bonus+=level>=2?.24:.16;
                if (skill==30790131 && Eureka(actor)>=SixCost())
                    hit.rate+=(level>=4?1.25:level>=1?1.0:.75)*
                        static_cast<double>(std::min<std::size_t>(level>=5?6:4,kinds.size()));
            }
            hit.critical = std::max(0.0,critFactor);

            auto& balances = data["hp"];
            double hp = balances.contains(id) ? balances.at(id).get<double>() : static_cast<double>(victim.currentHp);
            Ignite(w,a,victim,panel);
            const auto deal = [&](const Hit& resolved, const std::string& category, const std::string& source, bool isCrit) {
                const double amount=resolved.Calculate();
                const double absorbed=Shield(w,victim,amount);
                const double lost=std::min(hp,amount-absorbed);
                const double excess=amount-absorbed-lost;
                if (victim.team=="ally") Blood(w,lost,true);
                hp-=lost;
                Amount{Amount::Kind::Damage, source, id, category, static_cast<std::int64_t>(std::floor(amount)),
                       static_cast<std::int64_t>(std::floor(absorbed)),static_cast<std::int64_t>(std::floor(excess))}.Emit(events);
                events.back()["critical"]=isCrit;
                events.back()["advantage"]=!resolved.genesis && advantage;
                events.back()["calculation"]=resolved.Trace();
                events.back()["rawAmount"] = amount;
                events.back()["rawExcess"] = excess;
            };
            deal(hit, mental ? "mental" : "reality", a.actor,crit);
            if (hero)
            {
                // Same target even if the main hit already consumed all HP.
                hit.genesis = true;
                hit.rate = skill == follow ? rates_.at(follow)/3 : skill % 10 == 3 ? 1.00 : skill % 10 == 2 ? 0.60 : 0.40;
                hit.genesisBonus = (amplify ? 1.0 : 0)+out.Get("genesis")-in.Get("genesisReduction");
                hit.finalFactor=1;
                deal(hit, "genesis", a.actor,crit);
            }
            if (sturdy) AddSturdy(w,id,-1);
            if (actor.team == "enemy")
            {
                const auto& marks = data.at("timed");
                const auto wounds = std::count_if(marks.begin(), marks.end(), [&](const auto& mark) {
                    return mark.at("id") == 2220004 && mark.at("target") == id;
                });
                for (const auto& mark : marks)
                    if (mark.at("id") == 2220004 && mark.at("target") == id)
                    {
                        const auto source=mark.at("source").get<std::string>();
                        deal(Periodic(w,source,id,in.Stat(def,"attack"),.20*(1+.10*static_cast<double>(wounds))),
                             "genesis",source,false);
                    }
                if (actor.characterId=="enemy.180201") data.at("timed").push_back({{"id", a.ultimate ? 5112 : 2220004}, {"target", id},
                                             {"source", a.actor}, {"left", 2}});
            }
            balances[id] = hp;
            victim.currentHp = static_cast<std::int64_t>(std::floor(hp));
            victim.dead = hp <= 0;
        }
        if (boost) data["insight"][a.actor]=data.at("insight").at(a.actor).get<int>()-1;
        if (amplify) data["enlighten"] = data.at("enlighten").get<int>() - 1;
        if (hero && dual) AddSturdy(w,a.actor,skill==30660123 ? 2 : 1);
    }

    void CheckFollow(World& w,Events& events) const
    {
        for (auto& u:w.battle.entities)
        {
            if (!Active(u)||u.characterId!="character.37"||Eureka(u)<5) continue;
            const Action extra{u.entityId,follow,"",false};
            if (Targets(w,extra).empty() || Controlled(w,extra)) continue;
            if (ChangeEureka(w,u,-5,events,"follow"))
                Attack(w,extra,events,std::generate_canonical<double,53>(w.random));
        }
    }

    bool Resolve(World& w, const Action& a, std::size_t, Events& events) const override
    {
        auto& actor = Unit(w, a.actor);
        const bool hero = actor.characterId == "character.37";
        auto& data = w.mechanics;
        RefreshSources(w,events);
        const int noted=actor.team=="ally" && data.value("inspire",false) ? a.payload.value("inspiration",0) : 0;
        if (noted>0)
        {
            data["used"]=data.value("used",0)+noted;
            data["lastPlayer"]=a.actor;
        }
        if (a.ultimate)
        {
            const int cost = units_.at(actor.characterId).limit;
            if (actor.exPoint < cost)
            {
                events.push_back({{"type","cancelled"},{"actor",a.actor},{"skill",a.skill}});
                return true;
            }
            actor.exPoint -= cost;
        }
        else if (!a.payload.value("extraAction",false)) Gain(actor);
        if (a.skill == ritual)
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
            if (a.skill/10==3053012 && Level(actor.characterId)>=4)
                support.attack=a.skill%10==1?.90:a.skill%10==2?1.35:2.25;
            const int skill=static_cast<int>(a.skill);
            if (skill/10==3088011 || skill/10==3125011 || skill==30880131)
                for (auto& u:w.battle.entities)
                {
                    if (!Active(u)||u.team!=actor.team||(skill!=30880131 && u.entityId!=a.actor)) continue;
                    const double hp=Hp(w,u);
                    const double loss=hp*(skill==30880131?.2:.1);
                    Blood(w,loss,false);
                    data["hp"][u.entityId]=hp-loss;
                    u.currentHp=static_cast<std::int64_t>(std::floor(hp-loss));
                    events.push_back({{"type","hpLoss"},{"target",u.entityId},{"amount",loss}});
                }
            if (skill/10==3127012)
            {
                const auto rate=skill%10==1?1.50:skill%10==2?2.25:3.75;
                const auto out=Effects(w,a.actor);
                const auto base=rate*out.Stat(units_.at(actor.characterId).stats,"attack");
                const double bonus=std::max(0.0,1+out.Get("shield"));
                for (auto& u:w.battle.entities)
                    if (Active(u)&&u.team==actor.team)
                    {
                        const double received=std::max(0.0,1+Effects(w,u.entityId).Get("shieldReceived"));
                        const double value=base*bonus*received;
                        ApplyMark(w,events,a,u,31270001,3,value);
                        events.back()["calculation"]={{"base",base},{"shield",bonus},{"received",received},{"amount",value}};
                        Shield(w,u,0);
                    }
            }
            const int circle=circles_.contains(skill) ? circles_.at(skill) : 0;
            if (skill==31410131) ChangeEureka(w,actor,2,events,"beforeRitual");
            const bool attack=rates_.at(static_cast<int>(a.skill))>0;
            const double roll=std::generate_canonical<double,53>(w.random);
            if (attack) Attack(w,a,events,roll);
            else if (circle || skill/10==3127012 || support.target!=Support::None || skill/10==3113012)
                events.push_back({{"type","cast"},{"actor",a.actor},{"skill",a.skill}});
            else events.push_back({{"type","unverified"},{"actor",a.actor},{"skill",a.skill},{"reason","EFFECT_NOT_IMPLEMENTED"}});
            if (circle)
            {
                if (data.contains("circle")) events.push_back({{"type","fieldReplaced"},{"field",data.at("circle")}});
                data["circle"]={{"id",circle},{"source",a.actor},{"team",actor.team},{"left",3}};
                events.push_back({{"type","field"},{"field",data.at("circle")}});
            }
            const int group=skill/10;
            if (group==3079011 && Eureka(actor)<=4) ChangeEureka(w,actor,skill%10,events,"law");
            if (group==3079012)
            {
                if (ChangeEureka(w,actor,-5,events,"empower"))
                    ApplyMark(w,events,a,Unit(w,a.target),5022,skill%10==3?3:2,1);
                events.push_back({{"type","unverified"},{"reason","BUFF_POOL_AND_CLEANSE_PENDING"},{"skill",skill}});
            }
            else if (support.target!=Support::None)
                ApplySupport(w,events,a,units_.at(actor.characterId).stats,support,roll);
            if (skill==30790131) ChangeEureka(w,actor,-SixCost(),events,"ritual");
            if (skill==30650131 || group==3084012) ChangeEureka(w,actor,2,events,"skill");
            if (skill==30840131) ChangeEureka(w,actor,3,events,"ritual");
            if (skill==30740131)
            {
                for (auto& u:w.battle.entities)
                    if (Active(u) && u.team==actor.team && u.entityId!=a.actor) ChangeEureka(w,u,1,events,"allyRitual");
                ChangeEureka(w,actor,4,events,"ritual");
            }
            const bool plusHit=group==3113011 || group==3108011 || group==3117011 || group==3141011;
            const bool plusDamage=group==3108012 || group==3141012;
            if ((plusHit || plusDamage || group==3113012) && ChangeEureka(w,actor,-2,events,"skill"))
            {
                if (plusHit) data["extraNotes"]=data.value("extraNotes",0)+1;
                if (plusDamage) data["improvBonus"]=data.value("improvBonus",0.0)+.20;
                if (passive_.at(actor.characterId).contains(31130143) && Pick(w,4)==0)
                    ChangeEureka(w,actor,1,events,"refund");
            }
        }
        if (hero && a.skill!=follow) ChangeEureka(w,actor,a.skill==ritual?(Level(actor.characterId)>=5?5:Level(actor.characterId)>=3?4:3):1,events,"cast");
        if (a.payload.value("extraAction",false))
            for (auto& u:w.battle.entities)
                if (u.team==actor.team && u.entityId!=a.actor && u.characterId=="character.37")
                    ChangeEureka(w,u,1,events,"allyExtra");
        CheckFollow(w,events);
        RefreshSources(w,events);
        std::erase_if(w.battle.hand, [&](const auto& card) { return Unit(w, card.uid).dead; });
        return true;
    }

    void End(World& w, Events& events) const override
    {
        for (auto& card:w.battle.hand) card.energy=0;
        auto& d=w.mechanics;
        bool qualifying=false;
        for (const auto& u:w.battle.entities)
        {
            if (!Active(u)||u.team!="ally") continue;
            std::set<int> kinds;
            for (const auto& mark:d.at("timed"))
                if (mark.at("target")==u.entityId && (mark.value("positive",false) ||
                    mark.at("id")==30239000 || mark.at("id")==30239006 || mark.at("id")==5022 || mark.at("id")==600101))
                    kinds.insert(mark.at("id").get<int>());
            if (d.contains("sturdy") && d.at("sturdy").value(u.entityId,0)>0) kinds.insert(302);
            if (d.contains("insight") && d.at("insight").value(u.entityId,0)>0) kinds.insert(306601311);
            if (kinds.size()>=4) qualifying=true;
        }
        if (qualifying)
            for (auto& u:w.battle.entities)
                if (u.team=="ally" && passive_.at(u.characterId).contains(30790141))
                    ChangeEureka(w,u,Level(u.characterId)>=2?2:1,events,"fourBuffs");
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
                const double amount=tick.Calculate();
                const double hp=Hp(w,u);
                const auto absorbed=Shield(w,u,amount);
                const auto lost=std::min(hp,amount-absorbed);
                d["hp"][u.entityId]=hp-lost;
                u.currentHp=static_cast<std::int64_t>(std::floor(hp-lost));
                u.dead=hp<=lost;
                Amount{Amount::Kind::Damage,dot.at("source").get<std::string>(),u.entityId,"genesis",
                    static_cast<std::int64_t>(amount),static_cast<std::int64_t>(absorbed),
                    static_cast<std::int64_t>(amount-absorbed-lost)}.Emit(events);
                events.back()["periodic"]=true;
                events.back()["calculation"]=tick.Trace();
                events.back()["rawAmount"]=amount;
                dot["layers"]=layers/2;
            }
        }
        // Passive 222000341 marks a card. Discard trigger timing has not been verified.
        for (const auto& u : w.battle.entities)
        {
            if (!Active(u) || u.characterId != "enemy.180201" || w.battle.hand.empty()) continue;
            auto& card = w.battle.hand[Pick(w, w.battle.hand.size())];
            if (!HasEnchant(card, 10004)) card.enchants.push_back(10004);
            events.push_back({{"type","unverified"},{"actor",u.entityId},{"skill",222000341},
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
        if (c.id!="character.37" && c.id!="enemy.180201" && c.battleLogicStatus!="partial" &&
            !(c.battleLogicStatus=="local-v1" && c.definition.contains("skillBase"))) return nullptr;
    }
    return std::make_unique<StageRules>(built,content);
}
}
