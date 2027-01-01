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
 auto near=[](double a,double b){return std::abs(a-b)<1e-10;};
 Json stats={{"crit",100},{"critDmg",1300},{"technic",313}};
 CriticalStats::Prepare(stats);
 auto copy=stats;
 CriticalStats::Prepare(copy);
 check(!stats.contains("technic") && copy==stats,"prepare once");
 Attributes mods;
 mods.Add({{"crit",.11},{"critDamage",.15}});
 const auto base=CriticalStats::Panel(stats,mods,.03);
 check(near(base.chance,.24+313./3000) && near(base.multiplier,1.6065),"fractional technique");
 Attributes defense;
 defense.Add({{"critResist",.05},{"critDefense",.08}});
 auto strike=base.Against({{"recri",100},{"critDef",120}},defense,1.);
 check(near(strike.chance,base.chance+.85) && near(strike.Factor(.5),1.4065+.5*(strike.chance-1)),"target and overflow");
 auto& unit=catalog.characters.at("character.37");
 const auto raw=unit.stats;
 unit.definition["program"]={{"signals",Json::array({"roundStart"})},{"code",R"(
 for i=1,#ctx.units do local u=ctx.units[i]
   if u.id==ctx.owner then return {state={rate=u.crit,mult=u.critDamage}} end
 end
 )"}};
 for(int rank:{0,1,5,0}){
   auto plan=BuildWorldFromContent(catalog,"stage.test4",{"character.37"},Json{{"character.37",rank}});
   auto rules=CreateStage10805(plan,catalog);
   Events events;
   rules->Begin(plan.world,events);
   const auto& snapshot=plan.world.mechanics.at("packageState").at("entity/ally-1");
   std::cout<<rank<<" "<<snapshot.dump()<<std::endl;
   check(near(snapshot.at("rate").get<double>(),313./3000+.20+(rank?.20:0)) &&
         near(snapshot.at("mult").get<double>(),1.6065),"live entry profile");
   check(unit.stats==raw,"unchanged catalog");
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
