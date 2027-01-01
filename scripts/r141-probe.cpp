#include "re1999/stage10805.hpp"
#include "re1999/engine.hpp"
#include "re1999/local_rules.hpp"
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
 def["gauge"]=Json::parse(R"({"adjustments":[{"when":{"status":{"group":771}},"blockGain":true}]})");
 auto skill=hero.skills.front();
 skill.group="alternate";skill.id=99880011;skill.rank=1;
 skill.raw=Json::parse(R"({"id":99880011,"group":"alternate","rank":1,"effect":{"damageType":"mental","damageRate":1000,"targetLimit":1,"logicTarget":"1"}})");
 hero.skills.push_back(skill);
 def["battleRules"]=Json::parse(R"([
 {"on":"entry","op":"layerLimit","resource":"halo","bonus":10,"target":"enemies"},
 {"on":"beforeSelect","op":"replay","count":2},
 {"on":"beforeSelect","op":"choice","key":"a","total":2,"targets":"enemy","cost":{"resource":"points","amount":1},"options":[{"id":"red","limit":2},{"id":"blue","limit":1}]},
 {"on":"choiceConfirmed","op":"react","cast":99880011,"priority":"lowestHp"},
 {"on":"choiceConfirmed","op":"grant","target":"team","snapshot":{"maxHpFlat":{"basis":"maxHp","rate":0.2}},"buff":{"id":771,"group":771,"turns":2,"negative":false,"modifiers":{"maxHpFlat":0}}},
 {"on":"choiceConfirmed","op":"hpLoss","target":"team","basis":"maxHp","rate":4,"sourceMaxRatio":2,"floorRatio":0.5},
 {"on":"choiceConfirmed","op":"halo","target":"enemies","layers":3,"excludePrimary":true,"allowAtThreshold":true},
 {"on":"choiceConfirmed","op":"create","card":99880011,"ignoreHandLimit":true,"freeAP":true}
 ])");
 def["program"]={{"signals",Json::array({"activeLoss","beforeSelect"})},{"code",R"(
 if ctx.signal=="activeLoss" then return {state={seen=ctx.loss.eventId}} end
 return {payment={resource="pay",amount=1},state={paid=true}}
 )"}};
 auto start=[&](){return BuildWorldFromContent(catalog,"stage.test4",{"character.3030","character.3024"});};
 auto plan=start();
 auto r=CreateStage10805(plan,catalog);
 check(bool(r),"stage");
 auto& w=plan.world;auto& d=w.mechanics;Events events;
 r->Begin(w,events);
 for(auto& item:events) if(item.value("type","")=="packageError")std::cout<<item.dump()<<std::endl;
 for(auto& card:w.battle.hand) if(card.skillId==99880011) throw std::runtime_error("hidden draw");
 check(d["layerLimits"]["enemy-2"]["halo"]==40,"per enemy cap");
 check(d["payments"]["entity/ally-1"]["ok"]==false && !d["packageState"].contains("entity/ally-1"),"insufficient payment");
 auto& a=*std::find_if(w.battle.entities.begin(),w.battle.entities.end(),[](auto& u){return u.entityId=="ally-1";});
 auto& b=*std::find_if(w.battle.entities.begin(),w.battle.entities.end(),[](auto& u){return u.entityId=="ally-2";});
 auto base=a.maxHp,other=b.maxHp;
 d["charges"]["ally"]["points"]=1;
 for(auto id:{"enemy-1","enemy-2","enemy-3"}) d["halo"][id]={{"layers",20},{"source","ally-2"},{"attack",100},{"skill",100}};
 auto request=Json::parse(R"({"choice":"ally-1/a","target":"enemy-1","counts":{"red":0,"blue":2}})");
 bool rejected=false;
 try{r->Tune(w,request,events);}catch(...){rejected=true;}
 check(rejected && d["charges"]["ally"]["points"]==1,"invalid selection");
 request["counts"]={{"red",1},{"blue",1}};
 events.clear();
 r->Tune(w,request,events);
 check(d["charges"]["ally"]["points"]==0 && !d["choices"].contains("ally-1/a"),"choice payment");
 auto duplicate=request; bool used=false;
 try{r->Tune(w,duplicate,events);}catch(...){used=true;}
 check(used && d["charges"]["ally"]["points"]==0,"duplicate choice");
 check(w.reactions.size()==1 && w.reactions[0].payload.value("extraAction",false),"hidden extra");
 check(w.nextHand.back().ignoreHandLimit && !w.nextHand.back().extraInfos.empty(),"exempt free card");
 check(d["halo"]["enemy-1"]["layers"]==20 && d["halo"]["enemy-2"]["layers"]==23 && d["halo"]["enemy-3"]["layers"]==23,"exclude primary");
 check(a.maxHp==base+base/5 && b.maxHp==other+base/5,"snapshot");
 check(d.value("lossSerial",0)==2 && d["packageState"]["entity/ally-1"]["seen"]==1,"loss event");
 check(std::abs(a.currentHp-a.maxHp*.5)<=1,"loss floor");
 w.reactions.clear();
 int ordinary=0;
 for(auto& card:w.battle.hand) if(card.uid==a.entityId){ordinary=card.skillId;break;}
 check(ordinary!=0,"ordinary");
 Action act{a.entityId,ordinary,"enemy-1"};
 act.played=re1999::battle::CardState{a.entityId,ordinary};
 a.exPoint=0;
 r->Resolve(w,act,0,events);
 check(a.exPoint==0,"gain blocked");
 d["timed"]=Json::array();
 r->Resolve(w,act,0,events);
 check(a.exPoint==1 && a.maxHp==base,"gain restored");
 d["charges"]["ally"]["pay"]=1;
 r->End(w,events);++w.battle.round;r->Begin(w,events);
 check(d["charges"]["ally"]["pay"]==0 && d["packageState"]["entity/ally-1"]["paid"]==true,"lua payment");
 auto dead=w;
 for (auto& u:dead.battle.entities) if(u.entityId=="ally-1") u.dead=true;
 check(r->Plan(dead,Json::array()).actions.empty(),"dead replay skipped");
 auto trial=w;
 auto draft=r->Plan(trial,Json::array());
 check(draft.actions.size()==2 && draft.actions[0].payload.value("replayed",false) && d.contains("openingReplay"),"replay preview");
 auto before=a.exPoint;
 r->Resolve(w,draft.actions.front(),0,events);
 check(before==a.exPoint,"replay no gain");
 for(int bonus:{5,10}) {
   def["battleRules"][0]["bonus"]=bonus;
   auto sample=start();
   auto rules=CreateStage10805(sample,catalog);
   Events out;
   rules->Begin(sample.world,out);
   check(sample.world.mechanics["layerLimits"]["enemy-1"]["halo"]==30+bonus,"per-unit cap 35/40");
 }
 for(auto field:{"floorRatio","sourceMaxRatio","cast"}){
    auto& rows=def["battleRules"];
    auto saved=rows;
    if(std::string(field)=="cast") rows[3][field]=7654321;
    else rows[5][field]=std::string(field)=="floorRatio"?2:-1;
    bool denied=false;
    try{auto test=start();denied=!CreateStage10805(test,catalog);}catch(...){denied=true;}
    check(denied,field);rows=saved;
 }
} catch(const std::exception& ex){std::cerr<<ex.what();return 1;}
