"""Run from the project root with the local Release build and installed content."""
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
 js("document.querySelector('#nav-formation').click()")
 wait("__re1999Test.getState().screen==='formation'")
 for n in [3053,3079]:
  js(f"""document.querySelector('[data-roster-id="character.{n}"]:not(.deployed)')?.click()""")
 js("document.querySelector('#btn-start-battle').click()")
 wait("__re1999Test.getState().localPhase==='select'")
 wait("document.querySelector('[data-observer]')!==null")
 js("document.getElementById('btn-battle-stats').click()")
 wait("__re1999Test.getState().localStatsOpen")
 time.sleep(1)
 assert js("__re1999Test.getState().localStatsOpen")
 js("document.getElementById('btn-battle-stats').click()")
 js("document.getElementById('btn-calculations').click()")
 wait("document.querySelector('#calculation-detail').open")
 js("document.querySelector('#calculation-detail').close()")
 js("document.getElementById('btn-battle-data').click()")
 wait("!document.getElementById('modal').hidden")
 print('panels OK',flush=True)
 js("document.querySelector('[data-observer]').click()")
 assert js("document.getElementById('modal-title').textContent===document.querySelector('[data-observer]').textContent")
 js("BattleExtensions.get('statistics').finish(__re1999Test.getLocalState().battle)")
 assert js("document.querySelectorAll('.local-final-table tbody tr').length>0")
 print("final stats OK",flush=True)
finally:
 if proc.poll() is None:proc.terminate()
