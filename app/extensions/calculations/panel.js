window.BattleExtensions.register("calculations", ({state,dom,send,localLog,refreshLocalChrome,reportState,selectedStage,esc,openModal}) => {
  let records=[];
  function showCalculations() {
    const dialog = document.getElementById("calculation-detail");
    const list = dialog.querySelector(".calc-list");
    const names = {attack:"攻击", defense:"有效防御", attackTerm:"攻防项", attackFloor:"触发攻击下限（10%）", base:"基础量", rate:"倍率", bonus:"创伤区",
      defenseDown:"降防比例", penetration:"穿透比例", power:"威力", restraint:"克制", critical:"暴击", periodic:"持续", final:"最终",
      healing:"治疗", shield:"护盾", received:"接收", amount:"结果"};
    const history = records;
    list.replaceChildren();
    if (!history.length) list.textContent = "尚无结算记录";
    for (const event of history.slice().reverse()) {
      const row = document.createElement("article");
      const title = document.createElement("strong");
      const kind = event.type === "status" ? "护盾" : event.type === "healing" ? "治疗" :
        event.category === "genesis" ? "本源" : event.category === "mental" ? "精神" : "现实";
      title.textContent = [event.source ?? event.mark?.source, "→", event.recipient ?? event.mark?.target,
        kind, event.critical ? "暴击" : "", event.advantage ? "克制" : ""].join(" ");
      row.append(title);
      for (const [key, value] of Object.entries(event.calculation)) {
        const item = document.createElement("span");
        const scale = !["base","attack","attackTerm","attackFloor","defense","defenseDown","penetration","amount"].includes(key);
        item.textContent = (names[key] || key) + (scale ? " ×" : " ") + Number(value.toFixed(4));
        item.title = String(value);
        row.append(item);
      }
      list.append(row);
    }
    list.scrollTop = 0;
    dialog.showModal();
  }

  return {
    buttons:["btn-calculations","btn-result-calculations"].map(id=>document.getElementById(id)),
    show:showCalculations,reset:()=>{records=[];},
    consume:({events})=>{records=records.concat(events.filter(e=>e.calculation)).slice(-120);}
  };
});
