const assert = require("node:assert/strict");
global.window={BattlePresentation:{register(){}}};
require("../app/web/js/projection.js");
const api=window.BattleProjection;
const bone={worldX:30,worldY:50};
const actor={bounds:{centerX:10,centerY:50,height:100},skeleton:{findBone:n=>n==="tip"?bone:null}};
const shot={x:.5,baseline:.8,height:.4};
const tip={space:"bone",bone:"tip"};
const attach=b=>api.attachment(b,actor,shot,2);
assert.equal(attach(tip).x,.54);
actor.flipX=true;
bone.worldX=-30;
assert.equal(attach(tip).x,.46);
bone.worldY=75;
assert.ok(Math.abs(attach(tip).y-.5)<1e-8);
assert.equal(attach({...tip,bone:"missing"}),null);
assert.deepEqual(attach({space:"root"}),{x:.5,y:.8});
assert.deepEqual(api.attachment({space:"screen",x:.2,y:.3}),{x:.2,y:.3});
const allyA={key:"ally-1",placement:{x:.60,baseline:.66,height:.27}};
const allyB={key:"ally-2",placement:{x:.90,baseline:.68,height:.31}};
const enemyA={key:"enemy-1",placement:{x:.18,baseline:.66,height:.27}};
const extra={key:"ally-1/extra/0",placement:{x:.60,baseline:.66,height:.27}};
const stage={actors:[allyA,allyB,enemyA,extra],field:new Map([
  [allyA.key,{team:"ally",placement:allyA.placement}],
  [allyB.key,{team:"ally",placement:allyB.placement}],
  [enemyA.key,{team:"enemy",placement:enemyA.placement}]
])};
const ownSide=api.attachment({space:"side",side:"caster"},allyA,null,2,stage,"ally-1");
assert.ok(Math.abs(ownSide.x-.75)<1e-9);
assert.ok(Math.abs(ownSide.y-.67)<1e-9);
assert.ok(Math.abs(ownSide.height-.29)<1e-9);
const otherSide=api.attachment({space:"side",side:"opposite"},allyA,null,2,stage,"ally-1");
assert.ok(Math.abs(otherSide.x-.18)<1e-9);
// All rigs cross the centre. Team membership must follow entity IDs.
allyA.shotPlacement={...allyA.placement,x:.10};
enemyA.shotPlacement={...enemyA.placement,x:.95};
extra.placement.x=0;
const side=(key,which)=>api.attachment({space:"side",side:which},null,null,2,stage,key);
assert.equal(side(allyA.key,"caster").x,.5);
assert.equal(side(enemyA.key,"opposite").x,.5);
assert.equal(side(allyA.key,"opposite").x,.95);
assert.equal(side(extra.key,"caster"),null);
stage.field.delete(allyB.key);
stage.field.set("opaque",{team:"ally",placement:{x:.3,baseline:.66,height:.27}});
assert.equal(side(allyA.key,"caster").x,.2);
assert.equal(side("opaque","opposite").x,.95);
const fx={assetId:"sample"};
global.fetch=async()=>({ok:true,json:async()=>({format:"world-camera-v1",tracks:{},vfxBindings:{sample:tip}})});
api.load({cameraFile:"camera.json",skills:[{effectAssets:[fx]}]}).then(()=>{
  assert.deepEqual(api.calibration(fx).binding,tip);
  console.log("VFX binding checks passed");
}).catch(error=>{console.error(error);process.exitCode=1});
