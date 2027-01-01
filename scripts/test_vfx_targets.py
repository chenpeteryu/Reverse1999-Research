import sys,time,tempfile
from pathlib import Path
sys.path.insert(0,'app/tools')
from local_ui_regression import launch_host,wait_for_target,CDP
exe=Path('app/build/bin/Release/x64/re1999_win.exe').resolve()
proc=launch_host(exe,9466,Path(tempfile.mkdtemp(dir=Path('work').resolve())),None)
try:
 c=CDP(wait_for_target(9466,'/web/index.html',timeout=35)['webSocketDebuggerUrl'])
 js=c.evaluate
 def wait(expr):
  for i in range(250):
   if js(expr):return
   time.sleep(.1)
  raise RuntimeError(expr)
 wait('!!window.__re1999Test && __re1999Test.getAssets().length>600')
 js("document.querySelector('#btn-card-select').click()")
 wait("__re1999Test.getState().screen==='formation'")
 for n in [3083,3053]:
  js(f"""document.querySelector('[data-roster-id="character.{n}"]:not(.deployed)')?.click()""")
 js("document.querySelector('#btn-start-battle').click()")
 wait("__re1999Test.getState().localPhase==='select'")
 import base64
 time.sleep(.7)
 rigs={b:a for a,b in js('__re1999Test.getRigs().map(a=>[a.key,a.characterId])')}
 for n,skill in [(37,30660111),(37,30660121),(3083,30830111),(3053,30530111)]:
  actor=rigs['character.'+str(n)]
  for key in ['enemy-1','enemy-3']:
   for trigger in (['cast','hit'] if n==3083 or skill==30660111 else ['hit']):
    js("document.querySelectorAll('.skill-frame').forEach(e=>e.remove())")
    assert js(f"__re1999Test.debugEffect('{actor}',{skill},'{key}','{trigger}')")
    time.sleep(.94 if trigger=='cast' else .20)
    assert js(f"""Array.from(document.querySelectorAll('.skill-frame[data-anchor="target"]')).some(e=>e.dataset.entity==='{key}' && e.style.visibility==='visible')""")
    print(skill,key,trigger,js("""Array.from(document.querySelectorAll('.skill-frame')).filter(e=>e.style.visibility==='visible').map(e=>[e.dataset.entity,e.style.left,e.style.top])"""),flush=True)
    Path(f'work/r110-{skill}-{key}-{trigger}.jpg').write_bytes(base64.b64decode(c.call("Page.captureScreenshot",{"format":"jpeg","quality":85})["data"]))
finally:
 if proc.poll() is None:proc.terminate()
