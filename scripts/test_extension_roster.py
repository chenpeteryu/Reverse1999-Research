"""Smoke-test admission via the development host. Does not require a published build."""
from pathlib import Path
import test_character_filter as host


if __name__ == "__main__":
    host.root = Path("app").resolve()
    host.exe = host.root / "build/bin/Release/x64/re1999_win.exe"
    host.env["RE1999_APP_ROOT"] = str(host.root)
    for number in (3101, 3107, 3122, 3123, 3124, 3144, 3145, 3149, 3156, 3160):
        host.check_roster(["--characters", str(number)], {f"character.{number}"}, port=10000+number)
