const assert=require("node:assert/strict");
global.window=global;
let begin;
global.BattlePresentation={register(type,fn){assert.equal(type,30);begin=fn;}};
require("../app/web/js/projection.js");
const matrix=[1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,1,0];
const {project,validate,load,has}=BattleProjection;
assert.deepEqual(project(matrix,[1,0,2],1,2),[.625,.5]);
assert.equal(project(matrix,[1,0,-1],1,1),null);
const frame=(ms,x)=>({ms,matrix,points:{caster:[x,0,2,1],target:[0,0,-1,1]}});
const track={aspect:1,frames:[frame(0,0),frame(1000,1)]};
assert.throws(()=>validate(track,999));
assert.throws(()=>validate({...track,frames:[frame(0,0),frame(0,1),frame(1000,1)]},1000));
const event={type:30,params:["sample"],durationMs:1000};
global.fetch=async()=>({ok:true,json:async()=>({format:"world-camera-v1",tracks:{sample:track}})});
(async()=>{
  assert.equal(has(event),false);
  await load({cameraFile:"sample",skills:[{presentationEvents:[event]}]});
  const actors=[{key:"one"},{key:"two"}];
  const handler=begin({event,stage:{actors,width:800,height:800},caster:"one",target:"two",
    defenders:new Set(),position:(key,...values)=>{actors.find(a=>a.key===key).shotPlacement=values;}});
  handler.sample(500);
  assert.deepEqual(actors[0].shotPlacement,[.625,.5,.25]);
  assert.equal(actors[1].shotClipped,true);
  handler.exit();
  assert.deepEqual(actors,[{key:"one"},{key:"two"}]);
  console.log("Projection, clip, track binding and cleanup passed.");
})().catch(error=>{console.error(error);process.exitCode=1;});
