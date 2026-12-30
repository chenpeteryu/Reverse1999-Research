// Synthetic clock, no game resources required.
const assert = require("node:assert/strict");
global.window = global;
const canvas = {style:{transform:""}};
global.document = {getElementById:()=>canvas};
let next;
global.requestAnimationFrame = f => { next=f; return 1; };
global.cancelAnimationFrame = () => { next=null; };
require("../app/web/js/presentation.js");
const actor = {key:"a"}, enemy = {key:"b"};
const stage = {actors:[actor,enemy], playOneShot:()=>{stage.count++;},count:0};
const hud = stage.actors.map(a => ({entityId:a.key,element:{
  style:{visibility:""},classList:{contains:()=>a===actor}
}}));
const backdrop = {style:{visibility:"",transform:""}};
const event = (type,startMs,durationMs,...params)=>({type,startMs,durationMs,params});
const skill = {presentationEvents:[
  event(20,0,5000,"0"),event(9,1000,2000,"action"),
  event(13,0,2000,"2","0","0"),event(21,1000,1000,"-1","50"),
  event(26,1000,2000),event(30,1000,2000)
]};
let epoch, exits=0;
const unregister=BattlePresentation.register(30,({camera,position})=>({
  sample(ms){camera(0,0,1+ms/1000);position("a",.2,.6,.3);},
  exit(){exits++;}
}));
const ctx={stage,hud,skill,caster:"a",defenders:new Set(),backdrop,cast:t=>{epoch=t;}};
BattlePresentation.play(ctx);
assert.equal(stage.count,0);
assert.equal(enemy.shotAlpha,0);
next(epoch+500);
assert.equal(stage.count,1);
assert.equal(actor.shotPlacement.x,.2);
assert.equal(enemy.shotOrder,50);
assert.equal(backdrop.style.visibility,"hidden");
assert.match(canvas.style.transform,/scale\(1\.5\)/);
next(epoch+2100);
assert.equal(backdrop.style.visibility,"");
assert.equal(exits,1);
next(epoch+4100);
assert.equal(BattlePresentation.playing(),false);
BattlePresentation.play(ctx);
next(epoch+1);
BattlePresentation.cancel();
assert.equal(exits,2);
assert.equal(hud[0].element.style.visibility,"");
assert.equal(canvas.style.transform,"");
assert.equal(actor.shotPlacement,undefined);
assert.equal(enemy.shotAlpha,undefined);
assert.equal(next,null);
unregister();
console.log("Presentation clock, adapters and cleanup passed.");
