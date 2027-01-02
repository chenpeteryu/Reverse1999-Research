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
 def["battleRules"]=J::parse(R"([
 {"on":"beforeSelect","op":"choice","key":"now","options":[{"id":"go","limit":1}],"total":1},
 {"on":"choiceConfirmed","op":"react","cast":30660111,"immediate":true},
 {"on":"choiceConfirmed","op":"react","cast":30660121},
 {"on":"cast","skill":30660111,"op":"forceAdvantage"},
 {"on":"cast","skill":30660111,"op":"resource","resource":"gauge","target":"target","amount":-2,"steal":true}
 ])");
 cat.characters.at("character.3003").definition["battleRules"]=J::array();
 auto build=BuildWorldFromContent(cat,"stage.test4",{"character.37","character.3003"});
 check(build.ok,"world");
 auto rules=CreateStage10805(build,cat);
 check(!!rules,"rules");
 Session session(build.world,7);
 auto step=[&](std::optional<J> ops=std::nullopt){
   auto reply=session.Advance(*rules,session.State().revision,ops);
   if(!reply.ok)throw std::runtime_error(reply.error);
   return reply.events;
 };
 step();
 auto w=session.State().world;
 auto other=cat;
 other.characters.at("character.37").definition["battleRules"].push_back(
    {{"op","upgradeHand"},{"on","beforeSelect"},{"rightmost",true},{"selfOnly",true}});
 auto withUpgrade=CreateStage10805(build,other);
 Session upgraded(build.world,7);
 check(upgraded.Advance(*withUpgrade,0).ok,"start upgrade");
 const auto& after=upgraded.State().world;
 check(after.random==w.random && after.battle.hand.size()==w.battle.hand.size(),"rng");
 int changed=0;
 for(size_t i=w.battle.hand.size();i>0;--i){
   auto& old=w.battle.hand[i-1];auto& now=after.battle.hand[i-1];
   if(!changed && old.uid=="ally-1" && old.skillId%10<3){
     check(now.skillId==old.skillId+1,"last");++changed;
   }else check(old.skillId==now.skillId,"untouched");
 }
 check(changed==1,"upgraded");
 std::cout<<"rightmost OK\n";
 auto& ally=Unit(w,"ally-2");
 Events ev;
 auto mark=J::parse(R"({"id":900,"group":900,"negative":false,"turns":3,"modifiers":{},"featureTypes":["SkillNoUseActPoint","Taunt"],"immuneGroups":[6002,6003,6004]})");
 check(mechanics::BuffTable::Valid(mark),"valid");
 mechanics::Buffs::Apply({w,ev},{"ally-2",1},ally,mark);
 auto group=w;
 auto enemyTaunt=mark;enemyTaunt["featureTypes"]=J::array({"Taunt"});
 mechanics::Buffs::Apply({group,ev},{"enemy-2",1},Unit(group,"enemy-2"),enemyTaunt);
 check(rules->Targets(group,{"ally-1",30660121,"enemy-1"}).size()==3,"group taunt");
 check(rules->Targets(group,{"ally-1",30660111,"enemy-1"}).size()==1,"single taunt");
 auto attack=session.State().enemies.at(0);
 check(rules->Targets(w,attack)==std::vector<std::string>{"ally-2"},"taunt");
 attack.payload["ignoreTaunt"]=true;
 check(rules->Targets(w,attack).size()==2,"forced");
 mark["negative"]=true;mark["dispellable"]=false;mark.erase("immuneGroups");mark.erase("featureTypes");mark["category"]="ailment";
 for(int group:{6002,6003,6004,5111}){
   mark["group"]=group;
   mechanics::Buffs::Apply({w,ev},{"enemy-1",1},ally,mark);
   check((ev.back().at("type")=="immune")==(group!=5111),"immunity");
 }
 auto play=J::array({{{"operType",2},{"param1",1}}});
 auto trial=w;trial.battle.hand.front().uid="ally-2";trial.battle.hand.front().skillId=30030111;
 auto natural=trial;
 natural.battle.hand.front().extraInfos.push_back(re1999::battle::enum_value::kExtraNotUseActPoint);
 natural.mechanics["timed"]=J::array();
 check(rules->Plan(natural,play).remaining==w.battle.actPoint,"independent AP");
 auto paid=trial;paid.mechanics["timed"]=J::array();
 auto normal=rules->Plan(paid,play);
 check(rules->Plan(trial,play).remaining==normal.remaining+1,"dynamic AP");
 std::cout<<"taunt groups AP OK\n";
 for(int stock:{0,1,3,-1}){
   auto hit=w;Unit(hit,"enemy-1").career=Unit(hit,"ally-1").career;Unit(hit,"enemy-1").exPoint=stock<0?3:stock;Unit(hit,"ally-1").exPoint=0;
   if(stock<0)hit.mechanics["timed"].push_back({{"target","enemy-1"},{"left",1},{"id",999},{"featureTypes",J::array({"GaugeLossImmune"})}});
   Events results;
   rules->Resolve(hit,{"ally-1",30660111,"enemy-1"},0,results);
   const int loss=stock<0?0:std::min(stock,2);
   check(Unit(hit,"enemy-1").exPoint==(stock<0?3:stock-loss),"deduction");
   check(Unit(hit,"ally-1").exPoint==1+loss,"steal plus play");
   bool found=false;
   for(auto& e:results)if(e.at("type")=="damage")found=e.value("advantage",false);
   check(found && !hit.mechanics.contains("forceAdvantage"),"advantage");
   results.clear();
   for(auto& u:hit.battle.entities) u.career=1;
   rules->Resolve(hit,{"ally-1",30660121,"enemy-1"},0,results);
   int count=0;
   for(auto& e:results)if(e.at("type")=="damage"){
     check(!e.value("advantage",false),"leaked advantage");
     ++count;
   }
   check(count>=2,"group targets");
 }
 std::cout<<"gauge and advantage OK\n";
 step(J::array({{{"tuning",{{"choice","ally-1/now"},{"counts",{{"go",1}}}}}}}));
 check(session.State().phase==Phase::Allies,"immediate");
 for(int i=0;i<12 && session.State().phase!=Phase::Select;++i)step();
 auto& back=session.State();
 check(back.phase==Phase::Select && back.enemies.size()==3 && back.world.battle.actPoint==w.battle.actPoint && back.world.reactions.size()==1,"return");
 std::cout<<"choice resume OK\n";
}catch(const std::exception& e){std::cerr<<e.what();return 2;}