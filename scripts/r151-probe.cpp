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
 const std::vector<std::string> ids={"character.37","character.3003","character.3004","character.3007"};
 for(int i=0;i<4;i++){
   auto& d=catalog.characters.at(ids[i]).definition;
   d.erase("program"); d["battleRules"]=Json::array();
   d["identity"]["powerMax"]=std::vector<std::string>{"1#8","1#10","1#7","0#5"}[i];
 }
 auto& hero=catalog.characters.at(ids[0]);
 for(auto& skill:hero.skills) if(skill.id==30660121) skill.raw["circle"]=98765;
 hero.definition["battleRules"]=Json::parse(R"([
 {"on":"cast","op":"resource","resource":"power","amount":9,"target":"otherAllies"},
 {"on":"cast","op":"heal","target":"lowestHp","flat":80,"critical":false,"sourceSkill":991234},
 {"on":"cast","op":"heal","target":"lowestHpRatio","flat":400,"critical":false},
 {"on":"cast","op":"heal","target":"lowestHpRatio","flat":50,"critical":false},
 {"on":"beforeHit","op":"primaryHit","when":{"targetCount":2},"rate":0.35,"powerFactor":1.25},
 {"on":"beforeHit","op":"primaryHit","when":{"status":{"unit":"target","group":6003}},"bonus":0.16},
 {"on":"afterAction","op":"fieldPolicy","policy":{"modifiers":{"damage":0.2},"shiftPoison":true,"protectLast":true}}
 ])");
 auto plan=BuildWorldFromContent(catalog,"stage.test4",ids);
 check(plan.ok,"build");auto rules=CreateStage10805(plan,catalog);auto& w=plan.world;Events log;
 for(const auto& u:w.battle.entities)if(u.team=="enemy")catalog.characters.at(u.characterId).stats["mdefense"]=180;
 rules=CreateStage10805(plan,catalog);
 rules->Begin(w,log);
 auto& a=mechanics::Unit(w,"ally-1");auto& b=mechanics::Unit(w,"ally-2");auto& c=mechanics::Unit(w,"ally-3");auto& d=mechanics::Unit(w,"ally-4");
 check(a.powerInfos.at(1).max==8 && b.powerInfos.at(1).max==10 && c.powerInfos.at(1).max==7 && !d.powerInfos.contains(1),"caps");
 a.maxHp=1000;b.maxHp=2400;a.currentHp=100;b.currentHp=120;
 w.mechanics["hp"]["ally-1"]=100.;w.mechanics["hp"]["ally-2"]=120.;
 auto play=[&](int skill){
  log.clear(); Action action{"ally-1",skill,"enemy-1",false};
  rules->BeforeAction(w,action,log);for(int n=0;n<10;++n)if(rules->Resolve(w,action,n,log))break;
  for(auto& ev:log)if(ev.at("type")=="damage" || ev.at("type")=="healing")std::cout<<ev.dump()<<std::endl;
 };
 play(30660121);
 check(b.powerInfos.at(1).num==9 && c.powerInfos.at(1).num==7 && a.powerInfos.at(1).num==0,"others");
 check(std::count_if(log.begin(),log.end(),[](const Json& ev){
    return ev.at("type")=="healing" && ev.value("skill",0)==991234;
 })==1,"explicit heal source");
 check(a.currentHp==230 && b.currentHp==520,"reselect");
 check(w.mechanics.at("circle").contains("policy"),"field policy");
 mechanics::Poison::Apply({w,log},{"ally-1",30660121,"enemy-1"},mechanics::Unit(w,"enemy-1"),{{"turns",3},{"rate",.1}},100);
 w.mechanics["ammo"]["ally-1"]["test"]={{"amount",1}};
 w.mechanics["attributes"]["ally-1"]["power"]=.4;
 play(30660121);
 check(w.mechanics.at("ammo").at("ally-1").contains("test"),"protect last");
 int strikes=0,ticks=0;
 for(const auto& ev:log)if(ev.at("type")=="damage"){
    if(ev.at("kind")=="periodic"){++ticks;continue;}
    const auto& calc=ev.at("calculation");
    check(calc.at("defense")>0 && std::abs(calc.at("power").get<double>()-1.5)<1e-6 &&
        std::abs(calc.at("rate").get<double>()-1.05)<1e-6 &&
        std::abs(calc.at("bonus").get<double>()-(strikes?1.2:1.36))<1e-6,"isolated primary");
    ++strikes;
 }
 check(strikes==2 && ticks==1,"replacement tick");
 check(b.powerInfos.at(1).num==10,"overflow");
 for(int i=0;i<3;i++){
   log.clear();rules->End(w,log);
   auto count=[&](){return std::count_if(log.begin(),log.end(),[](const Json& ev){return ev.value("kind","")=="periodic";});};
   check(count()==0,"skip end");
   log.clear();rules->Begin(w,log);
   check(count()==1 && mechanics::Poison::Collect(w,"").at(0).at("left")==3,"frozen tick");
 }
 check(!w.mechanics.contains("circle"),"expiry");
 log.clear();rules->End(w,log);
 check(mechanics::Poison::Collect(w,"").at(0).at("left")==2,"clock restored");
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
