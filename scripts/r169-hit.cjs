// node scripts/r169-hit.cjs <local primary-tracks.json>
const fs=require('node:fs'),assert=require('node:assert/strict'),vm=require('node:vm');
const js=fs.readFileSync('app/web/js/app.js','utf8');
const data=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));
const emitted=[];
const ctx={state:{hudEntries:[]},spineStage:null,showLocalFloat(){},damageStyle(){},
  window:{dispatchEvent:e=>emitted.push(e.detail)},CustomEvent:class{constructor(_,o){this.detail=o.detail}}};
vm.runInNewContext(js.slice(js.indexOf('  function withPrimaryTrack'),js.indexOf('  async function playLocalEvents')),ctx);
for(const [skill,name] of Object.entries(data.skills)){
 const track=data.timelines[name];
 for(const amount of [0,1,23,17952,17953]){
   const parts=ctx.splitPrimary(amount,track);
   assert.equal(parts.reduce((a,b)=>a+b),amount);
   assert.ok(parts.every(x=>Number.isInteger(x)&&x>=0));
 }
}
for(const suffix of ['','_1','_2']){
 const skill={id:30860121,timeline:'luxi_308601_skill2'+suffix}, cast={actor:'a',skill:skill.id};
 const units=[0,1,2].map(i=>({entityId:'e'+i,currentHp:i?30000:5,maxHp:30000,shieldValue:10}));
 const rows=units.flatMap(({entityId},i)=>{
   const hit={type:'damage',recipient:entityId,kind:'primary',source:'a',attackPhase:'primary',phaseIndex:i+1,
      hitIndex:i+1,category:'reality',skill:skill.id,gross:17952+i,rawLoss:i?17942+i:5,rawAbsorbed:10,critical:i===1};
   return [hit,{...hit,kind:'segment',category:'genesis',gross:300,rawAbsorbed:0,rawLoss:i?300:0,critical:false}];
 });
 const before={battle:{entities:units}},after={battle:{entities:[{entityId:'e0',dead:true}]}};
 const ledger=ctx.timelineLedger(before,after,rows);
 const selected=ctx.withPrimaryTrack(skill,cast,rows,data);
 const impact=ledger.bind(selected,rows,cast);
 emitted.length=0;
 for(const node of selected.presentationEvents)impact(node,node.startMs);
 assert.equal(ledger.displayed.size,6);assert.equal(emitted.length,15);
 for(let i=0;i<3;i++){
   const hits=emitted.filter(e=>e.key==='e'+i);
   assert.deepEqual(hits.map(e=>e.ms),[1733,1900,2067,2233,2233]);
   assert.deepEqual(hits.map(e=>e.num),[4488,4488,4488,4488+i,300]);
   assert.equal(hits[4].category,'genesis');
   assert.ok(hits.slice(0,4).every(e=>e.critical===(i===1)));
   assert.equal(hits[4].shield,0);
   assert.equal(hits[4].hp,i?11758-i:0);
   assert.equal(hits[4].dead,!i);
 }
 for(const patch of [{attackPhase:'bounce'},{kind:'segment'},{category:'genesis'},{periodic:true}])
   assert.equal(ctx.withPrimaryTrack(skill,cast,[{...rows[0],...patch}],data),skill);
}
console.log('PASS',Object.keys(data.skills).length,'skills, integer totals, variants, shields, lethal and attached genesis');
// A real type-3 marker can also carry buff/behavior metadata. Never edit its parameters.
for(const [id,timeline] of Object.entries(data.skills)){
 const track=data.timelines[timeline], cast={actor:'a',skill:Number(id)};
 const markers=track.map(h=>({type:3,startMs:h.ms,params:['','','',h.ratio,'',h.last,'123','','1#2']}));
 const skill={id:Number(id),timeline,presentationEvents:markers};
 const hit={type:'damage',kind:'primary',category:'mental',attackPhase:'primary',source:'a',recipient:'b',skill:Number(id)};
 const snapshot=JSON.stringify(markers);
 assert.equal(ctx.withPrimaryTrack(skill,cast,[hit],data).primaryTrack,track);
 assert.equal(JSON.stringify(markers),snapshot);
 for(const index of [7,9,10,13,14]){
   markers[0].params[index]='1';
   assert.equal(ctx.withPrimaryTrack(skill,cast,[hit],data),skill);
   markers[0].params[index]='';
 }
}
console.log('PASS metadata isolation and special marker fallback');
for(const id of Object.keys(data.primaryExclusion||{})){
 const name=data.skills[id];
 const skill={id,timeline:name,presentationEvents:data.timelines[name].map(h=>({
   type:3,startMs:h.ms,params:['','','',h.ratio,'',h.last,'','','','','30006']}))};
 const cast={actor:'a',skill:id};
 const hit={type:'damage',kind:'primary',category:'reality',source:'a',recipient:'b',attackPhase:'primary',skill:id};
 assert.ok(ctx.withPrimaryTrack(skill,cast,[hit],data).primaryTrack);
 for(const patch of [{category:'genesis'},{kind:'extra'},{kind:'segment'},{attackPhase:'bounce'},{periodic:true}]){
   assert.equal(ctx.withPrimaryTrack(skill,cast,[{...hit,...patch}],data),skill);
 }
 skill.presentationEvents[0].params[10]='30007';
 assert.equal(ctx.withPrimaryTrack(skill,cast,[hit],data),skill);
}
