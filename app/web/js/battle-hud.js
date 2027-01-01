// Declarative HUD. Combat state is owned by the engine.
window.BattleHud=(()=>{
  const el=(tag,cls,text)=>{
    const node=document.createElement(tag);
    node.className=cls;
    if(text!=null) node.textContent=text;
    return node;
  };
  const data=fetch("/resources/buff-ui/catalog.json").then(r=>r.json()).catch(()=>({rows:{},names:{}}));
  const native={blood:"薪血",glow:"余晖",eye:"洞知",inspiration:"启示"};
  const fields={10002:"谶语之域",10004:"血红之域",10006:"坩埚军火库",22100003:"惊惧故事会"};
  const modules=new Map();
  const valid=/^[a-z0-9_-]+$/i;
  let tooltip,owner;
  function hide(){
    tooltip?.remove();
    owner=null;
  }
  function hint(node,title,desc,source){
    node.setAttribute("aria-label",[title,desc,source].filter(Boolean).join(" · "));
    function open(){
      hide();
      owner=node;
      tooltip=el("aside","effect-tooltip");
      tooltip.setAttribute("role","tooltip");
      tooltip.append(el("strong","",title),el("div","",desc),el("small","",source));
      document.body.append(tooltip);
      const box=node.getBoundingClientRect(), rect=tooltip.getBoundingClientRect();
      tooltip.style.left=Math.max(8,Math.min(box.left,innerWidth-rect.width-8))+"px";
      tooltip.style.top=Math.max(8,box.top>rect.height+12?box.top-rect.height-6:Math.min(innerHeight-rect.height-8,box.bottom+6))+"px";
    }
    node.onmouseenter=node.onfocus=open;
    node.onmouseleave=node.onblur=()=>{if(owner===node) hide();};
    node.onclick=e=>{e.stopPropagation();open();};
  }
  function status(element,unit,m,label){
    let row=element.querySelector(".status-marks");
    if(!row){row=el("div","status-marks");element.append(row);}
    const id=unit.entityId;
    const marks=(m.timed||[]).filter(t=>t.target===id && t.value!==0);
    for(const [key,name] of [["bank","储存激情"],["insight","数维感知"],["sturdy","坚固"],["burn","燃烧"],["halo","光晕"]]){
      const entry=m[key]?.[id], layers=entry?.layers??entry;
      if(layers>0) marks.push({name,layers,source:entry.source,sources:entry.sources});
    }
    if(m.geometryActors?.[id] && m.enlighten) marks.push({name:"启迪",layers:m.enlighten});
    const signature=JSON.stringify(marks);
    if(row.signature===signature) return;
    row.signature=signature;
    if(row.contains(owner)) hide();
    row.replaceChildren();
    data.then(({rows,names})=>{
      if(row.signature!==signature || !row.isConnected) return;
      const grouped=new Map();
      for(const t of marks){
        const def=rows[t.id]||[];
        const name=t.name||def[0]||(t.shield?"护盾":"状态 "+t.id);
        const source=[...new Set((t.sources||[t]).map(v=>v.source).filter(Boolean).map(label))].join("、")||"未记录";
        const desc=String(t.description||def[1]||"").replace(/<[^>]*>/g,"");
        const icon=t.iconId||def[2]||names[name]||(t.shield?names["护盾"]:"");
        const attrs=Object.entries(t.modifiers||{}).map(([key,v])=>key+" "+(v>0?"+":"")+v).join(" · ");
        const info=[desc||attrs,t.shield?"护盾值 "+Math.floor(t.value):"",t.count>0?"剩余 "+t.count+" 次":"",t.dispellable===false?"不可驱散":t.dispellable===true?"可驱散":""].filter(Boolean).join("\n");
        const k=JSON.stringify([t.id,name,icon,info,source,t.left]);
        const item=grouped.get(k)||{name,icon,info,source,left:t.left,n:0,negative:t.negative};
        item.n+=t.layers??1;
        grouped.set(k,item);
      }
      for(const g of grouped.values()){
        const button=el("button","effect-mark"+(g.negative?" negative":""));
        button.type="button";
        const fallback=()=>button.prepend(el("span","",g.negative?"−":"+"));
        if(g.icon && valid.test(g.icon)){
          const image=el("img","");
          image.alt="";
          image.onerror=()=>{image.remove();fallback();};
          image.src="/resources/buff-ui/"+g.icon+".png";
          button.append(image);
        }else fallback();
        if(g.n>1 || g.left>0) button.append(el("b","",g.n>1?g.n:g.left));
        const time=g.left===0?"无限期":g.left>0?"剩余 "+g.left+" 回合":"";
        hint(button,g.name+" · "+g.n+" 层", [g.info,time].filter(Boolean).join("\n"),"施加者 · "+g.source);
        row.append(button);
      }
    });
  }
  function choose(name,allies,label,apply){
    if(document.getElementById("ally-choice"))return;
    const dialog=el("dialog","ally-choice");
    dialog.id="ally-choice";
    dialog.append(el("small","","选择我方目标"),el("h3","",name));
    for(const u of allies){
      const button=el("button","");
      button.dataset.unit=u.entityId;
      button.append(el("strong","",u.position+"   "+label(u)),el("small","",u.currentHp+" / "+u.maxHp));
      const bar=el("meter","");
      bar.max=u.maxHp;bar.value=u.currentHp;
      button.append(bar);
      button.onclick=()=>{dialog.close();apply(u.entityId);};
      dialog.append(button);
    }
    const cancel=el("button","cancel","取消");
    cancel.onclick=()=>dialog.close();
    dialog.append(cancel);
    dialog.onclose=()=>dialog.remove();
    document.body.append(dialog);
    dialog.showModal();
  }
  function field(chip,local,label){
    if(!chip||!local.active) return;
    const m=local.state?.mechanics||{};
    const current=m.circle||(m.objects||[]).find(o=>o.kind==="field");
    const root=chip.closest(".battle")||chip.closest("section");
    if(current){
      const source=current.source||current.owner;
      const name=current.name||fields[current.id]||current.key||("术阵 #"+current.id);
      const rank=current.level?"  Lv."+current.level:"";
      chip.textContent="✧  "+name+rank+"   ·   "+(current.left>0?current.left:"∞")+" 回合";
      chip.title="术阵 · "+name+"   施加者 · "+(label(source)||"未记录");
    }
    chip.classList.toggle("field-live",!!current);
    root?.classList.toggle("field-live",!!current);
    let tray=document.getElementById("module-hud");
    if(!tray){tray=el("div","module-hud");tray.id="module-hud";chip.after(tray);}
    const keys=(m.moduleOrder||[]).filter(k=>valid.test(k) && (native[k]||k.startsWith("ext_")));
    const idx=JSON.stringify([keys,m.mode,m.eye,m.glow,m.bloodEarned,m.pool,local.phase,local.revision,local.matchId]);
    if(tray.signature===idx)return;
    tray.signature=idx;tray.replaceChildren();
    for(const id of keys){
      if(!modules.has(id))modules.set(id,fetch("/extensions/"+id+"/hud.json").then(r=>r.ok?r.json():null).catch(()=>null));
      modules.get(id).then(spec=>{
        if(tray.signature!==idx||(!spec&&!native[id]))return;
        const name=spec?.label||native[id]||id;
        const value=m[spec?.valueKey]??({eye:m.eye,glow:m.glow,blood:m.bloodEarned,inspiration:m.pool})[id];
        const btn=el("button","module-chip",name+(Number.isFinite(value)?" "+Math.floor(value):""));
        if(/^[\w-]+\.png$/i.test(spec?.icon)){
          const image=el("img","");
          image.src="/extensions/"+id+"/"+spec.icon;
          image.onerror=()=>image.remove();
          btn.prepend(image);
        }
        btn.title=spec?.description||name;
        btn.disabled=!spec?.action||!valid.test(spec.action)||local.phase!=="select";
        btn.onclick=()=>{
          if(!local.active||local.phase!=="select"||local.inFlight||local.presenting||local.submitLocked)return;
          window.dispatchEvent(new CustomEvent("battle:module-request",{detail:{module:id,action:spec.action,matchId:local.matchId,revision:local.revision}}));
        };
        tray.append(btn);
      });
    }
  }
  function reset(){
    hide();document.getElementById("ally-choice")?.close();
    document.getElementById("module-hud")?.remove();
    document.querySelectorAll(".field-live").forEach(n=>n.classList.remove("field-live"));
  }
  function note(n,first){
    return '<span class="hand-card queue-card inspiration-card" role="listitem" aria-current="'+first+'" title="即兴咒语 · 计入启示 '+Number(n)+'"><b>✧</b>即兴咒语<small>启示 × '+Number(n)+'</small></span>';
  }
  function perform(event){
    window.dispatchEvent(new CustomEvent("battle:improvised",{detail:{...event}}));
    document.querySelector(".inspiration-card")?.animate([{filter:"brightness(1)"},{filter:"brightness(2)"},{opacity:0}],{duration:490});
  }
  return {choose,status,field,note,perform,reset};
})();
