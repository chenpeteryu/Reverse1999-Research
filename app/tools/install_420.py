"""Copy local data only. Never replace a modified definition or image."""
import json
import shutil
from pathlib import Path

root = Path(__file__).resolve().parents[2]
folder = root / "app/resources/interfaces/characters"
folder.mkdir(parents=True, exist_ok=True)
icons = root / "extracted/art-assets/4.2.0-190/icons"
source = root / "database/characters/4.2.0-190"
files = sorted(source.glob("character_*.json"))
if not files:
    raise SystemExit(f"Missing data: {source}")
for path in files:
    d = json.loads(path.read_text(encoding="utf-8-sig"))
    number = int(d["numericId"])
    if number == 3066:
        continue  # already installed as character.37
    package = folder / f"character_{number}"
    package.mkdir(exist_ok=True)
    icon = int(d["art"]["sourceSkin"]["headIcon"])
    portraits = sorted(icons.glob(f"singlebg__headicon_middle*/sprites/{icon}.png"))
    for src, ext in [(path, ".json")] + [(p, ".png") for p in portraits[:1]]:
        dest = package / ("definition.json" if ext == ".json" else "icon.png")
        if not dest.exists():
            shutil.copyfile(src, dest)
        elif dest.read_bytes()!=src.read_bytes():
            print("Kept existing", dest)
print(folder, len(list(folder.glob("*/definition.json"))), "definitions", len(list(folder.glob("*/icon.png"))), "portraits")
