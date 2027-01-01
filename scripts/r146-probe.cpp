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
 auto& caster=catalog.characters.at("character.3030");
 auto& ally=catalog.characters.at("character.3024");
 auto& third=catalog.characters.at("character.3125");
 for(auto* c:{&caster,&ally,&third}){
   c->definition["passives"]=Json::array();
   c->definition["battleRules"]=Json::array();
   c->definition.erase("program");
   for(auto key:{"crit","technic","addDmg","dropDmg","critDef","recri"}) c->stats[key]=0;
   c->stats["critDmg"]=1000;
 }
 ally.stats["attack"]=1500;
 third.stats["attack"]=500;
 caster.stats["attack"]=1000;
 caster.stats["crit"]=900;
 caster.stats["technic"]=300;
 caster.stats["critDmg"]=1400;
 caster.definition["battleRules"]=Json::parse(R"([
 {"on":"entry","op":"grant","buff":{"id":71,"group":71,"negative":false,"turns":0,"modifiers":{"crit":0.25,"critDamage":0.20}}}
 ])");
 caster.definition["program"]={{"signals",Json::array({"roundStart"})},{"code",R"(
 local a=ctx.units[1]
 local b=ctx.units[2]
 return {state={c=a.crit,d=a.critDamage,z=b.crit,y=b.critDamage}}
 )"}};
 auto start=[&](){return BuildWorldFromContent(catalog,"stage.test4",{"character.3030","character.3024","character.3125"});};
 auto trial=start();
 auto& enemy=catalog.characters.at(mechanics::Unit(trial.world,"enemy-1").characterId);
 enemy.stats["defense"]=110;enemy.stats["mdefense"]=230;
 enemy.stats["dropDmg"]=100;enemy.stats["critDef"]=0;
 ally.definition["battleRules"]=Json::parse(R"([
 {"on":"roundStart","op":"damage","basis":"attack","rate":0.5,"kind":"reality","target":"enemies","sourceSkill":101},
 {"on":"roundStart","op":"damage","basis":"attack","rate":0.5,"kind":"mental","target":"enemies","sourceSkill":102},
 {"on":"roundStart","op":"damage","basis":"attack","rate":0.5,"target":"enemies","sourceSkill":103},
 {"on":"roundStart","op":"damage","basis":"attack","rate":0.5,"kind":"mental","target":"enemies","sourceSkill":104,"independentCrit":true,"critChance":1}
 ])");
 ally.stats["critDmg"]=1500;
 auto plan=start();
 auto& w=plan.world;
 for(auto& u:w.battle.entities)u.career=0;
 auto rules=CreateStage10805(plan,catalog);
 Events events;rules->Begin(w,events);
 auto panel=w.mechanics.at("packageState").at("entity/ally-1");
 std::cout<<panel.dump()<<std::endl;
 check(std::abs(panel.at("c").get<double>()-1.25)<1e-8 && std::abs(panel.at("d").get<double>()-1.75)<1e-8 &&
       panel.at("z")==0 && panel.at("y")==1.5,"panel");
 int hits=0;
 for(auto& m:events)if(m.value("kind","")=="extra" && m.value("recipient","")=="enemy-1"){
   std::cout<<m.dump()<<std::endl;
   const double expected[]={576,468,750,702};
   check(hits<4 && std::abs(m.at("rawAmount").get<double>()-expected[hits])<1e-6,"damage");
   ++hits;
 }
 check(hits==4,"four");
 ally.definition["battleRules"]=Json::array();
 catalog.buffDefinitions["98001"]=Json::parse(R"({"id":98001,"group":98001,"stacking":"refresh","cap":8,"program":{"signals":["death","roundStart"],"code":"if ctx.signal=='death' then return {ops={{op='passBuff',group=98001}}} end return {ops={{op='damage',flat=11,rate=0,basis='attack'}}}"}})");
 for(int mode=0;mode<4;mode++){
    auto sample=start();auto engine=CreateStage10805(sample,catalog);auto& world=sample.world;
    Events log;engine->Begin(world,log);
    auto& lost=mechanics::Unit(world,"ally-1");
    auto apply=[&](std::string from,std::string to,int n){
      Json row={{"id",98001},{"definitionId",98001},{"group",98001},{"negative",true},{"turns",0},{"tags",Json::array({"special"})},
        {"stacking","refresh"},{"cap",8},{"snapshotAttack",n*100},{"modifiers",Json::object()}};
      mechanics::Buffs::Apply({world,log},{from,777,to},mechanics::Unit(world,to),row,n);
    };
    if(mode==1 || mode==2)apply(mode==1?"enemy-1":"enemy-2","ally-2",5);
    apply("enemy-1","ally-1",6);
    lost.dead=true;lost.currentHp=0;
    if(mode==3)for(auto& u:world.battle.entities)if(u.team=="ally")u.dead=true;
    engine->Depart(world,lost,log);
    int found=0;
    for(auto& m:world.mechanics.at("timed"))if(m.value("definitionId",0)==98001 && m.at("target")=="ally-2"){
       ++found;
       if(m.at("source")=="enemy-1") check(m.at("layers")== (mode==1?8:6) && m.at("snapshotAttack")==600,"snapshot");
    }
    for(auto& m:log)if(m.value("type","")=="buffError")throw std::runtime_error(m.dump());
    check(found==(mode==3?0:mode==2?2:1),"transfer");
    if(mode==1){
       ++world.battle.round;log.clear();engine->Begin(world,log);
       int ticks=0;
       for(auto& m:log)if(m.value("type","")=="damage" && m.value("recipient","")=="ally-2")++ticks;
       check(ticks==1,"single tick");
    }
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
