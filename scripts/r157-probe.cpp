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
 auto& hero=catalog.characters.at("character.37");
 auto getSkill=[&](int id)->auto&{for(auto& x:hero.skills)if(x.id==id)return x.raw;throw std::runtime_error("missing skill");};
 const int skill=30660121;
 for(int n=1;n<=3;++n){
   getSkill(skill)["showTotal"]=true;
   def["battleRules"]=Json::parse(R"([{"on":"roundStart","op":"react","cast":30660121},{"on":"cast","op":"invoke","method":"panel"}])");
   def["program"]={{"signals",Json::array()},{"code","state.hudPanel={round=ctx.round,title='Test',value=0};return {state=state,ops={{op='groupLimit',count=3}}}"}};
   auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37"});
   auto rules=CreateStage10805(plan,catalog);
   int alive=0;
   for(auto& u:plan.world.battle.entities)if(u.team=="enemy" && ++alive>n){u.currentHp=0;u.dead=true;}
   Session match(plan.world,15);auto begin=match.Advance(*rules,0);check(begin.ok,"start");
   auto out=match.Advance(*rules,1);if(!out.ok)throw std::runtime_error(out.error);
   int total=0,panels=0;
   for(auto& ev:out.events){
     if(ev.at("type")=="packageError")std::cerr<<ev.dump();
     if(ev.at("type")=="cardTotal"){++total;check(ev.at("targets").size()==n,"actual targets");}
     if(ev.at("type")=="entityPanel" && ev.at("panel").at("value")==0)++panels;
   }
   check(total==1 && panels==1,"single total and zero panel");
 }
 {
   def["battleRules"]=Json::parse(R"([
     {"on":"cast","op":"invoke","method":"begin"},
     {"on":"beforeHit","op":"invoke","method":"scale"},
     {"on":"sourceHitComplete","op":"invoke","method":"observe"},
     {"on":"afterAction","op":"invoke","method":"finish"}])");
   def["program"]={{"signals",Json::array()},{"code",R"(
     if ctx.method=="begin" then
       return {ops={{op="groupLimit",count=3},{op="discardSkills",skills={30660111,30660112,30660113}},
         {op="temporary",target="enemies",entityId="enemy-1",modifiers={taken=0.3}},
         {op="temporary",target="enemies",entityId="enemy-3",modifiers={taken=0.3}}}}
     elseif ctx.method=="scale" then
       for i=1,#ctx.units do local u=ctx.units[i] if u.id==ctx.owner then
         return {ops={{op="temporary",modifiers={spellPower=u.panel.modifiers.ritualPower*0.8}}}}
       end end
     elseif ctx.method=="observe" then
       state.hits=(state.hits or 0)+1
       state.snapshot=ctx.timed[1].targetMaxHpAtApply
     else
       state.discarded=0
       for i=1,#ctx.removedCards do local c=ctx.removedCards[i] state.discarded=state.discarded+c.rank end
     end
     return {state=state}
   )"}};
   auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37","character.3079"});
   auto rules=CreateStage10805(plan,catalog);
   auto& w=plan.world; Events log;
   rules->Initialize(w,log);rules->Begin(w,log);
   w.mechanics["attributes"]["ally-1"]["ritualPower"]=.5;
   w.battle.hand.clear();
   for(int id:{30660111,30660112,30660113,30660131,30660111}){
     decltype(w.battle.hand)::value_type c;
     c.uid=w.battle.hand.size()==4?"ally-2":"ally-1";c.skillId=id;w.battle.hand.push_back(c);
   }
   Action action{"ally-1",skill,"enemy-2",false,{{"extraAction",true}}};
   for(auto& u:w.battle.entities)if(u.entityId=="enemy-1")
     for(int id:{991,992})mechanics::Buffs::Apply({w,log},{"ally-1",skill,u.entityId},u,
       {{"id",id},{"group",id},{"turns",3},{"negative",true},{"modifiers",Json::object()}});
   rules->BeforeAction(w,action,log);rules->Resolve(w,action,0,log);
   int hits=0;
   for(auto& ev:log){
     if(ev.at("type")=="packageError")std::cerr<<ev.dump();
     if(ev.at("type")=="damage" && ev.contains("calculation") && ev.at("calculation").value("power",1.)>1.01){
       auto& c=ev.at("calculation");
       check(std::abs(c.at("power").get<double>()-1.4)<1e-6,"dynamic power");
       check(std::abs(c.at("bonus").get<double>()-(hits?1.3:1.))<1e-6,"filtered modifier");
       ++hits;
     }
   }
   auto& st=w.mechanics["packageState"]["entity/ally-1"];
   std::cout<<st.dump()<<" hits "<<hits<<"\n";
   check(hits==3 && !w.mechanics.contains("actionAttributes"),"hit isolation");
   check(st.at("hits")==1 && st.at("snapshot")>0,"once per source");
   check(st.at("discarded")==6 && w.battle.hand.size()==2,"discard rank and owner");
 }
 {
   def["battleRules"]=Json::parse(R"([{"on":"beforeReceiveHit","op":"invoke","method":"check"}])");
   def["program"]={{"signals",Json::array()},{"code",R"(
     state.last=ctx.sourceType
     if ctx.sourceType=="basic" then return {state=state,ops={{op="skipHit"}}} end
     return {state=state}
   )"}};
   auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37"});
   auto rules=CreateStage10805(plan,catalog);auto& w=plan.world;Events log;
   rules->Initialize(w,log);rules->Begin(w,log);
   for(auto& u:w.battle.entities) if(u.entityId=="ally-1" || u.entityId=="enemy-1")
     mechanics::Buffs::Apply({w,log},{u.entityId,1,u.entityId},u,
       {{"id",994},{"group",994},{"turns",2},{"negative",false},{"modifiers",Json::object()},
        {"tags",u.team=="enemy"?Json::array({"evade_non_ritual"}):Json::array({"expire_after_action"})}});
   log.clear();
   auto action=rules->EnemyChoices(w,{}).front();
   action.target="ally-1";
   auto count=[&](const char* kind){
     return std::count_if(log.begin(),log.end(),[&](const auto& e){return e.at("type")==kind;});
   };
   rules->Resolve(w,action,0,log);
   check(count("hitSkipped")==1 && count("damage")==0,"recipient opted out");
   log.clear();
   action.ultimate=true;
   rules->Resolve(w,action,0,log);
   check(count("damage")>0 && w.mechanics.at("packageState").at("entity/ally-1").at("last")=="ritual","ritual source");
   log.clear();
   rules->Resolve(w,{"ally-1",30660111,"enemy-1"},0,log);
   check(count("damage")>0 && !count("hitSkipped"),"legacy tag has no built-in effect");
   check(count("expired")==1,"holder expiry");
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
