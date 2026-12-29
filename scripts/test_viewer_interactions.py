"""Exercise real viewer controls through the Chrome DevTools protocol."""
import base64
import json
import os
import pathlib
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
import urllib.parse
import urllib.request

from test_viewer import OUT, ROOT, find_chrome, start_server


class WebSocketClient:
    def __init__(self, host, port, path):
        self.sock = socket.create_connection((host, port), timeout=15)
        self.sock.settimeout(15)
        self.file = self.sock.makefile("rb")
        key = base64.b64encode(os.urandom(16)).decode("ascii")
        request = (
            f"GET {path} HTTP/1.1\r\n"
            f"Host: {host}:{port}\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            f"Sec-WebSocket-Key: {key}\r\n"
            "Sec-WebSocket-Version: 13\r\n"
            f"Origin: http://{host}:{port}\r\n\r\n"
        )
        self.sock.sendall(request.encode("ascii"))
        status = self.file.readline()
        if b" 101 " not in status:
            raise RuntimeError(f"WebSocket handshake failed: {status!r}")
        while True:
            line = self.file.readline()
            if line in (b"\r\n", b""):
                break

    def _send_frame(self, opcode, payload):
        length = len(payload)
        header = bytearray([0x80 | opcode])
        if length < 126:
            header.append(0x80 | length)
        elif length < 65536:
            header.append(0x80 | 126)
            header.extend(struct.pack("!H", length))
        else:
            header.append(0x80 | 127)
            header.extend(struct.pack("!Q", length))
        mask = os.urandom(4)
        header.extend(mask)
        masked = bytes(value ^ mask[i % 4] for i, value in enumerate(payload))
        self.sock.sendall(bytes(header) + masked)

    def send_text(self, text):
        self._send_frame(0x1, text.encode("utf-8"))

    def recv_text(self):
        chunks = []
        while True:
            head = self.file.read(2)
            if len(head) < 2:
                raise RuntimeError("WebSocket closed")
            fin = head[0] & 0x80
            opcode = head[0] & 0x0F
            masked = head[1] & 0x80
            length = head[1] & 0x7F
            if length == 126:
                length = struct.unpack("!H", self.file.read(2))[0]
            elif length == 127:
                length = struct.unpack("!Q", self.file.read(8))[0]
            mask = self.file.read(4) if masked else None
            payload = self.file.read(length)
            if mask:
                payload = bytes(value ^ mask[i % 4] for i, value in enumerate(payload))
            if opcode == 0x9:
                self._send_frame(0xA, payload)
                continue
            if opcode == 0x8:
                raise RuntimeError("WebSocket received close frame")
            if opcode in (0x1, 0x0):
                chunks.append(payload)
                if fin:
                    return b"".join(chunks).decode("utf-8")

    def close(self):
        try:
            self._send_frame(0x8, b"")
        except Exception:
            pass
        try:
            self.file.close()
        except Exception:
            pass
        self.sock.close()


class CDP:
    def __init__(self, ws_url):
        parsed = urllib.parse.urlparse(ws_url)
        self.ws = WebSocketClient(parsed.hostname, parsed.port, parsed.path)
        self.counter = 0
        self.events = []

    def call(self, method, params=None):
        self.counter += 1
        message_id = self.counter
        self.ws.send_text(json.dumps({"id": message_id, "method": method, "params": params or {}}))
        while True:
            message = json.loads(self.ws.recv_text())
            if message.get("id") == message_id:
                if "error" in message:
                    raise RuntimeError(f"CDP {method}: {message['error']}")
                return message.get("result", {})
            self.events.append(message)

    def evaluate(self, expression):
        result = self.call(
            "Runtime.evaluate",
            {
                "expression": expression,
                "returnByValue": True,
                "awaitPromise": True,
            },
        )
        if result.get("exceptionDetails"):
            raise RuntimeError(result["exceptionDetails"])
        return result.get("result", {}).get("value")

    def get_state(self):
        return self.evaluate("window.__viewerTest ? window.__viewerTest.getState() : null")


def wait_for(cdp, predicate, timeout=20, interval=0.1):
    deadline = time.time() + timeout
    last = None
    while time.time() < deadline:
        try:
            last = cdp.get_state()
            if last is not None and predicate(last):
                return last
        except Exception:
            pass
        time.sleep(interval)
    raise TimeoutError(f"viewer state condition not met; last={last!r}")


def element_center(cdp, selector):
    script = f"""(() => {{
        const el = document.querySelector({json.dumps(selector)});
        if (!el) return null;
        const r = el.getBoundingClientRect();
        return {{x: r.left + r.width / 2, y: r.top + r.height / 2,
                 left: r.left, right: r.right, top: r.top, bottom: r.bottom}};
    }})()"""
    value = cdp.evaluate(script)
    if not value:
        raise RuntimeError(f"element missing: {selector}")
    return value


def mouse_click(cdp, selector):
    center = element_center(cdp, selector)
    for kind, buttons in (("mousePressed", 1), ("mouseReleased", 0)):
        cdp.call(
            "Input.dispatchMouseEvent",
            {
                "type": kind,
                "x": center["x"],
                "y": center["y"],
                "button": "left",
                "buttons": buttons,
                "clickCount": 1,
            },
        )
    return center


def key_event(cdp, key, code, virtual_key, text=None):
    down = {
        "type": "keyDown",
        "key": key,
        "code": code,
        "windowsVirtualKeyCode": virtual_key,
        "nativeVirtualKeyCode": virtual_key,
    }
    if text:
        down["text"] = text
    cdp.call("Input.dispatchKeyEvent", down)
    cdp.call(
        "Input.dispatchKeyEvent",
        {
            "type": "keyUp",
            "key": key,
            "code": code,
            "windowsVirtualKeyCode": virtual_key,
            "nativeVirtualKeyCode": virtual_key,
        },
    )


def main():
    chrome = find_chrome()
    server, http_port = start_server()
    url = f"http://127.0.0.1:{http_port}/viewer/?form=306601&t=0.2&paused=1"
    probe = socket.socket()
    probe.bind(("127.0.0.1", 0))
    debug_port = probe.getsockname()[1]
    probe.close()
    checks = []
    report = {"url": url, "checks": checks}
    chrome_proc = None
    cdp = None
    profile_dir = None
    try:
        with tempfile.TemporaryDirectory(
            prefix="re1999-viewer-cdp-", ignore_cleanup_errors=True
        ) as profile:
            profile_dir = profile
            chrome_proc = subprocess.Popen(
                [
                    chrome,
                    "--headless=new",
                    "--no-sandbox",
                    "--disable-gpu-sandbox",
                    "--use-angle=swiftshader",
                    "--enable-unsafe-swiftshader",
                    "--ignore-gpu-blocklist",
                    "--hide-scrollbars",
                    "--no-first-run",
                    "--no-default-browser-check",
                    "--disable-background-networking",
                    "--disable-background-timer-throttling",
                    "--disable-renderer-backgrounding",
                    "--disable-backgrounding-occluded-windows",
                    f"--remote-debugging-port={debug_port}",
                    "--remote-allow-origins=*",
                    f"--user-data-dir={profile}",
                    "--window-size=1440,1000",
                    "about:blank",
                ],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            target = None
            for _ in range(100):
                try:
                    with urllib.request.urlopen(
                        f"http://127.0.0.1:{debug_port}/json/list", timeout=2
                    ) as response:
                        pages = json.loads(response.read().decode("utf-8"))
                    target = next((page for page in pages if page.get("type") == "page"), None)
                    if target:
                        break
                except Exception:
                    pass
                time.sleep(0.2)
            if not target:
                raise RuntimeError("Chrome DevTools page target not found")
            cdp = CDP(target["webSocketDebuggerUrl"])
            cdp.call("Page.enable")
            cdp.call("Runtime.enable")
            cdp.call("Page.navigate", {"url": url})
            state = wait_for(cdp, lambda s: s.get("ready") and s.get("formId") == "306601")
            checks.append({"name": "initial_load", "ok": state["animation"] == "idle", "state": state})

            # Real pointer click on the pause/play button.
            mouse_click(cdp, "#playPause")
            playing = wait_for(cdp, lambda s: s.get("paused") is False)
            time.sleep(0.15)
            t0 = cdp.get_state()["time"]
            time.sleep(0.45)
            t1 = cdp.get_state()["time"]
            mouse_click(cdp, "#playPause")
            paused = wait_for(cdp, lambda s: s.get("paused") is True)
            checks.append(
                {
                    "name": "play_pause_button",
                    "ok": t1 > t0 + 0.02 and paused["paused"] is True,
                    "time_advanced": t1 - t0,
                    "start_time": t0,
                    "end_time": t1,
                    "paused_after": paused["paused"],
                }
            )

            # Real pointer click on an animation button.
            cdp.evaluate("document.querySelector('#animationList').scrollTop = 0")
            time.sleep(0.05)
            mouse_click(cdp, 'button[data-anim="hit"]')
            state = wait_for(cdp, lambda s: s.get("animation") == "hit")
            checks.append({"name": "animation_button_click", "ok": True, "animation": state["animation"]})

            # Next-animation button.
            mouse_click(cdp, "#nextAnim")
            next_state = wait_for(cdp, lambda s: s.get("animation") != "hit")
            checks.append({"name": "next_animation_button", "ok": True, "animation": next_state["animation"]})

            # Keyboard shortcut cycles back to hit.
            key_event(cdp, "ArrowLeft", "ArrowLeft", 37)
            back_state = wait_for(cdp, lambda s: s.get("animation") == "hit")
            checks.append({"name": "keyboard_arrow_left", "ok": back_state["animation"] == "hit", "animation": back_state["animation"]})

            # Keyboard D toggles the skeleton overlay.
            time.sleep(0.1)
            key_event(cdp, "d", "KeyD", 68, "d")
            debug_state = wait_for(cdp, lambda s: s.get("debugBones") is True)
            checks.append({"name": "keyboard_debug_toggle", "ok": debug_state["debugBones"] is True})

            # Wheel zoom and pointer drag pan.
            canvas = element_center(cdp, "#canvas")
            cdp.call(
                "Input.dispatchMouseEvent",
                {
                    "type": "mouseWheel",
                    "x": canvas["x"],
                    "y": canvas["y"],
                    "deltaX": 0,
                    "deltaY": -260,
                },
            )
            zoom_state = wait_for(cdp, lambda s: s.get("zoomFactor", 0) > 1.05)
            checks.append({"name": "wheel_zoom", "ok": True, "zoomFactor": zoom_state["zoomFactor"]})

            before_pan = cdp.get_state()["viewCenter"]
            cdp.call(
                "Input.dispatchMouseEvent",
                {"type": "mousePressed", "x": canvas["x"], "y": canvas["y"], "button": "left", "buttons": 1, "clickCount": 1},
            )
            cdp.call(
                "Input.dispatchMouseEvent",
                {"type": "mouseMoved", "x": canvas["x"] + 110, "y": canvas["y"] + 55, "button": "left", "buttons": 1},
            )
            cdp.call(
                "Input.dispatchMouseEvent",
                {"type": "mouseReleased", "x": canvas["x"] + 110, "y": canvas["y"] + 55, "button": "left", "buttons": 0, "clickCount": 1},
            )
            pan_state = wait_for(
                cdp,
                lambda s: (
                    abs(s["viewCenter"]["x"] - before_pan["x"]) > 0.01
                    or abs(s["viewCenter"]["y"] - before_pan["y"]) > 0.01
                ),
            )
            checks.append(
                {
                    "name": "drag_pan",
                    "ok": True,
                    "delta": {
                        "x": pan_state["viewCenter"]["x"] - before_pan["x"],
                        "y": pan_state["viewCenter"]["y"] - before_pan["y"],
                    },
                }
            )

            # Fit button should restore zoom and center.
            mouse_click(cdp, "#fitView")
            fit_state = wait_for(
                cdp,
                lambda s: abs(s["zoomFactor"] - 1) < 0.01
                and abs(s["viewCenter"]["x"] - s["fitBounds"]["centerX"]) < 0.01
                and abs(s["viewCenter"]["y"] - s["fitBounds"]["centerY"]) < 0.01,
            )
            checks.append({"name": "fit_button", "ok": True, "zoomFactor": fit_state["zoomFactor"]})

            screenshot = OUT / "37-default-interaction.png"
            shot = cdp.call("Page.captureScreenshot", {"format": "png", "captureBeyondViewport": False})
            screenshot.write_bytes(base64.b64decode(shot["data"]))
            report["interaction_screenshot"] = str(screenshot.relative_to(ROOT))
            checks.append(
                {
                    "name": "capture_screenshot",
                    "ok": screenshot.exists() and screenshot.stat().st_size > 10000,
                    "bytes": screenshot.stat().st_size,
                }
            )

            # Selecting another form must reload the async asset set.
            cdp.evaluate(
                "(() => { const s = document.querySelector('#formSelect'); s.value = '306602';"
                " s.dispatchEvent(new Event('change', {bubbles: true})); return true; })()"
            )
            switched = wait_for(cdp, lambda s: s.get("ready") and s.get("formId") == "306602", timeout=25)
            checks.append(
                {
                    "name": "form_switch",
                    "ok": switched["bones"] == 189 and switched["animation"] == "idle",
                    "formId": switched["formId"],
                    "bones": switched["bones"],
                    "animations": len(switched["animations"]),
                }
            )
        report["ok"] = all(check["ok"] for check in checks)
        report["checks"] = checks
        (OUT / "viewer-interaction-report.json").write_text(
            json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8"
        )
        print(json.dumps({"ok": report["ok"], "checks": [(c["name"], c["ok"]) for c in checks]}, ensure_ascii=False, indent=2))
        if not report["ok"]:
            sys.exit(1)
    finally:
        if cdp:
            cdp.ws.close()
        if chrome_proc:
            chrome_proc.terminate()
            try:
                chrome_proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                chrome_proc.kill()
        time.sleep(0.4)
        if profile_dir:
            shutil.rmtree(profile_dir, ignore_errors=True)
        server.shutdown()
        server.server_close()


if __name__ == "__main__":
    main()
