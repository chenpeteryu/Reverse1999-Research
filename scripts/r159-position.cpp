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
 def["program"]={{"signals",Json::array({"positionChanged","positionsSampled"})},{"code",R"(
  if ctx.signal=="positionsSampled" then
    state.slots=ctx.positions
    state.cap=ctx.capacity
    return {state=state,ops={{op="resource",scope="team",resource="slot_"..ctx.positions[1],amount=6,cap=4}}}
  end
  state.move=ctx.movement
  return {state=state}
 )"}};

 for(int dest:{3,2,1,5})for(bool swap:{false,true}){
   def["battleRules"]=Json::array({
     {{"on","roundStart"},{"op","samplePositions"},{"count",5},{"excludeSelf",true}},
     {{"on","roundStart"},{"op","move"},{"target","self"},{"position",dest},{"swap",swap}},
     {{"on","exit"},{"op","resource"},{"resource","leftField"},{"amount",1},{"cap",1}}
   });
   auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37","character.3003"});
   check(plan.ok,"build");
   auto rules=CreateStage10805(plan,catalog);
   Events log;
   mechanics::Buffs::Apply({plan.world,log},{"ally-1",777,"ally-2"},mechanics::Unit(plan.world,"ally-2"),
     {{"id",9191},{"group",9191},{"turns",5},{"negative",false},{"modifiers",{{"damage",.1}}},
      {"removeOnSourceExit",true},{"removeOnHolderExit",true}});
   Session session(plan.world,133);
   auto result=session.Advance(*rules,0);
   if(!result.ok)throw std::runtime_error(result.error);
   const auto& w=session.State().world;
   const bool moved=dest==3 || (dest==2 && swap);
   int changes=0;
   for(const auto& ev:result.events){
     auto kind=ev.at("type").get<std::string>();
     if(kind=="unitExit" || kind=="replacement" || kind=="kill" || ev.value("reason","")=="exit")
       throw std::runtime_error("unexpected departure");
     if(kind=="positionMove" || kind=="positionSwap"){
       ++changes;
       check(kind==(dest==3?"positionMove":"positionSwap"),"move event");
     }
   }
   check(changes==int(moved),"event count");
   for(const auto& u:w.battle.entities)if(u.team=="ally"){
     int expected=u.entityId=="ally-1"?(moved?dest:1):(dest==2 && swap?1:2);
     check(u.inList && !u.dead && u.listType=="normal" && u.position==expected,"same unit");
   }
   const auto& st=w.mechanics.at("packageState").at("entity/ally-1");
   check(st.at("slots").size()==3 && st.at("cap")==4,"capacity");
   std::set<int> picked=st.at("slots").get<std::set<int>>();
   check(picked==std::set<int>{2,3,4},"empty, occupied, no self");
   check(w.mechanics.at("charges").at("ally").at("slot_"+std::to_string(st.at("slots")[0].get<int>()))==4,"slot cap");
   check(st.contains("move")==moved,"movement listener");
   if(moved)check(st.at("move").at("path").size()==dest-1 && st.at("move").at("from")==1 &&
      st.at("move").at("to")==dest,"ordered path");
   auto& marks=w.mechanics.at("timed");
   check(std::any_of(marks.begin(),marks.end(),[](const Json& m){
     return m.at("id")==9191 && m.at("target")=="ally-2" && m.at("source")=="ally-1";
   }),"exit flags retained");
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
