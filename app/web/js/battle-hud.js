// Declarative HUD. Combat state is owned by the engine.
window.BattleHud=(()=>{
  const el=(tag,cls,text)=>{
    const node=document.createElement(tag);
    node.className=cls;
    if(text!=null) node.textContent=text;
    return node;
  };
  const data=fetch("/resources/buff-ui/catalog.json").then(r=>r.json()).catch(()=>({rows:{},names:{}}));
  const native={blood:"薪血",glow:"余辉",eye:"洞知",inspiration:"启示"};
  const fields={10002:"谶语之域",10004:"血红之域",10006:"坩埚军火库",22100003:"惊惧故事会"};
  const modules=new Map();
  const valid=/^[a-z0-9_-]+$/i;
  function moduleNumbers(id,spec,m){
    function number(obj,key){
      if(typeof key!=="string" || !valid.test(key) || key.length>80 ||
         !obj || !Object.hasOwn(obj,key) || !Number.isFinite(obj[key])) return;
      return obj[key];
    }
    if(id.startsWith("ext_") && spec?.teamResourceKey){
      return {value:number(m.charges?.ally,spec.teamResourceKey)??0,
        remainder:number(m.packageState?.["shared/"+id],spec.sharedRemainderKey)};
    }
    return {value:number(m,spec?.valueKey)??({eye:m.eye,glow:m.glow,blood:m.bloodEarned,inspiration:m.pool})[id]};
  }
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
  const resourceKeys=["blood","glow","eye"];
  function resourceButton(id,spec,m,local,value,label){
    const meta=m.resourceHud?.[id]||{};
    const button=el("button","resource-button "+id);
    button.type="button";
    button.dataset.resource=id;
    const amount=Number.isFinite(meta.value)?meta.value:Number(value)||0;
    const max=Number(meta.max??(id==="eye"?15:0));
    const full=max>0 && amount>=max;
    const ready=meta.available??(full||(meta.threshold>0&&amount>=meta.threshold));
    const ratio=max>0?Math.max(0,Math.min(1,amount/max)):null;
    const display=Math.floor(amount)+(max>0?"/"+max:"");
    function layer(key,width,height,x=0,y=0,fill=null){
      const img=el("img","");
      img.alt=""; img.draggable=false;
      img.src="/extensions/"+id+"/assets/"+key+".png";
      Object.assign(img.style,{width:width/1.8+"%",height:height/1.7+"%",left:50+x/1.8+"%",top:50-y/1.7+"%"});
      if(fill!=null)img.style.clipPath="inset("+((1-fill)*100)+"% 0 0 0)";
      img.onerror=()=>img.remove();
      button.append(img);
    }
    if(id==="blood"){
      if(meta.variant==="burst"){
        layer("fight_nuodika_decbg4",198,198);
        layer("fight_blood2_iconbg2_1",170,170);
      }
      layer("fightblood2_05",476,508,.3,30.5);
      layer("fightblood2_03",452,400,0,31.4);
      layer("fightblood2_04",224,184,9.4,34.2);
      layer("fightblood2_02",56,136,8.3,29.7);
      if(ratio!=null){
        layer("fightblood2_02",56,136,8.3,29.7,ratio);
        button.lastChild.style.filter="brightness(1.5) saturate(1.4)";
      }
      if(meta.locked)layer("fight_blood_icon_hear3",240,240,9.6,39.1);
      layer(meta.variant==="burst"?"fight_blood2_numbg2":"fight_blood2_numbg",180,40,0,-61);
    }else if(id==="glow"){
      const base=meta.variant==="ble"?"fight_burn1_":"fight_burn2_";
      const over=meta.overflow??(max>0&&amount>max);
      layer(base+"bg",316,280,0,4.1);
      const frame=[over?132:88,over?208:140,0,over?0:4.1];
      layer(base+(over?"frame2":"frame"),...frame);
      layer(base+(over?"fg2":"fg"),...frame,ratio);
    }else{
      if(ready||full){
        if(full)layer("fight_breakthrough_bg_1",224,220,-7,.67);
        layer("fightbreakthroughbtn_bg01",196,196);
        layer("fightbreakthroughbtn_bg02",196,164,2.5,-2.2);
        layer("fightbreakthroughbtn_bg03",192,196,-6.2);
        layer("fightbreakthroughbtn_bg04",120,152,-5.1,-1.2);
        layer("fight_breakthrough_icon_2",116,92,0,-2.5);
      }else{
        layer("fight_breakthrough_bg_3",200,196);
        layer("fight_breakthrough_icon_3",96,72,1,-2.53);
      }
      for(let i=0;i<Math.min(max,15);i++){
        const angle=(i-(max-1)/2)*2*Math.PI/max;
        const x=Math.sin(angle)*56,y=Math.cos(angle)*56;
        layer("fight_breakthrough_pointbg",24,24,x,y);
        if(i<amount)layer("fight_breakthrough_point_1",28,28,x,y);
      }
    }
    button.append(el("b","",display));
    const detail=label+" · "+display;
    button.setAttribute("aria-label",detail);
    button.title=detail+"  "+(spec.description||"");
    function inspect(){
      document.getElementById("resource-info")?.remove();
      const dialog=el("dialog","ally-choice");
      dialog.id="resource-info";
      dialog.append(el("h3","",detail),el("p","",spec.description));
      if(id==="blood")dialog.append(el("small","","下一点进度  "+Math.floor(m.bloodRemainder||0)+" / 3000"));
      const close=el("button","cancel","关闭");
      close.onclick=()=>dialog.close();
      dialog.append(close);dialog.onclose=()=>dialog.remove();
      document.body.append(dialog);dialog.showModal();
    }
    let timer,long=false;
    button.onpointerdown=e=>{
      if(e.button!==0)return;
      long=false;
      timer=setTimeout(()=>{if(button.isConnected){long=true;inspect();}},550);
    };
    button.onpointerleave=button.onpointerup=button.onpointercancel=()=>clearTimeout(timer);
    button.onclick=e=>{
      if(long&&e.detail){long=false;return;}
      if(id==="glow"||meta.locked||meta.available===false||(id==="eye"&&!ready)||
          !local.active||local.phase!=="select"||local.inFlight||local.presenting||local.submitLocked||local.actions?.length)
        return inspect();
      const request=new CustomEvent("battle:module-request",{cancelable:true,
        detail:{module:id,action:spec.action,matchId:local.matchId,revision:local.revision}});
      if(window.dispatchEvent(request))inspect();
    };
    return button;
  }
  // Persistent field clips are separate from one-shot card presentation.
  const fieldBase="/extensions/field/runtime/";
  const fieldIndex=fetch(fieldBase+"approved.json").then(r=>r.ok?r.json():null).catch(()=>null);
  let fieldKey="",playing=null,closing=null,serial=0;
  function dispose(clip){
    if(!clip)return;
    cancelAnimationFrame(clip.frame);
    clip.node.remove();
  }
  function playField(row,side,closingTime=0){
    const clip=closingTime?row.close:row.loop;
    if(!clip)return null;
    const node=el("div","magic-field");
    node.dataset.field=row.id;
    const canvas=document.getElementById("spine-canvas");
    if(!canvas)return null;
    canvas.before(node);
    const item={node,row,side};
    const layers=clip.layers.map(layer=>{
      const img=el("img","");
      img.alt="";
      if(layer.blend==="additive")img.style.mixBlendMode="plus-lighter";
      node.append(img);
      return img;
    });
    const start=performance.now();
    let previous=-1;
    function render(now){
      if(!node.isConnected)return;
      const elapsed=now-start;
      if(closingTime&&elapsed>=closingTime){dispose(item);return;}
      item.frame=requestAnimationFrame(render);
      const index=Math.floor(elapsed*clip.fps/1000)%clip.frameCount;
      if(index===previous || document.hidden || document.getElementById("app")?.dataset.screen!=="battle")return;
      previous=index;
      // The simulator has a 2D formation. Calibrate the spell plane from the
      // two party centroids, using the default field's 5.2 world-unit offset.
      if(clip.fullScene){
        node.style.cssText="inset:0;width:100%;height:100%;aspect-ratio:auto;transform:scaleX("+side+")";
        for(const img of layers)img.style.objectFit="cover";
      } else if(item.viewWidth!==innerWidth || item.viewHeight!==innerHeight || !item.placed){
        const centers=["ally","enemy"].map(team=>{
          const units=[...document.querySelectorAll(".actor-hud."+team)].filter(n=>!n.hidden&&n.offsetWidth);
          return units.length?units.reduce((sum,n)=>sum+n.getBoundingClientRect().left+n.offsetWidth/2,0)/units.length:null;
        });
        if(centers.includes(null))return;
        const width=Math.abs(centers[0]-centers[1])/10.4;
        const [x,y]=row.pos;
        node.style.left=((centers[0]+centers[1])/2+x*width*side)+"px";
        node.style.top="calc(var(--field-floor,66.2vh) - "+y*width+"px)";
        node.style.width=(2*clip.ortho*width)+"px";
        node.style.transform="translate("+(-clip.anchor.x*100)+"%,"+(-clip.anchor.y*100)+"%) scaleX("+side+")";
        node.style.transformOrigin=(clip.anchor.x*100)+"% "+(clip.anchor.y*100)+"%";
        item.placed=true;
        item.viewWidth=innerWidth;
        item.viewHeight=innerHeight;
      }
      layers.forEach((img,i)=>img.src=fieldBase+clip.assetId+"/layer"+i+"/"+String(index).padStart(4,"0")+".png");
      node.dataset.frame=index;
    }
    item.frame=requestAnimationFrame(render);
    return item;
  }
  function syncField(current,local,chip,skinResolver){
    const source=current?.source||current?.owner;
    const team=current?.team||local.state?.battle?.entities?.find(u=>u.entityId===source)?.team;
    const owner=local.state?.battle?.entities?.find(u=>u.entityId===source);
    const skin=current?.skinId || owner?.skinId || skinResolver?.(owner?.characterId);
    const key=current?JSON.stringify([local.matchId,current.id,current.key,current.level,source,team,skin,current.skillFlow]):"";
    function updateLabel(row){
      if(!current?.name && row?.name)chip.textContent="✧  "+row.name+"   ·   "+(current.left>0?current.left:"∞")+" 回合";
    }
    if(key===fieldKey){updateLabel(playing?.row);return;}
    const version=++serial;
    fieldKey=key;
    dispose(closing);
    closing=null;
    if(playing){
      const {row,side}=playing;
      dispose(playing);
      playing=null;
      if(!current&&row.close)closing=playField(row,side,row.closeTime||row.close.frameCount/row.close.fps*1000);
    }
    if(!current)return;
    fieldIndex.then(index=>{
      if(!index||key!==fieldKey||version!==serial)return;
      const levels=index.bindings?.[current.key];
      const id=current.id??(Array.isArray(levels)?levels[(current.level||1)-1]:null)??current.key;
      const base=(current.skillFlow && index.skill_flow?.[id]) || index.rows?.[id];
      const row=index.skin?.[id+":"+skin] || base;
      if(!row?.loop)return;
      updateLabel(row);
      playing=playField(row,team==="enemy"?-1:1);
    });
  }
  function field(chip,local,label,skinResolver){
    if(!chip||!local.active) return;
    const m=local.state?.mechanics||{};
    const current=m.circle||(m.objects||[]).find(o=>o.kind==="field");
    syncField(current,local,chip,skinResolver);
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
    let dock=document.getElementById("resource-dock");
    if(!dock){dock=el("div","resource-dock");dock.id="resource-dock";root.append(dock);}
    const keys=(m.moduleOrder||[]).filter(k=>valid.test(k) && (native[k]||k.startsWith("ext_")));
    const shared=keys.filter(id=>id.startsWith("ext_")).map(id=>m.packageState?.["shared/"+id]);
    const idx=JSON.stringify([keys,m.charges?.ally,shared,m.bloodRemainder,m.resourceHud,m.mode,m.eye,m.glow,m.bloodEarned,m.pool,local.phase,local.revision,local.matchId]);
    if(tray.signature===idx)return;
    tray.signature=idx;tray.replaceChildren();dock.replaceChildren();
    for(const id of keys){
      if(!modules.has(id))modules.set(id,fetch("/extensions/"+id+"/hud.json").then(r=>r.ok?r.json():null).catch(()=>null));
      modules.get(id).then(spec=>{
        if(tray.signature!==idx||(!spec&&!native[id]))return;
        const name=spec?.label||native[id]||id;
        const {value,remainder}=moduleNumbers(id,spec,m);
        if(resourceKeys.includes(id)&&spec?.resourceButton===id){
          dock.append(resourceButton(id,spec,m,local,value,name));
          return;
        }
        const btn=el("button","module-chip",name+(Number.isFinite(value)?" "+Math.floor(value):""));
        if(Number.isFinite(remainder)) btn.append(document.createTextNode(" · 余 "+remainder));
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
    ++serial;fieldKey="";dispose(playing);dispose(closing);playing=closing=null;
    hide();document.getElementById("ally-choice")?.close();
    document.getElementById("module-hud")?.remove();
    document.getElementById("resource-dock")?.remove();
    document.getElementById("resource-info")?.close();
    document.querySelectorAll(".field-live").forEach(n=>n.classList.remove("field-live"));
  }
  function note(n,first){
    return '<span class="hand-card queue-card inspiration-card" role="listitem" aria-current="'+first+'" title="即兴咒语 · 计入启示 '+Number(n)+'">'+(window.ASFD ? window.ASFD.cardHtml({skillId:2240001,energy:n})+'<span class="asfd-caption">即兴咒语</span>' : '<b>✧</b>即兴咒语<small>启示 × '+Number(n)+'</small>')+'</span>';
  }
  function perform(event){
    window.dispatchEvent(new CustomEvent("battle:improvised",{detail:{...event}}));
    document.querySelector(".inspiration-card")?.animate([{filter:"brightness(1)"},{filter:"brightness(2)"},{opacity:0}],{duration:490});
  }
  return {choose,status,field,note,perform,reset};
})();
