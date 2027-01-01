"""Exercise the production HUD with a temporary rule pack and host-scoped screenshots."""
import base64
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
root = Path(tempfile.mkdtemp(prefix="team-",dir=Path("work").resolve()))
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
config["rules"].extend([
    {"on":"entry","op":"hpLoss","formula":{"hp":0.40}},
    {"on":"entry","op":"shield","id":80001,"group":80001,"turns":3,"rate":1.5,"ceiling":4}
])
rules.write_text(json.dumps(config),encoding="utf-8")
# Expose the pure presentation update only in this disposable WebView.
ui=root/"web/js/app.js"
source=ui.read_text(encoding="utf8")
ui.write_text(source.replace("  function addActorHud(", "  window.testVitality=renderVitality;\n  function addActorHud("),encoding="utf8")
def run():
    port=9733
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
            for _ in range(130):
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
        click("#btn-start-battle")
        wait("__re1999Test.getState().localPhase==='select'")
        wait("!!document.querySelector('.actor-hud.ally.shielded')")
        time.sleep(.8)
        unit=js("__re1999Test.getLocalState().battle.entities.find(u=>u.entityId==='ally-1')")
        assert unit["shieldValue"]>0 and unit["currentHp"]<unit["maxHp"]
        print("live",unit["currentHp"],unit["maxHp"],unit["shieldValue"])
        def check(hp,cap,shield,expected,side="ally",live=False):
            if not live:
                js(f"testVitality(document.querySelector('.actor-hud.{side}'),{hp},{cap},{shield})")
            values=js("""(()=>{const el=document.querySelector('.actor-hud.SIDE');
                const w=sel=>el.querySelector(sel).getBoundingClientRect().width;
                return [w('.hp-fill')/w('.hp-track'),w('.shield-fill')/w('.hp-track'),
                    getComputedStyle(el.querySelector('.hp-fill')).backgroundImage,
                    el.querySelector('.shield-ward').getBoundingClientRect().height]})()""".replace('SIDE',side))
            assert abs(values[0]-expected)<.001 and abs(values[1]-(1-expected if shield else 0))<.001,values
            assert values[3]>0 and '74, 203, 123' in values[2],values
            print(side,hp,cap,shield,values[:2])
        hp,cap,shield=(unit[k] for k in ("currentHp","maxHp","shieldValue"))
        check(hp,cap,shield,hp/(hp+shield),live=True)
        def shot(name):
            data=cdp.call("Page.captureScreenshot",{"format":"png"})["data"]
            (root/name).write_bytes(base64.b64decode(data))
        assert js("""(()=>{const el=document.querySelector('.actor-hud.ally');
            return el.getBoundingClientRect().bottom<=el.querySelector('.shield-ward').getBoundingClientRect().top})()""")
        shot("live.png")
        for args in [(60,100,40,.6),(20,100,80,.2),(60,100,0,.6),(0,100,0,0),(100,100,50,2/3)]:
            check(*args)
        check(25,100,75,.25,"enemy")
        print("PASS",root)
    finally:
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)


run()
