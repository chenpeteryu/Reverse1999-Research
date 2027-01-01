"""Windows integration test. No desktop capture, focus injection or global input."""
import base64
import ctypes as ct
from ctypes import wintypes as wt
from io import BytesIO
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time

from PIL import Image
sys.path.insert(0, "app/tools")
from local_ui_regression import CDP, wait_for_target

u = ct.windll.user32
u.SetProcessDPIAware()
u.GetForegroundWindow.restype = wt.HWND
u.FindWindowExW.argtypes = (wt.HWND, wt.HWND, wt.LPCWSTR, wt.LPCWSTR)
u.FindWindowExW.restype = wt.HWND
u.GetWindow.argtypes = (wt.HWND, wt.UINT)
u.GetWindow.restype = wt.HWND


def find_host(pid):
    hwnd = None
    while True:
        hwnd = u.FindWindowExW(None, hwnd, "Reverse1999LocalWindow", None)
        if not hwnd:
            return None
        owner = wt.DWORD()
        u.GetWindowThreadProcessId(hwnd, ct.byref(owner))
        if owner.value == pid and u.IsWindowVisible(hwnd):
            return hwnd


def verify_window(hwnd):
    rect = wt.RECT()
    assert u.IsWindowVisible(hwnd) and not u.IsIconic(hwnd)
    assert u.GetWindowRect(hwnd, ct.byref(rect))
    assert rect.right - rect.left >= 1100 and rect.bottom - rect.top >= 680
    assert not (u.GetWindowLongW(hwnd, -20) & 0x08000000), "permanent NOACTIVATE"
    above = 0
    other = u.GetWindow(hwnd, 3)  # GW_HWNDPREV
    while other:
        above += int(bool(u.IsWindowVisible(other)))
        other = u.GetWindow(other, 3)
    print("normal window", rect.right-rect.left, rect.bottom-rect.top, "visible above", above)
    return tuple((rect.left, rect.top, rect.right, rect.bottom))


def capture_client(hwnd):
    # PrintWindow with PW_CLIENTONLY | PW_RENDERFULLCONTENT, no desktop fallback.
    import struct
    rect = wt.RECT()
    assert u.GetClientRect(hwnd, ct.byref(rect))
    width, height = rect.right, rect.bottom
    g = ct.windll.gdi32
    for fn in (g.CreateCompatibleDC, g.CreateDIBSection, g.SelectObject):
        fn.restype = wt.HANDLE
    memory = wt.HANDLE(g.CreateCompatibleDC(None))
    pixels = ct.c_void_p()
    header = struct.pack("<IiiHHIIiiII",40,width,-height,1,32,0,0,0,0,0,0)
    bitmap = wt.HANDLE(g.CreateDIBSection(memory,header,0,ct.byref(pixels),None,0))
    try:
        assert memory.value and bitmap.value
        old = wt.HANDLE(g.SelectObject(memory,bitmap))
        try:
            assert u.PrintWindow(wt.HWND(hwnd),memory,3)
            raw = ct.string_at(pixels,width*height*4)
            return Image.frombytes("RGB",(width,height),raw,"raw","BGRX")
        finally:
            g.SelectObject(memory,old)
    finally:
        g.DeleteObject(bitmap)
        g.DeleteDC(memory)


def main():
    root = Path("app").resolve()
    exe = root / "build/bin/Release/x64/re1999_win.exe"
    folder = Path(tempfile.mkdtemp(prefix="background-", dir=Path("work").resolve()))
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    env = dict(os.environ, RE1999_APP_ROOT=str(root), RE1999_DEBUG_PORT=str(port),
               RE1999_WEBVIEW_USER_DATA=str(folder/"profile"))
    env.pop("RE1999_LOCAL_FIXTURE", None)
    args = [str(exe), "--background", "--characters", "3066,3079"]
    previous = u.GetForegroundWindow()
    proc = subprocess.Popen(args, env=env, stderr=subprocess.PIPE)
    stop = threading.Event()
    samples = []

    def monitor():
        while not stop.is_set():
            samples.append(u.GetForegroundWindow())
            stop.wait(.01)

    thread = threading.Thread(target=monitor)
    thread.start()
    try:
        for _ in range(500):
            hwnd = find_host(proc.pid)
            if hwnd:
                break
            time.sleep(.01)
        assert hwnd, proc.poll()
        bounds = verify_window(hwnd)
        time.sleep(.1)
        capture_client(hwnd).save(folder/"loading.png")
        page = wait_for_target(port, "/web/index.html", timeout=40)
        assert page
        cdp = CDP(page["webSocketDebuggerUrl"])
        for _ in range(200):
            if cdp.evaluate("!!document.querySelector('#stage-picker option')"):
                break
            time.sleep(.05)
        else:
            raise AssertionError("main view not ready")
        cdp.evaluate("document.querySelector('#btn-card-select').click()")
        time.sleep(.6)
        assert cdp.evaluate("document.querySelectorAll('[data-roster-id]').length") == 2
        assert find_host(proc.pid) == hwnd and verify_window(hwnd) == bounds
        shot = base64.b64decode(cdp.call("Page.captureScreenshot", {"format":"png"})["data"])
        image = Image.open(BytesIO(shot))
        assert image.width > 700 and image.height > 400 and len(set(image.resize((80,50)).getdata())) > 40
        (folder/"formation.png").write_bytes(shot)
        duplicate = subprocess.run(args, env=env, capture_output=True, timeout=10)
        assert duplicate.returncode and b"APP_ALREADY_RUNNING" in duplicate.stderr
        time.sleep(.3)
        assert hwnd not in samples and u.GetForegroundWindow() != hwnd
        print("PASS samples", len(samples), "original foreground unchanged", all(x==previous for x in samples), folder)
    finally:
        stop.set()
        thread.join()
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)


if __name__ == "__main__":
    main()
