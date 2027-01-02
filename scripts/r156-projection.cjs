const assert=require('node:assert/strict');
const hooks={};
global.window={BattlePresentation:{register:(id,fn)=>hooks[id]=fn}};
require('../app/web/js/projection.js');
const api=window.BattleProjection;
const ev={type:57,params:['78|81','mock/ref','1','handle','1,2,0'],durationMs:390};
const c={cameraFile:'fixture',skills:[{id:1},{id:3,presentationEvents:[ev]}]};
const json={format:'world-camera-v1',tracks:{},routing:{
 choices:{1:[2,3]},skills:{2:'choice2',4:'follow'},timelines:{choice2:{presentationEvents:[{type:9,params:['wave']}]},follow:{presentationEvents:[]}},
 rules:[{event:'ADDUSECARD',skills:[9],ranges:[[1,1],[2,4]],timelines:['choice2','follow']}],buffActs:{123:[78]}
},eventAssets:{'mock/ref':'sprite'},vfxOrthoSize:{sprite:2}};
global.fetch=async()=>({ok:true,json:async()=>json});
(async()=>{
 await api.load(c);
 assert.equal(api.resolve(c,1,0),null);assert.equal(api.resolve(c,1,4),null);
 assert.equal(api.resolve(c,1,2).timeline,'choice2');assert.equal(api.resolve(c,4).timeline,'follow');
 const effects=[{effectType:5,buffId:123,targetId:'p'},{type:'buff_update',buffActIds:[81],target:'p'},
 {effectType:6,buff:{buffId:123},recipient:'q'},{type:'status',mark:{id:123,target:'r'}},
 {type:'damage',target:'s',buffId:123},{type:'buffAdd',target:'other',buffId:567}];
 assert.deepEqual(api.buffTargets(c,ev,effects),['p','q','r']);
 const fx=api.buffFx(ev);assert.equal(fx.assetId,'sprite');assert.equal(fx.durationMs,390);
 assert.deepEqual(api.calibration(fx).binding,{space:'bone',bone:'handle',dx:1,dy:2});
 assert.equal(api.feedback(c,[{effectType:215,effectNum1:9},{type:'addUseCard',skillId:9}])[0].timeline,'follow');
 assert.equal(api.feedback(c,[{type:'cardCreated',skillId:9}]).length,0);
 let attachment='before';
 const slot={data:{index:0},getAttachment:()=>attachment,setAttachment:v=>{attachment=v;slot.deform.length=0},deform:[.1,.8]};
 const actor={skeleton:{findSlot:()=>slot,getAttachment:(_,v)=>v},entityMotion:{profiles:{8:{attachments:{hat:'alternate'}}},values:{variantID:8,m_Enabled:1}}};
 const undo=api.applyMaterials(actor,{});assert.equal(attachment,'alternate');undo();assert.equal(attachment,'before');assert.deepEqual(slot.deform,[.1,.8]);
 actor.entityMotion.values.m_Enabled=0;api.applyMaterials(actor,{});assert.equal(attachment,'before');
 console.log('PASS Choice, hidden lookup, Type57 match/dedupe/mount, count ranges, material slot restoration');
})().catch(e=>{console.error(e);process.exitCode=1})
