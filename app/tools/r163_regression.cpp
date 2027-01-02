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
 auto run=[&](bool valid){
   auto& rows=def["battleRules"];
   rows[0]["cost"]={{"resource","test"},{"amount",100}};
   rows[1]["tailSkill"]=valid?30660122:999999;
   auto build=BuildWorldFromContent(cat,"stage.test4",{"character.37"});
   check(build.ok,"world");
   build.world.mechanics["charges"]["ally"]["test"]=150;
   auto rules=CreateStage10805(build,cat);
   check(!!rules,"rules");
   Session session(build.world,7);
   auto& state=session.State();
   auto& world=state.world;
   auto step=[&](std::optional<J> ops=std::nullopt){
     auto reply=session.Advance(*rules,state.revision,ops);
     if(!reply.ok)throw std::runtime_error(reply.error);
     return reply.events;
   };
   step();
   auto original=world.battle.hand;
   auto ap=world.battle.actPoint;
   auto choice=J::array({{{"tuning",{{"choice","ally-1/turn"},{"counts",{{"go",1}}}}}}});
   auto balance=[&]{return world.mechanics.at("charges").at("ally").at("test").get<int>();};
   auto rev=state.revision;
   if(!valid){
     check(!session.Advance(*rules,rev,choice).ok && state.revision==rev && balance()==150,"rollback");
     std::cout<<"rollback OK\n";return;
   }
   for(const auto& e:step(choice))check(e.at("type")!="damage","early hit");
   check(state.phase==Phase::Select && world.battle.actPoint==2 && balance()==50,"enter");
   check(!session.Advance(*rules,rev,choice).ok && !session.Advance(*rules,state.revision,choice).ok && balance()==50,"duplicate");
   J play={{"operType",2},{"param1",1}};
   auto both=J::array({play,play});
   for(int i=0;i<2;++i){
     (void)session.Preview(*rules,J::array());
     check(session.Preview(*rules,both).actions.size()==2 && state.allies.empty(),"preview");
   }
   check(!session.Advance(*rules,state.revision,J::array({play})).ok && state.allies.empty(),"partial");
   step(both);
   auto area=world.mechanics.at("actionArea");
   check(area.at("pending").size()==3 && area.at("actions")[2].at("extra")==true && area.at("actions")[2].at("origin")=="turnTail","tail");
   // Fault injection on independent session copies immediately before the tail.
   Session retired=session,cleared=session;
   std::vector<int> order;
   for(int i=0;i<15 && state.phase!=Phase::Select;++i){
      check(state.phase==Phase::Allies,"unexpected phase");
      if(state.cursor<state.allies.size())order.push_back(static_cast<int>(state.allies.at(state.cursor).skill));
      step();
   }
   for(auto* fork:{&retired,&cleared}){
     for(int i=0;i<12;++i){
       const auto& snap=fork->State();
       if(snap.allies.at(snap.cursor).payload.value("origin","")=="turnTail")break;
       check(fork->Advance(*rules,snap.revision).ok,"fork");
     }
     auto& fixture=const_cast<World&>(fork->State().world);
     if(fork==&retired){
       auto replacement=Unit(fixture,"ally-1");
       Unit(fixture,"ally-1").inList=false;
       replacement.entityId="replacement";
       fixture.battle.entities.push_back(replacement);
     }else for(auto& u:fixture.battle.entities)if(u.team=="enemy")u.inList=false;
     auto result=fork->Advance(*rules,fork->State().revision);
     check(result.ok,result.error.c_str());
     bool cancelled=false;
     for(auto& event:result.events){
       check(event.at("type")!="damage","stale damage");
       if(event.at("type")=="cancelled")cancelled=true;
     }
     check(fork==&retired ? cancelled : fork->State().phase==Phase::Finished,"tail cleanup");
   }
   std::cout<<"replacement and elimination OK\n";
   std::cout<<J(order)<<"\n";
   check(order==std::vector<int>{30660111,30660112,30660121,30660122},"order");
   check(world.battle.hand.size()==original.size() && world.battle.actPoint==ap && world.battle.round==1 &&
     !state.suspended && state.enemies.size()==3 && balance()==50 && !world.mechanics.contains("extraSelection"),"restore");
   for(size_t i=0;i<original.size();++i)check(world.battle.hand[i].skillId==original[i].skillId,"restore hand");
   step(J::array({play}));
   check(state.allies.size()==1,"normal tail");
   std::cout<<"preview commit resume OK\n";
 };
 run(false);run(true);
}catch(const std::exception& e){std::cerr<<e.what();return 2;}
