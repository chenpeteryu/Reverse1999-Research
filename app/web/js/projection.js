// Row-major world-to-clip matrices, column vectors, positive w in front.
(() => {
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

  async function load(character) {
    if (!character.cameraFile) return;
    const response = await fetch("/"+character.cameraFile,{cache:"no-store"});
    if (!response.ok) throw Error("camera file "+response.status);
    const data = await response.json();
    if (data.format!=="world-camera-v1") throw Error("camera format");
    const worldHeight=Object.values(data.tracks)[0]?.frames?.[0]?.points?.caster?.[3];
    if (character?.id && Number.isFinite(worldHeight) && worldHeight>0) worldHeights.set(character.id,worldHeight);
    for (const skill of character.skills || []) {
      for (const fx of skill.effectAssets || []) {
        const width=data.vfxRootWidthVh?.[fx.assetId];
        const rootWidth=Number.isFinite(width) && width>0 && width<=500 ? width : null;
        const ortho=data.vfxOrthoSize?.[fx.assetId];
        const binding=parseBinding(data.vfxBindings?.[fx.assetId]);
        calibration.set(fx,{binding,worldHeight:Number.isFinite(worldHeight) && worldHeight>0 ? worldHeight : null,
          rootWidth:binding ? null : rootWidth,ortho:Number.isFinite(ortho) && ortho>0 ? ortho : null});
      }
      for (const e of skill.presentationEvents || []) {
        if (e.type===16 && data.videos?.[e.params[0]]) videos.set(e,data.videos[e.params[0]]);
        if (e.type===30 && data.sceneTracks?.includes(e.params[0])) scenes.add(e);
        if (e.type===11 && data.extraRigs?.[e.params[0]]) extras.set(e,data.extraRigs[e.params[0]]);
        if(e.type===31 && data.motion?.animations) entityTracks.set(e,data.motion.animations);
        if(e.type!==30) continue;
        const variants=data.motion?.cameras?.[e.params[0]];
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
    if(!state||!materials.size) return;
    const undo=[];
    const restore=()=>{for(const f of undo.reverse()) f();};
    try {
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
            state={name,values:{}};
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
  function worldCamera({event,stage,caster,target,defenders,position,skill},track) {
    const team=stage.field.get(caster)?.team;
    const side=team==="ally"?"r":"l";
    const n=Math.min(4,slot(stage,caster));
    const row=track.variants[side+n] || track.variants[side+"1"];
    const frames=row.frames;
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
        for(const actor of stage.actors) {
          const p=world(actor,event.startMs+ms);
          if(!p) continue;
          touched.add(actor);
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
        for (const role of roles) {
          const key=role.startsWith("extra/") ? caster+"/"+role : keys.get(role);
          if (role!=="caster" && key===caster) continue;
          const actor=stage.actors.find(a=>a.key===key);
          if (!actor) continue;
          touched.add(actor);
          const p=mix(a.points[role],b.points[role]);
          const feet=project(m,p,aspect,viewport);
          const head=project(m,[p[0],p[1]+p[3],p[2]],aspect,viewport);
          const height=feet && head && feet[1]-head[1];
          actor.shotClipped=!(height>0 && Number.isFinite(height));
          if (!actor.shotClipped) position(key,feet[0],feet[1],height,p[3]);
        }
      },
      exit(){touched.forEach(clear);}
    };
  }
  window.BattleProjection={registerMaterial,applyMaterials,video:e=>videos.get(e),scene:e=>scenes.has(e),extra:e=>extras.get(e),attachment,calibration:fx=>calibration.get(fx),load,project,validate,has:event=>tracks.has(event),worldHeight:id=>worldHeights.get(id)};
  window.BattlePresentation.register(30,begin);
})();
