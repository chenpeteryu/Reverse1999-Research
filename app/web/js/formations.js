window.createFormations = ({send,characterById,showToast,snapshot,restore}) => {
  const el = id => document.getElementById("team-"+id);
  let teams = [], busy = false, valid = false;
  function request(type,fields={}) {
    if (busy) return;
    busy = true;
    el("status").textContent=type==="formation_save"?"正在保存…":"正在读取…";
    el("form").querySelector("button").disabled=true;
    if (!send({protocol:1,type,...fields})) busy=false;
  }
  function refresh() {request("formation_list");}
  function members(slots) {
    return slots.map((s,i)=>s ? (i+1)+" · "+(characterById(s.id)?.name || s.id)+" 塑"+s.portray : (i+1)+" · 空").join("　");
  }
  function save(name,previous) {
    const slots=snapshot();
    if (!valid || busy) return;
    if (!name || !slots.some(Boolean)) {
      el("status").textContent="请先选择角色并填写编队名称。";
      return;
    }
    request("formation_save",{team:{name,slots},...(previous?{previous}:{})});
  }
  function render() {
    el("current").textContent=members(snapshot());
    el("list").replaceChildren();
    if (valid && !teams.length) el("list").textContent="还没有保存的编队。";
    for (const team of [...teams].reverse()) {
      const row=document.createElement("article");
      const info=document.createElement("div");
      const title=document.createElement("strong");
      title.textContent=team.name;
      const reason=team.slots.some((s,i)=>s && i>=snapshot().length) ? "当前关卡站位不足" :
        team.slots.some(s=>s && (!characterById(s.id) || characterById(s.id).battleLogicStatus==="catalog-only")) ?
        "部分角色未加载或不可上阵" : "";
      const detail=document.createElement("small");
      detail.textContent=members(team.slots)+(reason?" · "+reason:"");
      info.append(title,detail);
      const load=document.createElement("button");
      load.textContent="读取";
      load.disabled=!!reason;
      load.onclick=()=>{
        if (busy) return;
        restore(team.slots);
        el("dialog").close();
        showToast("已读取 "+team.name);
      };
      const overwrite=document.createElement("button");
      overwrite.textContent="覆盖";
      overwrite.onclick=()=>{
        if (overwrite.dataset.armed) save(team.name,team);
        else {
          overwrite.dataset.armed="1";
          overwrite.textContent="确认覆盖";
          setTimeout(()=>{delete overwrite.dataset.armed;overwrite.textContent="覆盖";},4000);
        }
      };
      row.append(info,load,overwrite);
      el("list").append(row);
    }
  }
  function receive(msg) {
    busy=false;
    valid=msg.ok;
    teams=msg.teams || [];
    el("form").querySelector("button").disabled=!valid;
    el("status").textContent=msg.error || (msg.saved ? "已保存 "+msg.saved : "共 "+teams.length+" 个编队");
    if (msg.saved) el("name").value="";
    el("library").textContent="保存 / 读取编队"+(teams.length?" · "+teams.length:"");
    render();
  }
  el("library").onclick=()=>{render();el("dialog").showModal();refresh();};
  el("refresh").onclick=refresh;
  el("close").onclick=()=>el("dialog").close();
  el("form").onsubmit=e=>{e.preventDefault();save(el("name").value.trim());};
  return {refresh,receive};
};
