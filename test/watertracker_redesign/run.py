#!/usr/bin/env python3
"""Water-only production VM behavior checks and actual offline SDL screenshots."""
from pathlib import Path
import subprocess,shutil,json,hashlib,os,argparse
R=Path(__file__).resolve().parents[2]; HERE=Path(__file__).resolve().parent
SIM=Path('/root/github/.host-data/crosssmudge/app-gallery/crosscub-sticky-simulator')
VM=Path('/root/.hermes-radxa-bot/cache/scratch/crosscub-button-review/tooling/capture-runner')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);p.add_argument('--simulator',type=Path);p.add_argument('--skip-native',action='store_true');a=p.parse_args();O=a.output.resolve();O.mkdir(parents=True,exist_ok=True)
VM=a.runner.resolve()
if not a.skip_native:
 assert a.simulator and a.simulator.is_file(), 'Supply --simulator for SDL captures'
 SIM=a.simulator.resolve()
records=[]
for cap in (225280,2097152):
 for w,h in ((480,800),(800,480)):
  work=O/f'vm-{cap}-{w}x{h}';shutil.copytree(R/'apps/watertracker',work,dirs_exist_ok=True);shutil.copy(HERE/'runtime.lua',work/'runtime-test.lua')
  q=subprocess.run([str(VM),'runtime-test.lua',str(cap),str(w),str(h)],cwd=work,capture_output=True,text=True)
  (work/'result.log').write_text(q.stdout+q.stderr);print(cap,w,h,q.returncode,q.stdout,q.stderr,flush=True);records.append({'kind':'production VM, text metric adapters','cap':cap,'w':w,'h':h,'exit':q.returncode,'output':q.stdout+q.stderr})
if not a.skip_native:
 for ori,total,name in [('portrait',1250,'reference-test-data'),('portrait',0,'empty-test-data'),('portrait',2000,'full-test-data'),('landscape',1250,'landscape-test-data'),('portrait',1250,'interactions-test-data')]:
  work=O/name;target=work/'fs_/.crosssmudge/applications/watertracker';shutil.copytree(R/'apps/watertracker',target,dirs_exist_ok=True)
  extra="\nlocal init=on_init\nfunction on_init()\nsmudge.set_orientation('"+ori+"')\nlocal d=smudge.get_date();local iso=string.format('%04d-%02d-%02d',d.year,d.month,d.day)\nsmudge.write_file('water_state_v1.dat',iso..';"+str(total)+";ml;2000;250;0;TEST DATA')\nsmudge.write_file('water_history_v1.dat','')\nsmudge.log('LOCAL SYNTHETIC TEST DATA; intake "+str(total)+" ml')\ninit()\nend\nlocal draw=on_draw\nfunction on_draw() draw();smudge.text(214,310,'TEST DATA','small',false,'left',true) end\n"
  with (target/'main.lua').open('a')as f:f.write(extra)
  bmp=O/(name+'.bmp');png=bmp.with_suffix('.png')
  env=os.environ.copy();env.update(CROSSPOINT_SIM_SD=str(work/'fs_'),CROSSCUB_GALLERY_APP='watertracker',CROSSPOINT_SIM_SCREENSHOTS=f'3500:{bmp}',CROSSPOINT_SIM_INPUT_SCRIPT='4500:QUIT',SDL_AUDIODRIVER='dummy',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LIBGL_ALWAYS_SOFTWARE='1')
  if name=='interactions-test-data':
   env.update(CROSSPOINT_SIM_INPUT_SCRIPT='2000:TAP:270,650;3000:TAP:400,650;4000:TAP:330,755;5000:TAP:330,560;6000:TAP:330,755;7500:QUIT',CROSSPOINT_SIM_SCREENSHOTS=f'6800:{bmp}')
   with (target/'main.lua').open('a')as f:f.write("\nlocal touch=on_touch\nfunction on_touch(...) touch(...);smudge.log('WATER_AFTER_TOUCH '..(smudge.read_file('water_state_v1.dat') or 'missing')) end\n")
  cmd=['unshare','-n',str(SIM)]
  q=subprocess.run(cmd,cwd=work,env=env,capture_output=True,text=True,timeout=60)
  (O/(name+'.log')).write_text(q.stdout+q.stderr)
  if bmp.exists():subprocess.run([os.environ.get('PILLOW_PYTHON','/usr/bin/python3'),'-c','from PIL import Image;import sys;Image.open(sys.argv[1]).save(sys.argv[2])',str(bmp),str(png)],check=True)
  ok=q.returncode==0 and png.exists() and 'Lua error' not in q.stdout+q.stderr
  if name=='interactions-test-data':
   import re
   actual=[int(v)for v in re.findall(r'WATER_AFTER_TOUCH [^;]+;(\d+);',q.stdout+q.stderr)]
   print('SDL real touch intake sequence',actual,flush=True)
   ok=ok and actual==[1400,1900,1400,1650,1400]
  records.append({'kind':'genuine SDL firmware','orientation':ori,'test_intake':total,'exit':0 if ok else 1,'png':str(png),'sha256':sha(png)if png.exists()else None,'fixture_instrumentation':extra});print(name,ok,str(png),flush=True)
manifest={'release':'Verification only; publication is coordinated separately','source':{str(p.relative_to(R)):sha(p)for p in (R/'apps/watertracker').iterdir()if p.is_file()},'simulator_sha256':None if a.skip_native else sha(SIM),'vm_sha256':sha(VM),'results':records}
(O/'results.json').write_text(json.dumps(manifest,indent=2));assert all(r['exit']==0 for r in records)
