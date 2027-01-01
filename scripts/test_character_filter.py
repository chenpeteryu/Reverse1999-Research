"""Run against a closed local publication with 3066 and 3053 installed."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, "app/tools")
from local_ui_regression import CDP, wait_for_target

root = Path("../Reverse1999-App").resolve()
exe = root / "re1999_win.exe"
env = dict(os.environ, RE1999_APP_ROOT=str(root))
env.pop("RE1999_LOCAL_FIXTURE",None)


def check_error(args, fragment):
    result = subprocess.run(["cmd.exe", "/d", "/c", "run.cmd", "--background", *args], cwd=root,
                            env=env, capture_output=True, timeout=20)
    stderr = result.stderr.decode("utf8")
    print(args, result.returncode, stderr[:180], flush=True)
    assert result.returncode != 0 and fragment in stderr


def check_roster(args, expected, port=None):
    port = port or (9520 + len(args))
    profile = tempfile.mkdtemp(dir=Path("work").resolve())
    start = time.monotonic()
    proc = subprocess.Popen([str(exe), "--background", *args], cwd=root, stderr=subprocess.PIPE,
                            env=dict(env,RE1999_DEBUG_PORT=str(port),RE1999_WEBVIEW_USER_DATA=profile))
    try:
        target = wait_for_target(port, "/web/index.html", timeout=45)
        assert target and proc.poll() is None, proc.stderr.read() if proc.poll() is not None else args
        js = CDP(target["webSocketDebuggerUrl"]).evaluate
        for _ in range(300):
            if js("!!document.querySelector('#stage-picker option[value=\"stage.test5\"]')"):
                break
            time.sleep(.1)
        js("document.querySelector('#btn-card-select').click()")
        for _ in range(100):
            roster = js("Array.from(document.querySelectorAll('[data-roster-id]'),c=>c.dataset.rosterId)")
            if roster:
                break
            time.sleep(.1)
        print(args,len(roster),round(time.monotonic()-start,2),flush=True)
        assert set(roster)==expected if expected else len(roster)>2, roster[:10]
        if expected:
            js("document.querySelector('#btn-start-battle').click()")
            for _ in range(200):
                if js("__re1999Test.getState().localPhase==='select'"):
                    break
                time.sleep(.1)
            else:
                raise AssertionError(js("__re1999Test.getState().toast"))
    finally:
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)


if __name__ == "__main__":
    check_error(["--characters", "3066,,3053"], "--characters")
    check_error(["--characters", "999999999"], "CHARACTER_NOT_FOUND")
    for name in ("37","6","character.37"):
        check_error(["--characters",name],"CHARACTER_NOT_FOUND")
    check_roster(["--characters", "3053"], {"character.3053"})
    check_roster(["--characters=3066,3053", "--characters", "3066"], {"character.37","character.3053"})
    check_roster([], None)
