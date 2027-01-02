// Timeline time is relative to the skill, clip delays to the first action.
(() => {
  const adapters = new Map();
  let active = null, serial=0;
  function register(type, handler) {
    if (!Number.isInteger(type) || typeof handler !== "function") throw new TypeError("track handler");
    adapters.set(type, handler);
    return () => { if (adapters.get(type) === handler) adapters.delete(type); };
  }

  const operations=new Set();
  function registerOperation(adapter) {
    for (const name of ["prepare","mount","schedule","finish"])
      if (typeof adapter?.[name]!=="function") throw new TypeError("operation "+name);
    operations.add(adapter);
    return ()=>operations.delete(adapter);
  }
  // Child clips run outside the parent timeline. No simulation commands are exposed.
  function beginOperation(ctx,event) {
    if (!ctx.step || !operations.size) return null;
    for (const adapter of operations) {
      const controller=new AbortController();
      const signal=controller.signal;
      const info={skill:ctx.skill,caster:ctx.caster,track:{...event,startMs:0},signal};
      let view,root,closed=false,skipping=false,resolve;
      const done=new Promise(r=>{resolve=r;});
      const children=[];
      function abort(skip=false) {
        if(signal.aborted)return;
        skipping=skip;
        try {if(skip && !closed)view?.skip?.();}catch(e){console.warn(e);}
        controller.abort();
        try {view?.abort?.();}catch(e){console.warn(e);}
        root?.remove();
        resolve();
      }
      try {
        const step=adapter.prepare(structuredClone(ctx.step),info);
        const items=step?.actEffect?.filter(item=>item.effectType===Number(event.params?.[0]));
        if (!items?.length || !step.events?.length) continue;
        root=document.createElement("div");
        root.style.cssText="position:absolute;inset:0;visibility:visible;pointer-events:none;z-index:25";
        ctx.layer.append(root);
        const host={
          auto:()=>!!adapter.auto?.(info),
          draw:(...args)=>adapter.draw?.(...args,info),
          accept(item) {
            if (closed || signal.aborted || item.index!==children.length+1 ||
                item.effect!==items[children.length]) return false;
            let job;
            try {job=skipping ? true : adapter.schedule(item,info);}
            catch(e){console.warn(e);return false;}
            if (!job) return false;
            children.push(Promise.resolve(job.done??job).catch(e=>console.warn(e)));
            return true;
          },
          finish(result) {
            if(closed || signal.aborted || children.length!==items.length)return;
            closed=true;
            Promise.all(children).then(async()=>{
              if(!signal.aborted && !skipping)await adapter.finish(result,info);
            }).catch(e=>console.warn(e)).finally(()=>{root.remove();resolve();});
          }
        };
        view=adapter.mount(root,info.track,step,host);
        if(!view?.abort || !view?.skip)throw new Error("Invalid operation handle");
        return {done,abort};
      } catch(e){abort();console.warn("Operation fallback",e);}
    }
    return null;
  }
  function play(ctx) {
    active?.stop();
    const { skill, caster, target, defenders, stage, hud, backdrop, layer } = ctx;
    const tracks = skill.presentationEvents.slice().sort((a,b) => a.startMs-b.startMs);
    const end = Math.max(skill.timeline && Number.isFinite(skill.durationMs)?skill.durationMs:0,...tracks.map(e => e.startMs+e.durationMs));
    const actionStart = tracks.find(e => e.type === 9)?.startMs ?? 0;
    const actors = stage.actors.slice();
    const field=stage.field;
    const team=field?.get(caster)?.team;
    const sameTeam=key=>Boolean(team && field.get(key)?.team===team);
    const opponent=key=>Boolean(team && field.get(key)?.team && !sameTeam(key));
    const hasCamera = tracks.some(e => e.type === 30 && window.BattleProjection?.has?.(e));
    const owner = actors.find(a => a.key === caster);
    let start,operation;
    const instanceId=++serial;
    function notify(phase,event,elapsed,reason) {
      const detail={phase,instanceId,castId:ctx.castId??instanceId,actor:caster,
        skill:skill.id,timeline:skill.timeline,targets:[...defenders],elapsedMs:elapsed,
        durationMs:end,reason};
      if(event)Object.assign(detail,{type:event.type,track:event.track??tracks.indexOf(event),
        startMs:event.startMs,params:[...(event.params||[])]});
      window.dispatchEvent(new CustomEvent("battle:visual-clock",{detail}));
    }
    const pending=[];
    const prepared = new Map();
    for (const event of tracks) {
      const rig = window.BattleProjection?.extra?.(event);
      if (!rig || rig.owner) continue;
      const key = "extra:"+rig.skeleton;
      stage.assets[key] = rig;
      pending.push(stage.loadSpine(key).then(entry => prepared.set(event,entry))
        .catch(error => console.warn("Extra rig unavailable",key,error)));
    }
    const running = new Map();
    const fade = new Map();
    const restore = [];
    let index = 0, frame, resolve, stopped = false;
    const done = new Promise(r => { resolve = r; });
    function style(el, key, value) {
      if (!el) return;
      const old = el.style[key];
      el.style[key] = value;
      restore.push(() => { el.style[key] = old; });
    }
    const cinematic=tracks.some(e=>window.BattleProjection?.scene?.(e));
    const hasMovie=tracks.some(e=>e.type===16 && window.BattleProjection?.video?.(e));
    if (cinematic || hasMovie) {
      const scene=document.createElement("div");
      scene.className="btl-effect-layer ritual-scene";
      scene.style.cssText="z-index:1;isolation:isolate";
      document.getElementById("spine-canvas").before(scene);
      const ui=document.getElementById("ui");
      style(ui,"visibility","hidden");
      style(layer,"visibility","visible");
      style(document.getElementById("btn-skip-presentation"),"visibility","visible");
      restore.push(()=>scene.remove());
    }
    function position(key, x, baseline, height, worldHeight) {
      const actor = stage.actors.find(a => a.key === key);
      if (actor && [x,baseline,height].every(Number.isFinite) && height > 0)
        actor.shotPlacement = {x, baseline, height, worldHeight};
    }
    const easeMove = (t, name) => {
      if (name === "InOutSine") return -(Math.cos(Math.PI * t) - 1) / 2;
      if (name === "OutCubic") return 1 - Math.pow(1 - t, 3);
      return t;
    };
    const worldHeightOf = (actor) => actor.shotPlacement?.worldHeight ||
      window.BattleProjection?.worldHeight?.(actor.characterId) || 1.2591644196221103;
    function applyMove(event) {
      const p = event.params || [];
      const select = String(p[0] ?? "");
      const targetType = Number(p[1]) || 0;
      const arc = Number(p[2]) || 0;
      const offsets = String(p[3] ?? "").split("#").filter(Boolean).map(part => {
        const v = part.split(",").map(Number);
        return [v[0] || 0, v[1] || 0, v[2] || 0];
      });
      const ease = p[4] || "Linear";
      const immediate = p[5] === "1";
      const duration = immediate ? 0 : Math.max(0, Number(event.durationMs) || 0);
      const aspect = (stage.width || innerWidth) / (stage.height || innerHeight) || 1.7777778;
      const isAlly = (actor) => sameTeam(actor.key);
      const find = (key) => actors.find(a => a.key === key) || null;
      const list = [];
      if (select === "1") list.push(find(caster));
      else if (select === "2") {
        const keys = [...defenders];
        if (!keys.length && target) keys.push(target);
        for (const key of keys) list.push(find(key));
      } else if (select === "3") for (const a of actors) { if (isAlly(a)) list.push(a); }
      else if (select === "4") for (const a of actors) { if (opponent(a.key)) list.push(a); }
      const moving = list.filter(Boolean);
      const targetActor = target ? find(target) : null;
      const plans = [];
      moving.forEach((actor, index) => {
        const base = actor.placement;
        if (!base) return;
        const current = actor.shotPlacement || base;
        const worldHeight = worldHeightOf(actor);
        const sx = base.height / (worldHeight * aspect);
        const sy = base.height / worldHeight;
        const off = offsets[select === "2" ? index : 0] || offsets[0] || [0, 0, 0];
        let x = current.x;
        let baseline = current.baseline;
        if (targetType === 3) {
          x = base.x; baseline = base.baseline;
        } else {
          let ref = base;
          let refAlly = isAlly(actor);
          if (targetType === 1) { ref = find(caster)?.placement || base; refAlly = isAlly(find(caster) || actor); }
          else if (targetType === 2) {
            ref = targetActor?.placement || base;
            refAlly = targetActor ? isAlly(targetActor) : isAlly(actor);
          }
          if (targetType === 0) {
            x = 0.5 + (isAlly(actor) ? -off[0] : off[0]) * sx;
            baseline = 0.5 - off[1] * sy;
          } else if (targetType === 4) {
            x = 0.5 + off[0] * sx;
            baseline = 0.5 - off[1] * sy;
          } else if (targetType === 5) {
            x = current.x + (isAlly(actor) ? off[0] : -off[0]) * sx;
            baseline = current.baseline - off[1] * sy;
          } else {
            x = ref.x + (refAlly ? -off[0] : off[0]) * sx;
            baseline = ref.baseline - off[1] * sy;
          }
        }
        plans.push({ actor, startX: current.x, startBaseline: current.baseline,
          endX: x, endBaseline: baseline, height: base.height, worldHeight });
      });
      if (!plans.length) return;
      return {
        sample(ms) {
          const raw = duration > 0 ? Math.max(0, Math.min(1, ms / duration)) : 1;
          const t = easeMove(raw, ease);
          for (const plan of plans) {
            plan.actor.shotPlacement = {
              x: plan.startX + (plan.endX - plan.startX) * t,
              baseline: plan.startBaseline + (plan.endBaseline - plan.startBaseline) * t -
                Math.sin(Math.PI * raw) * arc * (plan.height / plan.worldHeight),
              height: plan.height, worldHeight: plan.worldHeight,
            };
          }
        },
      };
    }
    function camera(x, y, zoom) {
      if (![x,y,zoom].every(Number.isFinite) || zoom <= 0) return;
      for (const el of [document.getElementById("spine-canvas"), layer, backdrop])
        if (el) el.style.transform = "translate("+x*100+"%,"+y*100+"%) scale("+zoom+")";
    }
    for (const el of [document.getElementById("spine-canvas"), layer, backdrop])
      if (el) style(el, "transform", el.style.transform);
    function enter(event,elapsed) {
      const {type,params:p,startMs} = event;
      notify("node",event,elapsed);
      if(stopped)return;
      if(type===7 && (p[8] || p[9] || p[11])){
        ctx.globalEffect?.(event,start+startMs);
        return;
      }
      if(type===42 && event.params?.[11])ctx.impact?.(event,elapsed);
      if(type===3){ctx.impact?.(event,elapsed);return;}
      if(type===57) {
        const canvases=ctx.buff?.(event)||[];
        return {exit(){for(const el of canvases)el.remove()}};
      }
      if (type===16) {
        const path=window.BattleProjection?.video?.(event);
        if (!path) return;
        const video=document.createElement("video");
        video.muted=true;
        video.dataset.timelineClip=p[0];
        video.playsInline=true;
        video.style.cssText="position:absolute;inset:0;width:100%;height:100%;object-fit:contain;background:black;z-index:20";
        video.src="/resources/"+path;
        layer.appendChild(video);
        video.play().catch(err=>{if(video.isConnected)console.warn("Timeline video",err)});
        return {exit(){video.pause(); video.removeAttribute("src"); video.load(); video.remove();}};
      }
      if (type === 10) return; // Audio intentionally ignored.
      const extension = adapters.get(type);
      if (extension) return extension({event,skill,caster,target,defenders,stage,position,camera});
      if (type === 0 && !hasCamera) return applyMove(event);
      if (type === 8 || type === 28) {
        if (!ctx.hit) return;
        const targets = defenders && defenders.size ? [...defenders] : (target ? [target] : []);
        const index=Number(p[5]);
        for (const [i,key] of targets.entries()) if(!(index>0)||i===index-1) ctx.hit(key,event);
        return;
      }
      if (type === 9) stage.playOneShot(caster,p[0]);
      if (type === 26 && backdrop) {
        const old = backdrop.style.visibility;
        backdrop.style.visibility = "hidden";
        return {exit: () => { backdrop.style.visibility = old; }};
      }
      if (type === 20) {
        for (const h of hud) style(h.element,"visibility",p[0] === "1" ? "visible" : "hidden");
      }
      if (type === 13) {
        for (const actor of actors) {
          if (!field?.has(actor.key) || !team) continue;
          const ally = sameTeam(actor.key);
          const mode = Number(p[ally ? 0 : 1]);
          const selected = ally ? actor.key === caster : defenders.has(actor.key);
          const visible = mode === 2 ? selected : mode === 3 ? !selected :
            mode === 4 ? actor.key === target : mode !== 0;
          fade.set(actor,{from:actor.shotAlpha ?? 1,to:Number(visible),startMs,ms:Number(p[2])*1000});
        }
      }
      if (type === 21) {
        for (const a of actors) {
          const order = a === owner ? Number(p[0]) : opponent(a.key) ? Number(p[1]) : -1;
          if (order >= 0) a.shotOrder = order;
        }
        return {exit: () => actors.forEach(a => delete a.shotOrder)};
      }
      if (type === 11 && owner) {
        const spec=window.BattleProjection?.extra?.(event);
        const source=spec && !spec.owner ? prepared.get(event) : owner;
        if (!source?.available.includes(p[1]) || (!spec && !p[0]?.includes("["+ctx.skin+"]"))) return;
        const skeleton = new window.spine.Skeleton(source.data);
        skeleton.scaleX = owner.skeleton.scaleX;
        const state = new window.spine.AnimationState(new window.spine.AnimationStateData(source.data));
        state.setAnimation(0,p[1],false);
        const extra = {...owner, key:caster+"/extra/"+(p[5] || startMs), skeleton,state,
          currentAnimation:p[1],shotAlpha:1};
        const pose=spec?.placements?.[p[5]];
        extra.data=source.data; extra.available=source.available; extra.bounds=source.bounds || owner.bounds;
        if (pose) {
          delete extra.shotPlacement;
          delete extra.shotClipped;
          extra.placement=pose;
          extra.bounds=spec.bounds || source.bounds;
          extra.fitPose=!!pose.fit;
          extra.data=source.data;
          extra.available=source.available;
        }
        extra.trackExtra=p;
        extra.trackSkin=p[0]?.match(/(?:^|_).?(\d{6})/)?.[1] || String(ctx.skin);
        stage.actors.push(extra);
        return {exit: () => {
          const i = stage.actors.indexOf(extra);
          if (i >= 0) stage.actors.splice(i,1);
        }};
      }
    }
    function release(handler) {
      try { handler?.exit?.(); } catch (err) { console.warn(err); }
    }
    function stop(completed=false,reason="cancel") {
      if (stopped) return;
      stopped = true;
      operation?.abort(reason==="skip");
      cancelAnimationFrame(frame);
      for (const handler of running.values()) release(handler);
      for (const a of actors) {
        delete a.entityMotion;
        delete a.shotAlpha;
        delete a.shotOrder;
        delete a.shotPlacement;
      }
      ctx.positionHud?.();
      for (const undo of restore.reverse()) undo();
      layer?.querySelectorAll(".skill-frame").forEach(el => {
        if(!el.dataset.visualOwner || !completed)el.remove();
      });
      if(!completed)ctx.abortVisuals?.();
      if (owner?.idle && stage.actors.includes(owner)) {
        owner.state.setAnimation(0,owner.idle,true);
        owner.currentAnimation = owner.idle;
      }
      active = null;
      notify("end",null,start==null?0:performance.now()-start,completed?"complete":reason);
      resolve(completed);
    }
    function tick(now) {
      if (stopped) return;
      try {
        const ms = now-start;

        for (const [event,handler] of running) {
          if (ms >= event.startMs+event.durationMs) {
            release(handler);
            running.delete(event);
          }
        }
        while (index < tracks.length && tracks[index].startMs <= ms) {
          const event = tracks[index++];
          if (event.type===54 && (operation=beginOperation(ctx,event))) {
            const paused=performance.now();
            operation.done.then(()=>{
              if(stopped)return;
              operation=null;
              start+=performance.now()-paused;
              frame=requestAnimationFrame(tick);
            });
            return;
          }
          const handler = enter(event,ms);
          if(stopped){release(handler);return;}
          if (ms >= event.startMs+event.durationMs) release(handler);
          else running.set(event,handler);
        }
        if(ms>=end) return stop(true);
        // Entity tracks modify the local Spine transform before projection.
        for (const [e,h] of running) if(e.type!==30) h?.sample?.(ms-e.startMs);
        for (const [e,h] of running) if(e.type===30) h?.sample?.(ms-e.startMs);
        ctx.positionHud?.();
        for (const [actor,f] of fade)
          actor.shotAlpha = f.from+(f.to-f.from)*(f.ms>0 ? Math.min(1,(ms-f.startMs)/f.ms) : 1);
        frame = requestAnimationFrame(tick);
      } catch (error) { console.error(error); stop(); }
    }
    active = {stop};
    function begin() {
      if (stopped) return;
      start=performance.now();
      try { notify("start",null,0); if(!stopped){ctx.cast(start+actionStart);tick(start);} }
      catch (error) { stop(); console.error(error); }
    }
    if (pending.length) Promise.all(pending).then(begin); else begin();
    return done;
  }
  window.BattlePresentation = {play,register,registerOperation,skip:()=>active?.stop(false,"skip"),cancel:reason => active?.stop(false,reason),playing:() => !!active};
})();
