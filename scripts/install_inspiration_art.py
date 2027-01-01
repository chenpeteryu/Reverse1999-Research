from pathlib import Path
import json,shutil,hashlib
root=Path('app/extensions/inspiration/art')
src=Path('app/resources/card-ui/asfd')
frames=Path("app/resources/interfaces/characters/character_3108/files/vfx/asfd")
meta=json.loads((src/'vfx-meta.json').read_text(encoding="utf8"))['assets']
assert len(meta)==50
def copy(s,d):
 d.parent.mkdir(exist_ok=True,parents=True)
 if not d.exists() or d.read_bytes()!=s.read_bytes():shutil.copy2(s,d)
for p in src.glob('*.*'):copy(p,root/p.name)
count=0
for row in meta.values():
 for i in range(len(row['blendLayers'])):
  for n in range(row['frameCount']):
   key=Path(row['prefab'])/('layer'+str(i))/('%04d.png'%n)
   a=frames/key
   assert a.is_file(),a
   copy(a,root/'vfx'/key);count+=1
print(count,len(list(root.glob('*.png'))))