const fs=require("node:fs"), assert=require("node:assert/strict");
const js=fs.readFileSync("app/web/js/app.js","utf8");
const start=js.indexOf('      if (type === "unitExit")');
const body=js.slice(start,js.indexOf('      if (type === "replacement")',start));
const window=new EventTarget(),seen=[];
const local={generation:1};
window.addEventListener("battle:unit-exit",({detail})=>{
  assert.equal(detail.actor.key,"ally-1");
  detail.signal.addEventListener("abort",()=>seen.push("close"));
  detail.waitUntil(new Promise(done=>setTimeout(()=>{seen.push("fx");done();},20)));
});
const sample=new Function("window","state","local","dom","spineStage","localDelay",
  'return (async()=>{for(const event of [{actor:"ally-1"}]){const type="unitExit";'+body+'}})()');
sample(window,{local},local,{battleEffectLayer:{}},{actors:[{key:"ally-1"}]},
  n=>new Promise(done=>setTimeout(done,n))).then(()=>{
    assert.deepEqual(seen,["fx","close"]);console.log("exit presentation OK");
  });
