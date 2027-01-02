#include "re1999/stage10805.hpp"
#include "re1999/engine.hpp"
#include "re1999/local_rules.hpp"
#include "re1999/mechanics/recipes.hpp"
#include <iostream>
using namespace re1999::battle::local;
using re1999::Json;
void check(bool b,const char* name){if(!b) throw std::runtime_error(name); std::cout<<name<<" OK\n";}
int main() try {
 re1999::Engine e; re1999::Diagnostics diag;
 if(!e.Load("../Reverse1999-App",diag)){std::cerr<<diag.ToJson().dump();return 2;}
 auto catalog=e.Content();
 auto& def=catalog.characters.at("character.37").definition;
 def.erase("program");
 auto& hero=catalog.characters.at("character.37");
 auto getSkill=[&](int id)->auto&{for(auto& x:hero.skills)if(x.id==id)return x.raw;throw std::runtime_error("missing skill");};
 const int skill=30660121;
 for(int test=0;test<5;++test){
   auto& spec=getSkill(skill);
   spec.erase("showTotal");
   if(test==1 || test==4)spec["showTotal"]=true;
   if(test==2)spec["showTotal"]=false;
   spec["effect"]["damageRate"]=test>=3?0:700;
   def["battleRules"]=Json::parse(R"([{"on":"roundStart","op":"react","cast":30660121},
     {"on":"cast","op":"grant","target":"self","buff":{"id":912,"group":912,"turns":2,"negative":false,"modifiers":{"damage":0.1}}}])");
   auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37"});
   auto rules=CreateStage10805(plan,catalog); Events log;
   for(auto& u:plan.world.battle.entities)if(u.team=="enemy"){
     u.currentHp=73;
     if(test==1) mechanics::Buffs::Apply({plan.world,log},{"ally-1",1,u.entityId},u,
       {{"id",913},{"group",913},{"turns",3},{"negative",false},{"modifiers",{{"finalReduction",1.}}}});
   }
   Session match(plan.world,15);auto begin=match.Advance(*rules,0);check(begin.ok,"start");
   auto out=match.Advance(*rules,1);if(!out.ok)throw std::runtime_error(out.error);
   int count=0;
   for(const auto& ev:out.events)if(ev.at("type")=="cardTotal"){
      ++count;std::cout<<ev.dump()<<std::endl;
      check(ev.at("amount")== (test==0?146:0),"actual hp");
      if(test<=1)check(ev.at("targets").size()==2,"group");
   }
   check(count==int(test==0 || test==1 || test==4),"switch");
 }
 getSkill(skill)["effect"]["damageRate"]=700;
 def["battleRules"]=Json::parse(R"([
 {"on":"entry","op":"enablePoisonCrit"},
 {"on":"cast","op":"grant","target":"target","buff":{"id":915,"group":915,"turns":4,"negative":true,"category":"weakening","modifiers":{"defense":-0.1}}},
 {"on":"allyDebuffApplied","op":"poison","target":"target","rate":0.2,"turns":1,"chancePermille":1000}
 ])");
 hero.stats["crit"]=2000;
 auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37"});
 auto rules=CreateStage10805(plan,catalog);auto& w=plan.world;Events log;
 rules->Begin(w,log);Action a{"ally-1",30660111,"enemy-1"};
 rules->BeforeAction(w,a,log);rules->Resolve(w,a,0,log);
 check(mechanics::Poison::Collect(w,"enemy-1").size()==1,"derive once");
 rules->End(w,log);
 check(std::any_of(log.begin(),log.end(),[](const Json& e){return e.value("periodic",false)&&e.value("critical",false);}),"poison crit");
 def["battleRules"]=Json::parse(R"([
 {"on":"cast","op":"heal","target":"self","critical":false,"flat":100},
 {"on":"cast","op":"heal","target":"self","critical":false,"flat":100}
 ])");
 for(int maximum:{8000,8001,20000}){
  auto test=BuildWorldFromContent(catalog,"stage.test4",{"character.37","character.3003"});
  auto r=CreateStage10805(test,catalog);auto& scene=test.world;log.clear();r->Begin(scene,log);
  auto& source=mechanics::Unit(scene,"ally-2");
  auto& holder=mechanics::Unit(scene,"enemy-1");
  holder.maxHp=5000;holder.currentHp=1;scene.mechanics["hp"]["enemy-1"]=1.;
  mechanics::Buffs::Apply({scene,log},{"ally-2",23,"enemy-1"},holder,Json::parse(R"({"id":917,"group":917,"turns":4,"negative":false,"modifiers":{},"lethalGuard":{"restore":0.3,"restoreBasis":"sourceMaxHp"}})"));
  source.maxHp=maximum;source.dead=true;source.inList=false;
  r->BeforeAction(scene,a,log);r->Resolve(scene,a,0,log);
  check(!holder.dead && std::abs(scene.mechanics.at("hp").at("enemy-1").get<double>()-std::min(5000.,maximum*.3))<1e-6,"source restore");
 }
 for(int hp:{901,900,801,800,200,50}){
  auto trial=BuildWorldFromContent(catalog,"stage.test4",{"character.37"});
  auto r=CreateStage10805(trial,catalog);auto& w2=trial.world;log.clear();r->Begin(w2,log);
  auto& u=mechanics::Unit(w2,"ally-1");u.maxHp=1000;u.currentHp=hp;w2.mechanics["hp"][u.entityId]=hp;
  mechanics::Buffs::Apply({w2,log},a,u,Json::parse(R"({"id":916,"group":916,"turns":4,"negative":false,"modifiers":{"healingReceived":0.1},"receivedHealSteps":{"every":0.1,"bonus":0.05,"limit":8}})"));
  r->BeforeAction(w2,a,log);r->Resolve(w2,a,0,log);
  double cur=hp;int count=0;
  for(const auto& e:log)if(e.at("type")=="healing"){
    double expected=110+5*std::min(8,int((1000-cur)/100));
    check(std::abs(e.at("rawAmount").get<double>()-expected)<1e-6,"steps");cur=std::min(1000.,cur+expected);++count;
  }
  check(count==2,"two heals");
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
