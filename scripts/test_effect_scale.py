"""Run from the project root with the local Release build and installed content."""
import sys,time,tempfile
from pathlib import Path
sys.path.insert(0,'app/tools')
from local_ui_regression import launch_host,wait_for_target,CDP
exe=Path('app/build/bin/Release/x64/re1999_win.exe').resolve()
proc=launch_host(exe,9479,Path(tempfile.mkdtemp(dir=Path('work').resolve())),None)
try:
 c=CDP(wait_for_target(9479,'/web/index.html',timeout=35)['webSocketDebuggerUrl'])
 js=c.evaluate
 def wait(expr):
  for i in range(250):
   if js(expr):return
   time.sleep(.1)
  raise RuntimeError(expr)
 wait('!!window.__re1999Test && __re1999Test.getAssets().length>600')
 js("document.querySelector('#btn-card-select').click()")
 wait("__re1999Test.getState().screen==='formation'")
 for n in [3053,3079]:
  js(f"""document.querySelector('[data-roster-id="character.{n}"]:not(.deployed)')?.click()""")
 js("document.querySelector('#btn-start-battle').click()")
 wait("__re1999Test.getState().localPhase==='select'")
 import base64
 time.sleep(.5)
 ratios=[]
 for width,height in [(1280,720),(1920,1080),(1440,900)]:
  c.call("Emulation.setDeviceMetricsOverride",dict(width=width,height=height,deviceScaleFactor=1,mobile=False))
  time.sleep(.4)
  js("document.querySelectorAll('.skill-frame').forEach(e=>e.remove())")
  assert js("__re1999Test.debugEffect('ally-1',30660111,'enemy-2','hit')")
  time.sleep(.2)
  ratio=js("document.querySelector('.skill-frame').getBoundingClientRect().width/innerHeight")
  ratios.append(ratio)
  print(width,height,ratio,flush=True)
  Path(f"work/r113-{width}.jpg").write_bytes(base64.b64decode(c.call("Page.captureScreenshot",{"format":"jpeg","quality":85})["data"]))
 assert min(ratios)>0 and max(ratios)-min(ratios)<.002
finally:
 if proc.poll() is None:proc.terminate()
