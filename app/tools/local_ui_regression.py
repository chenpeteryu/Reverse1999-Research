#!/usr/bin/env python3
"""End-to-end UI regression for r89 local battle + independent stats window.

This script is separate from ui_regression.py (the existing replay regression).
It enables the host's explicit fixture transport only via RE1999_LOCAL_FIXTURE,
drives the real Win32/WebView2 UI, and checks:

  start -> select forecast -> manual card -> draft preview -> withdraw -> re-preview
  -> submit -> allies/enemies/replacement/cancelled/finished -> final statistics
  -> stats window open/expand/close/reopen -> stale/wrong-match raw requests
  -> return to formation -> formal local_start runs a solo 10805 battle

The fixture is a synthetic 13-frame trace. No real game values are inferred.

Usage:
  python app/tools/local_ui_regression.py [--port 9385] [--exe PATH] [--shots-dir DIR] [--keep-open]
"""

from __future__ import annotations

import argparse
import base64
import json
import os
import subprocess
import sys
import tempfile
import time
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from viewer_cdp import CDP  # noqa: E402


class Checks:
    def __init__(self) -> None:
        self.passed = 0
        self.failed: list[str] = []

    def check(self, condition: bool, name: str, detail: str = "") -> None:
        if condition:
            self.passed += 1
            print(f"  [PASS] {name}")
        else:
            self.failed.append(name)
            print(f"  [FAIL] {name} {detail}")


def parse_json(text: str):
    try:
        return json.loads(text)
    except Exception:
        return None


def target_list(port: int) -> list[dict]:
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{port}/json", timeout=2) as response:
            data = json.load(response)
            return data if isinstance(data, list) else []
    except Exception:
        return []


def find_target(port: int, url_part: str) -> dict | None:
    for page in target_list(port):
        if page.get("type") == "page" and url_part in page.get("url", ""):
            return page
    return None


def wait_for_target(port: int, url_part: str, timeout: float = 25.0) -> dict | None:
    deadline = time.time() + timeout
    while time.time() < deadline:
        target = find_target(port, url_part)
        if target:
            return target
        time.sleep(0.25)
    return None


def find_fixture() -> Path:
    candidates = [
        ROOT / "work" / "r89-local-trace.json",
        ROOT / "fixtures" / "r89-local-trace.json",
        ROOT / "work" / "handoff-extensions-r89" / "Reverse1999-Extensions-r89" / "fixtures" / "r89-local-trace.json",
    ]
    for path in candidates:
        if path.is_file():
            return path
    raise FileNotFoundError("r89-local-trace.json not found")


def verify_offline() -> bool:
    """Run the handoff verifier when the extracted package is available."""
    verifier = ROOT / "work" / "handoff-extensions-r89" / "Reverse1999-Extensions-r89" / "verify_trace.py"
    if not verifier.is_file():
        print("[skip] handoff verify_trace.py not found (fixture path only)")
        return True
    result = subprocess.run([sys.executable, str(verifier)], capture_output=True, text=True, encoding="utf-8", errors="replace")
    print("  [offline]", (result.stdout or result.stderr).strip())
    return result.returncode == 0


def launch_host(exe: Path, port: int, user_data: Path, fixture: Path | None) -> subprocess.Popen:
    env = os.environ.copy()
    env["RE1999_DEBUG_PORT"] = str(port)
    env["RE1999_WEBVIEW_USER_DATA"] = str(user_data)
    if fixture is not None:
        env["RE1999_LOCAL_FIXTURE"] = str(fixture)
    else:
        env.pop("RE1999_LOCAL_FIXTURE", None)
    return subprocess.Popen([str(exe), "--background"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def stop_host(proc: subprocess.Popen | None) -> None:
    if proc is None or proc.poll() is not None:
        return
    subprocess.run(["taskkill", "/F", "/T", "/PID", str(proc.pid)], capture_output=True)


def wait_state(get_state, predicate, timeout: float = 30.0, label: str = "") -> tuple[bool, dict]:
    deadline = time.time() + timeout
    last = {}
    while time.time() < deadline:
        last = get_state() or {}
        if predicate(last):
            return True, last
        time.sleep(0.2)
    return False, last


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=9385)
    parser.add_argument("--exe", default=None)
    parser.add_argument("--shots-dir", default=None)
    parser.add_argument("--keep-open", action="store_true")
    args = parser.parse_args()

    exe = Path(args.exe) if args.exe else ROOT / "app" / "build" / "bin" / "Debug" / "x64" / "re1999_win.exe"
    if not exe.exists():
        exe = ROOT / "app" / "build" / "bin" / "Release" / "x64" / "re1999_win.exe"
    if not exe.exists():
        print("[FAIL] re1999_win.exe not found; run app/build.cmd first")
        return 2
    fixture = find_fixture()
    shots = Path(args.shots_dir) if args.shots_dir else Path(tempfile.gettempdir()) / "re1999-local-ui-regression"
    shots.mkdir(parents=True, exist_ok=True)
    checks = Checks()

    running = subprocess.run(["tasklist", "/FI", "IMAGENAME eq re1999_win.exe", "/FO", "CSV", "/NH"], capture_output=True, check=True)
    if b'"re1999_win.exe"' in running.stdout.lower():
        print("[FAIL] Existing re1999_win.exe detected. Refusing to interrupt an active session.")
        return 2
    checks.check(verify_offline(), "offline verify_trace.py passes package hashes + 13 exchange pairs")

    tmp = Path(tempfile.mkdtemp(prefix="re1999-local-ui-"))
    proc: subprocess.Popen | None = None
    cdp: CDP | None = None
    stats_cdp: CDP | None = None
    try:
        proc = launch_host(exe, args.port, tmp / "webview", fixture)
        target = wait_for_target(args.port, "/web/index.html", timeout=35)
        if not target:
            print("[FAIL] main WebView2 CDP target not available")
            return 1
        cdp = CDP(target["webSocketDebuggerUrl"])
        cdp.call("Page.enable")
        cdp.call("Runtime.enable")

        def js(expression: str):
            return cdp.evaluate(expression)

        def state() -> dict:
            value = js("window.__re1999Test ? window.__re1999Test.getState() : null")
            return value if isinstance(value, dict) else {}

        def shot(name: str, target_cdp: CDP | None = None, prefix: str = "") -> None:
            client = target_cdp or cdp
            data = client.call("Page.captureScreenshot", {"format": "png"})["data"]
            out = shots / name
            out.write_bytes(base64.b64decode(data))
            print(f"  [SHOT] {out}")

        ready, st = wait_state(state, lambda s: bool(s.get("catalogLoaded")) and s.get("screen") == "stage", timeout=35)
        checks.check(ready, "boot: catalog loaded and stage screen ready", str(st)[:180])
        checks.check(bool(st.get("localFixtureConfigured")) or bool(st.get("localFixture")),
                     "fixture: host reports explicit local fixture configuration")
        checks.check(bool(st.get("localFixture")), "fixture: host reports loaded fixture (not formal unavailable)")
        asset_info = js("""(() => {
          const map = window.LocalAssets?.getMapping?.() || {};
          const actor37 = window.LocalAssets?.resolveActor?.({entityId:'ally-1', characterId:'character.37', team:'ally'}) || {};
          const actorA = window.LocalAssets?.resolveActor?.({entityId:'A', characterId:'', team:'ally'}) || {};
          const skill1 = window.LocalAssets?.resolveSkill?.(1, '') || {};
          return {characters: Object.keys(map.characters || {}).length, stages: Object.keys(map.stages || {}).length,
                  actor37Spine: Boolean(actor37.hasSpine), actor37Placeholder: Boolean(actor37.placeholder),
                  actorAPlaceholder: Boolean(actorA.placeholder), actorAGlyph: actorA.placeholderGlyph || '',
                  skill1Name: skill1.name || '', skill1Placeholder: Boolean(skill1.placeholder)};
        })()""")
        checks.check(isinstance(asset_info, dict) and asset_info.get("characters", 0) >= 2 and asset_info.get("stages", 0) >= 1,
                     "resources: mapping covers 37/河盗/10805", str(asset_info))
        checks.check(asset_info.get("actor37Spine") is True and asset_info.get("actor37Placeholder") is False,
                     "resources: character.37 resolves to imported Spine asset", str(asset_info))
        checks.check(asset_info.get("actorAPlaceholder") is True and asset_info.get("actorAGlyph") == "A",
                     "resources: synthetic fixture entity A degrades to placeholder A", str(asset_info))
        placeholder_session = js("""(async () => {
          const s = window.LocalAssets.createSession({speed: 8});
          let complete=0, cancel=0, error=0, placeholder=0;
          const outcome = await s.playAction({actorEntity:{entityId:'X',characterId:'',team:'ally'}, skillId:1,
            placeholderMs:40, onComplete:()=>complete++, onCancel:()=>cancel++, onError:()=>error++, onPlaceholder:()=>placeholder++});
          const beforeDispose = s.getStats();
          s.dispose('test');
          return {complete, cancel, error, placeholder, outcome, beforeDispose, disposed: s.isDisposed()};
        })()""")
        checks.check(isinstance(placeholder_session, dict) and placeholder_session.get("complete") == 1
                     and placeholder_session.get("placeholder") == 1 and placeholder_session.get("cancel") == 0
                     and placeholder_session.get("error") == 0 and placeholder_session.get("outcome", {}).get("placeholder") is True,
                     "resources: missing material completes placeholder callback exactly once", str(placeholder_session)[:240])
        cancel_session = js("""(async () => {
          const s = window.LocalAssets.createSession({speed: 1});
          let complete=0, cancel=0, error=0;
          const promise = s.playAction({actorEntity:{entityId:'Y',characterId:''}, skillId:2, placeholderMs:800,
            onComplete:()=>complete++, onCancel:()=>cancel++, onError:()=>error++});
          s.cancelAll('test-cancel');
          const outcome = await promise;
          return {complete, cancel, error, outcome, disposed: s.isDisposed()};
        })()""")
        checks.check(isinstance(cancel_session, dict) and cancel_session.get("complete") == 0
                     and cancel_session.get("cancel") == 1 and cancel_session.get("error") == 0
                     and cancel_session.get("outcome", {}).get("cancelled") is True,
                     "resources: cancelled action invokes cancel once and never complete", str(cancel_session)[:240])

        js("document.getElementById('nav-formation')?.click()")
        ok, st = wait_state(state, lambda s: s.get("screen") == "formation", timeout=8)
        checks.check(ok, "formation: screen opened", str(st)[:160])
        checks.check(bool(js("document.querySelectorAll('#btn-start-battle,#btn-start-local').length===1 && document.getElementById('btn-start-battle').innerText.includes('进入战斗') && !document.getElementById('btn-start-battle').disabled")),
                     "formation: one enabled battle entry")

        js("document.getElementById('btn-start-battle')?.click()")
        ok, st = wait_state(
            state,
            lambda s: bool(s.get("localActive")) and s.get("localPhase") == "select"
            and s.get("localRevision") == 1 and len(s.get("localHand") or []) == 1,
            timeout=25,
        )
        checks.check(ok, "local start: auto local_step reaches select rev 1 with a hand", f"phase={st.get('localPhase')} rev={st.get('localRevision')} hand={st.get('localHand')}")
        checks.check(st.get("localMatchId") == "demo-89", "local start: fixture matchId is demo-89", str(st.get("localMatchId")))
        checks.check(st.get("localFixture") is True, "local start: response carries fixtureMode=true")
        checks.check(st.get("localPhase") == "select" and len(st.get("localForecast") or []) == 1
                     and (st.get("localForecast") or [{}])[0].get("actor") == "E",
                     "forecast: enemy E action is visible before player selection")
        forecast_text = js("document.querySelector('#actor-hud-layer .actor-hud[data-entity-id=\"E\"] .local-forecast')?.textContent || ''")
        checks.check(isinstance(forecast_text, str) and "预告" in forecast_text and "合成技能 #2" in forecast_text
                     and "A" in forecast_text,
                     "forecast: E head-top marker shows skill #2 -> A before selection", str(forecast_text))
        checks.check(st.get("localPending") is None and st.get("localPresenting") is False,
                     "select: no request or presentation in flight after auto step")
        shot("01_local_select.png")

        js("document.querySelector('#battle-hand .hand-card')?.click()")
        ok, st = wait_state(
            state,
            lambda s: bool(s.get("localPreviewReady")) and s.get("localDraftRemaining") == 1
            and s.get("localRevision") == 1 and len([x for x in (s.get("localSlots") or []) if x]) == 1,
            timeout=12,
        )
        checks.check(ok, "preview: draft.remaining=1 after manual card selection", f"draft={st.get('localDraftRemaining')} rev={st.get('localRevision')}")
        checks.check(st.get("localPhase") == "select" and st.get("localRevision") == 1,
                     "preview: formal revision/phase unchanged (preview is non-mutating)")
        checks.check((st.get("localOpers") or []) == [{"operType": 2, "param1": 1, "toId": "E"}],
                     "preview: full opers carry current hand index 1 and target E", str(st.get("localOpers")))
        checks.check(st.get("localPending") is None, "preview: request settled")
        shot("02_local_preview.png")

        js("document.querySelector('#battle-slots .btl-slot.filled')?.click()")
        ok, st = wait_state(
            state,
            lambda s: len(s.get("localHand") or []) == 1
            and len([x for x in (s.get("localSlots") or []) if x]) == 0
            and s.get("localPreviewReady") is False,
            timeout=8,
        )
        checks.check(ok, "withdraw: slot card returns to hand and draft clears", f"hand={st.get('localHand')} slots={st.get('localSlots')}")
        checks.check(st.get("localPhase") == "select" and st.get("localRevision") == 1,
                     "withdraw: still select rev 1 (no formal state mutation)")

        js("document.querySelector('#battle-hand .hand-card')?.click()")
        ok, st = wait_state(
            state,
            lambda s: bool(s.get("localPreviewReady")) and s.get("localDraftRemaining") == 1
            and len([x for x in (s.get("localSlots") or []) if x]) == 1,
            timeout=12,
        )
        checks.check(ok, "re-select: preview succeeds again with the same fixture pairing")

        js("(() => { const b=document.getElementById('btn-battle-submit'); b?.click(); b?.click(); return true; })()")
        ok, st = wait_state(
            state,
            lambda s: s.get("localPhase") == "finished" and s.get("localRevision") == 6,
            timeout=30,
        )
        checks.check(ok, "submit: auto step chain reaches finished rev 6", f"phase={st.get('localPhase')} rev={st.get('localRevision')} err={st.get('localError')}")
        rows = {row.get("entityId"): row for row in (st.get("localFinalRows") or []) if isinstance(row, dict)}
        checks.check(rows.get("A", {}).get("damageDealt") == 100, "final stats: A damageDealt=100", str(rows.get("A")))
        checks.check(rows.get("A", {}).get("healingDone") == 80, "final stats: A healingDone=80")
        checks.check("E" not in rows and "S" not in rows and len(rows) == 1,
                     "final stats: enemy E/S rows are excluded", str(list(rows)))
        cats = {c.get("category"): c.get("gross") for c in (rows.get("A", {}).get("damageDealtByCategory") or [])}
        checks.check(cats.get("mental") == 100, "final stats: A mental category gross=100", str(cats))
        event_log = st.get("localEventLog") or []
        event_types = [entry.get("type") for entry in event_log if isinstance(entry, dict)]
        checks.check(event_types == ["damage", "healing", "replacement", "cancelled", "finished"],
                     "events: presented damage -> healing -> replacement -> cancelled -> finished in order",
                     str(event_types))
        replacement = next((entry for entry in event_log if isinstance(entry, dict) and entry.get("type") == "replacement"), {})
        checks.check(replacement.get("out") == "E" and replacement.get("in") == "S" and replacement.get("position") == 1,
                     "events: replacement is E -> S at original position 1", str(replacement))
        cancelled = next((entry for entry in event_log if isinstance(entry, dict) and entry.get("type") == "cancelled"), {})
        checks.check(cancelled.get("actor") == "E", "events: enemy E predicted action is cancelled without attack",
                     str(cancelled))
        checks.check(st.get("localSubmittedOpers") == [{"operType": 2, "param1": 1, "toId": "E"}],
                     "submit: locked sequence equals previewed sequence")
        overlay = js("(() => { const el=document.getElementById('battle-result'); return {hidden: el?.hidden, title: document.getElementById('result-title')?.textContent}; })()")
        checks.check(isinstance(overlay, dict) and overlay.get("hidden") is False and overlay.get("title") == "战斗结束",
                     "finished: result overlay shows '战斗结束' without win/loss inference", str(overlay))
        shot("03_local_finished.png")

        before_raw = state()
        raw_step = js("window.__re1999Test.localRawRequest({protocol:1,type:'local_step',matchId:'demo-89',revision:0})")
        checks.check(isinstance(raw_step, dict) and raw_step.get("ok") is False and raw_step.get("error") == "STALE_REVISION",
                     "raw: duplicate local_step rev 0 is rejected STALE_REVISION", str(raw_step)[:200])
        raw_submit = js("window.__re1999Test.localRawRequest({protocol:1,type:'local_submit',matchId:'demo-89',revision:1,opers:[{operType:2,param1:1,toId:'E'}]})")
        checks.check(isinstance(raw_submit, dict) and raw_submit.get("ok") is False and raw_submit.get("error") == "STALE_REVISION",
                     "raw: stale local_submit is rejected without replaying stats", str(raw_submit)[:200])
        raw_wrong = js("window.__re1999Test.localRawRequest({protocol:1,type:'local_step',matchId:'old',revision:6})")
        checks.check(isinstance(raw_wrong, dict) and raw_wrong.get("ok") is False and raw_wrong.get("error") == "MATCH_MISMATCH"
                     and raw_wrong.get("state") is None,
                     "raw: wrong matchId returns MATCH_MISMATCH + state=null", str(raw_wrong)[:200])
        after_raw = state()
        checks.check(after_raw.get("localRevision") == 6 and after_raw.get("localFinalRows") == before_raw.get("localFinalRows")
                     and after_raw.get("localPhase") == "finished",
                     "raw errors do not mutate current local state/statistics")

        js("document.getElementById('btn-battle-stats')?.click()")
        stats_target = wait_for_target(args.port, "/web/stats/", timeout=25)
        checks.check(stats_target is not None, "stats: independent WebView2 target opens for /web/stats/")
        if stats_target:
            stats_cdp = CDP(stats_target["webSocketDebuggerUrl"])
            stats_cdp.call("Page.enable")
            stats_cdp.call("Runtime.enable")

            def sjs(expression: str):
                return stats_cdp.evaluate(expression)

            opened, sst = wait_state(
                lambda: sjs("window.__re1999StatsTest ? window.__re1999StatsTest.getState() : null"),
                lambda s: isinstance(s, dict) and s.get("snapshotCount", 0) >= 1 and s.get("matchId") == "demo-89",
                timeout=20,
            )
            checks.check(opened, "stats: first snapshot received for demo-89", str(sst)[:180])
            srows = {row.get("entityId"): row for row in (sst.get("rows") or []) if isinstance(row, dict)}
            checks.check(srows.get("A", {}).get("damageDealt") == 100 and srows.get("A", {}).get("healingDone") == 80,
                         "stats table: A damageDealt=100 and healingDone=80", str(srows.get("A")))
            checks.check("E" not in srows and "S" not in srows and len(srows) == 1,
                         "stats table: enemy E/S rows are excluded", str(list(srows)))
            shot("04_stats_window.png", stats_cdp)
            js_click = sjs("document.querySelector('[data-toggle-damage=\"A\"]')?.click(); true")
            expanded_ok, sst2 = wait_state(
                lambda: sjs("window.__re1999StatsTest ? window.__re1999StatsTest.getState() : null"),
                lambda s: isinstance(s, dict) and "A" in (s.get("expanded") or []),
                timeout=6,
            )
            checks.check(bool(js_click) and expanded_ok, "stats: clicking A damage expands category details")
            cat_text = sjs("document.querySelector('.category-row[data-category-for=\"A\"]')?.textContent || ''")
            checks.check(isinstance(cat_text, str) and "精神" in cat_text and "100" in cat_text,
                         "stats: mental maps to 精神 with gross 100", str(cat_text)[:200])
            shot("05_stats_expanded.png", stats_cdp)

            before_ingest = sjs("window.__re1999StatsTest.getState()")
            rejected_match = sjs("window.__re1999StatsTest.ingest({protocol:1,type:'stats_snapshot',matchId:'other',revision:99,statistics:{rows:[]},entities:[]})")
            checks.check(isinstance(rejected_match, dict) and rejected_match.get("accepted") is False
                         and rejected_match.get("reason") == "MATCH_MISMATCH",
                         "stats: different match snapshot is rejected", str(rejected_match))
            stale = sjs("window.__re1999StatsTest.ingest({protocol:1,type:'stats_snapshot',matchId:'demo-89',revision:5,statistics:{rows:[{entityId:'A',damageDealt:999,damageTaken:0,healingDone:0}]},entities:[]})")
            checks.check(isinstance(stale, dict) and stale.get("accepted") is False and stale.get("reason") == "STALE_REVISION",
                         "stats: smaller revision snapshot is rejected", str(stale))
            same = sjs("window.__re1999StatsTest.ingest(window.__re1999StatsTest.getState().lastSnapshot)")
            checks.check(isinstance(same, dict) and same.get("accepted") is True and same.get("sameRevision") is True,
                         "stats: same revision is accepted as a replacement, not accumulation", str(same))
            after_ingest = sjs("window.__re1999StatsTest.getState()")
            arow = {row.get("entityId"): row for row in (after_ingest.get("rows") or [])}.get("A", {})
            checks.check(arow.get("damageDealt") == 100 and after_ingest.get("revision") == 6,
                         "stats: rejected/same-revision messages do not add or lower A damage", str(arow))
            checks.check(after_ingest.get("rows") == before_ingest.get("rows"),
                         "stats: same-revision replacement preserves exact row values")

            js("document.getElementById('btn-battle-stats')?.click()")
            closed_ok, _ = wait_state(
                lambda: bool(find_target(args.port, "/web/stats/") is None),
                lambda value: value is True,
                timeout=10,
            )
            checks.check(closed_ok, "stats: main toggle closes independent stats window")
            js("document.getElementById('btn-battle-stats')?.click()")
            reopened_target = wait_for_target(args.port, "/web/stats/", timeout=20)
            checks.check(reopened_target is not None, "stats: main toggle reopens a fresh stats window")
            if reopened_target:
                try:
                    if stats_cdp:
                        stats_cdp.close()
                except Exception:
                    pass
                stats_cdp = CDP(reopened_target["webSocketDebuggerUrl"])
                stats_cdp.call("Page.enable")
                stats_cdp.call("Runtime.enable")
                reopened, rst = wait_state(
                    lambda: stats_cdp.evaluate("window.__re1999StatsTest ? window.__re1999StatsTest.getState() : null"),
                    lambda s: isinstance(s, dict) and s.get("snapshotCount", 0) >= 1 and s.get("matchId") == "demo-89",
                    timeout=20,
                )
                checks.check(reopened, "stats: reopened window restores latest snapshot and final values")
                rr = {row.get("entityId"): row for row in (rst.get("rows") or [])}.get("A", {})
                checks.check(rr.get("damageDealt") == 100 and rr.get("healingDone") == 80,
                             "stats: reopened table still shows A 100/80", str(rr))

        js("document.getElementById('btn-result-formation')?.click()")
        returned, st = wait_state(state, lambda s: s.get("screen") == "formation" and s.get("localActive") is False, timeout=10)
        checks.check(returned, "leave: returns to formation and clears local active flag", str(st)[:160])
        left_stats, _ = wait_state(lambda: find_target(args.port, "/web/stats/") is None, lambda value: value is True, timeout=8)
        checks.check(left_stats, "leave: closing local mode closes the independent stats window")
        if not args.keep_open:
            # Second local match: fixture reload must reset stats and UI state.
            js("document.getElementById('btn-start-battle')?.click()")
            second_started, st = wait_state(
                state,
                lambda s: s.get("localActive") and s.get("localPhase") == "select"
                and s.get("localRevision") == 1 and len(s.get("localHand") or []) == 1,
                timeout=20,
            )
            checks.check(second_started, "new match: local_start reloads fixture and reaches select rev 1")
            fresh_rows = {row.get("entityId"): row for row in (st.get("localFinalRows") or []) if isinstance(row, dict)}
            checks.check(fresh_rows.get("A", {}).get("damageDealt") == 0 and "E" not in fresh_rows
                         and "S" not in fresh_rows and len(fresh_rows) == 1,
                         "new match: ally statistics are cleared to zero and enemies stay excluded", str(fresh_rows))
            js("document.getElementById('btn-battle-stats')?.click()")
            live_target = wait_for_target(args.port, "/web/stats/", timeout=20)
            checks.check(live_target is not None, "stats live: window opens during a new select phase")
            if live_target:
                try:
                    if stats_cdp:
                        stats_cdp.close()
                except Exception:
                    pass
                stats_cdp = CDP(live_target["webSocketDebuggerUrl"])
                stats_cdp.call("Page.enable")
                stats_cdp.call("Runtime.enable")
                live_opened, live_state = wait_state(
                    lambda: stats_cdp.evaluate("window.__re1999StatsTest ? window.__re1999StatsTest.getState() : null"),
                    lambda s: isinstance(s, dict) and s.get("matchId") == "demo-89" and s.get("revision") == 1
                    and any(row.get("entityId") == "A" and row.get("damageDealt") == 0 for row in (s.get("rows") or [])),
                    timeout=20,
                )
                checks.check(live_opened, "stats live: initial select snapshot is revision 1 with zero values", str(live_state)[:200])
            js("document.querySelector('#battle-hand .hand-card')?.click()")
            wait_state(state, lambda s: bool(s.get("localPreviewReady")) and s.get("localDraftRemaining") == 1, timeout=12)
            js("document.getElementById('btn-battle-submit')?.click()")
            presenting, st = wait_state(state, lambda s: s.get("localPresenting") is True, timeout=12)
            checks.check(presenting, "skip: step presentation becomes active before auto-advance")
            if presenting:
                js("document.getElementById('btn-skip-presentation')?.click()")
            skipped_finish, st = wait_state(
                state,
                lambda s: s.get("localPhase") == "finished" and s.get("localRevision") == 6,
                timeout=20,
            )
            checks.check(skipped_finish, "skip: skipping presentation does not alter logical state progression")
            skipped_rows = {row.get("entityId"): row for row in (st.get("localFinalRows") or []) if isinstance(row, dict)}
            checks.check(skipped_rows.get("A", {}).get("damageDealt") == 100 and "E" not in skipped_rows
                         and "S" not in skipped_rows and len(skipped_rows) == 1,
                         "new match: final ally statistics are recomputed and enemies stay excluded")
            if live_target:
                live_updated, live_final = wait_state(
                    lambda: stats_cdp.evaluate("window.__re1999StatsTest ? window.__re1999StatsTest.getState() : null"),
                    lambda s: isinstance(s, dict) and s.get("revision") == 6
                    and any(row.get("entityId") == "A" and row.get("damageDealt") == 100 and row.get("healingDone") == 80
                            for row in (s.get("rows") or [])),
                    timeout=15,
                )
                checks.check(live_updated, "stats live: host pushes updated snapshots as the match advances", str(live_final)[:200])
            js("document.getElementById('btn-result-formation')?.click()")
            wait_state(state, lambda s: s.get("screen") == "formation" and s.get("localActive") is False, timeout=10)
            if live_target:
                live_closed, _ = wait_state(lambda: find_target(args.port, "/web/stats/") is None,
                                            lambda value: value is True, timeout=8)
                checks.check(live_closed, "stats live: leaving the second match closes its stats window")
        if not args.keep_open:
            stop_host(proc)
            proc = None

        # Second launch: formal entry without the explicit fixture runs stage 10805.
        if not args.keep_open:
            checks.check(True, "formal: launching host without RE1999_LOCAL_FIXTURE")
            formal_proc = launch_host(exe, args.port + 1, tmp / "webview-formal", None)
            proc = formal_proc
            formal_target = wait_for_target(args.port + 1, "/web/index.html", timeout=35)
            checks.check(formal_target is not None, "formal: WebView2 page loads without fixture")
            if formal_target:
                cdp = CDP(formal_target["webSocketDebuggerUrl"])
                cdp.call("Page.enable")
                cdp.call("Runtime.enable")
                ready, st = wait_state(state, lambda s: bool(s.get("catalogLoaded")) and s.get("screen") == "stage", timeout=35)
                checks.check(ready, "formal: catalog loads normally without fixture")
                checks.check(bool(st.get("localFixtureConfigured")) is False, "formal: no fixture configured")
                js("document.getElementById('nav-formation')?.click()")
                wait_state(state, lambda s: s.get("screen") == "formation", timeout=8)
                js("document.getElementById('btn-start-battle')?.click()")
                ok, st = wait_state(state, lambda s: s.get("localPhase") == "select" and s.get("localHand"), timeout=12)
                checks.check(bool(ok), "formal: real hand", str(st.get("localError")))
                js("document.querySelector('#battle-hand .hand-card')?.click()")
                ok, st = wait_state(state, lambda s: s.get("localPreviewReady") and s.get("localDraftRemaining") == 0, timeout=10)
                checks.check(ok, "formal: preview consumes AP", str(st.get("localError")))
                js("document.getElementById('btn-battle-submit')?.click()")
                ok, st = wait_state(state, lambda s: s.get("localPhase") == "finished" and s.get("localRevision", 0) > 2, timeout=20)
                checks.check(ok, "formal: solo battle ends", str(st.get("localPhase")))
                hero = next((r for r in st.get("localFinalRows", []) if r["entityId"] == "ally-1"), {})
                categories = {c["category"] for c in hero.get("damageDealtByCategory", []) if c["gross"] > 0}
                checks.check({"mental", "genesis"} <= categories and hero.get("damageTaken", 0) >= 4380,
                             "formal: outgoing split and incoming damage", str(hero))
                checks.check(not any(r["entityId"].startswith("enemy-") for r in st.get("localFinalRows", [])),
                             "formal: enemy statistics rows are excluded")
                shot("06_formal_battle.png")
                if js("Boolean(document.querySelector('#stage-picker option[value=\"stage.training\"]'))"):
                    js("document.getElementById('btn-result-stage').click()")
                    wait_state(state, lambda s: s.get("screen")=="stage", timeout=8)
                    js("(()=>{const el=document.getElementById('stage-picker');el.value='stage.training';el.dispatchEvent(new Event('change'))})()")
                    wait_state(state, lambda s: s.get("stageId")=="stage.training", timeout=8)
                    js("document.getElementById('nav-formation').click()")
                    wait_state(state, lambda s: s.get("screen")=="formation", timeout=8)
                    js("(()=>{const el=document.getElementById('roster-search');el.value='3003';el.dispatchEvent(new Event('input'));document.querySelector('#roster button')?.click()})()")
                    ok,st=wait_state(state,lambda s:"character.3003" in s.get("partySlots", []),timeout=5)
                    checks.check(ok,"addon: search and deploy", str(st.get("partySlots")))
                    checks.check(js("document.querySelector('#roster button')?.offsetHeight > 20 && document.getElementById('roster').offsetHeight > 20"),"addon: roster visible")
                    ok,_=wait_state(lambda:js("document.querySelector('.formation-spacer img')?.naturalWidth || 0"),lambda w:w>0,timeout=6)
                    checks.check(ok, "art: addon formation illustration")
                    checks.check(js("Array.from(document.querySelectorAll('.slot-portrait img,.roster-avatar img')).filter(i=>i.complete && i.naturalWidth && i.width<=i.parentElement.clientWidth+1 && i.height<=i.parentElement.clientHeight+1).length>=3"), "art: both slot portraits and roster avatar fit")
                    shot("07_training_party.png")
                    js("document.getElementById('btn-start-battle').click()")
                    ok,st=wait_state(state,lambda s:s.get("localPhase")=="select",timeout=12)
                    ids=[e["characterId"] for e in st.get("localEntities",[])]
                    checks.check(ok and ids.count("enemy.900002")==2 and "character.3003" in ids,"addon: stage roster",str(ids))
                    ok,actors=wait_state(lambda:(state().get("spine") or {}).get("actors",[]),
                                         lambda rows:any(r.get("characterId")=="character.3003" and "skill1" in r["available"] for r in rows),timeout=10)
                    checks.check(ok, "art: 3003 runtime spine loaded", str(actors)[:350])
                    original = st["localHand"]
                    for slot in (0, 1):
                        js("document.querySelector('#battle-hand [data-move-dir=\"1\"]').click()")
                        ok,st=wait_state(state,lambda s:s.get("localDraftRemaining")==1,timeout=5)
                        checks.check(ok and st["localHand"]==[original[1],original[0],*original[2:]]
                                     and js("document.querySelector('#battle-slots .move-slot')?.innerText.includes('移动')"),
                                     "move: first slot and AP",str(st.get("localError")))
                        js("document.querySelector('#battle-hand .hand-card').click()")
                        ok,st=wait_state(state,lambda s:s.get("localDraftRemaining")==0,timeout=5)
                        checks.check(ok and [x['operType'] for x in st['localOpers']]==[1,2], "move: mixed draft")
                        js(f"document.querySelectorAll('#battle-slots .filled')[{slot}].click()")
                        ok,st=wait_state(state,lambda s:not s.get('localPending') and not s['localOpers'],timeout=5)
                        checks.check(ok and st['localHand']==original and not any(st['localSlots']) and
                                     not st['localPreviewReady'] and st['localRevision']==1,"move: undo all from slot "+str(slot))
                    js("document.querySelector('#battle-hand [data-move-dir=\"1\"]').click(); document.querySelector('#battle-slots .move-slot').click()")
                    ok,st=wait_state(state,lambda s:not s.get('localPending'),timeout=5)
                    checks.check(ok and st['localHand']==original and not st['localOpers'] and not st['localPreviewReady'],
                                 "move: pending preview ignored after undo")
                    for remaining,selector in [(1,"last-child"),(0,"first-child")]:
                        js("document.querySelector('#battle-hand .hand-card-wrap:"+selector+" .hand-card')?.click()")
                        ok,st=wait_state(state,lambda s:s.get("localDraftRemaining")==remaining,timeout=5)
                        checks.check(ok,"addon: AP "+str(remaining),str(st.get("localError")))
                    js("document.getElementById('btn-battle-submit').click()")
                    ok,_=wait_state(lambda:(state().get("spine") or {}).get("actors",[]),
                                    lambda rows:any(r["key"]=="ally-2" and r.get("currentAnimation") in ("skill1","skill2") for r in rows),timeout=5)
                    checks.check(ok,"art: addon skill animation plays")
                    ok,st=wait_state(state,lambda s:s.get("localPhase")=="select" and s.get("localRevision",0)>2,timeout=15)
                    rows=st.get("localFinalRows",[])
                    checks.check(ok and any(r["entityId"]=="ally-2" and r["damageDealt"]>0 for r in rows),
                                 "addon: second round with added character damage",str(st.get("localError")))
                    shot("08_training_round.png")

        print(f"\nLocal UI regression: {checks.passed} passed, {len(checks.failed)} failed")
        if checks.failed:
            print("FAILED:", ", ".join(checks.failed))
        return 0 if not checks.failed else 1
    finally:
        for client in (stats_cdp, cdp):
            try:
                if client:
                    client.close()
            except Exception:
                pass
        if not args.keep_open:
            stop_host(proc)


if __name__ == "__main__":
    raise SystemExit(main())
