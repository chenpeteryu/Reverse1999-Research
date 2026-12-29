"""Reliable CDP-based verification for the local character 37 Spine viewer."""
import argparse
import functools
import http.server
import json
import os
import pathlib
import re
import sys
import threading
import time

from PIL import Image

from viewer_cdp import ChromeViewerSession

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "outputs" / "37" / "art" / "viewer"
SHOTS = OUT / "shots"
FORMS = [
    "306601",
    "306601_s",
    "306602",
    "306603",
    "306604",
    "306604_s",
    "306605",
    "30660001",
    "ytm",
]


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".skel": "application/octet-stream",
        ".atlas": "text/plain; charset=utf-8",
        ".js": "text/javascript; charset=utf-8",
    }

    def log_message(self, fmt, *args):
        pass


class QuietServer(http.server.ThreadingHTTPServer):
    daemon_threads = True

    def handle_error(self, request, client_address):
        error = sys.exc_info()[1]
        if isinstance(error, (ConnectionResetError, BrokenPipeError, ConnectionAbortedError)):
            return
        super().handle_error(request, client_address)


def find_chrome():
    candidates = [
        os.environ.get("CHROME"),
        r"C:\Program Files\Google\Chrome\Application\chrome.exe",
        r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
    ]
    for candidate in candidates:
        if candidate and pathlib.Path(candidate).exists():
            return candidate
    raise RuntimeError("Chrome/Edge executable not found")


def start_server():
    handler = functools.partial(QuietHandler, directory=str(ROOT))
    server = QuietServer(("127.0.0.1", 0), handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server, server.server_address[1]


def non_background_pixels(path, crop_left=348):
    with Image.open(path) as image:
        rgba = image.convert("RGBA")
        if crop_left:
            rgba = rgba.crop((crop_left, 0, rgba.width, rgba.height))
        count = 0
        pixels = rgba.get_flattened_data() if hasattr(rgba, "get_flattened_data") else rgba.getdata()
        for pixel in pixels:
            if pixel[3] > 0 and max(pixel[0], pixel[1], pixel[2]) > 95:
                count += 1
        return count


def choose_special_animation(names):
    return next(
        (name for name in names if re.search(r"unique|skill|attack", name, re.I)),
        next((name for name in names if name != "idle"), names[0] if names else ""),
    )


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-shots", action="store_true")
    parser.add_argument("--forms", nargs="*", default=FORMS)
    args = parser.parse_args()
    chrome = find_chrome()
    server, port = start_server()
    base = f"http://127.0.0.1:{port}/viewer/"
    OUT.mkdir(parents=True, exist_ok=True)
    SHOTS.mkdir(parents=True, exist_ok=True)
    results = []
    problems = []
    extra = {}
    try:
        with ChromeViewerSession(chrome) as session:
            for form in args.forms:
                session.navigate(f"{base}?form={form}&t=0.3&paused=1")
                state = session.wait_ready(form_id=form, timeout=35)
                time.sleep(0.15)
                record = {
                    "form": form,
                    "ready": state["ready"],
                    "animation": state["animation"],
                    "bones": state["bones"],
                    "slots": state["slots"],
                    "skins": state["skins"],
                    "animation_count": len(state["animations"]),
                    "animations": state["animations"],
                    "spine_data_version": state["spineDataVersion"],
                }
                if state["spineDataVersion"] != "4.2.36":
                    problems.append(f"{form}: unexpected Spine data version {state['spineDataVersion']!r}")
                if not state["animations"]:
                    problems.append(f"{form}: no animations reported")
                if not args.no_shots:
                    shot = SHOTS / f"{form}.png"
                    session.screenshot(shot)
                    count = non_background_pixels(shot)
                    record["screenshot"] = str(shot.relative_to(ROOT))
                    record["visible_pixels"] = count
                    if count < 1500:
                        problems.append(f"{form}: rendered stage looks empty ({count} bright pixels)")
                results.append(record)
                print(
                    f"{form:10s} ready={record['ready']} bones={record['bones']:>3d} "
                    f"anims={record['animation_count']:>2d} version={record['spine_data_version']}",
                    flush=True,
                )

            if "306601" in args.forms:
                session.navigate(f"{base}?form=306601&t=0.2&paused=1")
                initial = session.wait_ready("306601")
                special = choose_special_animation(initial["animations"])
                session.navigate(f"{base}?form=306601&anim={special}&t=0.65&paused=1")
                selected_state = session.wait_ready("306601")
                if selected_state["animation"] != special:
                    problems.append(
                        f"animation selection failed: {selected_state['animation']!r} != {special!r}"
                    )
                extra = {
                    "selected_animation": special,
                    "selected_state_animation": selected_state["animation"],
                    "ready": selected_state["ready"],
                }
                if not args.no_shots:
                    action_shot = OUT / "37-default-action.png"
                    session.screenshot(action_shot)
                    count = non_background_pixels(action_shot)
                    extra["action_screenshot"] = str(action_shot.relative_to(ROOT))
                    extra["action_visible_pixels"] = count
                    if count < 1500:
                        problems.append(f"action screenshot looks empty ({count})")

                    session.navigate(f"{base}?form=306601&anim=idle&t=0.6&paused=1&ui=0")
                    session.wait_ready("306601")
                    clean_shot = OUT / "37-default-clean.png"
                    session.screenshot(clean_shot)
                    count = non_background_pixels(clean_shot, crop_left=0)
                    extra["clean_screenshot"] = str(clean_shot.relative_to(ROOT))
                    extra["clean_visible_pixels"] = count
                    if count < 3000:
                        problems.append(f"clean screenshot looks empty ({count})")

                    session.navigate(f"{base}?form=306601&anim=idle&t=0.4&paused=1&debug=1")
                    session.wait_ready("306601")
                    bones_shot = OUT / "37-default-bones.png"
                    session.screenshot(bones_shot)
                    extra["bones_screenshot"] = str(bones_shot.relative_to(ROOT))
        report = {
            "viewer": "viewer/index.html",
            "chrome": chrome,
            "forms_tested": len(results),
            "forms": results,
            "extra": extra,
            "problems": problems,
            "ok": not problems,
        }
        (OUT / "viewer-test-report.json").write_text(
            json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8"
        )
        print(json.dumps({"ok": not problems, "forms": len(results), "problems": problems}, ensure_ascii=False))
        if problems:
            sys.exit(1)
    finally:
        server.shutdown()
        server.server_close()


if __name__ == "__main__":
    main()
