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
    shutil.copytree(base/folder,root/folder)
shutil.copy2(base/"resources/installed-packs.json",root/"resources/installed-packs.json")
for name in ("re1999_win.exe","WebView2Loader.dll"):
    shutil.copy2(base/"build/bin/Release/x64"/name,root/name)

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
config["script"]="logic.lua"
config["rules"].extend([{"on":"entry","op":"provider","passive":30660141,"mode":name}
                         for name in ("ext_curve","ext_blocked","ext_off","ext_cycle1","ext_fault","ext_wrong")])
config["rules"].extend([
    {"on":"afterAction","op":"invoke","method":"offer","perRound":1,"when":{"extra":False,"round":1}},
    {"on":"afterAction","op":"react","cast":30660111,"sameTarget":True,"when":{"extra":False},"perRound":1}
])
rules.write_text(json.dumps(config),encoding="utf8")

def run():
    port=9761
    n=0
    env=dict(os.environ,RE1999_DEBUG_PORT=str(port),RE1999_WEBVIEW_USER_DATA=str(root/f"profile{n}"),
             RE1999_APP_ROOT=str(root))
    env.pop("RE1999_LOCAL_FIXTURE",None)
    args=[root/"re1999_win.exe", "--background"]
    args.extend(["--characters","3066"])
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
        click("#nav-formation")
        wait("__re1999Test.getState().screen==='formation'")
        click("#btn-start-battle")
        wait("__re1999Test.getState().localPhase==='select'")
        state=lambda:js("__re1999Test.getLocalState()")
        before=state()
        m=before["mechanics"]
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
        print("resumed original enemy queue and reached round two",flush=True)
    finally:
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)


run()
