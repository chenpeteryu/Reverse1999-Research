"""Build a local, compact card-art index from the user-supplied R116 archive."""
import json
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
name = "R116-Card-Art-Markers-Handoff-v1"
dest = root / "app/resources/card-ui"
with zipfile.ZipFile(root / "work" / (name + ".zip")) as archive:
    def read(path):
        return archive.read(name + "/" + path)

    catalog = json.loads(read("catalog/card_skills.json"))
    tags = json.loads(read("catalog/tag_sprites.json"))
    enchantments = json.loads(read("catalog/enchant_catalog.json"))["rows"]
    cards = {"enchants": {str(row["id"]): row["name"] for row in enchantments}}
    images = {}
    def image(path):
        if path not in images:
            data = read(path)
            if not data.startswith(b"\x89PNG\r\n\x1a\n"):
                raise ValueError(path)
            images[path] = data
        return str(list(images).index(path)) + ".png"

    for row in catalog["rows"]:
        key = str(int(row["skill_id"]))
        tag = str(int(row["show_tag"]))
        record = dict(icon=image(row["icon_file"]), frame=image(row["frame_file_default_672800"]),
                      tag=image(row["tag_candidates"][0]), type=tag, label=tags["showTag_labels"][tag])
        if cards.setdefault(key, record) != record:
            raise ValueError("Conflicting card art for skill " + key)
    count = len(catalog["rows"])
    cards["shell"] = {name: image(f"assets/card_shell/default_672800/{name}.png")
                      for name in ("xx1", "xx2", "card001")}
    dest.mkdir(parents=True, exist_ok=True)
    # The frame's lower trim has a raised left edge and a transparent upper half.
    (dest / "bg_sx.png").write_bytes(read("assets/card_shell/default_672800/bg_sx.png"))
    for index, data in enumerate(images.values()):
        (dest / f"{index}.png").write_bytes(data)
    (dest / "index.json").write_text(json.dumps(cards, ensure_ascii=False), encoding="utf8")
    print(count, "skills,", len(images)+1, "images")
