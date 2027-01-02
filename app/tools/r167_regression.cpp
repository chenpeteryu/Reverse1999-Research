#include "re1999/stage10805.hpp"
#include "re1999/engine.hpp"
#include "re1999/mechanics/buffs.hpp"
#include <iostream>
using namespace re1999::battle::local;
using mechanics::Unit;
using J=re1999::Json;
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
int main(int argc,char** argv)try{
 re1999::Engine engine;re1999::Diagnostics diag;
 if(argc!=2 || !engine.Load(argv[1],diag)){std::cerr<<diag.ToJson();return 1;}
 auto cat=engine.Content();
 auto& hero=cat.characters.at("character.37");
 hero.definition["battleRules"]=J::parse(R"([{"op":"segment","on":"cast","kind":"genesis","critical":true,"basis":"attack","rate":0.4,"segmentId":"test"}])");
 hero.definition["program"]={{"signals",{"afterAction"}},{"code","if ctx.skill==30660111 then return {ops={{op='directUse',cast=30660121,times=2,sameTarget=true}}} end"}};
 hero.stats["crit"]=500;hero.stats["technic"]=0;
 auto build=BuildWorldFromContent(cat,"stage.test4",{"character.37","character.3003"});
 check(build.ok,"world");
 for(bool bounce:{false,true}){
   for(auto& skill:hero.skills)if(skill.id==30660121)skill.raw["targeting"]={{"mode",bounce?"bounce":"group"},{"count",bounce?8:2}};
   auto rules=CreateStage10805(build,cat);
   auto start=build.world;Events init;rules->Begin(start,init);
   int mixed=0,different=0;
   for(int seed=1;seed<=48;++seed){
     auto w=start;w.random.seed(seed);Events ev;
     rules->Resolve(w,{"ally-1",30660111,"enemy-1"},0,ev);
     check(w.reactions.size()==2,"Lua queue");
     auto queue=w.reactions;w.reactions.clear();
     J previous;
     for(const auto& action:queue){
       ev.clear();rules->Resolve(w,action,0,ev);
       J map;int hits=0,segments=0;
       for(const auto& e:ev){
         if(e.value("type","")=="cast" && e.contains("criticalByTarget"))map=e.at("criticalByTarget");
         if(e.value("type","")!="damage")continue;
         auto kind=e.value("kind","");
         if(kind!="primary" && kind!="segment")continue;
         auto id=e.at("recipient").get<std::string>();
         check(map.at(id)==e.at("critical"),"segment or repeat mismatch");
         if(kind=="primary")++hits;else ++segments;
       }
       check(hits==(bounce?8:2) && segments==hits,"hit count");
       if(!bounce){
         check(map.size()==2 && map.contains("enemy-1"),"target count");
         mixed+=map.begin().value()!=std::next(map.begin()).value();
         if(!previous.is_null())different+=previous.at("enemy-1")!=map.at("enemy-1");
         previous=map;
       }
     }
   }
   if(!bounce)check(mixed && different,"coupled rolls");
   std::cout<<(bounce?"bounce":"group")<<" actions=96 mixed="<<mixed<<" nextChanged="<<different<<" OK\n";
 }
}catch(const std::exception& e){std::cerr<<e.what();return 2;}