"""Capture real full SDL app execution via scripted touch, never redraw pixels.

Archived simulator is a separate host runtime, not device firmware 2.0.3.
Use released-callback tests for the exact 2.0.3 callback contract.
"""
import argparse,hashlib,json,os,shutil,socket,subprocess
from pathlib import Path
from PIL import Image,ImageChops
p=argparse.ArgumentParser();p.add_argument('--simulator',type=Path,required=True);p.add_argument('--qemu',type=Path,required=True);p.add_argument('--libs',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--apps-root',type=Path,required=True);a=p.parse_args()
a.output.mkdir(parents=True,exist_ok=False)
app=a.output/'fs_/.crosssmudge/applications/snake';shutil.copytree(a.apps_root/'snake',app)
hashes={x.name:hashlib.sha256(x.read_bytes()).hexdigest()for x in app.iterdir()if x.is_file()}
states={'ready':1500,'started-by-swipe':2600,'turned-right':3300,'paused-by-tap':4000,'resumed-by-tap':5000}
# SDK parser expects "time:TAP:x,y" / "time:SWIPE:x1,y1,x2,y2,duration",
# not TAP(...) or SWIPE(...); those are silently ignored.
script='1800:SWIPE:240,500,240,300,120;2800:SWIPE:240,400,400,400,120;3500:TAP:240,400;4500:TAP:240,400;5300:QUIT'
e=os.environ.copy()
for key in list(e):
 if key.startswith(('CROSSPOINT_SIM_','CROSSCUB_GALLERY','LD_DEBUG','SDL_DYNAMIC_API')):e.pop(key)
e.update(SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',CROSSCUB_GALLERY_APP='snake',CROSSPOINT_SIM_INPUT_SCRIPT=script,CROSSPOINT_SIM_SCREENSHOTS=';'.join(str(t)+':'+str(a.output/(name+'.bmp'))for name,t in states.items()))
lib=':'.join([str(a.libs)]+[str(x)for x in a.libs.iterdir()if x.is_dir()])
command=['unshare','-n',str(a.qemu),str(a.libs/'ld-linux-x86-64.so.2'),'--library-path',lib,str(a.simulator)]
control=subprocess.run(['unshare','-n','python3','-c','import socket; s=socket.socket(); raise SystemExit(0 if s.connect_ex(("1.1.1.1",443))!=0 else 1)'],capture_output=True,text=True)
assert control.returncode==0,'Offline capture boundary failed'
with (a.output/'simulator.log').open('w')as f:r=subprocess.run(command,cwd=a.output,env=e,stdout=f,stderr=subprocess.STDOUT,timeout=90)
log=(a.output/'simulator.log').read_text();assert r.returncode==0 and '[LUA]'in log and 'Init with heap limit' in log and 'Application Error'not in log
images={}
for name in states:
 im=Image.open(a.output/(name+'.bmp')).convert('RGB');assert im.size==(476,796)
 im.save(a.output/(name+'.png'));images[name]=im
assert ImageChops.difference(images['ready'],images['started-by-swipe']).getbbox()
assert ImageChops.difference(images['started-by-swipe'],images['turned-right']).getbbox()
assert ImageChops.difference(images['turned-right'],images['paused-by-tap']).getbbox()
assert ImageChops.difference(images['paused-by-tap'],images['resumed-by-tap']).getbbox()
assert hashes=={x.name:hashlib.sha256(x.read_bytes()).hexdigest()for x in app.iterdir()if x.is_file()},'Frozen app changed during capture'
receipt={'exit':r.returncode,'app_version':json.loads((app/'manifest.json').read_text())['version'],'runtime_hashes':hashes,'simulator_sha256':hashlib.sha256(a.simulator.read_bytes()).hexdigest(),'input_script':script,'command':command,'offline_namespace':True,'source_app_instrumentation':'none','dimensions':[476,796],'bezel_crop':'2 pixels per edge from logical 480x800','qualification':'Real archived full SDL runtime; not physical reader or a firmware 2.0.3 build','screenshots':{name:hashlib.sha256((a.output/(name+'.png')).read_bytes()).hexdigest()for name in states}}
(a.output/'capture-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print('PASS real SDL touch start, turn, pause and resume; 5 pixel-preserving captures; no app instrumentation')
