// Row-major world-to-clip matrices, column vectors, positive w in front.
(() => {
  const eventIds=new WeakMap();
  const calibration = new WeakMap();
  const videos=new WeakMap();
  const extras = new WeakMap(), scenes=new WeakSet();
  const tracks = new WeakMap();
  const worldHeights = new Map();
  const vector = (v,n) => Array.isArray(v) && v.length===n && v.every(Number.isFinite);
  function project(m, point, aspect, viewport) {
    const [x,y,z] = point;
    const dot = i => m[i]*x+m[i+1]*y+m[i+2]*z+m[i+3];
    const w = dot(12);
    if (!(w>1e-6)) return null;
    return [.5+.5*dot(0)/w*aspect/viewport,.5-.5*dot(4)/w];
  }

  function validate(track,end) {
    if (!(Number.isFinite(track?.aspect) && track.aspect>0) || !Array.isArray(track.frames) ||
        track.frames.length<2 || track.frames.length>7201 || track.frames[0]?.ms!==0 ||
        track.frames.at(-1)?.ms!==end) throw Error("camera duration or aspect");
    const roles = Object.keys(track.frames[0].points);
    let previous=-1;
    for (const f of track.frames) {
      if (!Number.isFinite(f.ms) || f.ms<=previous || !vector(f.matrix,16) ||
          roles.some(k=>!vector(f.points[k],4) || f.points[k][3]<=0)) throw Error("camera frame");
      previous=f.ms;
    }
    return track;
  }

  // Actor bounds and Spine world coordinates mirror SpineStage.drawActor.
  function attachment(binding,actor,shot,aspect,stage,anchorKey) {
    if (!binding) return null;
    if (binding.space==="screen") return {x:binding.x,y:binding.y};
    if (binding.space==="side") {
      if (!stage || !Array.isArray(stage.actors)) return null;
      const team=stage.field?.get(anchorKey ?? actor?.key)?.team;
      if (team!=="ally" && team!=="enemy") return null;
      const wanted=binding.side==="opposite" ? (team==="ally"?"enemy":"ally") : team;
      const members=[];
      for (const [key,entity] of stage.field) {
        if (entity.team!==wanted) continue;
        const rig=stage.actors.find(item=>item.key===key);
        const placement=rig?.shotPlacement || entity.placement;
        if (placement) members.push(placement);
      }
      if (!members.length) return null;
      const xs=members.map(p=>p.x), ys=members.map(p=>p.baseline), hs=members.map(p=>p.height);
      return {x:(Math.min(...xs)+Math.max(...xs))/2,
              y:ys.reduce((a,b)=>a+b,0)/ys.length,
              height:hs.reduce((a,b)=>a+b,0)/hs.length};
    }
    if (!shot) return null;
    if (binding.space==="root") return {x:shot.x,y:shot.baseline};
    const bone=actor?.skeleton?.findBone?.(binding.bone);
    if (!bone || !(actor.bounds.height>0 && aspect>0)) return null;
    if(shot.mvp) {
      const m=shot.mvp,x=bone.worldX,y=bone.worldY,w=m[3]*x+m[7]*y+m[15];
      return w>0?{x:.5+.5*(m[0]*x+m[4]*y+m[12])/w,y:.5-.5*(m[1]*x+m[5]*y+m[13])/w}:null;
    }
    if(shot.units) {
      const ratio=shot.height/shot.units;
      return {x:shot.x+bone.worldX*ratio/aspect,y:shot.baseline-bone.worldY*ratio};
    }
    const unit=shot.height/actor.bounds.height;
    const cx=actor.flipX ? -actor.bounds.centerX : actor.bounds.centerX;
    return {x:shot.x+(bone.worldX-cx)*unit/aspect,
            y:shot.baseline-shot.height/2-(bone.worldY-actor.bounds.centerY)*unit};
  }

  function parseBinding(row) {
    if (!row) return null;
    const width=row.widthVh;
    if (width!==undefined && !(Number.isFinite(width) && width>0 && width<=500)) return null;
    if (row.space==="screen" && width && Number.isFinite(row.x) && Number.isFinite(row.y)) return row;
    if (row.space==="root" || (row.space==="bone" && typeof row.bone==="string" && row.bone) ||
        (row.space==="side" && (row.side==="caster" || row.side==="opposite"))) return row;
    return null;
  }

  // Playback metadata lives in the character's camera file. Never invent battle results.
  const routes=new WeakMap(), assetsByEvent=new WeakMap();
  function initRoutes(character,data) {
    const route=data.routing || {};
    routes.set(character,route);
    for(const [name,s] of Object.entries(route.timelines||{})) {
      s.timeline=name;
      if(!s.presentationEvents && Array.isArray(s.events)){
        s.presentationEvents=s.events;
        // Raw auxiliary tracks have no exported effectAssets. Only explicit prefab mappings are safe.
        if(!s.effectAssets){
          const ids=new Set();
          s.effectAssets=[];
          for(const e of s.events){
            if(e.type!==7 || e.params[9] || !e.params[0])continue;
            const assetId=data.eventAssets?.[e.params[0]];
            if(typeof assetId!=="string" || !assetId || ids.has(assetId))continue;
            ids.add(assetId);
            s.effectAssets.push({assetId,anchor:"center",trigger:"cast"});
          }
        }
      }
    }
    for(const s of character.skills||[]) {
      const choice=route.choices?.[s.id];
      if(choice?.length && !s.variants?.length) s.variants=choice;
    }
    return [...(character.skills||[]),...Object.values(route.timelines||{})];
  }
  function visualState(character,name) {
    const states=routes.get(character)?.visualStates;
    return states && Object.hasOwn(states,name) ? states[name] : null;
  }
  function resolve(character,id,variant,timeline) {
    if(!character)return null;
    const r=routes.get(character),base=character.skills?.find(x=>x.id===Number(id));
    if(timeline) {
      if(!Object.hasOwn(r?.timelines||{},timeline))return null;
      const row=r.timelines[timeline];
      return row.id==null && id!=null ? {...row,id} : row;
    }
    const allowed=r?.choices?.[id]||base?.variants;
    if(allowed?.length) {
      if(!allowed.map(Number).includes(Number(variant)))return null;
      id=Number(variant);
    }
    const actual=character.skills?.find(x=>x.id===Number(id));
    const row=r?.timelines?.[r?.skills?.[id]];
    if(actual?.presentationEvents?.length || !row)return actual;
    return {...actual,...row,id:Number(id)};
  }
  function effectKind(x){
    const code=String(x.effectType??x.type??"").replace(/[_-]/g,"").toUpperCase();
    return ({5:"BUFFADD",6:"BUFFDEL",7:"BUFFUPDATE",215:"ADDUSECARD"})[code]||code;
  }
  function buffTargets(character,event,effects) {
    const table=routes.get(character)?.buffActs,ids=event.params[0].split("|"),keys=new Set();
    for(const x of effects||[]) {
      if(effectKind(x)==="STATUS" && x.mark){
        if(table?.[x.mark.id]?.some(id=>ids.includes(String(id))) && x.mark.target)keys.add(x.mark.target);
        continue;
      }
      if(!["BUFFADD","BUFFDEL","BUFFUPDATE","BUFFREMOVE"].includes(effectKind(x)))continue;
      const key=x.targetId||x.recipient||x.target;
      const feats=x.buffActIds||x.buff?.actIds||table?.[x.buff?.buffId??x.buff?.id??x.buffId??x.buff]||[];
      if(key&&[].concat(feats).some(v=>ids.includes(String(v))))keys.add(key);
    }
    return [...keys];
  }
  function feedback(character,effects) {
    const r=routes.get(character),out=[];
    for(const rule of r?.rules||[]) {
      const count=(effects||[]).filter(e=>effectKind(e)===rule.event&&rule.skills.includes(Number(e.effectNum1??e.skillId))).length;
      const index=rule.ranges.findIndex(([lo,hi])=>count>=lo&&count<=hi);
      const row=r.timelines[rule.timelines[index]];
      if(row)out.push(row);
    }
    return out;
  }
  // Variant profiles are optional. A disabled component bypasses the pass, not the actor.
  const shaders=new WeakMap(),profiles=new WeakMap();
  function beginMaterial(actor,renderer) {
    const values=actor.entityMotion?.values;
    if(!values||!(values.variantID>0)||values.m_Enabled===0)return;
    const profile=actor.entityMotion.profiles?.[Math.round(values.variantID)];
    if(profile?.enabled===false)return;
    const stock=renderer.batcherShader;
    let shader=shaders.get(stock);
    if(!shader) {
      const fs=stock.fsSource.replace(/void main\s*\(\s*\)/,`uniform vec4 u_wipe;
        uniform vec4 u_noiseST;
        uniform vec4 u_region;
        void main()`).replace(/}\s*$/,`
        vec2 pos=(gl_FragCoord.xy-u_region.xy)/max(u_region.zw,vec2(1.0));
        vec2 cell=floor((pos*u_noiseST.xy+u_noiseST.zw)*90.0);
        float grain=fract(sin(dot(cell,vec2(12.9898,78.233)))*4375.0);
        float dist=pos.y+grain*0.07-u_wipe.x;
        float rim=1.0-smoothstep(0.0,0.08,abs(dist));
        gl_FragColor.a*=mix(1.0,smoothstep(-0.03,0.04,dist),u_wipe.y);
        gl_FragColor.rgb+=vec3(0.55,0.76,0.87)*rim*u_wipe.y+
          vec3(0.16,0.08,0.04)*max(0.0,1.0-abs(pos.y-u_wipe.z)*6.0)*u_wipe.w;
      }`);
      shader=new window.spine.Shader(renderer.context,stock.vsSource,fs);
      shaders.set(stock,shader);
    }
    renderer.batcherShader=shader;
    return stock;
  }
  function bindMaterial(actor,renderer,placement) {
    const v=actor.entityMotion.values;
    const shader=renderer.batcherShader,gl=renderer.context.gl,w=gl.drawingBufferWidth,h=gl.drawingBufferHeight;
    const profile=actor.entityMotion.profiles?.[Math.round(v.variantID)]||{};
    const num=(k,alt)=>v["material._"+k]??alt;
    const threshold=num("DissolveOffset.x",0)*(profile.scale??1)+(profile.bias??0);
    shader.setUniform4f("u_region",placement.x*w,(1-placement.baseline)*h,placement.height*h,placement.height*h);
    shader.setUniform4f("u_noiseST",...Array.from("xyzw",(k,i)=>num("NoiseMap_ST."+k,i<2?1:0)));
    shader.setUniform4f("u_wipe",threshold,Number("material._DissolveOffset.x" in v),num("TempOffset.x",0),Number("material._TempOffset.x" in v));
  }


  async function load(character) {
    if (!character.cameraFile) return;
    const response = await fetch("/"+character.cameraFile,{cache:"no-store"});
    if (!response.ok) throw Error("camera file "+response.status);
    const data = await response.json();
    if (data.format!=="world-camera-v1") throw Error("camera format");
    const worldHeight=Object.values(data.tracks)[0]?.frames?.[0]?.points?.caster?.[3];
    if (character?.id && Number.isFinite(worldHeight) && worldHeight>0) worldHeights.set(character.id,worldHeight);
    for (const skill of initRoutes(character,data)) {
      for (const fx of skill.effectAssets || []) {
        const width=data.vfxRootWidthVh?.[fx.assetId];
        const rootWidth=Number.isFinite(width) && width>0 && width<=500 ? width : null;
        const ortho=data.vfxOrthoSize?.[fx.assetId];
        const binding=parseBinding(data.vfxBindings?.[fx.assetId]);
        calibration.set(fx,{binding,worldHeight:Number.isFinite(worldHeight) && worldHeight>0 ? worldHeight : null,
          rootWidth:binding ? null : rootWidth,ortho:Number.isFinite(ortho) && ortho>0 ? ortho : null});
      }
      for (const e of skill.presentationEvents || []) {
        if(e.type===57) {
          const ref=e.params[1],assetId=data.eventAssets?.[ref];
          if(assetId){
            const fx={assetId,trigger:"cast",anchor:"target",durationMs:e.durationMs};
            assetsByEvent.set(e,fx);
            const [, ,mode,mount,offset]=e.params;
            const [x,y]=String(offset||"").split(",").map(Number);
            const binding=mode==="2"?{space:"root",globalMount:mount}:mount==="mountroot"?{space:"root"}:{space:"bone",bone:mount};
            calibration.set(fx,{binding:{...data.vfxBindings?.[assetId],...binding,dx:x||0,dy:y||0},worldHeight,ortho:data.vfxOrthoSize?.[assetId]});
          }
        }
        if ([1,5,6,7,8,28].includes(e.type) && data.eventAssets) eventIds.set(e,data.eventAssets[e.params[0]] || null);
        if (e.type===16 && data.videos?.[e.params[0]]) videos.set(e,data.videos[e.params[0]]);
        if (e.type===30 && data.sceneTracks?.includes(e.params[0])) scenes.add(e);
        if (e.type===11 && data.extraRigs?.[e.params[0]]) extras.set(e,data.extraRigs[e.params[0]]);
        if(e.type===31 && data.motion?.animations) {entityTracks.set(e,data.motion.animations);profiles.set(e,data.materialVariants||{});}
        if(e.type!==30) continue;
        const variants=data.motion?.cameras?.[e.params[0]+"@"+e.durationMs]||data.motion?.cameras?.[e.params[0]];
        if(variants?.r1 && variants?.l1 && Object.values(variants).every(row=>{
          const f=row.frames;
          return Array.isArray(f)&&f.length>=2&&f[0][0]===0&&f.at(-1)[0]===e.durationMs&&
            f.every((v,i)=>vector(v,17)&&(!i||v[0]>f[i-1][0]));
        })) {
          tracks.set(e,{variants,aspect:data.motion.aspect});
          continue;
        }
        if(!Object.hasOwn(data.tracks,e.params[0])) continue;
        tracks.set(e,validate(data.tracks[e.params[0]],e.durationMs));
      }
    }
  }

  // Unweighted legacy AnimationClip keys. A non-finite tangent encodes a step.
  function curve(keys,t) {
    let i=0;
    while(i+1<keys.length && keys[i+1][0]<=t) i++;
    const a=keys[i],b=keys[i+1];
    if(!b || t<=a[0] || a[3]==null || b[2]==null) return a[1];
    const dt=b[0]-a[0],u=(t-a[0])/dt,v=1-u;
    return v*v*(1+2*u)*a[1]+u*u*(3-2*u)*b[1]+dt*u*v*(v*a[3]-u*b[2]);
  }
  const entityTracks=new WeakMap();
  // Optional material bridge. A handler can bind a custom shader and return a restore callback.
  const materials=new Map();
  function registerMaterial(channel,handler) {
    if(!channel || typeof handler!=="function") throw new TypeError("expected material channel and callback");
    materials.set(channel,handler);
    return ()=>{if(materials.get(channel)===handler) materials.delete(channel);};
  }
  function applyMaterials(actor,renderer) {
    const state=actor.entityMotion;
    if(!state)return;
    const undo=[];
    const restore=()=>{for(const f of undo.reverse()) f();};
    try {
      const v=state.values;
      const bindings=state.profiles?.[Math.round(v.variantID)]?.attachments;
      if(v.m_Enabled!==0 && bindings)for(const [slotName,name] of Object.entries(bindings)){
        const slot=actor.skeleton.findSlot(slotName);
        if(!slot)continue;
        const attachment=actor.skeleton.getAttachment(slot.data.index,name);
        if(!attachment)continue;
        const old=slot.getAttachment(),deform=slot.deform.slice();
        undo.push(()=>{slot.setAttachment(old);slot.deform.length=0;for(const v of deform)slot.deform.push(v)});
        slot.setAttachment(attachment);
      }
      for(const [key,fn] of materials) if(Object.hasOwn(state.values,key)) {
        const release=fn(actor,renderer,state.values);
        if(typeof release==="function") undo.push(release);
      }
    } catch(error) {restore(); throw error;}
    return restore;
  }
  function entity({event,caster,target,defenders,stage}) {
    const table=entityTracks.get(event);
    if(!table) return;
    const [id,common,left,right,reset,skin]=event.params;
    const owned=new Map();
    return {
      sample(ms) {
        for(const a of stage.actors) {
          const k=a.key;
          const selected=skin ? String(a.trackSkin)===skin :
            id==="1" ? k===caster : id==="2" ? defenders.has(k) :
            id==="3" ? k===target : id==="4" ? defenders.has(k)&&k!==caster :
            k===caster+"/extra/"+id;
          if(!selected) continue;
          const side=stage.field.get(k)?.team || stage.field.get(caster)?.team;
          const name=(side==="ally"?right:left)||common;
          const clip=table[name];
          if(!clip) continue;
          let state=owned.get(a);
          if(!state) {
            state={name,values:{},profiles:profiles.get(event)};
            owned.set(a,state);
            a.entityMotion=state;
          }
          for(const [key,keys] of Object.entries(clip)) state.values[key]=curve(keys,ms/1000);
        }
      },
      exit() {
        for(const [a,value] of owned) if(a.entityMotion===value) {
          if(reset==="1") delete a.entityMotion;
          else value.finished=true;
        }
        owned.clear();
      }
    };
  }
  function slot(stage,key) {
    const team=stage.field.get(key)?.team;
    return Math.max(1,[...stage.field.keys()].filter(k=>stage.field.get(k).team===team).indexOf(key)+1);
  }
  // Client stances 100 and 3, default three-unit battlefield.
  const homes={ally:[[3.47,0,-1.67],[6.32,0,.08],[6.42,0,-2.98]],
               enemy:[[-3.47,0,-1.67],[-6.35,0,.08],[-6.89,0,-2.98]]};
  const xyz=s=>String(s||"").split(",").map(Number).concat([0,0,0]).slice(0,3);
  // Type 7 uses a global Unity position, or a displacement from a side's outermost units.
  const views=new WeakMap();
  function globalPoint(stage,caster,p,binding){
    const view=views.get(stage), team=stage?.field?.get(caster)?.team;
    if(!view || !["ally","enemy"].includes(team) || binding?.plane==="back" ||
       binding?.matte || p[9] || !p[1])return null;
    const [x,y,z]=xyz(p[1]);
    if(![x,y,z].every(Number.isFinite))return null;
    const pos=[team==="enemy" && p[4]!=="1"?-x:x,y,z];
    const opposite=team==="ally"?"enemy":"ally";
    for(const [raw,side] of [[p[5],team],[p[6],opposite]]){
      if(!raw || stage.levelId==null || stage.stanceIds?.[side]==null)continue;
      for(const item of raw.split("|")){
        const [level,stance,...d]=item.split("#").map(Number);
        if(level===Number(stage.levelId) && stance===Number(stage.stanceIds[side]) && vector(d,3))
          d.forEach((v,i)=>pos[i]+=v);
      }
    }
    if(p[14]){
      const side=p[14]==="1"?team:opposite;
      const units=[];
      for(const [key,e] of stage.field){
        const point=view.units.get(key);
        if(point && e.team===side && !e.dead && !e.isSub && !e.isNpc &&
           !stage.actors.find(a=>a.key===key)?.hitRetired)units.push(point);
      }
      if(!units.length)return null;
      units.sort((a,b)=>a[0]-b[0]);
      if(side==="enemy")pos[0]*=-1;
      for(let i=0;i<3;++i)pos[i]+=(units[0][i]+units.at(-1)[i])/2;
    }
    const {m,aspect}=view,viewport=stage.width/stage.height;
    if(p[12]==="1"){
      // Local camera space, positive forward. Near-zero overlays need their baked binding.
      if(!(pos[2]>1e-6))return null;
      return {x:.5+.5*pos[0]*Math.hypot(...m.slice(0,3))*aspect/viewport/pos[2],
              y:.5-.5*pos[1]*Math.hypot(...m.slice(4,7))/pos[2],xyz:pos,space:"camera"};
    }
    const point=project(m,pos,aspect,viewport);
    return point?{x:point[0],y:point[1],xyz:pos,space:"world"}:{hidden:true};
  }


  function worldCamera({event,stage,caster,target,defenders,position,skill},track) {
    const team=stage.field.get(caster)?.team;
    const side=team==="ally"?"r":"l";
    const n=Math.min(4,slot(stage,caster));
    const row=track.variants[side+n] || track.variants[side+"1"];
    const frames=row.frames;
    const units=new Map();
    const touched=new Set();
    const base=new Map();
    let idx=0;
    function home(k) {
      const positions=homes[stage.field.get(k)?.team];
      return positions?.[slot(stage,k)-1] || positions?.[0] || [0,0,0];
    }
    for(const k of stage.field.keys()) base.set(k,home(k));
    const moves=skill.presentationEvents.filter(e=>e.type===0).sort((a,b)=>a.startMs-b.startMs);
    function world(actor,now) {
      const k=actor.key,extra=actor.trackExtra;
      const ally=(stage.field.get(k)?.team||team)==="ally";
      let p=extra?xyz(extra[2]):base.get(k);
      if(!p) return;
      if(extra && team!=="ally" && extra[8]!=="4") p[0]*=-1;
      if(extra && ["1","2"].includes(extra[8])) {
        const origin=home(extra[8]==="1"?caster:target);
        p=p.map((x,j)=>x+origin[j]);
      }
      for(const move of moves) {
        if(move.startMs>now) break;
        const [sel,mode,arc,offsets,ease,immediate]=move.params;
        let keys;
        if(sel==="1") keys=[caster];
        else if(sel==="2") keys=[...defenders];
        else if(sel==="3"||sel==="4"||sel==="5") keys=[...base.keys()].filter(x=>sel==="5"||
          stage.field.get(x)?.team===stage.field.get(sel==="3"?caster:target)?.team);
        else if(sel==="6") keys=[target];
        else keys=[caster+"/extra/"+sel];
        if(!keys.includes(k)) continue;
        const off=(offsets||"").split("#");
        const j=sel==="2"?keys.indexOf(k):["3","4"].includes(sel)?slot(stage,k)-1:0;
        const dst=xyz(off[j]||off[0]);
        const forced=keys.length<=3 && move.params[6+keys.length];
        let end=dst;
        if(forced && !/[|_]/.test(forced)) {
          end=xyz(forced.split(";")[keys.indexOf(k)]);
          if(!ally) end[0]*=-1;
        } else if(mode==="3") end=home(k);
        else if(mode==="1"||mode==="2") {
          const ref=mode==="1"?caster:target;
          if(stage.field.get(ref)?.team==="ally") dst[0]*=-1;
          end=home(ref).map((v,i)=>v+dst[i]);
        } else if(mode==="0" && ally) dst[0]*=-1;
        const u=immediate==="1"||!move.durationMs?1:Math.min(1,(now-move.startMs)/move.durationMs);
        const t=ease==="InOutSine"?(1-Math.cos(Math.PI*u))/2:ease==="OutCubic"?1-(1-u)**3:u;
        p=p.map((x,i)=>x+(end[i]-x)*t);
        p[1]+=Math.sin(Math.PI*u)*(Number(arc)||0);
      }
      const anim=actor.entityMotion?.values;
      if(anim) p=p.map((v,j)=>v+(anim["position."+"xyz"[j]]||0));
      return p;
    }
    stage.cameraMotion={name:row.name,ms:0};
    return {
      sample(ms) {
        if(!(stage.width>0&&stage.height>0)) return;
        stage.cameraMotion.ms=ms;
        while(idx+2<frames.length && frames[idx+1][0]<=ms) idx++;
        const a=frames[idx],b=frames[idx+1],u=Math.min(1,ms>a[0]?(ms-a[0])/(b[0]-a[0]):0);
        const m=a.slice(1).map((v,i)=>v+(b[i+1]-v)*u);
        const viewport=stage.width/stage.height;
        units.clear();views.set(stage,{m,aspect:track.aspect,units});
        for(const actor of stage.actors) {
          const p=world(actor,event.startMs+ms);
          if(!p) continue;
          touched.add(actor);
          if(!actor.trackExtra)units.set(actor.key,p);
          const scale=Number(actor.trackExtra?.[4])||1;
          const h=(worldHeights.get(actor.characterId)||2.6403)*scale;
          // Unity row-major world-to-clip -> WebGL column-major Spine plane.
          // For a camera-facing instance its first two axes are camera right and up.
          const facing=actor.trackExtra?.[10]==="1";
          const mat=new Float32Array(16);
          for(let j=0;j<4;j++) {
            const k=j*4, factor=j===0?track.aspect/viewport:1;
            mat[j]=factor*scale*.01*(facing?(j===0?Math.hypot(...m.slice(0,3)):0):m[k]);
            mat[j+4]=factor*scale*.01*(facing?(j===1?Math.hypot(...m.slice(4,7)):0):m[k+1]);
            mat[j+12]=factor*(m[k]*p[0]+m[k+1]*p[1]+m[k+2]*p[2]+m[k+3]);
          }
          const foot=project(m,p,track.aspect,viewport);
          const head=facing && foot ? [foot[0],foot[1]-h*Math.hypot(...m.slice(4,7))/(2*mat[15])] :
            project(m,[p[0],p[1]+h,p[2]],track.aspect,viewport);
          const height=foot&&head&&foot[1]-head[1];
          actor.shotClipped=!(height>0 && Number.isFinite(height));
          if(!actor.shotClipped) {
            position(actor.key,foot[0],foot[1],height,h);
            // Exported Spine coordinates are in hundredths of a world unit.
            // Keep the authored local offsets even when only a limb is visible.
            actor.shotPlacement.units=100*h/scale;
            actor.shotPlacement.mvp=mat;
          }
        }
      },
      exit() {
        if(views.get(stage)?.units===units)views.delete(stage);
        delete stage.cameraMotion;
        for(const a of touched) {delete a.shotPlacement;delete a.shotClipped;}
        touched.clear();
      }
    };
  }
  window.BattlePresentation.register(31,entity);


  function begin(ctx) {
    const {event,stage,caster,target,defenders,position}=ctx;
    const track=tracks.get(event);
    if (!track) return;
    if(track.variants) return worldCamera(ctx,track);
    const {frames,aspect}=track;
    const units=new Map();
    const roles=Object.keys(frames[0].points);
    const keys=new Map([["caster",caster],["target",target]]);
    [...defenders].forEach((key,i)=>keys.set("defender"+i,key));
    const touched=new Set();
    let index=0;
    function clear(actor) {
      delete actor.shotPlacement;
      delete actor.shotClipped;
    }
    return {
      sample(ms) {
        if (!(stage.width>0 && stage.height>0)) return;
        while(index+2<frames.length && frames[index+1].ms<=ms) index++;
        const a=frames[index],b=frames[index+1];
        const t=Math.max(0,Math.min(1,(ms-a.ms)/(b.ms-a.ms)));
        const mix=(v,u)=>v.map((n,i)=>n+(u[i]-n)*t);
        const m=mix(a.matrix,b.matrix);
        const viewport=stage.width/stage.height;
        units.clear();views.set(stage,{m,aspect,units});
        for (const role of roles) {
          const key=role.startsWith("extra/") ? caster+"/"+role : keys.get(role);
          if (role!=="caster" && key===caster) continue;
          const actor=stage.actors.find(a=>a.key===key);
          if (!actor) continue;
          touched.add(actor);
          const p=mix(a.points[role],b.points[role]);
          units.set(key,p);
          const feet=project(m,p,aspect,viewport);
          const head=project(m,[p[0],p[1]+p[3],p[2]],aspect,viewport);
          const height=feet && head && feet[1]-head[1];
          actor.shotClipped=!(height>0 && Number.isFinite(height));
          if (!actor.shotClipped) position(key,feet[0],feet[1],height,p[3]);
        }
      },
      exit(){if(views.get(stage)?.units===units)views.delete(stage);touched.forEach(clear);}
    };
  }
  window.BattleProjection={visualState,globalPoint,resolve,feedback,buffTargets,buffFx:e=>assetsByEvent.get(e),beginMaterial,bindMaterial,eventId:e=>eventIds.get(e),registerMaterial,applyMaterials,video:e=>videos.get(e),scene:e=>scenes.has(e),extra:e=>extras.get(e),attachment,calibration:fx=>calibration.get(fx),load,project,validate,has:event=>tracks.has(event),worldHeight:id=>worldHeights.get(id)};
  window.BattlePresentation.register(30,begin);
})();
