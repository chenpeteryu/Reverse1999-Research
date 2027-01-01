#include "re1999/stage10805.hpp"
#include "re1999/engine.hpp"
#include "re1999/local_rules.hpp"
#include <iostream>
using namespace re1999::battle::local;
using re1999::Json;
void check(bool b,const char* name){if(!b) throw std::runtime_error(name); std::cout<<name<<" OK\n";}
int main() try {
 re1999::Engine e; re1999::Diagnostics diag;
 if(!e.Load("../Reverse1999-App",diag)){std::cerr<<diag.ToJson().dump();return 2;}
 auto catalog=e.Content();
 auto& hero=catalog.characters.at("character.3030");
 auto& def=hero.definition;
 def["passives"]=Json::array();
 auto skill=hero.skills.front();
 skill.group="alternate";skill.id=99880011;skill.rank=1;
 skill.raw=Json::parse(R"({"id":99880011,"group":"alternate","rank":1,"effect":{"damageType":"mental","damageRate":1000,"targetLimit":1,"logicTarget":"1"}})");
 skill.raw["effect"]["logicTarget"]="202";
 skill.raw["circle"]=10002;
 hero.skills.push_back(skill);
 def["gauge"]=Json::parse(R"({"limit":12,"ritualLike":[99880011]})");
 def["battleRules"]=Json::parse(R"([
 {"on":"entry","op":"grant","buff":{"id":71,"group":71,"negative":false,"turns":0,"modifiers":{"ritualPower":0.25},"layerPolicy":{"resource":"burn","immune":true,"preserve":true,"protected":true,"bonus":15}}},
 {"on":"afterAction","op":"fieldDuration","skill":99880011,"turns":4},
 {"on":"afterAction","op":"react","cast":99880011,"chancePermille":334,"targetGroup":77},
 {"on":"beforeSelect","op":"choice","key":"link","targets":"ally","excludeSelf":true,"options":[{"id":"yes","limit":1}],"total":1},
 {"on":"choiceConfirmed","op":"contract"},
 {"on":"choiceConfirmed","op":"grant","transferAttack":true,"target":"enemies","buff":{"id":77,"group":77,"negative":true,"turns":3,"modifiers":{"attack":-0.2}}},
 {"on":"choiceConfirmed","op":"burn","layers":45},
 {"on":"choiceConfirmed","op":"damage","flat":100,"rate":0,"target":"enemies","independentCrit":true,"critChance":1,"ritualPower":true},
 {"on":"choiceConfirmed","op":"damage","sourceSkill":99880012,"flat":100,"rate":0,"target":"enemies","independentCrit":true,"critChance":0},
 {"on":"exit","op":"passBuff","group":71},
 {"on":"allyAction","op":"directUse","cast":99880011,"contractFinish":true}
 ])");
 def["program"]={{"signals",Json::array({"beforeHit"})},{"code",R"(
 for i=1,#ctx.units do local u=ctx.units[i]
   if u.id==ctx.target then return {ops={{op="hitPower",amount=u.burn*0.01}}} end
 end
 )"}};
 // Force an attacking ritual in the in-memory fixture, independent of package revisions.
 for(auto& item:catalog.characters.at("character.3024").skills) if(item.raw.value("isBigSkill",false)) {
    item.raw["effect"]=skill.raw.at("effect");
    item.raw.erase("targeting");
 }
 auto& partner=catalog.characters.at("character.3024").definition;
 partner["battleRules"]=Json::parse(R"([{"on":"roundStart","op":"hpLoss","basis":"selfHp","rate":0.5},{"on":"roundStart","op":"contractRitual","specialCost":"waive"}])");
 auto start=[&](){return BuildWorldFromContent(catalog,"stage.test4",{"character.3030","character.3024","character.3125"});};
 auto plan=start();
 auto r=CreateStage10805(plan,catalog);
 check(bool(r),"stage");
 auto& w=plan.world;auto& d=w.mechanics;Events events;
 r->Begin(w,events);
 auto unit=[&](std::string id)->decltype(w.battle.entities.front()) {
    for(auto& u:w.battle.entities) if(u.entityId==id) return u;
    throw std::runtime_error("unit");
 };
 auto& a=unit("ally-1");auto& b=unit("ally-2");
 auto request=Json::parse(R"({"choice":"ally-1/link","target":"ally-2","counts":{"yes":1}})");
 events.clear();
 r->Tune(w,request,events);
 check(d.at("contracts").at("ally-2")=="ally-1","link");
 int marks=0,gen=0,noncrit=0;
 for(const auto& m:d.at("timed")) if(m.contains("transferredAttack")){
    ++marks;check(m.at("transferredAttack")>0,"transfer");
 }
 for(auto& item:events) if(item.value("kind","")=="extra" && item.value("type","")=="damage") {
    if(item.value("skill",0)==99880012){++noncrit;check(!item.value("critical",false) && item.at("calculation").at("power")==1,"no crit default power");continue;}
    ++gen;check(item.at("critical")==true && item.at("calculation").at("power")>1,"genesis");
 }
 check(marks==3 && gen==3 && noncrit==3,"per target");
 check(d.at("burn").at("ally-1").at("layers")==45,"dynamic cap");
 for(int i=1;i<=3;++i)d["burn"]["enemy-"+std::to_string(i)]={{"source","ally-1"},{"skill",99880011},{"layers",i+2},{"attack",100}};
 Action attack{a.entityId,99880011,"enemy-1"};
 const auto before=a.exPoint;
 events.clear();r->Resolve(w,attack,0,events);
 check(a.exPoint==before && d["history"].back()["ultimate"]==true,"ritual classification");
 check(d.at("circle").at("left")==4,"field duration");
 std::set<double> powers;
 for(auto& ev:events)if(ev.value("type","")=="damage" && ev.value("kind","")=="primary") powers.insert(ev.at("calculation").at("power").get<double>());
 if(d.contains("scriptFaults")) std::cerr<<d["scriptFaults"]<<std::endl;
 check(powers.size()==3 && std::abs(*powers.rbegin()-*powers.begin()-.02)<1e-6,"hit power");
 attack.payload={{"extraAction",true},{"targetGroup",77}};
 check(r->Targets(w,attack).size()==3,"filtered 3");
 unit("enemy-1").dead=true;
 check(r->Targets(w,attack).size()==2,"dead excluded");
 unit("enemy-1").dead=false;
 for(int i=1;i<=3;++i){
    auto& timed=d.at("timed");
    if(i==1) for(auto& m:timed)if(m.value("target","")=="enemy-3" && m.value("buffGroup",0)==77)m["id"]=78;
    std::erase_if(timed.get_ref<Json::array_t&>(),[&](const Json& m){return m.value("buffGroup",0)==77 && m.value("target","")=="enemy-"+std::to_string(i);});
    check(r->Targets(w,attack).size()==3-i,"filtered");
 }
 w.reactions.clear();
 auto hp=a.currentHp;
 r->End(w,events);
 check(a.currentHp==hp && d["burn"]["ally-1"]["layers"]==45 && d["burn"]["enemy-1"]["layers"]==1,"protected burn");
 ++w.battle.round;b.exPoint=0;auto prevHp=b.currentHp;
 r->Begin(w,events);
 check(!w.reactions.empty() && w.reactions.front().payload.value("origin","")=="contract","forced queue");
 check(std::abs(b.currentHp-prevHp*.5)<=1,"partner current hp");
 auto forced=w.reactions.front();w.reactions.clear();forced.target=r->Targets(w,forced).front();
 check(!r->Controlled(w,forced),"forced enabled");
 for(int gauge:{0,1,2,3,4,5}) {
    auto trial=w;
    Events observed;
    trial.mechanics["ammo"][forced.actor]=Json::parse(R"({"ritualRound":{"amount":2,"match":"ritual","source":"ally-2"},"spellRound":{"amount":2,"match":"spell","source":"ally-2"}})");
    for(auto& u:trial.battle.entities) if(u.entityId==forced.actor) u.exPoint=gauge;
    auto ordinaryRitual=forced;ordinaryRitual.payload=Json::object();
    check(r->Controlled(trial,ordinaryRitual),"ordinary ritual locked");
    const auto size=trial.mechanics["history"].size();
    r->BeforeAction(trial,forced,observed);
    r->Resolve(trial,forced,0,observed);
    const auto& bag=trial.mechanics.at("ammo").at(forced.actor);
    check(bag.at("ritualRound").at("amount")==1 && bag.at("spellRound").at("amount")==2,"ritual ammo only");
    check(std::count_if(observed.begin(),observed.end(),[](const Json& ev){return ev.value("type","")=="ammoAttack";})==1,"one ammo trigger");
    check(trial.mechanics["history"].size()==size+1 && trial.mechanics["history"].back()["skill"]==forced.skill,"forced cast");
    for(const auto& u:trial.battle.entities) if(u.entityId==forced.actor)check(u.exPoint==gauge,"preserved gauge");
    for(const auto& ev:observed)if(ev.value("reason","")=="ritual")throw std::runtime_error("unexpected payment");
 }
 r->Resolve(w,forced,0,events);
 check(b.exPoint==0 && d["history"].back()["owner"]=="ally-2","free ritual");
 check(w.reactions.size()==1 && w.reactions[0].actor==a.entityId && w.reactions[0].skill==99880011,"finish queued");
 auto finish=w.reactions[0];w.reactions.clear();finish.target="enemy-1";
 check(!r->Controlled(w,finish),"system finish");
 r->Resolve(w,finish,0,events);
 check(d["history"].back()["owner"]=="ally-1" && d["history"].back()["ultimate"]==true,"finish only");
 int ordinary=0;
 for(auto& card:w.battle.hand) if(card.uid==b.entityId){ordinary=card.skillId;break;}
 auto old=a.exPoint;
 r->Resolve(w,{b.entityId,ordinary,"enemy-1"},0,events);
 check(a.exPoint==old+1 && b.exPoint==0,"redirect");
 auto none=w;
 for(auto& u:none.battle.entities)if(u.team=="ally")u.dead=true;
 Events empty;
 for(auto& u:none.battle.entities)if(u.entityId==a.entityId)r->Depart(none,u,empty);
 check(std::none_of(empty.begin(),empty.end(),[](const Json& ev){return ev.value("type","")=="buffPassed";}),"no survivors");
 d["attributes"]["ally-3"]["attackFlat"]=1e6;
 a.dead=true;
 r->Depart(w,a,events);
 bool passed=false;
 for(auto& ev:events)if(ev.value("type","")=="buffPassed")passed=ev.at("target")=="ally-3";
 check(passed,"pass stacks");
 attack.payload=Json::object();
 std::mt19937 endpoint;
 for(int odds:{-1,0,334,668,1000,1001}){
   def["battleRules"][2]["chancePermille"]=odds;
   auto sample=start();bool rejected=false;
   try{
     auto rules=CreateStage10805(sample,catalog);
     if(!rules){rejected=true;}else{
       auto& state=sample.world;Events log;rules->Begin(state,log);
       auto clone=state;
       rules->Resolve(state,attack,0,log);
       rules->Resolve(clone,attack,0,log);
       check(state.random==clone.random && state.reactions.size()==clone.reactions.size(),"repeat seed");
       if(odds==0) endpoint=state.random;
       if(odds==1000) check(endpoint==state.random,"no endpoint RNG");
       if(odds==0 || odds==1000)check(state.reactions.size()==(odds==1000?1:0),"endpoint");
     }
   }catch(...){rejected=true;}
   check(rejected==(odds<0 || odds>1000),"odds bounds");
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
