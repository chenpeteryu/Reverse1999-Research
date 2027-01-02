#include "re1999/support.hpp"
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

 hero.definition["battleRules"]=J::array();
 hero.definition["program"]={{"signals",{"beforeAction","cast","afterAction"}},{"code",R"(
 if ctx.signal=="cast" then
   return {ops={{op="heal",target="team",basis="targetMissing",rate=0.2}}}
 end
 return {ops={{op="heal",target="team",basis="attack",rate=0.1}}}
 )"}};
 hero.stats["crit"]=500;hero.stats["technic"]=0;
 auto build=BuildWorldFromContent(cat,"stage.test4",{"character.37","character.3003"});
 check(build.ok,"world");
 auto rules=CreateStage10805(build,cat);
 // Test process only: combine ordinary party healing, a second pulse and script heals.
 const_cast<traits::Bindings&>(traits::Rules()).support["3066012"]={{"attack",0.1},{"secondHeal",0.05}};
 auto start=build.world;Events init;rules->Begin(start,init);
 int mixed=0,changed=0;
 for(int seed=1;seed<=48;++seed){
  auto w=start;w.random.seed(seed);J previous;
  for(int run=0;run<2;++run){
   Action action{"ally-1",30660121,"enemy-1"};
   if(run)action.payload["extraAction"]=true;
   Events log;rules->BeforeAction(w,action,log);rules->Resolve(w,action,0,log);
   J seen;int eligible=0,missing=0;
   for(auto& e:log)if(e.value("type","")=="healing"){
    auto id=e.at("recipient").get<std::string>();
    if(e.at("calculation").at("base")==0){++missing;check(!e.at("critical").get<bool>(),"missing");continue;}
    if(seen.contains(id))check(seen.at(id)==e.at("critical"),"reroll");
    seen[id]=e.at("critical");++eligible;
   }
   if(eligible!=7 || missing!=2)std::cerr<<eligible<<" "<<missing<<" "<<w.mechanics.value("scriptFaults",J::object()).dump();
   check(eligible==7 && missing==2 && seen.size()==2,"counts");
   mixed+=seen.at("ally-1")!=seen.at("ally-2");
   if(run)changed+=seen.at("ally-1")!=previous.at("ally-1");
   previous=seen;
  }
 }
 check(mixed && changed,"coupled");
 std::cout<<"96 actions, mixed="<<mixed<<" repeatChanged="<<changed<<" OK\n";
}catch(const std::exception& e){std::cerr<<e.what();return 2;}