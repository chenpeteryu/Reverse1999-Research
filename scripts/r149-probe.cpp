#include "re1999/stage10805.hpp"
#include "re1999/engine.hpp"
#include "re1999/local_rules.hpp"
#include "re1999/mechanics/recipes.hpp"
#include "re1999/combat_math.hpp"
#include <iostream>
using namespace re1999::battle::local;
using re1999::Json;
void check(bool b,const char* name){if(!b) throw std::runtime_error(name); std::cout<<name<<" OK\n";}
int main() try {
 re1999::Engine e; re1999::Diagnostics diag;
 if(!e.Load("../Reverse1999-App",diag)){std::cerr<<diag.ToJson().dump();return 2;}
 auto catalog=e.Content();
 int failed=0;
 for(const auto& [id,u]:catalog.characters){
   if(u.team!="ally") continue;
   std::cout<<id<<" "<<u.battleLogicStatus<<" "<<u.skills.size();
   if(u.battleLogicStatus=="catalog-only"){
     const auto single=BuildWorldFromContent(catalog,"stage.test4",{id});
     const auto mixed=BuildWorldFromContent(catalog,"stage.test4",{"character.37",id});
     if(single.ok || mixed.ok || single.code!="PARTY_MEMBER_UNAVAILABLE" ||
        mixed.code!="PARTY_MEMBER_UNAVAILABLE") ++failed;
     else std::cout<<" blocked";
   }else try{
     auto plan=BuildWorldFromContent(catalog,"stage.test4",{id});
     auto rules=CreateStage10805(plan,catalog);
     if(!rules) throw std::runtime_error("no rules");
     Events events;
     rules->Begin(plan.world,events);
     std::cout<<" ready";
   }catch(const std::exception& err){std::cout<<" failed "<<err.what();++failed;}
   std::cout<<std::endl;
 }
 return failed?1:0;
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
