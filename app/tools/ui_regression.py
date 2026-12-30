#!/usr/bin/env python3
"""Automated UI regression for Reverse1999Local (Win32 host + WebView2 + CLI).

It launches a fresh re1999_win.exe with WebView2 remote debugging enabled, then
drives the real UI through the control named pipe (re1999_cli.exe ui ...) and
CDP (click target HUD / read Spine rigs / screenshots).

Flow (all combat data are the bundled SYNTHETIC protocol fixtures, not original
game results):
  preview -> select (no character animation) -> submit (presentation sequence)
  -> reset -> AP=1 packet -> card-rules gating (disabled card / withdraw) -> reset
  -> replay-round 1 -> select authoritative hand -> target enemy-2
  -> invalid stale-index opers guard -> submit (opers, current-hand indexes)
  -> ui round-request cache -> submit lock
  -> replay-round 2 -> finished result overlay -> "关卡选择" button
  -> out-of-order guard -> round1+round2 again
  -> 3-card MoveCard packet -> hover ◀/▶ move button -> MoveCard+PlayCard opers
  -> CLI ui move-card -> move-only RoundRequest
  -> Play -> Move -> Play action log -> withdraw first play -> replay/recompute
  -> interleaved RoundRequest
  -> drag auth-0 onto auth-2 -> MoveCard(1->3) -> move-only RoundRequest
  -> Blockade middle card disabled -> move to edge -> dynamically enabled
  -> universal cards rendered -> card-rules moveCost 0 + universalTargets
  -> drag universal onto valid target -> MoveUniversal(3) -> host cache
  -> upgrade chain U1/U2 -> select upgraded target -> PlayCard -> host cache
  -> effect 318 round-offset -> raw maxRound changes while HUD shows effective maxRound.

Usage:
  python app/tools/ui_regression.py [--port 9337] [--exe PATH] [--shots-dir DIR] [--keep-open]

Notes:
  * Requires a free host pipe. Closes only the launched app at the end (unless
    --keep-open). Requires WebView2 Runtime and a prior app build.
  * Stdlib only (+ scripts/viewer_cdp.py for the CDP WebSocket client).
  * Round 17: packet fixtures derived from the bundled example carry explicit
    effect 59 (DEALCARD1) because fightVersion=4 no longer auto-distributes.
"""

from __future__ import annotations

import argparse
import base64
import json
import os
import shutil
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


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=9337)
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
    cli = exe.with_name("re1999_cli.exe")
    if not cli.exists():
        print("[FAIL] re1999_cli.exe not found next to host")
        return 2

    shots = Path(args.shots_dir) if args.shots_dir else Path(tempfile.gettempdir()) / "re1999-ui-regression"
    shots.mkdir(parents=True, exist_ok=True)
    example_data = json.loads((ROOT / "app" / "examples" / "battle-replay.example.json").read_text(encoding="utf-8"))
    tmp = Path(tempfile.mkdtemp(prefix="re1999-ui-regression-"))
    p1 = tmp / "round1.packet.json"
    p2 = tmp / "round2.packet.json"
    p1_ap1 = tmp / "round1.ap1.packet.json"
    p_move = tmp / "round1.move.packet.json"
    p_blockade = tmp / "round1.blockade.packet.json"
    p_universal = tmp / "round1.universal.packet.json"
    p1_data = json.loads(json.dumps(example_data["rounds"][0]))
    p1_data["exPointInfo"] = [{"uid": "ally-1", "currentHp": 4380, "exPoint": 3}]
    p1.write_text(json.dumps(p1_data, ensure_ascii=False), encoding="utf-8")
    p2.write_text(json.dumps(example_data["rounds"][1], ensure_ascii=False), encoding="utf-8")
    ap1_data = json.loads(json.dumps(example_data["rounds"][0]))
    ap1_data["actPoint"] = 1
    p1_ap1.write_text(json.dumps(ap1_data, ensure_ascii=False), encoding="utf-8")
    move_data = json.loads(json.dumps(example_data["rounds"][0]))
    move_data["actPoint"] = 3
    move_data["extraMoveAct"] = 0
    move_data["beforeCards1"] = []
    move_data["teamACards1"] = [
        {"uid": "ally-1", "skillId": 30660121, "cardType": 0},
        {"uid": "ally-1", "skillId": 30660111, "cardType": 0},
        {"uid": "ally-1", "skillId": 30660112, "cardType": 0},
    ]
    p_move.write_text(json.dumps(move_data, ensure_ascii=False), encoding="utf-8")
    blockade_data = json.loads(json.dumps(move_data))
    blockade_data["teamACards1"] = [
        {"uid": "ally-1", "skillId": 30660121, "cardType": 0},
        {"uid": "ally-1", "skillId": 30660111, "cardType": 0, "enchants": [{"enchantId": 10005}]},
        {"uid": "ally-1", "skillId": 30660112, "cardType": 0},
    ]
    p_blockade.write_text(json.dumps(blockade_data, ensure_ascii=False), encoding="utf-8")
    universal_data = json.loads(json.dumps(example_data["rounds"][0]))
    universal_data["beforeCards1"] = []
    universal_data["teamACards1"] = [
        {"uid": "ally-1", "skillId": 30660111, "cardType": 0},
        {"uid": "ally-1", "skillId": 30000001, "cardType": 0},
    ]
    universal_data["fightStep"].append(
        {"actType": 3, "actEffect": [{"effectType": 58, "teamType": 1, "effectNum": 30000002}]}
    )
    p_universal.write_text(json.dumps(universal_data, ensure_ascii=False), encoding="utf-8")

    running = subprocess.run(["tasklist", "/FI", "IMAGENAME eq re1999_win.exe", "/FO", "CSV", "/NH"],
                             capture_output=True, check=True)
    if b'"re1999_win.exe"' in running.stdout.lower():
        raise SystemExit("Existing re1999_win.exe detected. Refusing to interrupt an active session.")
    env = os.environ.copy()
    env["RE1999_DEBUG_PORT"] = str(args.port)
    env["RE1999_WEBVIEW_USER_DATA"] = str(tmp / "webview")
    proc = subprocess.Popen([str(exe)], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def cdp_target():
        try:
            pages = json.load(urllib.request.urlopen(f"http://127.0.0.1:{args.port}/json", timeout=2))
            for page in pages:
                if page.get("type") == "page" and "app.re1999.local" in page.get("url", ""):
                    return page["webSocketDebuggerUrl"]
        except Exception:
            return None
        return None

    ws_url = None
    for _ in range(80):
        ws_url = cdp_target()
        if ws_url:
            break
        time.sleep(0.5)
    if not ws_url:
        print("[FAIL] WebView2 CDP target not available")
        subprocess.run(["taskkill", "/F", "/PID", str(proc.pid)], capture_output=True)
        return 1

    cdp = CDP(ws_url)
    cdp.call("Page.enable")
    cdp.call("Runtime.enable")
    checks = Checks()

    def js(expression: str):
        return cdp.evaluate(expression)

    def state() -> dict:
        value = js("window.__re1999Test ? window.__re1999Test.getState() : null")
        return value if isinstance(value, dict) else {}

    def ui(*ui_args: str, timeout: int = 60):
        result = subprocess.run([str(cli), "ui", *ui_args], capture_output=True, text=True, encoding="utf-8",
                                errors="replace", timeout=timeout)
        return result.returncode, parse_json(result.stdout or ""), (result.stderr or "").strip()

    def shot(name: str) -> None:
        data = cdp.call("Page.captureScreenshot", {"format": "png"})["data"]
        out = shots / name
        out.write_bytes(base64.b64decode(data))
        print(f"  [SHOT] {out}")

    def rigs() -> dict:
        raw = js("JSON.stringify(window.__re1999Test.getRigs())")
        return {item["key"]: item["currentAnimation"] for item in json.loads(raw)}

    def hud() -> list[dict]:
        raw = js(
            "JSON.stringify([...document.querySelectorAll('#actor-hud-layer .actor-hud')]"
            ".map(h=>({id:h.dataset.entityId,hp:h.querySelector('.hp-num').textContent,"
            "dead:h.classList.contains('dead')})))"
        )
        return json.loads(raw)

    try:
        ready = False
        for _ in range(75):
            st = state()
            if st.get("catalogLoaded") and st.get("screen") == "stage":
                ready = True
                break
            time.sleep(0.4)
        checks.check(ready, "boot: catalog loaded and initial screen is stage")
        # CDP can observe the page before the host control pipe has received the
        # first app_state message; wait for the CLI-visible state to avoid a
        # startup race in the first start-battle command.
        host_ready = False
        for _ in range(40):
            pipe_code, pipe_state, _ = ui("state")
            if pipe_code == 0 and pipe_state and pipe_state.get("screen") == "stage":
                host_ready = True
                break
            time.sleep(0.25)
        checks.check(host_ready, "boot: control pipe reports UI state before CLI-driven flow")
        checks.check(len(st.get("partySlots") or []) == 4,
                     "formation: total party slots follow stage roleNum (4 for 10805)")

        # ---------------- preview mode ----------------
        code, st, err = ui("start-battle")
        checks.check(
            code == 0 and bool(st) and st.get("screen") == "battle" and st.get("battlePhase") == "awaiting-battle-logic"
            and st.get("battleStateLoaded") is False,
            "preview: start-battle -> awaiting-battle-logic with no replay state", err[:160],
        )
        checks.check(bool(st) and len((st.get("spine") or {}).get("actors", [])) == 4,
                     "preview: 4 Spine actors (ally-1 + enemy-1..3)")
        time.sleep(0.3)
        checks.check(bool(st) and "30660111" in st.get("battleHand", []) and
                     "30660131" not in st.get("battleHand", []), "preview: no unearned ultimate")
        shot("01-preview.png")

        code, st, err = ui("card", "30660111")
        checks.check(code == 0 and bool(st) and (st.get("battleSlots") or [None])[0] == "30660111",
                     "preview: selecting a card fills slot 1")
        time.sleep(0.3)
        checks.check(rigs().get("ally-1") == "idle",
                     "preview: selecting a card does NOT play an animation (ally-1 stays idle)")
        hp_before = [item["hp"] for item in hud()]

        code, st, err = ui("submit")
        checks.check(code == 0 and bool(st) and st.get("lastAction") == "submit:1:awaiting-authority"
                     and st.get("battleSubmitted") is True, "preview: submit -> awaiting-authority")
        time.sleep(0.4)
        checks.check(rigs().get("ally-1") == "skill1",
                     "preview: animation plays AFTER submit (ally-1 skill1)")
        checks.check([item["hp"] for item in hud()] == hp_before,
                     "preview: submit changes no HP (presentation only)")

        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        checks.check(code_stage == 0 and code == 0 and bool(st) and st.get("battleStateLoaded") is False
                     and st.get("battlePhase") == "awaiting-battle-logic",
                     "reset: stage -> start-battle returns to a fresh preview")

        # ---------------- card front-end rules: AP gating (synthetic AP=1 packet) ----------------
        code, st, err = ui("replay-round", str(p1_ap1))
        checks.check(
            code == 0 and bool(st) and st.get("battleCardRulesLoaded") is True and st.get("battleActPoint") == 1
            and st.get("battlePlayableHandCount") == 2 and st.get("battleStateHandCount") == 2,
            "card rules: AP=1 packet exposes host-computed rules for 2 playable cards", err[:160],
        )
        code, cr, err = ui("card-rules")
        cr_rules = (cr or {}).get("cardRules") or {}
        cr_hand = cr_rules.get("hand") or []
        checks.check(
            code == 0 and (cr or {}).get("hasBattleRuntime") is True and cr_rules.get("actPoint") == 1
            and len(cr_hand) == 2 and all(item.get("playCost") == 1 and item.get("canPlay") is True for item in cr_hand)
            and all("enemy-1" in (item.get("targetCandidates") or [])
                    and "ally-1" not in (item.get("targetCandidates") or []) for item in cr_hand)
            and cr_rules.get("isCardOpEnd") is False,
            "host: ui card-rules reports AP=1, playCost=1, canPlay=true, isCardOpEnd=false", str(cr)[:200],
        )
        code, st, err = ui("card", "auth-0")
        checks.check(code == 0 and bool(st) and st.get("battleSlots") == ["auth-0", None, None],
                     "card rules: first card can be selected at AP=1")
        raw_blocks = js(
            "JSON.stringify([...document.querySelectorAll('#battle-hand .hand-card')]"
            ".map(b=>({id:b.dataset.cardId,disabled:b.disabled,title:b.title})))"
        )
        try:
            blocks = json.loads(raw_blocks)
        except Exception:
            blocks = []
        checks.check(
            len(blocks) == 1 and blocks[0].get("id") == "auth-1" and blocks[0].get("disabled") is True
            and "行动点不足" in blocks[0].get("title", ""),
            "card rules: remaining hand card is disabled after AP is exhausted",
        )
        shot("01b-ap1-card-blocked.png")
        js("document.querySelector('#battle-hand .hand-card')?.click()")
        time.sleep(0.25)
        st = state()
        checks.check(st.get("battleSlots") == ["auth-0", None, None],
                     "card rules: clicking the disabled card adds no operation")
        code, st, err = ui("uncard", "0")
        enabled_after = js("document.querySelectorAll('#battle-hand .hand-card:not(:disabled)').length")
        checks.check(code == 0 and bool(st) and st.get("battleSlots") == [None, None, None] and enabled_after == 2,
                     "card rules: withdrawing the card restores both playable hand cards")
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        checks.check(code_stage == 0 and code == 0 and bool(st) and st.get("battleStateLoaded") is False
                     and st.get("battleCardRulesLoaded") is False,
                     "card rules: returning to a fresh preview clears host card rules")

        # ---------------- authoritative round 1 (synthetic packet) ----------------
        code, st, err = ui("replay-round", str(p1))
        checks.check(
            code == 0 and bool(st) and st.get("battleStateLoaded") is True and st.get("battleStateRound") == 2
            and st.get("battleStatePhase") == "operate" and st.get("battleStateHandCount") == 2,
            "replay-round 1: round=2 operate, hand=2", err[:160],
        )
        time.sleep(0.4)
        checks.check(any(item["id"] == "enemy-2" and item["hp"] == "6654" and not item["dead"] for item in hud()),
                     "replay-round 1: HUD enemy-2 HP 6654")
        checks.check(
            js("document.querySelectorAll('.actor-hud.ally[data-entity-id=\"ally-1\"] .pips i.lit').length") == 3,
            "exPoint: HUD ally-1 passion pips lit = 3 from exPointInfo",
        )
        checks.check(rigs().get("ally-1") == "skill1",
                     "replay-round 1: action driven by events (ally-1 skill1)")
        code, cr, err = ui("card-rules")
        cr_rules = (cr or {}).get("cardRules") or {}
        cr_hand = cr_rules.get("hand") or []
        checks.check(
            code == 0 and cr_rules.get("actPoint") == 3 and len(cr_hand) == 2
            and all(item.get("playCost") == 1 and item.get("canPlay") is True for item in cr_hand)
            and cr_rules.get("isCardOpEnd") is False,
            "host: card-rules after round 1 reports AP=3 and playCost=1 per card", str(cr)[:200],
        )

        code_a, st, _ = ui("card", "auth-0")
        code_b, st, _ = ui("card", "auth-1")
        checks.check(code_a == 0 and code_b == 0 and bool(st) and st.get("battleSlots") == ["auth-0", "auth-1", None]
                     and st.get("battleHand") == [],
                     "auth mode: authoritative hand cards auth-0, auth-1 move into slots")

        js("document.querySelector('.actor-hud.enemy[data-entity-id=\"enemy-2\"]').click()")
        time.sleep(0.3)
        _, st, _ = ui("state")
        checks.check(bool(st) and st.get("battleTargetEntityId") == "enemy-2",
                     "auth mode: clicking enemy HUD sets target enemy-2")
        targeted = js("JSON.stringify([...document.querySelectorAll('.actor-hud.enemy.targeted')].map(e=>e.dataset.entityId))")
        checks.check(targeted == '["enemy-2"]', "auth mode: .targeted highlight only on enemy-2")
        shot("02-opers-ready.png")

        # Guard: PlayCard.param1 addresses the shrinking local hand. The stale
        # (1,2) form must be rejected by the host's engine-backed validation.
        stale_request = {
            "protocol": 1, "type": "battle_round_request", "stageId": "stage.10805", "round": 2,
            "opers": [{"operType": 2, "param1": 1, "toId": "enemy-2"},
                      {"operType": 2, "param1": 2, "toId": "enemy-2"}],
        }
        js(f"window.chrome.webview.postMessage({json.dumps(stale_request)})")
        time.sleep(0.5)
        _, st, _ = ui("state")
        last_error = st.get("lastHostError") or {}
        checks.check(
            last_error.get("code") == "ROUND_REQUEST_CARD_RULE_VIOLATION"
            and "HAND_INDEX_OUT_OF_RANGE" in (last_error.get("message") or ""),
            "host: stale PlayCard indexes (1,2) are rejected by client card-rule validation",
            str(last_error)[:200],
        )
        code, rr_bad, _ = ui("round-request")
        checks.check(code == 3 and (rr_bad or {}).get("hasRequest") is False,
                     "host: rejected card-rule violation does not cache a RoundRequest")

        code, st, err = ui("submit")
        expected_opers = [{"operType": 2, "param1": 1, "toId": "enemy-2"},
                          {"operType": 2, "param1": 1, "toId": "enemy-2"}]
        checks.check(code == 0 and bool(st) and st.get("battleSubmitted") is True
                     and st.get("lastAction") == "submit:2:opers-ready" and st.get("battleOpers") == expected_opers,
                     "auth mode: submit generates current-hand PlayCard opers (1,1), not stale (1,2)")

        code, rr, err = ui("round-request")
        req = (rr or {}).get("request") or {}
        checks.check(
            code == 0 and (rr or {}).get("hasRequest") is True
            and req.get("format") == "re1999-battle-round-request" and req.get("schemaVersion") == "1.0"
            and req.get("round") == 2 and req.get("stageId") == "stage.10805"
            and req.get("party") == ["character.37"] and req.get("opers") == expected_opers,
            "host: round_request cache holds the normalized RoundRequest", str(rr)[:200],
        )

        js("document.querySelector('.btl-slot.filled')?.click()")
        time.sleep(0.3)
        st = state()
        checks.check(str(st.get("lastAction", "")).startswith("error:opers already submitted")
                     and st.get("battleSlots") == ["auth-0", "auth-1", None] and st.get("battleSubmitted") is True,
                     "auth mode: submit locks selection/withdraw")
        shot("03-opers-submitted.png")

        # ---------------- authoritative round 2 -> finish ----------------
        code, st, err = ui("replay-round", str(p2))
        checks.check(
            code == 0 and bool(st) and st.get("battleStateRound") == 2 and st.get("battleStatePhase") == "finished"
            and st.get("battleStateIsFinish") is True and st.get("battleStateFightResult") == 1
            and st.get("battleOpers") == [] and st.get("battleSubmitted") is False,
            "replay-round 2: finished fightResult=1, opers cleared, lock released", err[:160],
        )
        time.sleep(0.4)
        checks.check(js("!document.getElementById('battle-result').hidden") is True,
                     "finish: result overlay visible")
        checks.check(js("document.getElementById('result-title').textContent") == "胜利",
                     "finish: result title is 胜利")
        checks.check(
            st.get("battleHasEndDungeon") is True and st.get("battleSettlementEpisodeId") == 10805
            and st.get("battleSettlementStar") == 3 and st.get("battleSettlementBonusCount") == 3,
            "finish: EndDungeonPush normalized into app_state settlement summary",
        )
        checks.check(
            js("!document.getElementById('result-settlement').hidden"
               " && document.getElementById('result-settlement').textContent.includes('首通 firstBonus')"
               " && document.getElementById('result-settlement').textContent.includes('2:202 ×3')") is True,
            "finish: settlement panel renders server-provided bonus groups",
        )
        checks.check(
            js("document.getElementById('result-note').textContent.includes('EndDungeonPush')") is True,
            "finish: result note identifies EndDungeonPush projection",
        )
        checks.check(any(item["id"] == "enemy-2" and item["hp"] == "0" and item["dead"] for item in hud()),
                     "finish: HUD enemy-2 0 dead")
        checks.check(rigs().get("ally-1") == "skill1",
                     "finish: action driven by round-2 events (ally-1 skill1)")
        code, rr, err = ui("round-request")
        checks.check(code == 3 and (rr or {}).get("hasRequest") is False,
                     "round_request cache cleared after authoritative packet applied")
        shot("04-finished.png")

        js("document.getElementById('btn-result-stage').click()")
        time.sleep(0.6)
        _, st, _ = ui("state")
        checks.check(bool(st) and st.get("screen") == "stage" and st.get("battleStateLoaded") is False,
                     "result overlay: 关卡选择 button returns to stage and clears replay state")

        # ---------------- guards: wrong order + retry ----------------
        code, st, err = ui("start-battle")
        code, st, err = ui("replay-round", str(p2))
        checks.check(code == 3 and "ROUND_OUT_OF_ORDER" in err,
                     "guard: round-2 packet on a fresh preview is rejected (ROUND_OUT_OF_ORDER)")
        _, st, _ = ui("state")
        checks.check(bool(st) and st.get("battleStateLoaded") is False and st.get("screen") == "battle",
                     "guard: rejected packet leaves the UI in preview state")
        code1, st1, _ = ui("replay-round", str(p1))
        code2, st2, err2 = ui("replay-round", str(p2))
        checks.check(code1 == 0 and code2 == 0 and bool(st2) and st2.get("battleStatePhase") == "finished"
                     and st2.get("battleStateFightResult") == 1,
                     "guard: round1 then round2 replay succeeds after rejection")
        shot("05-final.png")

        # ---------------- MoveCard UI flow (synthetic 3-card hand) ----------------
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        checks.check(code_stage == 0 and code == 0 and bool(st) and st.get("battleStateLoaded") is False,
                     "move: reset to fresh preview before 3-card packet")
        code, st, err = ui("replay-round", str(p_move))
        checks.check(
            code == 0 and bool(st) and st.get("battleStateHandCount") == 3 and st.get("battleActPoint") == 3
            and st.get("battleMoveOps") == [],
            "move: 3-card packet loaded with AP=3 and no move ops", err[:160],
        )
        rect = json.loads(js(
            "JSON.stringify(document.querySelector('.hand-card[data-card-id=\"auth-0\"]')"
            ".closest('.hand-card-wrap').getBoundingClientRect())"
        ))
        cdp.call("Input.dispatchMouseEvent", {
            "type": "mouseMoved",
            "x": rect["x"] + rect["width"] / 2,
            "y": rect["y"] + rect["height"] / 2,
        })
        time.sleep(0.3)
        shot("06a-move-buttons.png")
        left_disabled = js(
            "document.querySelector('.hand-move-btn[data-move-card=\"auth-0\"][data-move-dir=\"-1\"]').disabled"
        )
        right_disabled = js(
            "document.querySelector('.hand-move-btn[data-move-card=\"auth-0\"][data-move-dir=\"1\"]').disabled"
        )
        checks.check(left_disabled is True and right_disabled is False,
                     "move: first card's left boundary is disabled, right is enabled")
        js("document.querySelector('.hand-move-btn[data-move-card=\"auth-0\"][data-move-dir=\"1\"]').click()")
        time.sleep(0.35)
        _, st, _ = ui("state")
        expected_move_ops = [{"operType": 1, "param1": 1, "param2": 2}]
        checks.check(
            bool(st) and st.get("battleHand") == ["auth-1", "auth-0", "auth-2"]
            and st.get("battleMoveOps") == expected_move_ops,
            "move: UI button reorders local hand and records MoveCard(1->2)", str(st)[:200],
        )
        hint = js("document.getElementById('battle-submit-hint').textContent")
        checks.check("AP 3" in hint and "已选费用 1" in hint and "MoveCard" in hint,
                     "move: paid MoveCard is included in AP hint")
        code_a, st, _ = ui("card", "auth-1")
        code_b, st, _ = ui("card", "auth-0")
        checks.check(
            code_a == 0 and code_b == 0 and bool(st) and st.get("battleSlots") == ["auth-1", "auth-0", None]
            and st.get("battleHand") == ["auth-2"],
            "move: two reordered cards move into slots, third remains in hand",
        )
        raw_blocks = js(
            "JSON.stringify([...document.querySelectorAll('#battle-hand .hand-card')]"
            ".map(b=>({id:b.dataset.cardId,disabled:b.disabled,title:b.title})))"
        )
        try:
            blocks = json.loads(raw_blocks)
        except Exception:
            blocks = []
        checks.check(
            len(blocks) == 1 and blocks[0].get("id") == "auth-2" and blocks[0].get("disabled") is True
            and "行动点不足" in blocks[0].get("title", ""),
            "move: paid move + two plays exhaust AP 3, third card disabled",
        )
        code, st, err = ui("submit")
        expected_move_opers = [
            {"operType": 1, "param1": 1, "param2": 2},
            {"operType": 2, "param1": 1, "toId": "enemy-1"},
            {"operType": 2, "param1": 1, "toId": "enemy-1"},
        ]
        checks.check(
            code == 0 and bool(st) and st.get("battleSubmitted") is True
            and st.get("lastAction") == "submit:3:opers-ready" and st.get("battleOpers") == expected_move_opers,
            "move: submit emits MoveCard then two current-hand PlayCard intents",
            str(st)[:240],
        )
        code, rr, err = ui("round-request")
        req = (rr or {}).get("request") or {}
        checks.check(
            code == 0 and (rr or {}).get("hasRequest") is True and req.get("round") == 2
            and req.get("opers") == expected_move_opers,
            "move: host round_request cache accepts MoveCard + PlayCard sequence",
            str(rr)[:240],
        )
        shot("06-move-opers.png")

        # CLI path for the same MoveCard action, plus a move-only RoundRequest.
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        code, st, err = ui("replay-round", str(p_move))
        code, st, err = ui("move-card", "auth-0", "1")
        checks.check(
            code == 0 and bool(st) and st.get("battleHand") == ["auth-1", "auth-0", "auth-2"]
            and st.get("battleMoveOps") == expected_move_ops,
            "move: CLI ui move-card drives the same reorder", err[:160],
        )
        code, st, err = ui("submit")
        checks.check(
            code == 0 and bool(st) and st.get("battleOpers") == expected_move_ops
            and st.get("lastAction") == "submit:1:opers-ready" and st.get("battleSubmitted") is True,
            "move: move-only submit is allowed as a MoveCard intent", str(st)[:200],
        )
        code, rr, err = ui("round-request")
        req = (rr or {}).get("request") or {}
        checks.check(
            code == 0 and (rr or {}).get("hasRequest") is True and req.get("opers") == expected_move_ops,
            "move: host accepts a move-only RoundRequest", str(rr)[:200],
        )

        # ---------------- interleaved Play -> Move -> Play, then withdraw/replay ----------------
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        code, st, err = ui("replay-round", str(p_move))
        code, st, err = ui("card", "auth-0")
        checks.check(
            code == 0 and bool(st) and st.get("battleSlots") == ["auth-0", None, None]
            and st.get("battleHand") == ["auth-1", "auth-2"],
            "interleave: Play auth-0 removes it, current hand [auth-1, auth-2]",
        )
        code, st, err = ui("move-card", "auth-1", "1")
        checks.check(
            code == 0 and bool(st) and st.get("battleHand") == ["auth-2", "auth-1"]
            and st.get("battleMoveOps") == expected_move_ops,
            "interleave: MoveCard after a play reorders only the remaining hand",
            str(st)[:200],
        )
        code, st, err = ui("card", "auth-2")
        checks.check(
            code == 0 and bool(st) and st.get("battleSlots") == ["auth-0", "auth-2", None]
            and st.get("battleHand") == ["auth-1"],
            "interleave: second PlayCard selects auth-2 after the move",
        )
        code, st, err = ui("uncard", "0")
        checks.check(
            code == 0 and bool(st) and st.get("battleSlots") == ["auth-2", None, None]
            and st.get("battleHand") == ["auth-0", "auth-1"]
            and st.get("battleMoveOps") == [{"operType": 1, "param1": 2, "param2": 3}],
            "interleave: withdrawing the first play replays the move and recomputes its index (2->3)",
            str(st)[:260],
        )
        code, st, err = ui("card", "auth-0")
        checks.check(
            code == 0 and bool(st) and st.get("battleSlots") == ["auth-2", "auth-0", None]
            and st.get("battleHand") == ["auth-1"],
            "interleave: re-selecting auth-0 replays the remaining chronological actions",
            str(st)[:220],
        )
        code, st, err = ui("submit")
        expected_interleaved = [
            {"operType": 1, "param1": 2, "param2": 3},
            {"operType": 2, "param1": 2, "toId": "enemy-1"},
            {"operType": 2, "param1": 1, "toId": "enemy-1"},
        ]
        checks.check(
            code == 0 and bool(st) and st.get("battleOpers") == expected_interleaved
            and st.get("lastAction") == "submit:3:opers-ready",
            "interleave: submit emits recomputed Move(2->3) + Play(2) + Play(1)",
            str(st)[:260],
        )
        code, rr, err = ui("round-request")
        req = (rr or {}).get("request") or {}
        checks.check(
            code == 0 and (rr or {}).get("hasRequest") is True and req.get("opers") == expected_interleaved,
            "interleave: host accepts the chronological mixed RoundRequest", str(rr)[:240],
        )
        shot("07-interleaved-opers.png")

        # ---------------- arbitrary-position drag-and-drop MoveCard ----------------
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        code, st, err = ui("replay-round", str(p_move))
        drag_over = js(
            "(() => {"
            "window.__dragDT = new DataTransfer();"
            "window.__dragSrc = document.querySelector('.hand-card[data-card-id=\"auth-0\"]').closest('.hand-card-wrap');"
            "window.__dragDst = document.querySelector('.hand-card[data-card-id=\"auth-2\"]').closest('.hand-card-wrap');"
            "window.__dragSrc.dispatchEvent(new DragEvent('dragstart', {bubbles:true, cancelable:true, dataTransfer:window.__dragDT}));"
            "const over = new DragEvent('dragover', {bubbles:true, cancelable:true, dataTransfer:window.__dragDT});"
            "window.__dragDst.dispatchEvent(over);"
            "window.__dragoverPrevented = over.defaultPrevented;"
            "return over.defaultPrevented && window.__dragDst.classList.contains('drop-target');"
            "})()"
        )
        time.sleep(0.25)
        shot("08a-drag-target.png")
        checks.check(drag_over is True, "drag: dragover on target accepted and highlights the drop target")
        js(
            "(() => {"
            "window.__dragDst.dispatchEvent(new DragEvent('drop', {bubbles:true, cancelable:true, dataTransfer:window.__dragDT}));"
            "window.__dragSrc.dispatchEvent(new DragEvent('dragend', {bubbles:true, cancelable:true, dataTransfer:window.__dragDT}));"
            "})()"
        )
        time.sleep(0.35)
        _, st, _ = ui("state")
        expected_drag_move = [{"operType": 1, "param1": 1, "param2": 3}]
        checks.check(
            bool(st) and st.get("battleHand") == ["auth-1", "auth-2", "auth-0"]
            and st.get("battleMoveOps") == expected_drag_move,
            "drag: dropping auth-0 on auth-2 moves it to position 3 (MoveCard 1->3)",
            str(st)[:220],
        )
        code, st, err = ui("submit")
        checks.check(
            code == 0 and bool(st) and st.get("battleOpers") == expected_drag_move
            and st.get("lastAction") == "submit:1:opers-ready",
            "drag: move-only submit emits arbitrary-position MoveCard(1->3)", str(st)[:220],
        )
        code, rr, err = ui("round-request")
        req = (rr or {}).get("request") or {}
        checks.check(
            code == 0 and (rr or {}).get("hasRequest") is True and req.get("opers") == expected_drag_move,
            "drag: host accepts the arbitrary-position MoveCard RoundRequest", str(rr)[:220],
        )
        shot("08-drag-opers.png")

        # ---------------- position-dependent Blockade rule after local reorder ----------------
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        code, st, err = ui("replay-round", str(p_blockade))
        code, cr, err = ui("card-rules")
        blockade_rules = ((cr or {}).get("cardRules") or {}).get("hand") or []
        checks.check(
            code == 0 and len(blockade_rules) == 3 and blockade_rules[1].get("requiresEdge") is True
            and blockade_rules[1].get("canPlayAtEdge") is True and blockade_rules[1].get("canPlay") is False,
            "blockade: host card-rules exposes canPlayAtEdge=true, requiresEdge=true, canPlay=false for middle card",
            str(cr)[:240],
        )
        blockade_before = js("document.querySelector('.hand-card[data-card-id=\"auth-1\"]').disabled")
        code, st, err = ui("move-card", "auth-1", "-1")
        blockade_after = js("document.querySelector('.hand-card[data-card-id=\"auth-1\"]').disabled")
        checks.check(
            blockade_before is True and code == 0 and blockade_after is False and bool(st)
            and st.get("battleHand") == ["auth-1", "auth-0", "auth-2"],
            "blockade: middle card disabled; moving it to the edge enables it dynamically",
            str(st)[:220],
        )
        shot("09-blockade-edge.png")

        # ---------------- universal cards: projection + fail-closed UI guard ----------------
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        code, st, err = ui("replay-round", str(p_universal))
        checks.check(
            code == 0 and bool(st) and st.get("battleStateHandCount") == 3,
            "universal: replay-round yields normal card + two universal cards",
            str(st)[:220],
        )
        code, cr, err = ui("card-rules")
        universal_rules = ((cr or {}).get("cardRules") or {}).get("hand") or []
        checks.check(
            code == 0 and len(universal_rules) == 3
            and universal_rules[1].get("moveCost") == 0 and universal_rules[2].get("moveCost") == 0
            and universal_rules[1].get("canPlay") is True
            and universal_rules[1].get("canCombineWithNext") is False
            and universal_rules[2].get("canCombineWithNext") is False
            and universal_rules[1].get("universalTargets") == [1]
            and universal_rules[2].get("universalTargets") == [1],
            "universal: card-rules projects moveCost=0, no normal combine, and upgrade targets [1]",
            str(cr)[:240],
        )
        raw_cards = js(
            "JSON.stringify([...document.querySelectorAll('#battle-hand .hand-card')]"
            ".map(b=>({id:b.dataset.cardId,disabled:b.disabled,blocked:b.classList.contains('rule-blocked'),"
            "dragOnly:b.dataset.dragOnly==='1',title:b.title})))"
        )
        try:
            universal_cards = json.loads(raw_cards)
        except Exception:
            universal_cards = []
        by_id = {item.get("id"): item for item in universal_cards if isinstance(item, dict)}
        checks.check(
            len(universal_cards) == 3
            and by_id.get("auth-0", {}).get("disabled") is False
            and by_id.get("auth-0", {}).get("blocked") is False
            and by_id.get("auth-1", {}).get("disabled") is False
            and by_id.get("auth-2", {}).get("disabled") is False
            and by_id.get("auth-1", {}).get("blocked") is True
            and by_id.get("auth-2", {}).get("blocked") is True
            and by_id.get("auth-1", {}).get("dragOnly") is True
            and by_id.get("auth-2", {}).get("dragOnly") is True
            and "万能牌" in by_id.get("auth-1", {}).get("title", "")
            and "万能牌" in by_id.get("auth-2", {}).get("title", ""),
            "universal: UI marks universal cards as drag-only and blocks normal click play",
        )
        code, _, err = ui("card", "auth-1")
        checks.check(
            code != 0 and "万能牌" in (err or ""),
            "universal: CLI card selection rejects universal cards fail-closed",
            str(err)[:160],
        )
        shot("10-universal-cards.png")

        # ---------------- Round 19: drag universal onto valid target -> MoveUniversal(3) ----------------
        univ_over = js(
            "(() => {"
            "window.__uDT = new DataTransfer();"
            "window.__uSrc = document.querySelector('.hand-card[data-card-id=\"auth-1\"]').closest('.hand-card-wrap');"
            "window.__uDst = document.querySelector('.hand-card[data-card-id=\"auth-0\"]').closest('.hand-card-wrap');"
            "window.__uSrc.dispatchEvent(new DragEvent('dragstart', {bubbles:true, cancelable:true, dataTransfer:window.__uDT}));"
            "const over = new DragEvent('dragover', {bubbles:true, cancelable:true, dataTransfer:window.__uDT});"
            "window.__uDst.dispatchEvent(over);"
            "return over.defaultPrevented && window.__uDst.classList.contains('drop-target');"
            "})()"
        )
        checks.check(
            univ_over is True,
            "universal: dragover U1 onto rank1 target accepted and highlights the drop target",
        )
        shot("11-universal-combine-target.png")
        js(
            "(() => {"
            "window.__uDst.dispatchEvent(new DragEvent('drop', {bubbles:true, cancelable:true, dataTransfer:window.__uDT}));"
            "window.__uSrc.dispatchEvent(new DragEvent('dragend', {bubbles:true, cancelable:true, dataTransfer:window.__uDT}));"
            "})()"
        )
        time.sleep(0.35)
        _, st, _ = ui("state")
        checks.check(
            bool(st) and st.get("battleHand") == ["auth-0", "auth-2"]
            and st.get("lastAction") == "card:move-universal:auth-1:auth-0",
            "universal: drop records MoveUniversal and removes the universal card from the local hand",
            str(st)[:240],
        )
        expected_universal = [{"operType": 3, "param1": 2, "param2": 1}]
        code, st, err = ui("submit")
        checks.check(
            code == 0 and bool(st) and st.get("battleOpers") == expected_universal
            and st.get("lastAction") == "submit:1:opers-ready",
            "universal: submit emits MoveUniversal(2->1)",
            str(st)[:240],
        )
        code, rr, err = ui("round-request")
        req = (rr or {}).get("request") or {}
        checks.check(
            code == 0 and (rr or {}).get("hasRequest") is True and req.get("opers") == expected_universal,
            "universal: host accepts the MoveUniversal RoundRequest",
            str(rr)[:240],
        )
        shot("12-universal-move-opers.png")

        # ---------------- Round 19: CLI move-universal command ----------------
        code_stage, _, _ = ui("stage")
        code, st, err = ui("start-battle")
        code, st, err = ui("replay-round", str(p_universal))
        code, st, err = ui("move-universal", "auth-1", "auth-0")
        checks.check(
            code == 0 and bool(st) and st.get("battleHand") == ["auth-0", "auth-2"]
            and st.get("lastAction") == "card:move-universal:auth-1:auth-0",
            "universal: CLI move-universal records MoveUniversal and compacts the hand",
            str(st)[:220],
        )

        # ---------------- Round 20: local upgrade projection allows follow-up ops ----------------
        title_after_u1 = js("document.querySelector('.hand-card[data-card-id=\"auth-0\"]').title")
        checks.check(
            "技能 30660112" in (title_after_u1 or ""),
            "universal chain: target card name/skill projects U1 upgrade to 30660112",
            str(title_after_u1)[:180],
        )
        code, st, err = ui("move-universal", "auth-2", "auth-0")
        title_after_u2 = js("document.querySelector('.hand-card[data-card-id=\"auth-0\"]').title")
        checks.check(
            code == 0 and bool(st) and st.get("battleHand") == ["auth-0"]
            and "技能 30660113" in (title_after_u2 or ""),
            "universal chain: second U2 upgrades the rank2 target to 30660113 and compacts hand",
            str(st)[:220] + " | " + str(title_after_u2)[:140],
        )
        code, st, err = ui("card", "auth-0")
        checks.check(
            code == 0 and bool(st) and st.get("battleSlots") == ["auth-0", None, None],
            "universal chain: upgraded rank3 target can be selected for PlayCard",
            str(st)[:220] + " | " + str(err)[:120],
        )
        expected_chain = [
            {"operType": 3, "param1": 2, "param2": 1},
            {"operType": 3, "param1": 2, "param2": 1},
            {"operType": 2, "param1": 1, "toId": "enemy-1"},
        ]
        code, st, err = ui("submit")
        checks.check(
            code == 0 and bool(st) and st.get("battleOpers") == expected_chain
            and st.get("lastAction") == "submit:3:opers-ready",
            "universal chain: submit emits MoveUniversal + MoveUniversal + PlayCard",
            str(st)[:260],
        )
        code, rr, err = ui("round-request")
        req = (rr or {}).get("request") or {}
        checks.check(
            code == 0 and (rr or {}).get("hasRequest") is True and req.get("opers") == expected_chain,
            "universal chain: host accepts the upgraded-target PlayCard sequence",
            str(rr)[:260],
        )
        shot("13-universal-chain-opers.png")

        # ---------------- Round 57: MySide unique target auto-selection ----------------
        target_data = json.loads(json.dumps(example_data["rounds"][0]))
        target_data["actPoint"] = 3
        target_data["beforeCards1"] = []
        target_data["teamACards1"] = [{"uid": "ally-1", "skillId": 30660131, "cardType": 0}]
        p_target = tmp / "round1.target.packet.json"
        p_target.write_text(json.dumps(target_data, ensure_ascii=False), encoding="utf-8")
        _, _, _ = ui("stage")
        _, _, _ = ui("start-battle")
        code, st, err = ui("replay-round", str(p_target))
        code_card, st_card, err_card = ui("card", "auth-0")
        checks.check(
            code == 0 and code_card == 0 and bool(st_card) and st_card.get("battleSlots") == ["auth-0", None, None]
            and st_card.get("battleTargetEntityId") == "ally-1",
            "target rules: MySide unique card auto-selects ally-1 instead of the default enemy",
            str(st_card)[:240] + " | " + str(err_card)[:120],
        )

        # ---------------- Round 60: auto-combine after local MoveCard ----------------
        combine_data = json.loads(json.dumps(example_data["rounds"][0]))
        combine_data["actPoint"] = 3
        combine_data["beforeCards1"] = []
        combine_data["teamACards1"] = []
        combine_data["fightStep"] = [{
            "actType": 3,
            "actEffect": [{
                "effectType": 154,
                "cardInfoList": [
                    {"uid": "ally-1", "skillId": 30660111, "cardType": 0},
                    {"uid": "ally-1", "skillId": 30660121, "cardType": 0},
                    {"uid": "ally-1", "skillId": 30660111, "cardType": 0},
                ],
            }],
        }]
        p_combine = tmp / "round1.combine.packet.json"
        p_combine.write_text(json.dumps(combine_data, ensure_ascii=False), encoding="utf-8")
        _, _, _ = ui("stage")
        _, _, _ = ui("start-battle")
        code, st, err = ui("replay-round", str(p_combine))
        code_move, st_move, err_move = ui("move-card", "auth-2", "-1")
        title_after_combine = js("document.querySelector('.hand-card[data-card-id=\"auth-0\"]').title")
        checks.check(
            code == 0 and code_move == 0 and bool(st_move)
            and st_move.get("battleHand") == ["auth-0", "auth-1"]
            and "技能 30660112" in (title_after_combine or ""),
            "auto-combine: MoveCard reorder merges adjacent A,A into rank2 in the UI hand",
            str(st_move)[:240] + " | " + str(title_after_combine)[:160],
        )

        # ---------------- Round 70/71: effect 318 round offset & effective maxRound HUD ----------------
        offset_data = json.loads(json.dumps(example_data["rounds"][0]))
        offset_data["isFinish"] = False
        offset_data["fightStep"].append({
            "actType": 3,
            "actEffect": [{"effectType": 318, "effectNum": 7}],
        })
        p_offset = tmp / "round1.roundoffset.packet.json"
        p_offset.write_text(json.dumps(offset_data, ensure_ascii=False), encoding="utf-8")
        _, _, _ = ui("stage")
        _, _, _ = ui("start-battle")
        base_max_text = js("document.getElementById('battle-round-max').textContent")
        base_max = int(base_max_text)
        code, st, err = ui("replay-round", str(p_offset))
        checks.check(
            code == 0 and bool(st)
            and st.get("battleStateMaxRound") == base_max + 7
            and st.get("battleStateRoundOffset") == 7
            and st.get("battleStateMaxRoundEffective") == base_max,
            "round-offset: BattleState exposes raw maxRound, offset and effective maxRound",
            str(st)[:260] + " | " + str(err)[:120],
        )
        hud_after_offset = js("document.getElementById('battle-round-max').textContent")
        checks.check(
            hud_after_offset == str(base_max),
            "round-offset: HUD displays effective maxRound instead of renumbered raw maxRound",
            f"base={base_max_text}, after={hud_after_offset}",
        )
        shot("14-round-offset.png")

        # ---------------- Round 77: Guard HUD projection ----------------
        guard_data = json.loads(json.dumps(example_data["rounds"][0]))
        guard_data["isFinish"] = False
        guard_data["fightStep"].append({
            "actType": 3,
            "actEffect": [{"effectType": 236, "targetId": "enemy-1", "effectNum": 7}],
        })
        p_guard = tmp / "round1.guard.packet.json"
        p_guard.write_text(json.dumps(guard_data, ensure_ascii=False), encoding="utf-8")
        _, _, _ = ui("stage")
        _, _, _ = ui("start-battle")
        code, st, err = ui("replay-round", str(p_guard))
        guard_text = js(
            "(() => { const h=[...document.querySelectorAll('#actor-hud-layer .actor-hud')]"
            ".find(x => x.dataset.entityId === 'enemy-1');"
            " return h ? h.querySelector('.hp-num').textContent : ''; })()"
        )
        guard_title = js(
            "(() => { const h=[...document.querySelectorAll('#actor-hud-layer .actor-hud')]"
            ".find(x => x.dataset.entityId === 'enemy-1'); return h ? h.title : ''; })()"
        )
        checks.check(
            code == 0 and "G7" in (guard_text or ""),
            "guard HUD: actor HP label includes G7 after effect 236",
            str(st)[:200] + " | " + str(guard_text)[:120] + " | " + str(err)[:120],
        )
        checks.check(
            "Guard 7" in (guard_title or ""),
            "guard HUD: actor tooltip includes Guard 7",
            str(guard_title)[:180],
        )
        shot("15-guard-hud.png")
    except Exception as error:  # keep cleanup deterministic even if a call throws
        checks.failed.append(f"exception: {error}")
        print(f"  [FAIL] exception: {error}")
    finally:
        try:
            cdp.ws.close()
        except Exception:
            pass
        if not args.keep_open:
            subprocess.run(["taskkill", "/F", "/PID", str(proc.pid)], capture_output=True)
        shutil.rmtree(tmp, ignore_errors=True)

    print(f"\n== UI regression: {checks.passed} passed, {len(checks.failed)} failed ==")
    if checks.failed:
        print("failed checks: " + "; ".join(checks.failed))
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
