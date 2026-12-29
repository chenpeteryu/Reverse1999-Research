/* Local Spine 4.2.36 viewer for the extracted character 37 assets. */
(() => {
  "use strict";

  const ART_ROOT = "extracted/37/art";
  const FORMS = [
    {
      id: "306601",
      label: "37 · 默认",
      en: "Default / v1a4",
      base: "roles__v1a4_306601_37",
      kind: "skel",
      skeleton: "306601_37_fight",
      atlas: "306601_37",
      page: "306601_37.png",
    },
    {
      id: "306601_s",
      label: "37 · 替换形态 S",
      en: "Default alt / v1a4",
      base: "roles__v1a4_306601_37_s",
      kind: "skel",
      skeleton: "306601_37_s_fight",
      atlas: "306601_37_s",
      page: "306601_37_s.png",
    },
    {
      id: "306602",
      label: "一位质数",
      en: "A Prime Number / v1a4",
      base: "roles__v1a4_306602_37",
      kind: "skel",
      skeleton: "306602_37_fight",
      atlas: "306602_37",
      page: "306602_37.png",
    },
    {
      id: "306603",
      label: "快乐的捕鸟人",
      en: "Happy Bird Catcher / v1a7",
      base: "roles__v1a7_306603_37",
      kind: "skel",
      skeleton: "306603_37_fight",
      atlas: "306603_37",
      page: "306603_37.png",
    },
    {
      id: "306604",
      label: "泉眼深处",
      en: "Down in the Grotto / v2a2",
      base: "roles__v2a2_306604_37",
      kind: "skel",
      skeleton: "306604_37_fight",
      atlas: "306604_37",
      page: "306604_37.png",
    },
    {
      id: "306604_s",
      label: "泉眼深处 · 替换形态 S",
      en: "Grotto alt / v2a2",
      base: "roles__v2a2_306604_37_s",
      kind: "skel",
      skeleton: "306604_37_s_fight",
      atlas: "306604_37_s",
      page: "306604_37_s.png",
    },
    {
      id: "306605",
      label: "完美的流体",
      en: "A Gift of Nourishment / v3a7",
      base: "roles__v3a7_306605_37",
      kind: "skel",
      skeleton: "306605_37_fight",
      atlas: "306605_37",
      page: "306605_37.png",
    },
    {
      id: "30660001",
      label: "37的往日",
      en: "Portrait of the Past / story",
      base: "rolesstory__rolesprefab__v4a0_30660001_37_p",
      kind: "skel",
      skeleton: "30660001_37_p",
      atlas: "30660001_37_p",
      page: "30660001_37_p.png",
    },
    {
      id: "ytm",
      label: "YTM 活动变体",
      en: "YTM variant / JSON Spine",
      base: "roles_special__roles_ytm__v3a2_306601_ytm",
      kind: "json",
      skeleton: "306601_ytm",
      atlas: "306601_ytm",
      page: "306601_ytm.png",
    },
  ];

  const $ = (id) => document.getElementById(id);
  const canvas = $("canvas");
  const dom = {
    formSelect: $("formSelect"),
    formBadge: $("formBadge"),
    formMeta: $("formMeta"),
    animationList: $("animationList"),
    animCount: $("animCount"),
    playPause: $("playPause"),
    prevAnim: $("prevAnim"),
    nextAnim: $("nextAnim"),
    loopToggle: $("loopToggle"),
    timeFill: $("timeFill"),
    timeReadout: $("timeReadout"),
    currentAnim: $("currentAnim"),
    speedRange: $("speedRange"),
    speedValue: $("speedValue"),
    fitView: $("fitView"),
    zoomIn: $("zoomIn"),
    zoomOut: $("zoomOut"),
    debugToggle: $("debugToggle"),
    statBones: $("statBones"),
    statSlots: $("statSlots"),
    statSkins: $("statSkins"),
    statAnims: $("statAnims"),
    stageTitle: $("stageTitle"),
    stageAnim: $("stageAnim"),
    loadingOverlay: $("loadingOverlay"),
    loadingText: $("loadingText"),
    errorOverlay: $("errorOverlay"),
    errorText: $("errorText"),
  };

  const params = new URLSearchParams(window.location.search);
  if (params.get("ui") === "0" || params.get("clean") === "1") {
    document.body.classList.add("clean-ui");
  }

  let gl = null;
  let renderer = null;
  let assetManager = null;
  let skeleton = null;
  let skeletonData = null;
  let animationState = null;
  let currentForm = null;
  let animations = [];
  let currentName = "";
  let currentEntry = null;
  let paused = params.get("paused") === "1";
  let currentLoop = params.get("loop") !== "0";
  let speed = Number(params.get("speed")) || 1;
  let debugBones = params.get("debug") === "1";
  let loadSequence = 0;
  let lastFrameTime = 0;
  let fitBounds = null;
  let viewCenter = { x: 0, y: 0 };
  let zoomFactor = 1;
  let dragging = false;
  let dragLast = null;
  let cacheWidth = 0;
  let cacheHeight = 0;

  function setReady(value) {
    document.documentElement.dataset.ready = String(value);
  }

  function showError(error) {
    console.error(error);
    setReady("error");
    if (dom.loadingOverlay) dom.loadingOverlay.hidden = true;
    dom.errorOverlay.hidden = false;
    dom.errorText.textContent = String(error && (error.stack || error.message) || error);
  }

  function clamp(value, min, max) {
    return Math.max(min, Math.min(max, value));
  }

  function chooseDefaultAnimation() {
    if (!animations.length) return "";
    const preferences = [
      /^idle$/i,
      /^b_idle$/i,
      /^b_zhanshi$/i,
      /^zhanshi$/i,
      /idle/i,
      /stand/i,
      /wait/i,
    ];
    for (const rx of preferences) {
      const found = animations.find((entry) => rx.test(entry.name));
      if (found) return found.name;
    }
    return animations[0].name;
  }

  function populateFormSelect() {
    for (const form of FORMS) {
      const option = document.createElement("option");
      option.value = form.id;
      option.textContent = `${form.label}  ·  ${form.id}`;
      dom.formSelect.appendChild(option);
    }
  }

  function buildAnimationButtons() {
    dom.animationList.textContent = "";
    dom.animCount.textContent = String(animations.length);
    for (const anim of animations) {
      const button = document.createElement("button");
      button.type = "button";
      button.className = "anim-btn";
      button.dataset.anim = anim.name;
      button.innerHTML = `<span class="aname"></span><span class="adur"></span>`;
      button.querySelector(".aname").textContent = anim.name;
      button.querySelector(".adur").textContent = `${anim.duration.toFixed(2)}s`;
      button.addEventListener("click", () => selectAnimation(anim.name));
      dom.animationList.appendChild(button);
    }
    syncActiveAnimation();
  }

  function syncActiveAnimation() {
    for (const button of dom.animationList.querySelectorAll(".anim-btn")) {
      button.classList.toggle("active", button.dataset.anim === currentName);
    }
    const active = dom.animationList.querySelector(".anim-btn.active");
    if (active) {
      const listRect = dom.animationList.getBoundingClientRect();
      const buttonRect = active.getBoundingClientRect();
      if (buttonRect.top < listRect.top) {
        dom.animationList.scrollTop -= listRect.top - buttonRect.top + 4;
      } else if (buttonRect.bottom > listRect.bottom) {
        dom.animationList.scrollTop += buttonRect.bottom - listRect.bottom + 4;
      }
    }
    dom.currentAnim.textContent = currentName || "—";
    dom.stageAnim.textContent = currentName || "—";
  }

  function syncTransportUI() {
    dom.playPause.textContent = paused ? "播放" : "暂停";
    dom.loopToggle.checked = currentLoop;
    dom.debugToggle.checked = debugBones;
    dom.speedRange.value = String(speed);
    dom.speedValue.textContent = `${speed.toFixed(2)}×`;
    document.documentElement.dataset.paused = String(paused);
  }

  function initializeGL() {
    if (!window.spine || !spine.SceneRenderer || !spine.AssetManager) {
      throw new Error("spine-webgl.js 未加载");
    }
    gl =
      canvas.getContext("webgl2", {
        alpha: true,
        antialias: true,
        premultipliedAlpha: false,
      }) ||
      canvas.getContext("webgl", {
        alpha: true,
        antialias: true,
        premultipliedAlpha: false,
      });
    if (!gl) throw new Error("WebGL 不可用");
    renderer = new spine.SceneRenderer(canvas, gl, true);
    resizeCanvas();
  }

  function resizeCanvas() {
    if (!renderer) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const cssWidth = Math.max(1, canvas.clientWidth);
    const cssHeight = Math.max(1, canvas.clientHeight);
    const width = Math.max(1, Math.round(cssWidth * dpr));
    const height = Math.max(1, Math.round(cssHeight * dpr));
    if (cacheWidth !== cssWidth || cacheHeight !== cssHeight || canvas.width !== width || canvas.height !== height) {
      cacheWidth = cssWidth;
      cacheHeight = cssHeight;
      canvas.width = width;
      canvas.height = height;
      renderer.resize(spine.ResizeMode.Expand);
      updateCamera();
    }
  }

  function baseZoomFor(canvasWidth, canvasHeight) {
    if (!fitBounds) return 1;
    const targetWidth = Math.max(fitBounds.width * 1.22, 0.6);
    const targetHeight = Math.max(fitBounds.height * 1.25, 0.6);
    return Math.max(targetWidth / canvasWidth, targetHeight / canvasHeight);
  }

  function updateCamera() {
    if (!renderer) return;
    const camera = renderer.camera;
    camera.position.x = viewCenter.x;
    camera.position.y = viewCenter.y;
    camera.zoom = baseZoomFor(canvas.width, canvas.height) / zoomFactor;
    camera.update();
  }

  function measureAnimationBounds(data, animName) {
    const helper = new spine.Skeleton(data);
    helper.setToSetupPose();
    helper.updateWorldTransform(spine.Physics.update);
    const firstOffset = new spine.Vector2();
    const firstSize = new spine.Vector2();
    helper.getBounds(firstOffset, firstSize, []);
    let minX = firstOffset.x;
    let maxX = firstOffset.x + firstSize.x;
    let minY = firstOffset.y;
    let maxY = firstOffset.y + firstSize.y;
    const anim = data.animations.find((entry) => entry.name === animName);
    if (anim && anim.duration > 0) {
      const boundsStateData = new spine.AnimationStateData(data);
      boundsStateData.defaultMix = 0;
      const boundsState = new spine.AnimationState(boundsStateData);
      boundsState.setAnimation(0, animName, true);
      const steps = 18;
      const dt = anim.duration / steps;
      for (let i = 0; i < steps; i++) {
        boundsState.update(dt);
        boundsState.apply(helper);
        helper.updateWorldTransform(spine.Physics.update);
        const offset = new spine.Vector2();
        const size = new spine.Vector2();
        helper.getBounds(offset, size, []);
        if (!Number.isFinite(offset.x) || !Number.isFinite(offset.y) || !Number.isFinite(size.x) || !Number.isFinite(size.y)) continue;
        minX = Math.min(minX, offset.x);
        maxX = Math.max(maxX, offset.x + size.x);
        minY = Math.min(minY, offset.y);
        maxY = Math.max(maxY, offset.y + size.y);
      }
    }
    return {
      centerX: (minX + maxX) / 2,
      centerY: (minY + maxY) / 2,
      width: Math.max(maxX - minX, 0.5),
      height: Math.max(maxY - minY, 0.5),
    };
  }

  function fitView(recompute = true) {
    if (!skeleton || !renderer) return;
    if (recompute && skeletonData && currentName) {
      fitBounds = measureAnimationBounds(skeletonData, currentName);
    }
    if (!fitBounds) return;
    viewCenter = { x: fitBounds.centerX, y: fitBounds.centerY };
    zoomFactor = 1;
    updateCamera();
    document.documentElement.dataset.zoom = "1";
  }

  function setZoomFactor(value) {
    zoomFactor = clamp(value, 0.55, 5.5);
    updateCamera();
    document.documentElement.dataset.zoom = zoomFactor.toFixed(3);
  }

  function advanceSimulation(seconds) {
    if (!skeleton || !animationState || !(seconds > 0)) return;
    const steps = Math.max(1, Math.ceil(seconds / (1 / 60)));
    const dt = seconds / steps;
    for (let i = 0; i < steps; i++) {
      animationState.update(dt);
      animationState.apply(skeleton);
      skeleton.updateWorldTransform(spine.Physics.update);
    }
  }

  function selectAnimation(name, options = {}) {
    if (!animationState || !skeletonData) return false;
    const anim = animations.find((entry) => entry.name === name);
    if (!anim) return false;
    if (typeof options.loop === "boolean") currentLoop = options.loop;
    currentName = name;
    currentEntry = animationState.setAnimation(0, name, currentLoop);
    if (typeof options.time === "number") {
      currentEntry.trackTime = Math.max(0, options.time);
    }
    animationState.apply(skeleton);
    skeleton.updateWorldTransform(spine.Physics.update);
    syncActiveAnimation();
    syncTransportUI();
    updateTimelineUI();
    document.documentElement.dataset.anim = currentName;
    return true;
  }

  function stepAnimation(direction) {
    if (!animations.length) return;
    const index = Math.max(0, animations.findIndex((entry) => entry.name === currentName));
    const next = (index + direction + animations.length) % animations.length;
    selectAnimation(animations[next].name);
  }

  function updateTimelineUI() {
    const duration = currentEntry && currentEntry.animation ? currentEntry.animation.duration : 0;
    let time = currentEntry ? currentEntry.trackTime : 0;
    if (currentLoop && duration > 0) time %= duration;
    const progress = duration > 0 ? clamp(time / duration, 0, 1) : 0;
    dom.timeFill.style.transform = `scaleX(${progress.toFixed(4)})`;
    dom.timeReadout.textContent = `${Math.max(0, time).toFixed(2)} / ${duration.toFixed(2)} s`;
  }

  function render() {
    if (!renderer || !skeleton) return;
    gl.clearColor(0, 0, 0, 0);
    gl.clear(gl.COLOR_BUFFER_BIT);
    renderer.begin();
    renderer.drawSkeleton(skeleton, false);
    if (debugBones) renderer.drawSkeletonDebug(skeleton, false);
    renderer.end();
  }

  function disposeCurrentAssets() {
    if (assetManager) {
      try {
        assetManager.dispose();
      } catch (error) {
        console.warn("asset dispose", error);
      }
      assetManager = null;
    }
    skeleton = null;
    skeletonData = null;
    animationState = null;
    currentEntry = null;
  }

  async function loadForm(formId, options = {}) {
    const form = FORMS.find((entry) => entry.id === formId) || FORMS[0];
    const token = ++loadSequence;
    setReady("loading");
    dom.errorOverlay.hidden = true;
    dom.loadingOverlay.hidden = false;
    dom.loadingText.textContent = `${form.label} · ${form.skeleton}.${form.kind === "json" ? "json" : "skel"}`;
    dom.stageTitle.textContent = form.label;
    dom.formSelect.value = form.id;
    dom.formBadge.textContent = form.id;
    dom.formMeta.textContent = `${form.en} · ${form.base}`;

    try {
      disposeCurrentAssets();
      const manager = new spine.AssetManager(gl, "/");
      const atlasPath = `${ART_ROOT}/${form.base}/spine/${form.atlas}.atlas`;
      const skeletonPath = `${ART_ROOT}/${form.base}/spine/${form.skeleton}.${form.kind === "json" ? "json" : "skel"}`;
      const pageAliases = {
        [form.page]: `${ART_ROOT}/${form.base}/textures/${form.page}`,
      };
      manager.loadTextureAtlas(atlasPath, undefined, undefined, pageAliases);
      if (form.kind === "json") manager.loadText(skeletonPath);
      else manager.loadBinary(skeletonPath);
      await manager.loadAll();
      if (token !== loadSequence) {
        manager.dispose();
        return;
      }
      assetManager = manager;
      const atlas = manager.require(atlasPath);
      const atlasLoader = new spine.AtlasAttachmentLoader(atlas);
      let data;
      if (form.kind === "json") {
        data = new spine.SkeletonJson(atlasLoader).readSkeletonData(manager.require(skeletonPath));
      } else {
        data = new spine.SkeletonBinary(atlasLoader).readSkeletonData(manager.require(skeletonPath));
      }
      skeletonData = data;
      skeleton = new spine.Skeleton(data);
      skeleton.setToSetupPose();
      skeleton.updateWorldTransform(spine.Physics.update);
      const offset = new spine.Vector2();
      const size = new spine.Vector2();
      skeleton.getBounds(offset, size, []);
      if (!(size.x > 0.001) || !(size.y > 0.001)) {
        size.x = Math.max(size.x, 2);
        size.y = Math.max(size.y, 2);
      }
      fitBounds = {
        centerX: offset.x + size.x / 2,
        centerY: offset.y + size.y / 2,
        width: size.x,
        height: size.y,
      };
      viewCenter = { x: fitBounds.centerX, y: fitBounds.centerY };
      zoomFactor = 1;
      currentForm = form;
      animations = data.animations.map((anim) => ({
        name: anim.name,
        duration: Number(anim.duration) || 0,
      }));
      buildAnimationButtons();
      const stateData = new spine.AnimationStateData(data);
      stateData.defaultMix = 0.16;
      animationState = new spine.AnimationState(stateData);
      dom.statBones.textContent = String(data.bones.length);
      dom.statSlots.textContent = String(data.slots.length);
      dom.statSkins.textContent = String(data.skins.length);
      dom.statAnims.textContent = String(data.animations.length);
      document.documentElement.dataset.form = form.id;
      document.documentElement.dataset.version = data.version || "";
      document.documentElement.dataset.spineVersion = spine.VERSION || "";
      dom.loadingOverlay.hidden = true;
      resizeCanvas();
      updateCamera();
      const requested = options.animation || params.get("anim");
      const animName = requested && animations.some((entry) => entry.name === requested)
        ? requested
        : chooseDefaultAnimation();
      selectAnimation(animName, { loop: currentLoop });
      fitBounds = measureAnimationBounds(data, animName);
      fitView(false);
      if (options.paused !== undefined) paused = Boolean(options.paused);
      if (options.advance !== undefined) advanceSimulation(Number(options.advance) || 0);
      paused = params.has("t") && params.get("paused") !== "0" ? true : paused;
      syncTransportUI();
      updateTimelineUI();
      render();
      setReady("1");
      if (params.get("debug") === "1") {
        debugBones = true;
        syncTransportUI();
      }
      return true;
    } catch (error) {
      if (token === loadSequence) showError(error);
      return false;
    }
  }

  function bindUI() {
    dom.formSelect.addEventListener("change", () => loadForm(dom.formSelect.value));
    dom.playPause.addEventListener("click", () => {
      paused = !paused;
      syncTransportUI();
    });
    dom.prevAnim.addEventListener("click", () => stepAnimation(-1));
    dom.nextAnim.addEventListener("click", () => stepAnimation(1));
    dom.loopToggle.addEventListener("change", () => {
      currentLoop = dom.loopToggle.checked;
      if (currentEntry) {
        try {
          currentEntry.loop = currentLoop;
        } catch (error) {
          console.warn("loop toggle", error);
        }
      }
    });
    dom.speedRange.addEventListener("input", () => {
      speed = Number(dom.speedRange.value) || 1;
      dom.speedValue.textContent = `${speed.toFixed(2)}×`;
    });
    dom.fitView.addEventListener("click", fitView);
    dom.zoomIn.addEventListener("click", () => setZoomFactor(zoomFactor * 1.2));
    dom.zoomOut.addEventListener("click", () => setZoomFactor(zoomFactor / 1.2));
    dom.debugToggle.addEventListener("change", () => {
      debugBones = dom.debugToggle.checked;
    });

    canvas.addEventListener(
      "wheel",
      (event) => {
        event.preventDefault();
        setZoomFactor(zoomFactor * Math.exp(-event.deltaY * 0.0012));
      },
      { passive: false }
    );
    canvas.addEventListener("pointerdown", (event) => {
      if (event.button !== 0) return;
      dragging = true;
      dragLast = { x: event.clientX, y: event.clientY };
      canvas.classList.add("dragging");
      canvas.setPointerCapture(event.pointerId);
    });
    canvas.addEventListener("pointermove", (event) => {
      if (!dragging || !dragLast || !renderer) return;
      const dx = event.clientX - dragLast.x;
      const dy = event.clientY - dragLast.y;
      dragLast = { x: event.clientX, y: event.clientY };
      const dpr = canvas.width / Math.max(1, canvas.clientWidth);
      const worldPerPixel = renderer.camera.zoom * dpr;
      viewCenter.x -= dx * worldPerPixel;
      viewCenter.y += dy * worldPerPixel;
      updateCamera();
    });
    const endDrag = () => {
      dragging = false;
      dragLast = null;
      canvas.classList.remove("dragging");
    };
    canvas.addEventListener("pointerup", endDrag);
    canvas.addEventListener("pointercancel", endDrag);
    canvas.addEventListener("lostpointercapture", endDrag);

    window.addEventListener("keydown", (event) => {
      if (event.target && ["INPUT", "SELECT", "TEXTAREA"].includes(event.target.tagName)) return;
      if (event.code === "Space") {
        event.preventDefault();
        paused = !paused;
        syncTransportUI();
      } else if (event.key === "ArrowRight") {
        event.preventDefault();
        stepAnimation(1);
      } else if (event.key === "ArrowLeft") {
        event.preventDefault();
        stepAnimation(-1);
      } else if (event.key.toLowerCase() === "f") {
        fitView();
      } else if (event.key.toLowerCase() === "d") {
        debugBones = !debugBones;
        syncTransportUI();
      } else if (/^[1-9]$/.test(event.key)) {
        const form = FORMS[Number(event.key) - 1];
        if (form) loadForm(form.id);
      }
    });

    window.addEventListener("resize", () => {
      resizeCanvas();
      updateCamera();
    });
    if (window.ResizeObserver) {
      new ResizeObserver(() => {
        resizeCanvas();
        updateCamera();
      }).observe(canvas);
    }
  }

  function frame(now) {
    requestAnimationFrame(frame);
    resizeCanvas();
    const delta = lastFrameTime ? Math.min((now - lastFrameTime) / 1000, 0.05) : 0;
    lastFrameTime = now;
    if (skeleton && animationState) {
      if (!paused && delta > 0) {
        animationState.update(delta * speed);
        animationState.apply(skeleton);
        skeleton.updateWorldTransform(spine.Physics.update);
      }
      updateTimelineUI();
      render();
    }
  }

  window.__viewerTest = {
    forms: FORMS.map((form) => ({ id: form.id, label: form.label })),
    loadForm: (id, options = {}) => loadForm(id, options),
    playAnimation: (name, options = {}) => selectAnimation(name, options),
    advance: (seconds) => {
      advanceSimulation(Number(seconds) || 0);
      updateTimelineUI();
      render();
    },
    setPaused: (value) => {
      paused = Boolean(value);
      syncTransportUI();
    },
    fit: fitView,
    setZoomFactor,
    getState: () => {
      const duration = currentEntry && currentEntry.animation ? currentEntry.animation.duration : 0;
      return {
        ready: document.documentElement.dataset.ready === "1",
        formId: currentForm ? currentForm.id : null,
        formLabel: currentForm ? currentForm.label : null,
        animation: currentName,
        animations: animations.map((entry) => entry.name),
        animationDurations: Object.fromEntries(animations.map((entry) => [entry.name, entry.duration])),
        paused,
        loop: currentLoop,
        speed,
        time: currentEntry ? currentEntry.trackTime : 0,
        duration,
        bones: skeletonData ? skeletonData.bones.length : 0,
        slots: skeletonData ? skeletonData.slots.length : 0,
        skins: skeletonData ? skeletonData.skins.length : 0,
        spineDataVersion: skeletonData ? skeletonData.version : null,
        fitBounds,
        zoomFactor,
        viewCenter: { x: viewCenter.x, y: viewCenter.y },
        debugBones,
      };
    },
  };

  function boot() {
    try {
      populateFormSelect();
      initializeGL();
      bindUI();
      syncTransportUI();
      speed = Number(params.get("speed")) || 1;
      currentLoop = params.get("loop") !== "0";
      debugBones = params.get("debug") === "1";
      syncTransportUI();
      requestAnimationFrame(frame);
      const initialForm = params.get("form") || params.get("skin") || FORMS[0].id;
      loadForm(initialForm, {
        animation: params.get("anim") || undefined,
        advance: params.has("t") ? Number(params.get("t")) : undefined,
      });
    } catch (error) {
      showError(error);
    }
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", boot);
  } else {
    boot();
  }
})();
