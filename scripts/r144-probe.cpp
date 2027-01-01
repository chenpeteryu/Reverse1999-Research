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
 auto& hero=catalog.characters.at("character.3030");
 auto& def=hero.definition;
 def["passives"]=Json::array();
 auto skill=hero.skills.front();
 skill.group="alternate";skill.id=99880011;skill.rank=1;
 skill.raw=Json::parse(R"({"id":99880011,"group":"alternate","rank":1,"effect":{"damageType":"mental","damageRate":1000,"targetLimit":1,"logicTarget":"1"}})");
 skill.raw["effect"]["logicTarget"]="202";
 skill.raw["circle"]=10002;
 hero.skills.push_back(skill);
 def["gauge"]=Json::parse(R"({"limit":12,"ritualLike":[99880011]})");
 auto& partner=catalog.characters.at("character.3024").definition;
 auto start=[&](){return BuildWorldFromContent(catalog,"stage.test4",{"character.3030","character.3024","character.3125"});};
 hero.skills.back().raw["targeting"]={{"mode","bounce"},{"count",3}};
 hero.skills.back().raw.erase("circle");
 partner["battleRules"]=Json::array();
 catalog.characters.at("character.3024").stats["attack"]=1234;
 partner["passives"]=Json::array();
 partner["program"]={{"signals",Json::array({"allyBeforeAction","allyAction","allyHit"})},{"code",R"(
 if ctx.actor~="ally-1" then return end
 state[ctx.signal]=(state[ctx.signal] or 0)+1
 if ctx.signal=="allyHit" then
   state[ctx.attackPhase]=(state[ctx.attackPhase] or 0)+1
   state.first=ctx.attackPrimary
   state.last=ctx.target
   return {state=state,ops={{op="damage",target="target",basis="attack",rate=0.1,sourceSkill=99880111}}}
 end
 if ctx.signal=="allyAction" then state.n=#ctx.attackTargets state.hits=ctx.hitCount end
 return {state=state}
 )"}};
 {
   auto world=start().world;
   auto& entities=world.battle.entities;
   auto& owner=entities.at(0);
   auto& partnerUnit=entities.at(1);
   auto& replacement=entities.at(2);
   mechanics::Recipes rules;
   rules.Bind(owner.characterId,Json::parse(R"([{"on":"cast","op":"lock","skill":99880011,"scope":"contractPair"}])"),{});
   world.mechanics["contracts"][partnerUnit.entityId]=owner.entityId;
   auto preview=world;
   rules.ProjectLocks(preview,owner,{owner.entityId,99880011});
   check(rules.Locked(preview,partnerUnit.entityId) && rules.Locked(preview,owner.entityId) &&
         !rules.Locked(preview,replacement.entityId) && !rules.Locked(world,owner.entityId),"preview rollback");
   rules.ProjectLocks(world,owner,{owner.entityId,99880011},false);
   partnerUnit.dead=true;
   partnerUnit.inList=false;
   replacement.position=partnerUnit.position;
   check(!rules.Locked(world,replacement.entityId),"replacement unlocked");
   ++world.battle.round;
   check(!rules.Locked(world,owner.entityId) && !rules.Locked(world,partnerUnit.entityId),"next round");
   rules.ProjectLocks(world,owner,{owner.entityId,99880011});
   check(!rules.Locked(world,partnerUnit.entityId),"inactive contract");
 }
 bool terminalOnly=false;
 for(int count:{3,6,24,27,30})for(int enemies:{1,3})for(int seed=129;seed<(count==3?133:130);++seed){
   def["battleRules"]=Json::parse(R"([
    {"on":"roundStart","op":"react","cast":99880011},
    {"on":"cast","op":"scaleHit","part":"primary","formula":{"selfMaxHp":0.25},"rate":1,"skill":99880011},
    {"on":"afterAction","op":"heal","basis":"maxHp","rate":0.05,"skill":99880011}
   ])");
   def["program"]={{"signals",Json::array({"cast"})},{"code",std::string(R"(
     if ctx.skill~=99880011 then return end
     local n=)")+std::to_string(count)+R"(
     return {ops={{op="segment",kind="reality",segmentId="finish",formula={selfMaxHp=0.5},rate=1,finishAll=true,bounceCount=n}}}
   )"}};
   auto sample=start();
   auto rules=CreateStage10805(sample,catalog);
   if(enemies==1) for(auto& u:sample.world.battle.entities) if(u.team=="enemy" && u.entityId!="enemy-1")u.inList=false;
   const bool lethal=seed==132;
   if(lethal) for(auto& u:sample.world.battle.entities) if(u.team=="enemy")u.currentHp=1;
   Session match(sample.world,seed);
   auto begin=match.Advance(*rules,0);
   if(!begin.ok)throw std::runtime_error(begin.error);
   auto result=match.Advance(*rules,1);
   if(!result.ok)throw std::runtime_error(result.error);
   Session replay(sample.world,seed);
   check(replay.Advance(*rules,0).ok && replay.Advance(*rules,1).events==result.events,"replay");
   int extra=0;
   std::set<std::string> early;
   int primary=0,last=0,heal=0,cast=0;
   std::set<std::string> recipients;
   for(auto& m:result.events){
     if(m.value("type","")=="cast")++cast;
     if(m.value("type","")=="healing")++heal;
     if(m.value("type","")!="damage")continue;
     if(m.value("kind","")=="primary"){if(last)throw std::runtime_error("bad order");++primary;early.insert(m.at("recipient").get<std::string>());}
     if(m.value("source","")=="ally-2"){++extra;
       if(m.at("skill")!=99880111 || m.at("kind")!="extra" ||
          std::abs(m.at("calculation").at("attack").get<double>()-123.4)>1e-6)throw std::runtime_error("owner panel");}
     if(m.value("kind","")=="segment"){++last;recipients.insert(m.at("recipient").get<std::string>());}
   }
   std::cout<<count<<"/"<<enemies<<" observed "<<primary<<","<<last<<","<<cast<<","<<heal<<std::endl;
   const auto& data=match.State().world.mechanics;
   std::cout<<data.value("scriptFaults",Json{}).dump()<<" extra "<<extra<<std::endl;
   const auto& calls=data.at("packageState").at("entity/ally-2");
   std::cout<<calls.dump()<<std::endl;
   check(calls.at("allyBeforeAction")==1 && calls.at("allyAction")==1 && calls.at("allyHit")==primary+last &&
         calls.at("hits")==primary+last && calls.at("n")==enemies && calls.at("bounce")==primary &&
         calls.value("finishAll",0)==last,"listeners");
   check(cast==1 && heal==1,"once");
   if(lethal)check(primary==enemies && early.size()==enemies && last==0,"death");
   else {
     terminalOnly|=early.size()<recipients.size();
     check(primary==count && last==enemies && recipients.size()==enemies && extra==primary+last,"queue phases");
   }
 }
 check(terminalOnly,"terminal-only target");
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
