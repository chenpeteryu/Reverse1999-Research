"""Exercise the real host with an isolated copy of a few installed packages."""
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
db=root/"saves/formations.json"


def run(n):
    port=9620+n
    env=dict(os.environ,RE1999_DEBUG_PORT=str(port),RE1999_WEBVIEW_USER_DATA=str(root/f"profile{n}"),
             RE1999_APP_ROOT=str(root))
    env.pop("RE1999_LOCAL_FIXTURE",None)
    args=[root/"re1999_win.exe", "--background"]
    args.extend(["--characters","3066,3053" if n==6 else "3120,3134" if n>=4 else "3053" if n==2 else "3066,3053"])
    proc=subprocess.Popen(args,env=env,stderr=subprocess.PIPE)
    try:
        time.sleep(1)
        if proc.poll() is not None: raise RuntimeError(proc.returncode,proc.stderr.read().decode("utf8"))
        target=wait_for_target(port,"/web/index.html",timeout=25)
        assert target, proc.stderr.read() if proc.poll() is not None else "timeout"
        js=CDP(target["webSocketDebuggerUrl"]).evaluate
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
        if n==6:
            click('[data-roster-id="character.3053"]:enabled')
            click("#btn-start-battle")
            wait("__re1999Test.getState().localPhase==='select'")
            click(".hand-card.local:enabled:has([data-skill^='3066'])")
            wait("document.querySelector('.hand-card.local:disabled .sealed') && !document.querySelector('.hand-card.local:enabled')")
            wait("!document.querySelector('#btn-battle-submit').disabled")
            click(".btl-slot.filled.local")
            wait("!!document.querySelector('.hand-card.local:enabled') && !document.querySelector('.hand-card.local .sealed')")
            print("passed projected locks and rollback",flush=True)
            return
        if n>=4:
            order=[3120,3134] if n==4 else [3134,3120]
            click(".roster-card.deployed")
            for num in order:
                click(f'[data-roster-id="character.{num}"]:enabled')
            click("#btn-start-battle")
            wait("__re1999Test.getState().localPhase==='select'")
            m=js("__re1999Test.getLocalState().mechanics")
            unit=js("__re1999Test.getLocalState().battle.entities.find(u=>u.characterId==='character.3120')")
            assert unit["maxHp"]==9309 and unit["exPoint"]==0, unit
            assert m["moxieLimits"][unit["entityId"]]==8
            wait("__re1999Test.getRigs().some(r=>r.assetId==='character.3120.skin.312002.fight')")
            assert not js("__re1999Test.getLocalState().battle.hand.some(c=>[31200201,31200211].includes(c.skillId))")
            assert m["entryOrder"]==["enemy-1","enemy-2","enemy-3","ally-1","ally-2"],m["entryOrder"]
            assert m["mode"]==("blood" if n==4 else "glow"),m
            assert m["moduleConflicts"][0]["actor"]=="ally-2"
            print("entry",order,m["mode"],m["moduleConflicts"],flush=True)
            return
        if n==0:
            click('[data-roster-id="character.3053"]:not(.deployed)')
            click('[data-portray-id="character.37"]')
            click('[data-level="3"]')
        click("#team-library")
        wait("document.querySelector('#team-dialog').open")
        wait("!document.querySelector('#team-status').textContent.includes('正在')")
        if n==0:
            js("document.querySelector('#team-name').value='双人测试'")
            click("#team-form button")
            wait("!!document.querySelector('#team-list article')")
            assert json.loads(db.read_text(encoding="utf8"))["teams"][0]["slots"][0]["portray"]==3
        elif n==1:
            click("#team-list article button")
            wait("__re1999Test.getState().partySlots[1]==='character.3053'")
            wait("document.querySelector('.slot-portray').textContent.includes('3 / 5')")
            click("#team-library")
            wait("!document.querySelector('#team-status').textContent.includes('正在')")
            click("#team-list article button:last-child")
            click("#team-list article button:last-child")
            wait("document.querySelector('#team-status').textContent.includes('已保存')")
            assert len(json.loads(db.read_text(encoding="utf8"))["teams"])==1
        elif n==2:
            wait("document.querySelector('#team-list button')?.disabled")
        else:
            wait("document.querySelector('#team-status').textContent.includes('无法')")
            assert db.read_text()=="bad"
        print("passed",n,flush=True)
    finally:
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)


for index in (4,5,0,1,2):
    run(index)
db.write_text("bad")
run(3)

# Synthetic lock on every possible opening card in the isolated copy only.
folder=root/"resources/interfaces/characters/character_3066"
rules=folder/"mechanics.json"
config=json.loads(rules.read_text(encoding="utf-8-sig"))
definition=json.loads((folder/"definition.json").read_text(encoding="utf-8-sig"))
config["rules"].extend({"on":"cast","op":"lock","scope":"team","skill":skill["id"]}
                       for skill in definition["skills"] if skill["group"].startswith("active_"))
rules.write_text(json.dumps(config),encoding="utf-8")
run(6)
