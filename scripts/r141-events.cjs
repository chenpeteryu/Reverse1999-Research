const fs=require("node:fs"), assert=require("node:assert/strict");
const src=fs.readFileSync("app/web/js/app.js","utf8");
const state={local:{generation:1}}, window={}, spineStage=null;
const calls=[],floats=[],stats=[];
const localActionForEvent=()=>null,localDelay=()=>{}, recordLocalEvent=e=>stats.push(e), localLog=()=>{},
  localEntityForEvent=()=>({characterId:"fixture"}), characterById=()=>({skills:[{id:1},{id:2}]}),
  playSkillEffect=()=>{},playLocalAction=(old,next,who,id)=>calls.push(id),
  showLocalFloat=id=>floats.push(id), damageStyle=()=>"";
const play=eval("("+src.slice(src.indexOf("async function playLocalEvents("),src.indexOf("  function scheduleLocalStep(")).trim()+")");
(async()=>{
 const cast={type:"cast",actor:"a",target:"b",skill:2};
 const hit={type:"damage",source:"a",recipient:"b",skill:2,gross:3};
 await play([cast,hit]);
 await play([{...hit,periodic:true,recipient:"a"},{...hit,kind:"periodic",skill:1},
   {...hit,periodic:true,recipient:"c"},{...hit,category:"periodic",type:"healing"}]);
 assert.deepEqual(calls,[2]);
 await play([hit,hit]);
 await play([{...cast,skill:1,extraAction:true},{...hit,skill:1}]);
 assert.deepEqual(calls,[2,2,1]);
 assert.equal(floats.length,8);
 assert.equal(stats.length,10);
 console.log("periodic, fallback, follow-up, statistics and floats passed");
})().catch(e=>{console.error(e);process.exitCode=1});
