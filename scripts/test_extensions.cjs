const assert=require("node:assert/strict");
global.window=global;
let button, html;
global.document={
  querySelectorAll:()=>[],
  createElement:()=>({dataset:{}}),
  querySelector:()=>({appendChild:el=>{button=el;}})
};
require("../app/web/js/extensions.js");
const B=BattleExtensions;
const toggle={style:{}};
B.register("test",()=>({buttons:[toggle],consume:()=>assert.fail("disabled")}));
B.mount({extensions:[
  {id:"test",enabled:false},
  {id:"log",type:"observer",enabled:true,name:"log",subscribe:["cast"]}
]}, {esc:s=>s,openModal:(_,value)=>{html=value;}});
assert.equal(toggle.style.display,"none");
const state={matchId:"A",revision:1};
B.publish(state,[{type:"cast"},{type:"damage"}]);
B.publish(state,[{type:"cast"}]);
button.onclick();
assert.equal(html.match(/cast/g).length,1);
assert(!html.includes("damage"));
B.publish({matchId:"B",revision:0},[]);
button.onclick();
assert.equal(html,"<pre>[]</pre>");
console.log("Observer filters, disable, revision and match reset passed");
