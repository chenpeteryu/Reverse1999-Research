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
 def["battleRules"]=Json::parse(R"([
   {"on":"roundStart","op":"react","cast":30660111},
   {"on":"roundStart","op":"react","cast":30660111}
 ])");
 for(bool reserve:{false,true}) {
   auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37"});
   auto rules=CreateStage10805(plan,catalog);
   auto& w=plan.world;Events log;
   auto& enemy=mechanics::Unit(w,"enemy-1");
   enemy.currentHp=1;enemy.maxHp=100;
   for(auto& u:w.battle.entities)if(u.team=="enemy" && u.entityId!=enemy.entityId){
     if(reserve && u.entityId=="enemy-2"){u.listType="sub";u.isSub=true;}else u.inList=false;
   }
   auto install=[&](int id,const char* from,const char* to,Json patch){
     Json row={{"id",id},{"group",id},{"turns",4},{"negative",false},{"modifiers",{{"damage",0.0}}}};
     row.update(patch);
     check(mechanics::BuffTable::Valid(row),"valid");
     mechanics::Buffs::Apply({w,log},{from,777,to},mechanics::Unit(w,to),row);
   };
   install(9101,"enemy-1","enemy-1",{{"lethalGuard",{{"restore",.3},{"cleanse",true}}}});
   install(9102,"ally-1","enemy-1",{{"negative",true}});
   install(9103,"enemy-1","ally-1",{{"removeOnSourceExit",true},{"dispellable",false}});
   install(9104,"enemy-1","ally-1",Json::object());
   install(9105,"ally-1","enemy-1",{{"removeOnHolderExit",true}});
   {
     auto sample=w;
     auto& defender=mechanics::Unit(sample,"enemy-1");
     defender.maxHp=defender.currentHp=100000;
     rules->Begin(sample,log);
     Action attack{"ally-1",30660111,"enemy-1"};
     rules->BeforeAction(sample,attack,log);
     for(int n=0;n<8;++n)if(rules->Resolve(sample,attack,n,log)) break;
     const auto& buffs=sample.mechanics.at("timed");
     check(defender.currentHp<100000 && !defender.dead &&
           std::any_of(buffs.begin(),buffs.end(),[](const Json& m){return m.contains("lethalGuard");}),"nonlethal");
   }
   {
     auto copy=catalog;
     copy.characters.at("character.37").definition["battleRules"]=Json::parse(R"([
       {"on":"afterPayment","op":"hpLoss","target":"target","flat":500}
     ])");
     auto test=w;
     auto loss=CreateStage10805(plan,copy);
     log.clear();loss->Begin(test,log);
     Action cast{"ally-1",30660111,"enemy-1"};
     loss->BeforeAction(test,cast,log);
     for(int n=0;n<8;++n)if(loss->Resolve(test,cast,n,log))break;
     check(std::any_of(log.begin(),log.end(),[](const Json& e){return e.at("type")=="hpLoss";}) &&
       std::none_of(log.begin(),log.end(),[](const Json& e){return e.at("type")=="lethalPrevented";}),"loss bypass");
   }
   Session session(w,133);
   auto begin=session.Advance(*rules,0);
   check(begin.ok,"begin");
   auto result=session.Advance(*rules,1);
   if(!result.ok)throw std::runtime_error(result.error);
   int saves=0,exits=0,kills=0,subs=0,removed=0,cleansed=0;
   for(int revision=2;revision<=3;++revision){
     for(const auto& ev:result.events){
       auto type=ev.at("type").get<std::string>();std::cout<<type<<" ";
       if(type=="lethalPrevented"){check(ev.at("restored")==30 && !kills && !exits,"restore");++saves;}
       if(type=="kill"){check(saves==1,"guard before kill");++kills;}
       if(type=="dispelled")++cleansed;
       if(type=="expired" && ev.value("reason","")=="exit")++removed;
       if(type=="unitExit"){check(removed==2 && kills==1,"cleanup before exit");++exits;}
       if(type=="replacement"){check(exits==1,"exit before sub");++subs;}
     }
     if(exits)break;
     result=session.Advance(*rules,revision);
   }
   check(saves==1 && cleansed==1 && exits==1 && kills==1 && subs==int(reserve),"session");
   auto& marks=session.State().world.mechanics.at("timed");
   check(std::any_of(marks.begin(),marks.end(),[](const Json& m){return m.at("id")==9104;}),"persistent");
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
