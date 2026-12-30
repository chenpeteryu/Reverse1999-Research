// Only the bundled UI owns DOM access. Drop-in observers are declarative.
window.BattleExtensions = (() => {
  const builtins = new Map();
  const observers = new Map();
  let match, revision;
  function register(id, setup) {
    if (builtins.has(id)) throw Error("Duplicate extension "+id);
    builtins.set(id, setup);
  }
  function mount(catalog, api) {
    const list = catalog.extensions || [];
    for (const error of catalog.extensionErrors || []) console.warn("Invalid extension",error);
    observers.clear();
    document.querySelectorAll("[data-observer]").forEach(el => el.remove());
    for (const [id,setup] of builtins) {
      const enabled = list.find(row => row.id===id)?.enabled !== false;
      const mod = setup(api);
      for (const el of mod.buttons) if (el) el.style.display = enabled ? "" : "none";
      if (enabled) observers.set(id,mod);
    }
    for (const spec of list) {
      if (spec.type!=="observer" || !spec.enabled || observers.has(spec.id)) continue;
      const button=document.createElement("button");
      button.dataset.observer=spec.id;
      button.className="btl-icon-btn";
      button.textContent=spec.name;
      const rows=[];
      const show=()=>api.openModal(String(api.esc(spec.name)),
        "<pre>"+api.esc(JSON.stringify(rows,null,2))+"</pre>");
      button.onclick=show;
      document.querySelector(".btl-topright").appendChild(button);
      observers.set(spec.id,{
        reset:()=>{rows.length=0;},
        consume(batch) {
          for (const event of batch.events) {
            if (!spec.subscribe.includes("*") && !spec.subscribe.includes(event.type)) continue;
            rows.push({revision:batch.revision,event});
            if (rows.length>120) rows.shift();
          }
        }
      });
    }
    match=null;
  }
  function publish(next, events) {
    if (next.matchId!==match) {
      match=next.matchId;
      revision=-1;
      for (const mod of observers.values()) mod.reset?.();
    }
    if (!(next.revision>revision)) return;
    revision=next.revision;
    for (const mod of observers.values()) {
      try { mod.consume?.({match,revision,events:structuredClone(events || [])}); }
      catch (error) { console.warn("Observer failed",error); }
    }
  }
  return {register,mount,publish,get:id=>observers.get(id),
    open:(id,...args)=>observers.get(id)?.show(...args)};
})();
