#include "re1999/psychubes.hpp"
#include "re1999/stage10805.hpp"
#include "re1999/combat_math.hpp"
#include <iostream>
using namespace re1999::battle::local;
using J=re1999::Json;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
int main(int argc,char** argv)try{
 re1999::Engine engine;re1999::Diagnostics diag;
 if(argc!=2 || !engine.Load(argv[1],diag)){std::cerr<<diag.ToJson();return 1;}
 const auto& cat=engine.Content();
 psychubes::Catalog items;items.Load(argv[1]);
 check(items.errors.empty() && items.items.contains("psychube.00"),"catalog");
 const auto raw=cat.characters.at("character.37").stats;
 double crit=0,critDmg=0;
 for(std::string key:{"attack","hp","crit","critDamage","ritualPower","healing","damage","none","zero"}){
   auto build=BuildWorldFromContent(cat,"stage.test4",{"character.37","character.3003"});
   check(build.ok,"build");
   auto id=key=="zero"?"psychube.00":"psychube.demo";
   if(key!="none" && key!="zero")items.items[id]["bonus"]={{key,.1}};
   J load=J::object();
   if(key!="none")load={{"character.37",id},{"character.3003",id}};
   items.Equip(build,cat,load);
   auto rules=CreateStage10805(build,cat);Session session(build.world,7);
   const auto result=session.Advance(*rules,0);
   check(result.ok,"advance");
   const auto& world=session.State().world;
   const auto& d=world.mechanics;
   check(!d.contains("scriptFaults"),"fault");
   if(key=="none" || key=="zero"){
     check(build.psychubePrograms.empty(),"legacy");
     for(const auto& u:world.battle.entities)if(u.entityId=="ally-1")check(u.maxHp==raw.at("maxHp"),"base hp");
     continue;
   }
   for(auto uid:{"ally-1","ally-2"}){
     check(d.at("charges").at(uid).at("psychube_demo")==1,"effect");
     check(d.at("packageState").at(std::string("equipment/")+uid).at("rounds")==1,"state");
   }
   const auto& s=d.at("packageState").at("equipment/ally-1");
   auto near=[](double x,double y){return std::abs(x-y)<1e-7;};
   check(near(s.at("attack"),(raw.value("attack",0.)+50)*(key=="attack"?1.1:1)),"attack");
   check(s.at("hp")==std::floor((raw.value("maxHp",0.)+100)*(key=="hp"?1.1:1)),"hp");
   check(s.at("defense")==raw.value("defense",0.)+20 && s.at("mdefense")==raw.value("mdefense",0.)+30,"defense");
   if(key=="attack"){crit=s.at("crit");critDmg=s.at("critDamage");}
   check(near(s.at("crit"),crit+(key=="crit"?.1:0)),"crit");
   check(near(s.at("critDamage"),critDmg+(key=="critDamage"?.1:0)),"crit damage");
   if(key=="healing" || key=="ritualPower")check(d.at("attributes").at("ally-1").at(key)==.1,"modifier");
   if(key=="damage")check(build.psychubePanels.at("ally-1").at("addDmg")==raw.value("addDmg",0.)+100,"damage");
 }
 check(raw==cat.characters.at("character.37").stats,"source mutation");
 std::cout<<"psychube tests passed\n";
}catch(const std::exception& e){std::cerr<<e.what();return 2;}