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
 auto& def=cat.characters.at("character.37").definition;
 def["battleRules"]=J::parse(R"([{"on":"beforeSelect","op":"choice","key":"turn","label":"独立行动","layout":"turnButton","energyLabel":"100%","enabled":true,"total":1,"options":[{"id":"go","limit":1}]},{"on":"choiceConfirmed","op":"extraSelection","ap":2,"inheritHand":false,"cards":[30660111,30660121],"tailSkill":30660122,"label":"独立选牌"},{"on":"afterAction","op":"react","skill":30660111,"cast":30660112}])");
 auto& rows=def["battleRules"];
 rows[1]={{"on","choiceConfirmed"},{"op","extraSelection"},{"fullTurn",true},{"tailSkill",30660122}};
 for(auto key:{"roundStart","beforeSelect","roundEnd"})rows.push_back({{"on",key},{"op","resource"},{"resource",std::string("test")+key},{"amount",1},{"cap",20},{"perRound",1}});
 auto build=BuildWorldFromContent(cat,"stage.test4",{"character.37","character.3003"});
 check(build.ok,"world");auto rules=CreateStage10805(build,cat);
 Session session(build.world,7);
 auto& state=session.State();
 auto& world=state.world;
 auto step=[&](std::optional<J> ops=std::nullopt){
   auto reply=session.Advance(*rules,state.revision,ops);
   if(!reply.ok)throw std::runtime_error(reply.error);
   return reply.events;
 };
 step();
 auto& fix=const_cast<World&>(world);
 Unit(fix,"ally-1").exPoint=5;
 auto card=fix.battle.hand.front();
 card.skillId=30660131;card.uid="ally-1";fix.battle.hand={card};
 Events ev;
 for(auto id:{"ally-1","enemy-1"}){
    mechanics::Buffs::Apply({fix,ev},{"ally-1",1},Unit(fix,id),{{"id",9999},{"group",9999},{"turns",1},{"negative",false},{"modifiers",{{"damage",.01}}}});
 }
 auto live=[&](){int n=0;for(auto& m:world.mechanics.at("timed"))if(m.at("id")==9999 && m.at("left")==1)++n;return n;};
 auto choice=J::array({{{"tuning",{{"choice","ally-1/turn"},{"counts",{{"go",1}}}}}}});
 step(choice);
 check(world.mechanics.contains("extraSelection") && world.battle.actPoint==2 && world.battle.hand.size()>1,"full deal");
 check(!world.mechanics.contains("choices") || world.mechanics.at("choices").empty(),"recursive");
 check(live()==2,"timing");
 J play={{"operType",2},{"param1",1}};
 auto both=J::array({play,play});
 for(int i=0;i<2;++i)check(session.Preview(*rules,both).actions.size()==2,"preview");
 step(both);
 check(state.allies.size()==3 && state.allies.back().skill==30660122,"tail");
 for(int i=0;i<20 && state.phase!=Phase::Select;++i){
   check(state.phase!=Phase::Enemies,"enemy");step();
 }
 check(!state.suspended && world.battle.round==1 && state.enemies.size()==3 && live()==2,"resume");
 check(Unit(fix,"ally-1").exPoint<5,"payment");
 for(const auto& c:world.battle.hand)check(c.skillId!=30660131,"spent ritual");
 auto& charges=world.mechanics.at("charges").at("ally-1");
 std::cout<<charges.dump()<<"\n";
 check(charges.at("testroundStart")==2 && charges.at("testbeforeSelect")==2 && charges.at("testroundEnd")==1,"hooks");
 (void)session.Preview(*rules,J::array({play}));
 Events normal;rules->Begin(fix,normal);
 check(live()==0,"normal tick");
 std::cout<<"full turn OK\n";
}catch(const std::exception& e){std::cerr<<e.what();return 2;}