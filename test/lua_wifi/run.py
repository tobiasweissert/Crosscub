#!/usr/bin/env python3
"""Generic production Lua Wi-Fi binding + Activity adapter; device/selector seams."""
import argparse, os, pathlib, subprocess, tempfile
R=pathlib.Path(__file__).resolve().parents[2]
os.environ['ASAN_OPTIONS']='detect_leaks=1'
os.environ['UBSAN_OPTIONS']='halt_on_error=1'
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');p.add_argument('--baseline',action='store_true');a=p.parse_args()
with tempfile.TemporaryDirectory(prefix='lua-wifi-',dir=os.environ['TMPDIR']) as td:
 o=pathlib.Path(td);flags=['-g','-O1',*(['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if a.sanitize else [])]
 includes=['test/lua_wifi/stubs','test/airdrop/coordinator_stubs','test/browser/activity_stubs','src/activities/apps/lua','lib/Lua/src','lib/LuaHttp','lib/LuaBrowser','lib/Memory','src']
 inc=['-I'+str(R/d) for d in includes]
 objects=[]
 for c in (R/'lib/Lua/src').glob('*.c'):
  obj=o/(c.stem+'.o');subprocess.run(['gcc',*flags,*inc,'-c',str(c),'-o',str(obj)],check=True);objects.append(str(obj))
 subprocess.run(['g++','-std=c++20',*flags,*inc,*(['-DWIFI_BASELINE'] if a.baseline else []),str(R/'test/lua_wifi/activity.cpp'),str(R/'lib/AirDrop/browser/BrowserLaunch.cpp'),str(R/'lib/AirDrop/core/Offer.cpp'),*objects,'-lm','-ldl','-pthread','-o',str(o/'activity')],check=True)
 subprocess.run([str(o/'activity')],check=True,timeout=30)
 if not a.baseline:
  source=(R/'src/activities/network/WifiSelectionActivity.cpp').read_text()
  def function(marker):
   start=source.index(marker);end=source.index('{',start)+1;depth=1
   while depth:
    depth+=(source[end]=='{')-(source[end]=='}');end+=1
   return source[start:end]
  (o/'cancel-layout.inc').write_text(function('TouchActionButtons::Layout connectionCancelLayout('))
  loop=source[source.index('void WifiSelectionActivity::loop() {'):source.index('  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer))',source.index('void WifiSelectionActivity::loop() {'))]
  (o/'selector-production.inc').write_text(loop+'  continued = true;\n}\n'+function('void WifiSelectionActivity::onComplete(')+'\n'+function('void WifiSelectionActivity::onExit()'))
  subprocess.run(['g++','-std=c++20',*flags,'-I'+str(o),str(R/'test/lua_wifi/selector.cpp'),'-o',str(o/'selector')],check=True)
  subprocess.run([str(o/'selector')],check=True,timeout=15)
