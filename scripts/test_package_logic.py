"""Load real packages in an isolated directory. No changes to installed characters."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
sys.path.insert(0, "app/tools")
from local_ui_regression import CDP, wait_for_target

base = Path("app").resolve()
root = Path(tempfile.mkdtemp(prefix="r126-",dir=Path("work").resolve()))
for folder in ("web", "extensions", "data", "resources/card-ui", "resources/interfaces/enemies",
               "resources/interfaces/stages", "resources/interfaces/characters/character_3053",
               "resources/interfaces/characters/character_3120", "resources/interfaces/characters/character_3134",
               "resources/interfaces/characters/character_3066"):
    origin=Path("../Reverse1999-App") if folder=="web" and "--formal-web" in sys.argv else base
    shutil.copytree(origin/folder,root/folder)
# Preview clips are opt-in and only mounted in this disposable app.
runtime=root/"extensions/field/runtime"
preview="--preview-fields" in sys.argv
if preview and not (runtime/"approved.json").exists():
    shutil.copy2(runtime/"index.json",runtime/"approved.json")
if "--formal-web" in sys.argv:
    for item in ("web/js/battle-hud.js","web/css/battle-hud.css"):
        shutil.copy2(base/item,root/item)
if (base/"resources/buff-ui").is_dir():
    shutil.copytree(base/"resources/buff-ui",root/"resources/buff-ui")
shutil.copy2(base/"resources/installed-packs.json",root/"resources/installed-packs.json")
for name in ("re1999_win.exe","WebView2Loader.dll"):
    shutil.copy2(Path(os.getenv("R137_TEST_BIN",base/"build/bin/Release/x64"))/name,root/name)

folder=root/"resources/interfaces/characters/character_3066"
rules=folder/"mechanics.json"
config=json.loads(rules.read_text(encoding="utf-8-sig"))
def install(name, *, requires=(), excludes=(), code=None, enabled=True):
    path=root/"extensions"/name
    path.mkdir()
    manifest={"id":name,"type":"mechanic","format":"shared-rules-v1","enabled":enabled,
              "requires":list(requires),"excludes":list(excludes)}
    if code is None:
        manifest["rules"]=[{"on":"entry","op":"resource","resource":name,"amount":1,"cap":10}]
    else:
        manifest.update(script="logic.lua",signals=["entry","afterAction"])
        (path/"logic.lua").write_text(code,encoding="utf8")
    (path/"manifest.json").write_text(json.dumps(manifest),encoding="utf8")

install("ext_base")
install("ext_blocked")
install("ext_off",enabled=False)
install("ext_cycle1",requires=["ext_cycle2"])
install("ext_cycle2",requires=["ext_cycle1"])
install("ext_fault",code="while true do end")
install("ext_wrong",code="return {ops={{op='resource',resource='leak',amount=10,cap=10},{op='bad'}}}")
install("ext_curve",requires=["ext_base"],excludes=["ext_blocked"],code="""
state.count=(state.count or 0)+1
if ctx.signal=="entry" then
  return {state=state,ops={{op="resource",resource="curve",amount=math.floor(2.5),cap=5}}}
end
if ctx.extra then state.follow=true end
return {state=state}
""")
# Standalone definitions are loaded independently of the selected character packages.
buff=root/"resources/interfaces/buffs/buff_99131"
buff.mkdir(parents=True)
(buff/"definition.json").write_text(json.dumps({
    "format":"buff-v1","id":99131,"group":99131,"turns":5,"negative":False,"modifiers":{},
    "tags":["probe","custom"],"stacking":"independent","script":"logic.lua","signals":["apply","settle"],
    "effects":[{"trigger":"settle","op":"resource","resource":"buffSettled","amount":1,"cap":10}]
}),encoding="utf8")
(buff/"logic.lua").write_text("""
state.calls=(state.calls or 0)+1
if ctx.signal=="settle" and ctx.factor==1.25 then state.factor=ctx.factor end
return {state=state}
""",encoding="utf8")
config["rules"].extend([
    {"on":"entry","op":"addBuff","buffId":99131,"applications":4},
    {"on":"entry","op":"buffStacks","buffId":99131,"mode":"consume","layers":2},
    {"on":"entry","op":"settleBuffs","tags":["probe","custom"],"excludeTags":["negative"],"factor":1.25},
    {"on":"entry","op":"resource","resource":"buffMatched","amount":1,"cap":2,
     "when":{"buffs":{"anyTags":["probe","missing"],"min":2,"max":2}}}
])
counter=buff.parent/"buff_99133"
counter.mkdir()
(counter/"definition.json").write_text(json.dumps({
    "format":"buff-v1","id":99133,"group":99133,"turns":0,"negative":False,"modifiers":{},
    "tags":["counter"],"iconId":"4102","stacking":"refresh","cap":100,"dispellable":False
}),encoding="utf8")
config["rules"].extend([
    {"on":"entry","op":"buffStacks","buffId":99133,"mode":"set","layers":99},
    {"on":"entry","op":"buffStacks","buffId":99133,"mode":"add","layers":8},
    {"on":"entry","op":"buffStacks","buffId":99133,"mode":"consume","layers":3},
    {"on":"entry","op":"resource","resource":"layersOK","amount":1,"cap":2,
     "when":{"buffs":{"buffId":99133,"countLayers":True,"min":97,"max":97}}},
    {"on":"entry","op":"buffStacks","buffId":99133,"mode":"clear"},
    {"on":"entry","op":"buffStacks","buffId":99133,"mode":"add","layers":5},
])
timer=buff.parent/"buff_99134"
timer.mkdir()
(timer/"definition.json").write_text(json.dumps({
    "format":"buff-v1","id":99134,"group":99134,"turns":4,"negative":False,"modifiers":{},
    "tags":["timer_probe"],"clock":"event","timers":[{"event":"roundEnd","delta":-2}],
    "effects":[{"trigger":"durationChanged","op":"resource","resource":"clockChanged","amount":1,"cap":3}]
}),encoding="utf8")
config["rules"].append({"on":"entry","op":"addBuff","buffId":99134})
toxin=buff.parent/"buff_99132"
toxin.mkdir()
(toxin/"definition.json").write_text(json.dumps({
    "format":"buff-v1","id":99132,"group":99132,"turns":3,"negative":True,"category":"ailment",
    "tags":["poison","dot","genesis"],"stacking":"independent","modifiers":{},
    "script":"logic.lua","signals":["afterDamage"],
    "effects":[{"trigger":"roundEnd","op":"damage","periodic":True,"flat":8,"rate":0}]
}),encoding="utf8")
(toxin/"logic.lua").write_text("""
local e=ctx.event
if e.dot and e.dot.instance==ctx.buff.instance then
    state.ticks=(state.ticks or 0)+1
    state.rate=e.calculation.rate
    state.base=e.calculation.attack
end
return {state=state}
""",encoding="utf8")
config["rules"].extend([
    {"on":"entry","op":"addBuff","target":"enemies","buffId":99132},
    {"on":"entry","op":"settleDot","target":"enemies","resource":"poison","rate":1.5}
])
config["script"]="logic.lua"
config["rules"].extend([{"on":"entry","op":"provider","passive":30660141,"mode":name}
                         for name in ("ext_curve","ext_blocked","ext_off","ext_cycle1","ext_fault","ext_wrong")])
config["rules"].extend([
    {"on":"afterAction","op":"invoke","method":"offer","perRound":1,"when":{"extra":False,"round":1}},
    # Keep the single synthetic tester alive regardless of random enemy crits.
    {"on":"entry","op":"shield","id":88112,"group":88112,"rate":100,"ceiling":100,"turns":3},
    {"on":"beforeHit","op":"burn","target":"target","layers":2,"perRound":1},
    {"on":"afterHit","op":"burn","target":"target","layers":4,"when":{"damageKind":"primary"},"perRound":1},
    {"on":"layersApplied","op":"resource","resource":"layerNotice","amount":1,"cap":10,"when":{"minAdded":1,"eventResource":"burn"}},
    {"on":"beforeHit","op":"adjustDuration","buffId":88113,"delta":1,"perRound":1},
    {"on":"entry","op":"shield","id":88113,"group":88113,"basis":"defense","rate":1.5,"ceiling":2,"turns":3},
    {"on":"entry","op":"shield","id":88114,"group":88114,"basis":"defense","rate":3,"ceiling":4,"turns":3},
    {"on":"cast","op":"scaleHit","basis":"selfMaxHp","rate":0.15,"when":{"extra":False}},
    {"on":"beforeAction","op":"tag","tag":"probe"},
    {"on":"beforeAction","op":"temporary","modifiers":{"attack":0.01},"when":{"tag":"probe"}},
    {"on":"entry","op":"resource","resource":"ticket","amount":1,"cap":2},
    {"on":"afterAction","op":"react","cast":30660111,"fee":"ticket","sameTarget":True,"when":{"extra":False},"perRound":1}
])
rules.write_text(json.dumps(config),encoding="utf8")

def run(n=0):
    port=9761+n
    env=dict(os.environ,RE1999_DEBUG_PORT=str(port),RE1999_WEBVIEW_USER_DATA=str(root/f"profile{n}"),
             RE1999_APP_ROOT=str(root))
    env.pop("RE1999_LOCAL_FIXTURE",None)
    args=[root/"re1999_win.exe", "--background"]
    args.extend(["--characters","3066,3053" if n==3 else "3066"])
    proc=subprocess.Popen(args,env=env,stderr=subprocess.PIPE)
    try:
        time.sleep(1)
        if proc.poll() is not None: raise RuntimeError(proc.returncode,proc.stderr.read().decode("utf8"))
        target=wait_for_target(port,"/web/index.html",timeout=25)
        assert target, proc.stderr.read() if proc.poll() is not None else "timeout"
        cdp=CDP(target["webSocketDebuggerUrl"])
        js=cdp.evaluate
        def wait(expr):
            for _ in range(430):
                if js(expr):
                    return
                time.sleep(.08)
            raise AssertionError((expr,js("document.body.innerText.slice(-650)")))
        def click(selector):
            query=f"document.querySelector({json.dumps(selector)})"
            wait(f"!!{query}")
            js(query+".click()")
        wait("!!window.__re1999Test && !!document.querySelector('#stage-picker option')")
        click("#btn-card-select")
        wait("__re1999Test.getState().screen==='formation'")
        if n==3:
            for uid in ("character.37","character.3053"):
                if uid not in js("__re1999Test.getState().partySlots"):
                    click(f'[data-roster-id="{uid}"]')
        click("#btn-start-battle")
        wait("__re1999Test.getState().localPhase==='select'")
        state=lambda:js("__re1999Test.getLocalState()")
        if (root/"resources/buff-ui").is_dir():
            wait("!!document.querySelector('.effect-mark img') && document.querySelector('.effect-mark img').naturalWidth===28")
            js("document.querySelector('.effect-mark img').parentElement.dispatchEvent(new MouseEvent('mouseenter'))")
            assert "施加者" in js("document.querySelector('.effect-tooltip').innerText")
            js("document.querySelector('.effect-mark img').parentElement.dispatchEvent(new MouseEvent('mouseleave'))")
            print("buff icon decoded + source tooltip passed",flush=True)
        before=state()
        m=before["mechanics"]
        assert next(v["left"] for v in m["timed"] if v["id"]==99134)==4
        if n==3:
            import base64
            def capture(key):
                snap=cdp.call("Page.captureScreenshot", {"format":"png"})
                Path("work/r142-"+key+".png").write_bytes(base64.b64decode(snap["data"]))
            wait("document.querySelector('#battle-field-chip').textContent.includes('test_field')")
            if not preview and not (runtime/"approved.json").exists():
                js("""const state=__re1999Test.getLocalState();
                  state.mechanics.objects=[{kind:"field",key:"electricField",level:3,owner:"ally-1",left:3}];
                  BattleHud.field(document.querySelector("#battle-field-chip"),{state,matchId:"probe",active:true,phase:"select"},id=>id);0""")
                wait("document.querySelector('#battle-field-chip').classList.contains('field-live')")
                time.sleep(.4)
                assert js("document.querySelectorAll('.magic-field').length")==0
                print("unapproved field hidden, status visible",flush=True)
            if preview:
                js("""window.hudProbe=(mode,value,key,level,options={})=>{
                  const state=__re1999Test.getLocalState();
                  const m=state.mechanics;
                  m.moduleOrder=mode?[mode]:["inspiration"];
                  m.mode=mode;
                  m[mode==="blood"?"bloodEarned":mode]=value;
                  m.resourceHud={[mode]:options};
                  m.objects=key?[{kind:"field",key,level,owner:"ally-1",left:3}]:[];
                  BattleHud.field(document.querySelector("#battle-field-chip"),{state,matchId:"probe",revision:level,active:true,phase:"select"},id=>id);
                };0""")
                for mode,val,level,opts in [("blood",7,1,{"max":10}),("glow",31,2,{"variant":"ble","overflow":True}),
                                          ("eye",15,3,{}),("eye",0,1,{})]:
                    js(f'hudProbe("{mode}",{val},"electricField",{level},{json.dumps(opts)})')
                    wait(f'!!document.querySelector(".resource-button.{mode}") && document.querySelector(".magic-field")?.dataset.field==="{30000+level}"')
                    wait("Array.from(document.querySelectorAll('.resource-button img,.magic-field img')).every(i=>i.naturalWidth>0)")
                    wait("+document.querySelector('.magic-field').dataset.frame>17")
                    wait("document.querySelector('#battle-field-chip').textContent.includes('涌动电场')")
                    capture(mode+str(val))
                    click(".resource-button")
                    wait("!!document.querySelector('#resource-info[open]')")
                    click("#resource-info .cancel")
                for circle in ("10002","10004","10006","40002","40004","22100003"):
                    js(f'hudProbe(null,0,"{circle}",1)')
                    wait(f'document.querySelector(".magic-field")?.dataset.field==="{circle}" && document.querySelector(".magic-field img")?.naturalWidth>0')
                    if circle=="40004":
                        capture("scene")
                        assert js("document.querySelector('.magic-field').offsetWidth >= innerWidth*.95")
                        assert js("ASFD.pickVariant({mechanics:{circle:{id:40004,team:'ally'}}}).emitter.includes('lsj')")
                        assert not js("ASFD.pickVariant({battle:{entities:[{team:'ally',characterId:'character.3141'}]}}).emitter.includes('lsj')")
                js('hudProbe(null,0,null,0)')
                wait("!document.querySelector('.magic-field,.resource-button')")
                print("3 resource controls, 3 field tiers, 4 legacy fields, 2 scenes, replacement, release, tip passed",flush=True)
            js("window.addEventListener('battle:improvised',e=>window.observed=e.detail);0")
            js("window.addEventListener('battle:module-request',e=>window.clickedModule=e.detail.module);0")
            click(".module-chip:enabled")
            assert js("window.clickedModule")=="inspiration"
            click(".hand-card.local:enabled")
            wait("!!document.querySelector('#ally-choice[open]')")
            capture("ally")
            click("#ally-choice .cancel")
            assert not js("__re1999Test.getState().localOpers")
            for i in (2,1):
                wait("!document.getElementById('ally-choice')")
                click(".hand-card.local:enabled")
                click(f'#ally-choice [data-unit="ally-{i}"]')
                wait("__re1999Test.getState().localPreviewReady && !__re1999Test.getState().localPending")
            assert [op["toId"] for op in js("__re1999Test.getState().localOpers")]==["ally-2","ally-1"]
            click("#btn-battle-submit:enabled")
            wait("document.querySelector('#battle-action-queue .inspiration-card:last-child')?.textContent.includes('即兴咒语')")
            if (root/"extensions/inspiration/art/vfx-meta.json").is_file():
                wait("document.querySelector('.inspiration-card .asfd-card-bg img')?.naturalWidth>0")
                assert js("document.querySelector('.inspiration-card .asfd-card-num').textContent")==str(js("__re1999Test.getLocalState().mechanics.actionArea.improvised.points"))
            capture("queue")
            wait("window.observed?.points>0")
            if (root/"extensions/inspiration/art/vfx-meta.json").is_file():
                wait("Array.from(document.querySelectorAll('[data-asset]')).some(n=>n.dataset.asset.startsWith('asfd.vfx.') && n.dataset.asset.includes('hit'))")
                time.sleep(.12)
                capture("impact")
            wait("__re1999Test.getLocalState().battle.round===2 && __re1999Test.getState().localPhase==='select'")
            result=state()["mechanics"]["timed"]
            assert {v["target"] for v in result if v["id"]==99135}=={"ally-1","ally-2"},result
            print("distinct ally targets applied, cancel, field HUD, extension click and final improvised action passed",flush=True)
            return
        assert not m.get("inspire") and not any(c.get("energy",0) for c in before["battle"]["hand"])
        js("""window.unexpectedNote=false;
          new MutationObserver(()=>{if(document.querySelector(".inspiration-card"))window.unexpectedNote=true})
            .observe(document.querySelector("#battle-action-queue"),{childList:true});
          window.addEventListener("battle:improvised",()=>window.unexpectedNote=true);0""")
        counts=[v for v in m["timed"] if v["id"]==99133]
        assert len(counts)==1 and counts[0]["layers"]==5 and counts[0]["left"]==0,counts
        assert m["charges"]["ally-1"]["layersOK"]==1
        print("stack set/add/cap/consume/count/clear passed",flush=True)
        probes=[v for v in m["timed"] if v["id"]==99131]
        assert len(probes)==2 and len({v["instance"] for v in probes})==2
        assert all(m["buffState"][str(v["instance"])]=={"calls":2,"factor":1.25} for v in probes),m.get("buffState")
        assert m["charges"]["ally-1"]["buffMatched"]==1 and m["charges"]["ally-1"]["buffSettled"]==2
        toxins=[v for v in m["timed"] if v["id"]==99132]
        assert toxins and all(m["buffState"][str(v["instance"])]["base"]==12 for v in toxins)
        print("buff registry, multi-tag selectors, legacy poison settlement and isolated Lua state passed",flush=True)
        shields={item["id"]:item["value"] for item in m["timed"] if item.get("shield")}
        assert shields[88113]>0 and shields[88114]==2*shields[88113],shields
        if n==2:
            assert not any(card["skillId"]==ritual for card in before["battle"]["hand"])
            assert m["moxieLimits"]["ally-1"]==12
            assert next(v["left"] for v in m["timed"] if v["id"]==77221)==3
            click(".hand-card.local:enabled")
            click("#btn-battle-submit:enabled")
            wait("__re1999Test.getLocalState().battle.round===2 && __re1999Test.getState().localPhase==='select'")
            m=state()["mechanics"]
            assert next(v["left"] for v in m["timed"] if v["id"]==99134)==2
            assert m["charges"]["ally-1"]["clockChanged"]==1
            assert next(v["layers"] for v in m["timed"] if v["id"]==99133)==5
            print("event clock, durationChanged and permanent stacks passed",flush=True)
            closing=[x for x in m["history"] if x["skill"]==ritual and x["round"]==1]
            assert len(closing)==1 and closing[0]["extra"],closing
            assert m["charges"]["ally-1"]["paid"]==1
            assert not any(v["id"]==77222 for v in m["timed"])
            print("manual clock, immunity, dynamic limit, paid closing ritual and round transition passed",flush=True)
            return
        if n:
            assert any(entry["skill"]==ritual for entry in m["history"]),m.get("history")
            assert not any(card["skillId"]==ritual for card in before["battle"]["hand"])
            assert "actionTags" not in m and "actionAttributes" not in m
            assert m["charges"]["ally-1"]["versionProbe"]==1
            assert m["charges"]["ally-1"]["removedProbe"]==1
            assert not any(mark["id"]==77123 for mark in m["timed"])
            print("automatic ritual, version selection and feature removal passed",flush=True)
            return
        print("modules",m.get("moduleOrder"),m.get("scriptFaults"),flush=True)
        assert "ext_base" in m["moduleOrder"] and "ext_curve" in m["moduleOrder"]
        assert not ({"ext_cycle1","ext_cycle2","ext_off","ext_blocked"} & set(m["moduleOrder"]))
        assert m["charges"]["ally-1"]["curve"]==2 and "leak" not in m["charges"]["ally-1"]
        assert m["scriptFaults"]["shared/ext_fault"]=="SCRIPT_STEP_LIMIT"
        assert "shared/ext_wrong" in m["scriptFaults"]
        assert "entity/ally-1" not in m["packageState"]
        # This file did not exist when the host loaded the character.
        (folder/"logic.lua").write_text("""
if ctx.method=="offer" and not state.called then
  return {state={called=true},ops={{op="extraSelection",ap=1,card=30660111}}}
end
""",encoding="utf8")
        click(".hand-card.local:enabled")
        click("#btn-battle-submit:enabled")
        wait("__re1999Test.getLocalState().mechanics.extraSelection && __re1999Test.getState().localPhase==='select'")
        second=state()
        m=second["mechanics"]
        assert m["charges"]["ally-1"]["ticket"]==0
        assert m["charges"]["ally-1"]["layerNotice"]==2
        assert sum(v["layers"] for v in m["burn"].values())==6
        assert all(b["attack"]>0 for v in m["burn"].values() for b in v["sources"])
        initialMark=next(v for v in before["mechanics"]["timed"] if v["id"]==88113)
        extended=next(v for v in m["timed"] if v.get("instance")==initialMark["instance"])
        assert extended["left"]==initialMark["left"]+1
        print("beforeHit, afterHit, layer notifications and in-place extension passed",flush=True)
        assert not {"actionAttributes","actionTags","hitBasis"} & set(m)
        assert m["packageState"]["entity/ally-1"]["called"]
        assert m["packageState"]["shared/ext_curve"]["follow"]
        assert m["packageState"]["shared/ext_curve"]["count"]==3
        assert second["enemies"]==before["enemies"] and second["battle"]["round"]==1
        assert second["battle"]["operate"]["actPoint"]==1 and second["battle"]["hand"][-1]["skillId"]==30660111
        print("lazy script and inserted follow-up passed",flush=True)
        click(".hand-card.local:enabled")
        click("#btn-battle-submit:enabled")
        wait("__re1999Test.getLocalState().battle.round===2 && __re1999Test.getState().localPhase==='select'")
        assert "extraSelection" not in state()["mechanics"]
        m=state()["mechanics"]
        assert all(m["buffState"][str(v["instance"])]["ticks"]==2 and
                   m["buffState"][str(v["instance"])]["base"]==8 for v in toxins)
        assert not js("window.unexpectedNote")
        print("eureka without inspiration provider: no queue item, no resolution passed",flush=True)
        print("automatic tagged DOT settled once after manual trigger",flush=True)
        print("resumed original enemy queue and reached round two",flush=True)
    finally:
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)


if "--hud-only" not in sys.argv: run()

ritual=next(s["id"] for s in json.loads((folder/"definition.json").read_text(encoding="utf-8-sig"))["skills"] if s.get("isBigSkill"))
config["rules"].extend([
    {"skill":ritual,"versions":{str(ritual):{"on":"cast","op":"resource","resource":"versionProbe","cap":2,"amount":1}}},
    {"on":"cast","skill":ritual,"minPortrait":1,"op":"resource","resource":"versionProbe","cap":2,"amount":1},
    {"on":"entry","op":"grant","buff":{"id":77123,"group":77123,"negative":False,"turns":3,"modifiers":{},"featureIds":[77124]}},
    {"on":"beforeAction","op":"consume","skill":ritual,"buffId":77123},
    {"on":"buffRemoved","op":"resource","resource":"removedProbe","cap":2,"amount":1,"when":{"eventFeature":77124,"origin":"consumed"}}
])
config["gauge"]={"initial":2,"rituals":[{"skill":ritual,"threshold":2,"cost":1,"reset":True,"deal":"auto"}]}
rules.write_text(json.dumps(config),encoding="utf8")
if "--hud-only" not in sys.argv: run(1)
config["rules"]=[r for r in config["rules"] if r.get("op") not in ("invoke","react")]
config["rules"].extend([
    {"on":"entry","op":"grant","buff":{"id":77221,"group":77221,"clock":"manual","turns":3,"negative":False,"immuneCategories":["ailment","weakening"],"modifiers":{}}},
    {"on":"entry","op":"grant","buff":{"id":77222,"group":77222,"turns":4,"negative":True,"category":"ailment","modifiers":{"damage":-0.1}}},
    {"on":"resourceChanged","op":"resource","amount":1,"cap":2,"resource":"paid","when":{"eventResource":"gauge","reason":"ritual"}}
])
config["gauge"]={"limit":7,"initial":5,"adjustments":[{"when":{"status":{"group":77221}},"limitDelta":5}],
                 "rituals":[{"skill":ritual,"threshold":5,"cost":3,"deal":"roundEnd","minPlays":1}]}
rules.write_text(json.dumps(config),encoding="utf8")
if "--hud-only" not in sys.argv: run(2)
# Exercise the targeting contract without installing character overrides.
for number in (3066,3053):
    path=root/f"resources/interfaces/characters/character_{number}"
    spec=json.loads((path/"definition.json").read_text(encoding="utf-8-sig"))
    custom={"format":"battle-rules-v1","rules":[],"targeting":{}}
    for skill in spec["skills"]:
        if not skill["group"].startswith("active_"):continue
        skill["effect"].update(targetLimit=2,logicTarget="1",damageRate=0)
        custom["targeting"][str(skill["id"])]={"mode":"ally"}
        custom["rules"].append({"on":"cast","skill":skill["id"],"op":"grant","target":"target",
           "buff":{"id":99135,"group":99135,"negative":False,"modifiers":{"damage":0.01},"turns":4}})
    if number==3066:
        custom["rules"].extend([
            {"on":"entry","op":"provider","mode":"inspiration","entryAmount":50},
            {"on":"entry","op":"field","resource":"test_field","turns":4,"level":2},
            {"on":"entry","op":"addBuff","buffId":99134},
            {"on":"entry","op":"addBuff","buffId":99133}])
    (path/"mechanics.json").write_text(json.dumps(custom),encoding="utf8")
    (path/"definition.json").write_text(json.dumps(spec),encoding="utf8")
hud=root/"extensions/inspiration"
hud.mkdir(exist_ok=True)
(hud/"hud.json").write_text(json.dumps({"label":"Test","action":"inspect"}),encoding="utf8")
run(3)
# WebView2 releases its profile asynchronously after the host exits.
for attempt in range(40):
    try:
        shutil.rmtree(root)
        break
    except (PermissionError, FileNotFoundError):
        if not root.exists():
            break
        if attempt==39:
            raise
        time.sleep(.5)
