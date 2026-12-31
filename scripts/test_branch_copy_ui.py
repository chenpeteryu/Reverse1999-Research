"""Run from repository root with installed test5 stage, roster and a Release build."""
import json
from pathlib import Path
import sys
import tempfile
import time

sys.path.insert(0, "app/tools")
from local_ui_regression import CDP, launch_host, wait_for_target


def fixture():
    costs = [0, 0, 0, 3, 6, 6, 6]
    definition = {
        "format": "local-v1", "kind": "ally", "name": "Branch Test", "number": 990098,
        "artFrom": "character.3053", "skillBase": 9800000, "moxieLimit": 7,
        "stats": {"maxHp": 20000, "attack": 100, "defense": 0, "mdefense": 0},
        "skills": [
            {"name": f"Test{i}", "type": "mental", "rates": [1000] * (1 if cost else 3),
             "bigSkillPoint": cost}
            for i, cost in enumerate(costs)
        ]
    }
    rules = {
        "format": "battle-rules-v1", "variants": {"9800010": [9800011, 9800012]},
        "rules": [{"on": "entry", "op": "gain", "limit": 7} for _ in range(4)] + [
            {"on": "initialize", "op": "gain", "limit": 7},
            {"on": "roundStart", "op": "react", "cast": 9800006},
            {"on": "cast", "op": "copy", "skill": 9800011, "select": "ordinary",
             "copies": 3, "enchant": 10010, "temporary": True},
            {"on": "cast", "skill": 9800011, "op": "nextAP", "amount": 1}
        ]
    }
    if "--merge" in sys.argv:
        rules["rules"].extend({"on": "roundStart", "op": "create", "card": skill}
                              for skill in (9800000, 9800003, 9800000, 9800006))
    return {"definition.json": json.dumps(definition), "mechanics.json": json.dumps(rules)}


def verify(js):
    def wait(condition):
        for _ in range(550):
            if js(condition):
                return
            time.sleep(.1)
        raise AssertionError(condition)

    def click(selector):
        literal = json.dumps(selector)
        wait(f"!!document.querySelector({literal})")
        js(f"document.querySelector({literal}).click()")

    wait("!!window.__re1999Test && !!document.querySelector('#stage-picker option[value=\"stage.test5\"]')")
    js("(()=>{const p=document.querySelector('#stage-picker');p.value='stage.test5';"
       "p.dispatchEvent(new Event('change',{bubbles:true}));return p.value})()")
    time.sleep(1)
    click("#nav-formation")
    wait("__re1999Test.getState().screen==='formation'")
    click('[data-roster-id="character.990098"]:not(.deployed)')
    click("#btn-start-battle")
    wait("__re1999Test.getState().localPhase==='select'")
    battle = "__re1999Test.getLocalState().battle"
    assert js("__re1999Test.getLocalState().initialized")
    wait("__re1999Test.getRigs().length>=3")
    assert js("__re1999Test.getRigs().every(r=>__re1999Test.getLocalState().battle.entities.some(e=>e.entityId===r.key && e.team===r.team))")
    assert js(battle + ".entities.find(e=>e.entityId==='ally-1').exPoint===2")
    assert js(battle + ".entities.find(e=>e.entityId==='ally-2').exPoint===7")
    hand = js(battle + ".hand")
    ids = [c["skillId"] for c in hand]
    assert 9800009 in ids and 9800010 in ids and not {9800011, 9800012}.intersection(ids)
    assert js(battle + ".entities.some(e=>e.team==='enemy' && e.currentHp<10000000000)")
    if "--merge" in sys.argv:
        start = next(i for i in range(len(ids)) if ids[i:i+3] == [9800000, 9800003, 9800000])
        ui = "__re1999Test.getState()"
        click(f'#battle-hand [data-card-id="local-card-{start+1}"]:not(:disabled)')
        wait(f"{ui}.localHand.length==={len(ids)-2} && !{ui}.localPending")
        merged = js(f"{ui}.localHand[{start}]")
        click(f'#battle-hand [data-card-id="{merged}"]:not(:disabled)')
        wait(f"{ui}.localDraftActions[1]?.skill===9800001")
        assert js(battle + ".hand") == hand
        click(".btl-slot.filled")
        wait(f"{ui}.localOpers.length===0 && {ui}.localHand.length==={len(ids)}")
        assert js(ui + ".localHand") == [f"local-card-{i}" for i in range(len(ids))]
        print("ABA merge, rank-two play and complete undo passed.")
        return
    ordinary = next(i for i, c in enumerate(hand) if c["uid"] == "ally-1")
    base = ids.index(9800010)
    has_art = Path("app/resources/card-ui/index.json").is_file()
    if has_art:
        wait("document.querySelectorAll('#battle-hand .hc-icon').length>0 && [...document.querySelectorAll('#battle-hand .hc-icon,#battle-hand .hc-tag,#battle-hand .hc-shell')].every(i=>i.naturalWidth>0)")
        assert js("document.querySelector('#battle-hand .illustrated .hc-banner').dataset.type")
    click(f'#battle-hand [data-card-id="local-card-{base}"]:not(:disabled)')
    wait("document.querySelectorAll('#skill-variant-choice [data-variant]').length===2")
    click('#skill-variant-choice [data-variant="9800011"]')
    click(f'#ordinary-card-choice [data-copy-id="local-card-{ordinary}"]')
    wait("!!document.querySelector('.btl-slot.filled')")
    click(f'#battle-hand [data-card-id="local-card-{ordinary}"]:not(:disabled)')
    js("window.queueTrace=[];new MutationObserver(()=>{const q=document.querySelector('#battle-action-queue');"
       "if(!q.hidden)queueTrace.push([document.querySelector('#battle-hand').hidden,document.querySelector('#battle-slots').hidden,"
       "...Array.from(q.querySelectorAll('.hc-frame'),el=>Number(el.dataset.skill))])"
       "}).observe(document.querySelector('#battle-action-queue'),{childList:true})")
    click("#btn-battle-submit:not(:disabled)")
    wait(battle + ".round===2 && __re1999Test.getState().localPhase==='select'")
    trace=js("queueTrace")
    assert [True,True,9800011,ids[ordinary]] in trace and [True,True,ids[ordinary]] in trace, trace
    assert js("document.querySelector('#battle-action-queue').hidden && !document.querySelector('#battle-hand').hidden")
    assert js(battle + ".entities.find(e=>e.entityId==='ally-2').exPoint===1")
    assert js(battle + ".operate.actPoint===3")
    copies = [c for c in js(battle + ".hand") if {"enchantId": 10010} in c["enchants"]]
    assert len(copies) == 3 and all(c["skillId"] == ids[ordinary] for c in copies)
    wait("[...document.querySelectorAll('#battle-hand .hc-marks')].filter(el=>el.textContent.includes('分维')).length===3")
    if has_art:
        wait("document.querySelectorAll('#battle-hand .illustrated .hc-marks').length>=3")
    print("Opening, variant, selection, copy, cost and AP passed.")


def main():
    root = Path("app/resources/interfaces/characters").resolve()
    folder = root / "character_990098"
    exe = Path("app/build/bin/Release/x64/re1999_win.exe").resolve()
    files = fixture()
    proc = None
    folder.mkdir()  # Never merge with an existing package.
    try:
        for name, data in files.items():
            (folder / name).write_text(data, encoding="utf8")
        profile = Path(tempfile.mkdtemp(dir=Path("work").resolve()))
        proc = launch_host(exe, 9490, profile, None)
        client = CDP(wait_for_target(9490, "/web/index.html", timeout=45)["webSocketDebuggerUrl"])
        verify(client.evaluate)
    finally:
        if proc and proc.poll() is None:
            proc.terminate()
        for name, data in files.items():
            path = folder / name
            if path.is_file() and path.read_text(encoding="utf8") == data:
                path.unlink()
        folder.rmdir()


if __name__ == "__main__":
    main()
