#!/usr/bin/env python3
"""Capture real offline Sticky SDL firmware on ARM via an existing x86 runtime.
Run with a Python environment containing Pillow. No source or simulator rebuild.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
from PIL import Image

ROOT=Path(__file__).resolve().parents[2]
TOOL=Path('/root/.hermes-radxa-bot/cache/scratch/watertracker-redesign')
SIM=Path('/root/github/.host-data/crosssmudge/app-gallery/crosscub-sticky-simulator')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=Path('/root/.hermes-radxa-bot/cache/scratch/stacked-clock/sdl-qualified'));a=parser.parse_args()
    out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
    inputs={p.name:sha(p) for p in (ROOT/'apps/stacked-clock').iterdir() if p.is_file()}
    results=[]
    for orientation in ['portrait','landscape']:
        work=out/orientation
        if work.exists():shutil.rmtree(work)
        app=work/'fs_/.crosssmudge/applications/stacked-clock'
        shutil.copytree(ROOT/'apps/stacked-clock',app)
        instrumentation="\n-- Capture-only fixed local time; NOT part of delivered runtime.\nlocal init=on_init\nfunction on_init()\nsmudge.set_orientation('"+orientation+"')\nsmudge.get_date=function()return {year=2026,month=11,day=24,hour=14,min=49,wday=3}end\ninit()\nend\n"
        mainfile=app/'main.lua';mainfile.write_text(mainfile.read_text()+instrumentation)
        # Every uninstrumented app member must match the delivered source.
        assert all(sha(app/name)==digest for name,digest in inputs.items() if name!='main.lua')
        assert mainfile.read_bytes()==(ROOT/'apps/stacked-clock/main.lua').read_bytes()+instrumentation.encode()
        bmp=work/'clock.bmp';png=work/'clock.png'
        env=os.environ.copy();env.update(CROSSPOINT_SIM_SD=str(work/'fs_'),CROSSCUB_GALLERY_APP='stacked-clock',CROSSPOINT_SIM_SCREENSHOTS=f'3500:{bmp}',CROSSPOINT_SIM_INPUT_SCRIPT='4500:QUIT',SDL_AUDIODRIVER='dummy',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LIBGL_ALWAYS_SOFTWARE='1')
        cmd=['unshare','-n',str(TOOL/'qemu/usr/bin/qemu-x86_64-static'),'-L',str(TOOL/'x86'),str(TOOL/'x86/usr/lib64/ld-linux-x86-64.so.2'),'--library-path',str(TOOL/'x86/usr/lib/x86_64-linux-gnu'),str(SIM)]
        r=subprocess.run(cmd,cwd=work,env=env,capture_output=True,text=True,timeout=60)
        log=r.stdout+r.stderr;(work/'simulator.log').write_text(log)
        assert r.returncode==0 and 'Lua error' not in log and bmp.is_file(),log
        assert 'Entering activity: stacked-clock' in log
        image=Image.open(bmp);image.save(png)
        assert image.size==((476,796) if orientation=='portrait' else (796,476)),image.size
        results.append({'kind':'genuine Sticky SDL firmware; offline isolated network namespace; FIXED 2026-11-24 14:49 clock fixture','orientation':orientation,'exit':r.returncode,'command':cmd,'environment':{k:v for k,v in env.items() if k.startswith('CROSS') or k.startswith('SDL_')},'instrumentation':instrumentation,'staged_main_sha256':sha(mainfile),'png':str(png),'png_sha256':sha(png),'dimensions':image.size,'log_sha256':sha(work/'simulator.log')})
        (out/'results.json').write_text(json.dumps({'source':inputs,'simulator':str(SIM),'simulator_sha256':sha(SIM),'qemu_sha256':sha(TOOL/'qemu/usr/bin/qemu-x86_64-static'),'crop':'Simulator excludes 2-pixel bezel on each edge; no padding or scaling applied','results':results},indent=2)+'\n')
        print('PASS genuine SDL',orientation,image.size,png,flush=True)
    assert inputs=={p.name:sha(p) for p in (ROOT/'apps/stacked-clock').iterdir() if p.is_file()}
if __name__=='__main__':main()
