// Row-major world-to-clip matrices, column vectors, positive w in front.
(() => {
  const calibration = new WeakMap();
  const tracks = new WeakMap();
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
        if (e.type!==30 || !Object.hasOwn(data.tracks,e.params[0])) continue;
        tracks.set(e,validate(data.tracks[e.params[0]],e.durationMs));
      }
    }
  }

  function begin({event,stage,caster,target,defenders,position}) {
    const track=tracks.get(event);
    if (!track) return;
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
  window.BattleProjection={attachment,calibration:fx=>calibration.get(fx),load,project,validate,has:event=>tracks.has(event)};
  window.BattlePresentation.register(30,begin);
})();
