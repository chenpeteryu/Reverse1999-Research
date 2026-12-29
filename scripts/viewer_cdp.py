"""Minimal Chrome DevTools client used by the viewer verification scripts."""
import base64
import json
import os
import shutil
import socket
import struct
import subprocess
import tempfile
import time
import urllib.parse
import urllib.request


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
            {"expression": expression, "returnByValue": True, "awaitPromise": True},
        )
        if result.get("exceptionDetails"):
            raise RuntimeError(result["exceptionDetails"])
        return result.get("result", {}).get("value")

    def get_state(self):
        return self.evaluate("window.__viewerTest ? window.__viewerTest.getState() : null")


class ChromeViewerSession:
    """Own a headless Chrome instance and poll the viewer until it is ready."""

    def __init__(self, chrome, width=1440, height=1000):
        self.chrome = chrome
        self.width = width
        self.height = height
        self.profile_dir = tempfile.mkdtemp(prefix="re1999-viewer-cdp-")
        self.proc = None
        self.cdp = None
        self.run_counter = 0
        self.current_run = ""

    def __enter__(self):
        probe = socket.socket()
        probe.bind(("127.0.0.1", 0))
        debug_port = probe.getsockname()[1]
        probe.close()
        self.proc = subprocess.Popen(
            [
                self.chrome,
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
                f"--user-data-dir={self.profile_dir}",
                f"--window-size={self.width},{self.height}",
                "about:blank",
            ],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        target = None
        for _ in range(120):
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
        self.cdp = CDP(target["webSocketDebuggerUrl"])
        self.cdp.call("Page.enable")
        self.cdp.call("Runtime.enable")
        self.cdp.call(
            "Emulation.setDeviceMetricsOverride",
            {"width": self.width, "height": self.height, "deviceScaleFactor": 1, "mobile": False},
        )
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()

    def navigate(self, url):
        self.run_counter += 1
        self.current_run = str(self.run_counter)
        separator = "&" if "?" in url else "?"
        target = f"{url}{separator}_run={self.current_run}"
        self.cdp.call("Page.navigate", {"url": target})
        return target

    def wait_ready(self, form_id=None, timeout=30):
        deadline = time.time() + timeout
        last = None
        while time.time() < deadline:
            try:
                snapshot = self.cdp.evaluate(
                    "(() => { const q = new URLSearchParams(location.search);"
                    " return {run: q.get('_run'), state: window.__viewerTest ? window.__viewerTest.getState() : null}; })()"
                )
                last = snapshot
                if (
                    snapshot
                    and snapshot.get("run") == self.current_run
                    and snapshot.get("state")
                    and snapshot["state"].get("ready") is True
                    and (form_id is None or snapshot["state"].get("formId") == form_id)
                ):
                    return snapshot["state"]
            except Exception:
                pass
            time.sleep(0.1)
        raise TimeoutError(f"viewer did not become ready; last={last!r}")

    def screenshot(self, path):
        result = self.cdp.call(
            "Page.captureScreenshot",
            {"format": "png", "captureBeyondViewport": False, "fromSurface": True},
        )
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(base64.b64decode(result["data"]))
        return path

    def close(self):
        if self.cdp:
            try:
                self.cdp.ws.close()
            except Exception:
                pass
            self.cdp = None
        if self.proc:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
            self.proc = None
        time.sleep(0.3)
        shutil.rmtree(self.profile_dir, ignore_errors=True)
