/* ASFD / 即兴咒语（启示）UI + 触发特效 for the research App.
 * Evidence: docs/R138_ASFD_INSPIRATION_HANDOFF.md; 4.2.0/190 client Lua + UI sprites + VFX bake. */
(() => {
  "use strict";
  const SPRITE_BASE = "/extensions/inspiration/art/";
  const ASSET_BASE = SPRITE_BASE + "vfx/";
  const ASFD_SKILLS = new Set(["2240001", "31410001", "31411001"]);
  const LOCAL_IMPROV_SKILLS = new Set(["2240002"]);
  const SCALE_PER_ORTHO = 2.8735632183908044; // VfxBaker SCALE_PER_ORTHO
  const ORTHO_REF = 8.0; // 4.2 ASFD const emitter framing (VfxBaker finalOrthoSize=8)
  const EMITTER_POS = {
    1: { x: 7.92, y: 4.2 },
    2: { x: 7.92, y: 5.0 },
    3: { x: 6.8, y: 4.63 },
    4: { x: 6.8, y: 4.63 },
  };
  const VARIANTS = {
    default: { name: "default", emitter: "asfd_fz", endEmitter: "asfd_fz_end", missiles: ["asfd_fx"], hits: ["asfd_hit"], sceneEmitter: 1, flyPath: 1, priority: 1 },
    bkle: { name: "asfd_bkle（芭卡洛儿）", emitter: "asfd_bkle_fz", endEmitter: "asfd_bkle_fz_end", missiles: ["asfd_bkle_fx"], hits: ["asfd_bkle_hit"], sceneEmitter: 1, flyPath: 1, priority: 10 },
    bklepf1: { name: "asfd_bklepf1（芭卡洛儿310803）", emitter: "asfd_bklepf1_fz", endEmitter: "asfd_bklepf1_fz_end", missiles: ["asfd_bklepf1_fx"], hits: ["asfd_bklepf1_hit"], sceneEmitter: 3, flyPath: 1, priority: 10 },
    alf: { name: "asfd_alf（阿莱夫）", emitter: "asfd_alf_fz", endEmitter: "asfd_alf_fz_end", missiles: ["asfd_alf_fx_1", "asfd_alf_fx_2", "asfd_alf_fx_3"], hits: ["asfd_alf_hit"], sceneEmitter: 2, flyPath: 2, priority: 11 },
    v3a1: { name: "v3a1_asfd_alf（阿莱夫311303）", emitter: "v3a1_asfd_alf_fz", endEmitter: "v3a1_asfd_alf_fz_end", missiles: ["v3a1_asfd_alf_fx_1", "v3a1_asfd_alf_fx_2", "v3a1_asfd_alf_fx_3"], hits: ["v3a1_asfd_alf_hit"], sceneEmitter: 2, flyPath: 2, priority: 11 },
    v4a1: { name: "v4a1_asfd_alf（阿莱夫311304）", emitter: "v4a1_asfd_alf_fz", endEmitter: "v4a1_asfd_alf_fz_end", missiles: ["v4a1_asfd_alf_fx_1", "v4a1_asfd_alf_fx_2", "v4a1_asfd_alf_fx_3"], hits: ["v4a1_asfd_alf_fx_hit"], sceneEmitter: 2, flyPath: 2, priority: 11 },
    lsj: { name: "v3a4_asfd_lsj（鹭鸶剪）", emitter: "v3a4_asfd_lsj_fz", endEmitter: "v3a4_asfd_lsj_fz_end", missiles: ["v3a4_asfd_lsj_feijian_2", "v3a4_asfd_lsj_feijian_1"], hits: ["v3a4_asfd_lsj_feijian_2_hit", "v3a4_asfd_lsj_feijian_1_hit"], sceneEmitter: 4, flyPath: 3, priority: 15 },
  };

  let meta = null;
  let metaPromise = null;
  const active = { tokens: new Set(), timers: new Set(), veils: new Set(), raf: new Set(), energyEl: null };
  let lastEnergy = null;

  function esc(value) {
    return String(value ?? "").replace(/[&<>"']/g, (ch) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[ch]));
  }
  function img(name, cls = "", alt = "") {
    return `<img class="${cls}" src="${SPRITE_BASE}${name}" alt="${esc(alt)}" draggable="false">`;
  }
  function isAsfdSkill(skillId) { return ASFD_SKILLS.has(String(skillId ?? "")); }
  function isLocalImprovSkill(skillId) { return LOCAL_IMPROV_SKILLS.has(String(skillId ?? "")); }

  function badgeHtml(energy) {
    const n = Math.max(0, Math.trunc(Number(energy) || 0));
    if (!n) return "";
    return `<span class="hc-asfd-badge" data-energy="${n}" title="牌面启示 ×${n}">
      ${img("asfd_icon03.png", "asfd-badge-base", "")}
      ${img("asfd_icon07.png", "asfd-badge-cri1", "")}
      ${img("asfd_icon02.png", "asfd-badge-cri2", "")}
      ${img("asfd_icon05.png", "asfd-badge-icon2", "")}
      ${img("asfd_icon01.png", "asfd-badge-icon1", "")}
      ${img("asfd_icon06.png", "asfd-badge-ying", "")}
      <b class="asfd-badge-num">${n}</b>
    </span>`;
  }

  function cardHtml(card) {
    const careerRaw = card.asfdCareer ?? card.career ?? 1;
    const wood = String(careerRaw).toLowerCase() === "wood" || Number(careerRaw) === 2;
    const theme = wood ? "wood" : "star";
    const bg = wood ? "card_asfd2.png" : "card_asfd.png";
    const inner = wood ? "asfd_2_bg.png" : "asfd_bg.png";
    const ring1 = wood ? "asfd_2_01.png" : "asfd03.png";
    const ring2 = wood ? "asfd_2_02.png" : "asfd04.png";
    const tri1 = wood ? "asfd_2_05.png" : "asfd01.png";
    const tri2 = wood ? "asfd_2_04.png" : "asfd02.png";
    const n = Math.max(0, Math.trunc(Number(card.asfdEmitterEnergy ?? card.emitterEnergy ?? card.energy ?? 0) || 0));
    const overlay = `<span class="asfd-overlay-mask">
      ${img("asfd_bg2.png", "asfd-overlay-bg", "")}
      ${img("asfd08.png", "asfd-overlay-frame", "")}
      ${img("edge_01.png", "asfd-overlay-edge", "")}
    </span>`;
    return `<span class="hc-frame asfd-special ${theme}" data-skill="${esc(String(card.skillId))}" data-energy="${n}">
      <span class="asfd-card-stage">
        <span class="asfd-card-bg">${img(bg, "", "")}</span>
        <span class="asfd-card-icon">${img(inner, "asfd-card-inner", "")}
          <span class="asfd-card-noise">${img("ui_noise_011.png", "", "")}</span>
          <span class="asfd-card-rings">${img(ring1, "asfd-ring1", "")}${img(ring2, "asfd-ring2", "")}${img(tri1, "asfd-tri1", "")}${img(tri2, "asfd-tri2", "")}</span>
        </span>
        <span class="asfd-card-open">${overlay}</span>
        <span class="asfd-card-agg">${overlay}</span>
        <span class="asfd-card-num">${n}</span>
        <span class="asfd-card-tag">${img("attribute_asfd.png", "", "即兴咒语")}</span>
      </span>
    </span>`;
  }

  async function ensureMeta() {
    if (meta) return meta;
    if (!metaPromise) metaPromise = fetch(SPRITE_BASE + "vfx-meta.json", { cache: "no-store" }).then((r) => r.json()).then((doc) => {
      meta = doc.assets || {};
      return meta;
    }).catch(() => { meta = {}; return meta; });
    return metaPromise;
  }

  function numId(value) {
    const m = String(value ?? "").match(/(\d{3,})$/);
    return m ? Number(m[1]) : Number(value) || 0;
  }
  function entityNum(e, keys) {
    for (const k of keys) {
      if (e && e[k] !== undefined && e[k] !== null && e[k] !== "") return numId(e[k]);
    }
    return 0;
  }
  function teamEntities(localState) {
    const list = localState?.battle?.entities || localState?.entities || [];
    return Array.isArray(list) ? list : [];
  }
  function pickVariant(localState, skinResolver = null) {
    const allies = teamEntities(localState).filter((e) => String(e.team || "") === "ally" || String(e.side || "") === "1");
    const has = (id) => allies.some((e) => entityNum(e, ["characterId", "numericId", "heroId", "modelId"]) === id);
    const skinOf = (id) => {
      const e = allies.find((x) => entityNum(x, ["characterId", "numericId", "heroId", "modelId"]) === id);
      const fromEntity = e ? entityNum(e, ["originSkin", "skinId", "skin", "currentSkin"]) : 0;
      if (fromEntity) return fromEntity;
      try { return Number(skinResolver?.(id)) || 0; } catch (_) { return 0; }
    };
    const m=localState?.mechanics;
    const field=m?.circle || m?.objects?.find(o=>o.kind==="field");
    const circle=Number(field?.id ?? field?.key);
    const source=field?.source || field?.owner;
    const team=field?.team || teamEntities(localState).find(e=>e.entityId===source)?.team;
    if (field && team!=="enemy" && field.left!==0 &&
        (field.asfdVariant==="lsj" || (circle>=40001 && circle<=45004 && circle%1000>=1 && circle%1000<=4)))
      return VARIANTS.lsj;
    if (has(3113)) {
      const skin = skinOf(3113);
      if (skin === 311304) return VARIANTS.v4a1;
      if (skin === 311303) return VARIANTS.v3a1;
      return VARIANTS.alf;
    }
    if (has(3108)) {
      const skin = skinOf(3108);
      if (skin === 310803) return VARIANTS.bklepf1;
      return VARIANTS.bkle;
    }
    return VARIANTS.default;
  }

  function projectWorld(wx, wy, stage) {
    // Calibrate the emitter plane to the battle viewport. Keep variant offsets.
    const aspect = stage?.width>0 && stage?.height>0 ? stage.width/stage.height : 16/9;
    return { x: 0.795 + (wx-7.92)/(2*ORTHO_REF*aspect), y: 0.203 - (wy-4.2)/(2*ORTHO_REF) };
  }
  function actorCenter(key, placements) {
    const place = placements?.get?.(key) || null;
    if (!place) return { x: 0.78, y: 0.48 };
    return { x: place.x, y: place.baseline - place.height * 0.5 };
  }
  function easeInOut(t) { return -(Math.cos(Math.PI * t) - 1) / 2; }

  function placeToken(token, x, y) {
    token.x = x; token.y = y;
    token.root.style.left = (x * 100).toFixed(3) + "%";
    token.root.style.top = (y * 100).toFixed(3) + "%";
  }

  function playClip(assetId, opts = {}) {
    const entry = meta?.[assetId];
    if (!entry) return null;

    const asset = { ...entry, layers: entry.blendLayers.map((blend,i)=>({
      blend, frames:Array.from({length:entry.frameCount},(_,n)=>entry.prefab+"/layer"+i+"/"+String(n).padStart(4,"0")+".png")
    })) };
    if (!asset || !Array.isArray(asset.layers)) return null;
    const layerHost = opts.layer;
    if (!layerHost) return null;
    const stem = entry.prefab;
    // finalOrtho = clipScale / SCALE_PER_ORTHO. The baked clip spans 2*finalOrtho
    // world units; the ASFD camera framing spans 2*ORTHO_REF. Convert that
    // fraction of the viewport height to vh.
    const baseSizeVh = (Number(entry.clipScale) || 1) / SCALE_PER_ORTHO * (100 / ORTHO_REF);
    const scale = Number(opts.scale) || 1;
    const root = document.createElement("div");
    root.className = "asfd-effect" + (opts.className ? " " + opts.className : "");
    root.dataset.asset = assetId;
    root.style.width = (baseSizeVh) + "vh";
    root.style.height = (baseSizeVh) + "vh";
    const anchor = asset.anchor || entry.anchor || { x: 0.5, y: 0.5 };
    root.style.transformOrigin = `${(Number(anchor.x) || 0.5) * 100}% ${(Number(anchor.y) || 0.5) * 100}%`;
    root.style.transform = `translate(${-(Number(anchor.x) || 0.5) * 100}%, ${-(Number(anchor.y) || 0.5) * 100}%) scale(${scale})`;
    const canvases = [];
    for (let li = 0; li < asset.layers.length; li++) {
      const layer = asset.layers[li];
      const canvas = document.createElement("canvas");
      canvas.className = "asfd-effect-layer";
      canvas.width = 1024; canvas.height = 1024;
      const blend = layer.blend || entry.blendLayers?.[li] || "normal";
      canvas.style.mixBlendMode = blend === "additive" ? "plus-lighter" : "normal";
      root.appendChild(canvas);
      canvases.push({ canvas, ctx: canvas.getContext("2d"), images: [], current: -1, frames: layer.frames || [] });
    }
    layerHost.appendChild(root);
    const token = {
      assetId, root, canvases, stopped: false, start: performance.now(), x: opts.x ?? 0.5, y: opts.y ?? 0.5,
      fps: Number(asset.fps || entry.fps) || 24,
      frameCount: Number(asset.frameCount || entry.frameCount) || 1,
      loop: Boolean(opts.loop ?? asset.loop ?? entry.loop),
      ttl: Number.isFinite(Number(opts.ttl)) && Number(opts.ttl) > 0 ? Number(opts.ttl) : null,
      stop() {
        if (this.stopped) return;
        this.stopped = true;
        if (this.raf) cancelAnimationFrame(this.raf);
        active.tokens.delete(this);
        root.remove();
      },
      setPosition(x, y) { placeToken(this, x, y); },
      draw(li, idx) {
        const layer = canvases[li];
        if (!layer || idx < 0 || idx >= layer.frames.length) return;
        layer.current = idx;
        const src = ASSET_BASE + layer.frames[idx];
        // Bound decoded frame retention during long casts.
        if (layer.images.length>3) layer.images=[];
        let im = layer.images[idx];
        if (!im) {
          im = new Image();
          im.onload = () => { if (layer.current === idx && !token.stopped) layer.ctx.drawImage(im, 0, 0, layer.canvas.width, layer.canvas.height); };
          im.onerror = () => {};
          layer.images[idx] = im;
          im.src = src;
          return;
        }
        if (im.complete && im.naturalWidth) layer.ctx.drawImage(im, 0, 0, layer.canvas.width, layer.canvas.height);
      },
      tick(now) {
        if (this.stopped) return;
        const age = now - this.start - (Number(opts.delayMs) || 0);
        if (age >= 0) {
          const frame = Math.floor(age * this.fps / 1000);
          for (let li = 0; li < canvases.length; li++) {
            const idx = this.loop ? (frame % this.frameCount) : Math.min(Math.max(frame, 0), this.frameCount - 1);
            if (canvases[li].current !== idx) {
              canvases[li].ctx.clearRect(0, 0, canvases[li].canvas.width, canvases[li].canvas.height);
              this.draw(li, idx);
            }
          }
          const limit = this.ttl ?? (!this.loop ? Math.min(30000, this.frameCount * 1000 / this.fps) : null);
          if (limit !== null && age >= limit) {
            this.stop();
            if (typeof opts.onDone === "function") opts.onDone();
            return;
          }
        }
        this.raf = requestAnimationFrame((t) => this.tick(t));
      },
    };
    placeToken(token, token.x, token.y);
    active.tokens.add(token);
    token.raf = requestAnimationFrame((t) => token.tick(t));
    return token;
  }

  function addTimer(fn, ms) {
    const id = window.setTimeout(() => { active.timers.delete(id); fn(); }, Math.max(0, ms));
    active.timers.add(id);
    return id;
  }
  function addVeil(_layer, startAtMs, endAtMs) {
    // Original light/direct.m_Color.a dims the 3D/scene layer, below the HUD.
    // #app children: backdrop z0, spine-canvas z2, #ui z3. Append the veil
    // after spine-canvas at z2 so it covers the scene but not the HUD.
    const host = document.getElementById("app");
    if (!host) return null;
    const veil = document.createElement("div");
    veil.className = "asfd-veil";
    host.appendChild(veil);
    active.veils.add(veil);
    const startAnim = veil.animate([{ opacity: 0 }, { opacity: 0.7 }], { duration: 333, fill: "forwards", easing: "linear" });
    const t = addTimer(() => {
      try {
        veil.animate([{ opacity: 0.7 }, { opacity: 0 }], { duration: 400, fill: "forwards", easing: "linear" });
      } catch (_) {}
      addTimer(() => { active.veils.delete(veil); veil.remove(); }, 420);
    }, Math.max(0, endAtMs - startAtMs - 400));
    veil._asfdStartAnim = startAnim;
    return veil;
  }

  function animateCards(selector, className, durationMs = 700) {
    document.querySelectorAll(selector).forEach((el) => {
      el.classList.remove(className);
      void el.offsetWidth;
      el.classList.add(className);
      addTimer(() => el.classList.remove(className), durationMs);
    });
  }

  async function playImprovised(ctx = {}) {
    await ensureMeta();
    const { event, events = [], index = -1, localState, assets = {}, placements, stage, layer, skip = false } = ctx;
    if (skip) return { ok: false, skipped: true };
    if (!meta || !Object.keys(meta).length) return { ok: false, reason: "missing vfx-meta" };
    const variant = pickVariant(localState, ctx.skinResolver || null);
    const impacts = new Map();
    // Targets: following damage recipients until the next non-improv cast.
    const targets = [];
    for (let i = index + 1; i < events.length; i++) {
      const e = events[i];
      const ty = String(e?.type || "");
      if (ty === "cast") {
        const sk = Number(e.skill);
        if (!LOCAL_IMPROV_SKILLS.has(String(sk))) break;
        continue;
      }
      if (ty === "damage" && String(e.skill)===String(event.skill) && (!e.kind || e.kind==="primary")) {
        const t = e.recipient || e.target;
        if (t && placements?.has(String(t))) { impacts.set(e,targets.length);targets.push(String(t)); }
      }
      if (ty === "replay_end" || ty === "finished") break;
    }
    const hits=targets.length;
    if (!hits) return {ok:false};
    const started=performance.now();
    const emitterWorld = EMITTER_POS[variant.sceneEmitter] || EMITTER_POS[1];
    const emitterStart = projectWorld(emitterWorld.x, emitterWorld.y, stage);
    const emitterAsset = "asfd.vfx." + variant.emitter;
    const emitterToken = playClip(emitterAsset, { assets, layer, x: emitterStart.x, y: emitterStart.y, loop: true });
    // onEmitterEnergyChange: special ASFD cards play aggrandizement (0.6667s).
    // Allocated card badges play open (0.3333s) when allocation is done.
    animateCards(".hc-frame.asfd-special", "asfd-aggrandizing", 680);
    animateCards(".hc-asfd-badge", "asfd-badge-open", 360);
    const interval = (i) => Math.max(0.1, 0.4 - (i - 1) * 0.04);
    const flyDuration = (i) => Math.max(0.2, 0.5 - (i - 1) * 0.04);
    let launchAt = 0.6; // emitterWaitTime
    const sequence = [];
    for (let i = 1; i <= hits; i++) {
      if (i > 1) launchAt += interval(i);
      const targetKey = targets[i - 1];
      const target = actorCenter(targetKey, placements);
      const startJitter = { x: (Math.random() - 0.5) * 0.04, y: (Math.random() - 0.5) * 0.04 };
      const start = { x: emitterStart.x + startJitter.x, y: emitterStart.y + startJitter.y };
      const missileName = variant.name.startsWith("v3a4") ? variant.missiles[i >= 3 ? 1 : 0] : variant.missiles[Math.floor(Math.random() * variant.missiles.length)];
      const hitName = variant.name.startsWith("v3a4") ? variant.hits[i >= 3 ? 1 : 0] : variant.hits[0];
      const dur = flyDuration(i) * 1000;
      const control = variant.flyPath === 1
        ? { x: (start.x + target.x) / 2 + (Math.random() - 0.5) * 0.10, y: Math.min(start.y, target.y) - 0.04 - Math.random() * 0.04 }
        : null;
      sequence.push({ i, launchAtMs: launchAt * 1000, dur, start, target, missileName, hitName, control });
    }
    const last = sequence[sequence.length - 1];
    const endAtMs = last.launchAtMs + last.dur + 1200;
    const veil = addVeil(layer, 0, endAtMs);
    let completed = 0;
    const total = sequence.length;
    sequence.forEach((step) => {
      addTimer(() => {
        const missileToken = playClip("asfd.vfx." + step.missileName, { assets, layer, x: step.start.x, y: step.start.y });
        const t0 = performance.now();
        let rafId = 0;
        const move = (now) => {
          active.raf.delete(rafId);
          if (!missileToken || missileToken.stopped) return;
          const t = Math.max(0, Math.min(1, (now - t0) / step.dur));
          const e = easeInOut(t);
          let x, y;
          if (step.control) {
            const u = 1 - e;
            x = u * u * step.start.x + 2 * u * e * step.control.x + e * e * step.target.x;
            y = u * u * step.start.y + 2 * u * e * step.control.y + e * e * step.target.y;
          } else {
            x = step.start.x + (step.target.x - step.start.x) * e;
            y = step.start.y + (step.target.y - step.start.y) * e;
          }
          missileToken.setPosition(x, y);
          if (t >= 1) {
            missileToken.stop();
            playClip("asfd.vfx." + step.hitName, { assets, layer, x: step.target.x, y: step.target.y, ttl: 1200 });
            completed++;
            return;
          }
          rafId = requestAnimationFrame(move);
          active.raf.add(rafId);
        };
        rafId = requestAnimationFrame(move);
        active.raf.add(rafId);
      }, step.launchAtMs);
    });
    addTimer(() => {
      if (emitterToken && !emitterToken.stopped) emitterToken.stop();
      const endToken = playClip("asfd.vfx." + variant.endEmitter, { assets, layer, x: emitterStart.x, y: emitterStart.y });
      // endToken self-terminates from its clip duration.
    }, endAtMs);
    return { ok:true,variant:variant.name,hits,targets,durationMs:endAtMs+1000,
      due(e){const step=sequence[impacts.get(e)];return step ? started+step.launchAtMs+step.dur : 0;}
    };
  }

  function cancelAll() {
    for (const id of active.timers) clearTimeout(id);
    active.timers.clear();
    for (const id of active.raf) cancelAnimationFrame(id);
    active.raf.clear();
    for (const token of Array.from(active.tokens)) token.stop();
    active.tokens.clear();
    for (const veil of Array.from(active.veils)) { try { veil.getAnimations?.().forEach(a => a.cancel()); } catch (_) {} veil.remove(); }
    active.veils.clear();
    document.querySelectorAll(".asfd-aggrandizing, .asfd-badge-open, .asfd-energy-open, .asfd-energy-click").forEach((el) => el.classList.remove("asfd-aggrandizing", "asfd-badge-open", "asfd-energy-open", "asfd-energy-click"));
  }

  function ensureEnergyBar() {
    if (active.energyEl && active.energyEl.isConnected) return active.energyEl;
    const host = document.getElementById("screen-battle");
    if (!host) return null;
    const el = document.createElement("div");
    el.id = "asfd-energy";
    el.className = "asfd-energy";
    el.hidden = true;
    el.setAttribute("role", "meter");
    el.setAttribute("aria-label", "启示");
    el.innerHTML = `<div class="asfd-energy-icon">
      ${img("asfd_icon03.png", "asfd-energy-bg", "")}
      ${img("asfd_icon02.png", "asfd-energy-cri2", "")}
      ${img("asfd_icon04.png", "asfd-energy-cri1", "")}
      ${img("asfd_icon05.png", "asfd-energy-icon2", "")}
      ${img("asfd_icon01.png", "asfd-energy-icon1", "")}
      ${img("asfd_icon06.png", "asfd-energy-ying", "")}
      ${img("glow_009_xs.png", "asfd-energy-glow", "")}
      <b class="asfd-energy-num">0</b>
    </div>`;
    host.appendChild(el);
    active.energyEl = el;
    return el;
  }

  function setEnergy(total, opts = {}) {
    const el = ensureEnergyBar();
    if (!el) return;
    const inspire = Boolean(opts.inspire);
    const value = Math.max(0, Math.trunc(Number(total) || 0));
    if (!inspire) {
      if (!el.hidden) {
        el.classList.add("asfd-energy-closing");
        addTimer(() => {
          if (!el.classList.contains("asfd-energy-closing")) return;
          el.hidden = true;
          el.classList.remove("asfd-energy-closing", "asfd-energy-open", "asfd-energy-click");
        }, 170);
      } else {
        el.classList.remove("asfd-energy-open", "asfd-energy-click");
      }
      lastEnergy = 0;
      return;
    }
    const wasHidden = el.hidden;
    const changed = lastEnergy !== value;
    el.hidden = false;
    el.classList.remove("asfd-energy-closing");
    el.querySelector(".asfd-energy-num").textContent = String(value);
    el.title = opts.derived
      ? `队伍启示能量 ${value}（本地派生：待分配 ${opts.pool ?? 0} + 手牌 ${opts.allocated ?? 0}；本地引擎未产生原版 effect 275）`
      : `队伍启示能量 ${value}（state.asfdEnergy.mySide；手牌已分配 ${opts.allocated ?? 0}，发射源 ${opts.emitter ?? "—"}）`;
    el.setAttribute("aria-valuenow", String(value));
    if (wasHidden) {
      el.classList.remove("asfd-energy-open");
      void el.offsetWidth;
      el.classList.add("asfd-energy-open");
      addTimer(() => el.classList.remove("asfd-energy-open"), 360);
    } else if (changed) {
      el.classList.remove("asfd-energy-click");
      void el.offsetWidth;
      el.classList.add("asfd-energy-click");
      addTimer(() => el.classList.remove("asfd-energy-click"), 120);
    }
    lastEnergy = value;
  }

  function playBadgeRipple() {
    document.querySelectorAll(".hc-asfd-badge").forEach((el) => {
      el.classList.remove("asfd-badge-open");
      void el.offsetWidth;
      el.classList.add("asfd-badge-open");
      addTimer(() => el.classList.remove("asfd-badge-open"), 350);
    });
  }

  window.ASFD = {
    isAsfdSkill, isLocalImprovSkill, badgeHtml, cardHtml, playImprovised, cancelAll, setEnergy,
    ensureEnergyBar, playBadgeRipple, pickVariant, variants: VARIANTS, sprites: SPRITE_BASE,
    metaReady: ensureMeta,
  };
})();
