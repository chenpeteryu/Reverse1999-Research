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
 cat.buffDefinitions["9999"]=J::parse(R"({"program":{"signals":["afterAction"],"code":"return {state={count=(state.count or 0)+1,crit=ctx.event.anyCritical}}"}})");
 for(int mode=0;mode<3;mode++){
 auto build=BuildWorldFromContent(cat,"stage.test4",{"character.37","character.3003"});
 check(build.ok,"world");auto rules=CreateStage10805(build,cat);
 auto& fix=build.world;Events ev;rules->Begin(fix,ev);
 auto add=[&](std::string who,int id,double value){
 mechanics::Buffs::Apply({fix,ev},{"ally-1",1},Unit(fix,who),{{"id",id},{"group",id},{"turns",2},{"negative",false},{"modifiers",{{id==9999?"crit":"critResist",value}}}});
 };
 add("ally-1",9999,mode?2.:-2.);
 fix.mechanics["timed"].back()["definitionId"]=9999;
 if(mode==1)add("enemy-1",9998,4.);
 ev.clear();
 rules->Resolve(fix,{"ally-1",30660121,"enemy-1"},0,ev);
 int count=0;
 for(auto& e:ev)if(e.value("kind","")=="primary" && e.value("critical",false))count++;
 auto v=fix.mechanics.at("buffState").begin().value();
 std::cout<<count<<" "<<v.dump()<<"\n";
 check(count==mode && v.at("count")==1 && v.at("crit")==bool(mode),"crit aggregation");
 }
}catch(const std::exception& e){std::cerr<<e.what();return 2;}