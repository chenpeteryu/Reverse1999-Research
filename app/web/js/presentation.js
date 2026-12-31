// Timeline time is relative to the skill, clip delays to the first action.
(() => {
  const adapters = new Map();
  let active = null;
  function register(type, handler) {
    if (!Number.isInteger(type) || typeof handler !== "function") throw new TypeError("track handler");
    adapters.set(type, handler);
    return () => { if (adapters.get(type) === handler) adapters.delete(type); };
  }

  function play(ctx) {
    active?.stop();
    const { skill, caster, target, defenders, stage, hud, backdrop, layer } = ctx;
    const tracks = skill.presentationEvents.slice().sort((a,b) => a.startMs-b.startMs);
    const end = Math.max(...tracks.map(e => e.startMs+e.durationMs));
    const actionStart = tracks.find(e => e.type === 9)?.startMs ?? 0;
    const actors = stage.actors.slice();
    const field=stage.field;
    const team=field?.get(caster)?.team;
    const sameTeam=key=>Boolean(team && field.get(key)?.team===team);
    const opponent=key=>Boolean(team && field.get(key)?.team && !sameTeam(key));
    const owner = actors.find(a => a.key === caster);
    const start = performance.now();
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
    function position(key, x, baseline, height, worldHeight) {
      const actor = stage.actors.find(a => a.key === key);
      if (actor && [x,baseline,height].every(Number.isFinite) && height > 0)
        actor.shotPlacement = {x, baseline, height, worldHeight};
    }
    function camera(x, y, zoom) {
      if (![x,y,zoom].every(Number.isFinite) || zoom <= 0) return;
      for (const el of [document.getElementById("spine-canvas"), layer, backdrop])
        if (el) el.style.transform = "translate("+x*100+"%,"+y*100+"%) scale("+zoom+")";
    }
    for (const el of [document.getElementById("spine-canvas"), layer, backdrop])
      if (el) style(el, "transform", el.style.transform);
    function enter(event) {
      const {type,params:p,startMs} = event;
      if (type === 10) return; // Audio intentionally ignored.
      const extension = adapters.get(type);
      if (extension) return extension({event,caster,target,defenders,stage,position,camera});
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
      // Only instantiate an animation present on the exact caster skeleton.
      if (type === 11 && owner?.available.includes(p[1]) && p[0]?.includes("["+ctx.skin+"]")) {
        const skeleton = new window.spine.Skeleton(owner.data);
        skeleton.scaleX = owner.skeleton.scaleX;
        const state = new window.spine.AnimationState(new window.spine.AnimationStateData(owner.data));
        state.setAnimation(0,p[1],false);
        const extra = {...owner, key:caster+"/extra/"+(p[5] || startMs), skeleton,state,
          currentAnimation:p[1],shotAlpha:1};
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
    function stop() {
      if (stopped) return;
      stopped = true;
      cancelAnimationFrame(frame);
      for (const handler of running.values()) release(handler);
      for (const a of actors) {
        delete a.shotAlpha;
        delete a.shotOrder;
        delete a.shotPlacement;
      }
      for (const undo of restore.reverse()) undo();
      layer?.querySelectorAll(".skill-frame").forEach(el => el.remove());
      if (owner?.idle && stage.actors.includes(owner)) {
        owner.state.setAnimation(0,owner.idle,true);
        owner.currentAnimation = owner.idle;
      }
      active = null;
      resolve();
    }
    function tick(now) {
      if (stopped) return;
      try {
        const ms = now-start;
        if (ms >= end) return stop();
        for (const [event,handler] of running) {
          if (ms >= event.startMs+event.durationMs) {
            release(handler);
            running.delete(event);
          }
        }
        while (index < tracks.length && tracks[index].startMs <= ms) {
          const event = tracks[index++];
          const handler = enter(event);
          if (ms >= event.startMs+event.durationMs) release(handler);
          else running.set(event,handler);
        }
        for (const [event,handler] of running) handler?.sample?.(ms-event.startMs);
        for (const [actor,f] of fade)
          actor.shotAlpha = f.from+(f.to-f.from)*(f.ms>0 ? Math.min(1,(ms-f.startMs)/f.ms) : 1);
        frame = requestAnimationFrame(tick);
      } catch (error) { console.error(error); stop(); }
    }
    active = {stop};
    try { ctx.cast(start+actionStart); tick(start); }
    catch (error) { stop(); console.error(error); }
    return done;
  }
  window.BattlePresentation = {play,register,cancel:() => active?.stop(),playing:() => !!active};
})();
