const assert=require("node:assert/strict");
global.window={};
global.document={getElementById:()=>null,createElement:()=>({style:{},remove(){}})};
global.requestAnimationFrame=fn=>setTimeout(()=>fn(performance.now()),2);
global.cancelAnimationFrame=clearTimeout;
require("../app/web/js/presentation.js");
const api=window.BattlePresentation;
const ctx={stage:{actors:[]},layer:{style:{},append(){},querySelectorAll:()=>[]},cast(){},
 skill:{presentationEvents:[{type:54,startMs:0,durationMs:1,params:["341"]}]},
 step:{events:[{}],actEffect:[{effectType:341}]}};
let host,item,release,accept=false;
const calls=[];
const remove=api.registerOperation({
 prepare:s=>s,
 mount(root,t,s,h){
   host=h;item={effect:s.actEffect[0],index:1};
   return {abort(){calls.push("abort")},skip(){calls.push("skip");h.accept(item);h.finish({})}};
 },
 schedule(){if(!accept)return false;calls.push("child");return new Promise(r=>release=r)},
 finish(){calls.push("finish")}
});
(async()=>{
 const done=api.play(ctx);
 assert.equal(host.accept(item),false);
 accept=true;
 assert.equal(host.accept(item),true);
 assert.equal(host.accept(item),false);
 host.finish({});host.finish({});
 await new Promise(r=>setTimeout(r,12));
 assert.deepEqual(calls,["child"]);assert(api.playing());
 release();assert(await done);assert.deepEqual(calls,["child","finish"]);
 const skip=api.play(ctx);api.skip();assert.equal(await skip,false);
 const exit=api.play(ctx);api.cancel();assert.equal(await exit,false);
 assert.deepEqual(calls,["child","finish","skip","abort","abort"]);
 assert(await api.play({...ctx,step:{events:[],actEffect:[]}}));remove();
 console.log("PASS pause, reject, retry, dedupe, drain, resume, skip, abort, fallback");
})().catch(e=>{console.error(e);process.exitCode=1});
