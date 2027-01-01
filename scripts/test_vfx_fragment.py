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
 actor=rigs["character.3053"]
 for skill in [30530121,30530122,30530123]:
  js("document.querySelectorAll('.skill-frame').forEach(e=>e.remove())")
  assert js(f"__re1999Test.debugEffect('{actor}',{skill},'ally-1','cast')")
  wait("""document.querySelectorAll('.skill-frame[data-asset$="skill2.03"]').length===2 && [...document.querySelectorAll('.skill-frame[data-asset$="skill2.03"]')].every(e=>e.style.visibility==='visible')""")
  time.sleep(.3)
  print(skill,'normal + additive OK',flush=True)
  Path(f'work/r112-{skill}.jpg').write_bytes(base64.b64decode(c.call("Page.captureScreenshot",{"format":"jpeg","quality":85})["data"]))
finally:
 if proc.poll() is None:proc.terminate()
