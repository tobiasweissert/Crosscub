#!/usr/bin/env python3
"""Weather callbacks through actual production renderer/font runner; no shared builds."""
from pathlib import Path
import argparse, subprocess, shutil, hashlib, json, os, sys
from datetime import datetime, timedelta

ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
DEFAULT=Path('/root/.hermes-radxa-bot/cache/scratch/weather-redesign')
RUNNER=Path('/root/.hermes-radxa-bot/cache/scratch/crosscub-button-review/tooling/capture-runner')
SIM=Path('/root/github/.host-data/crosssmudge/app-gallery/crosscub-sticky-simulator')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def fixture():
    lines=['latitude,longitude,elevation,utc_offset_seconds,timezone,timezone_abbreviation','47.37,8.54,400,3600,Europe/Zurich,CET','','time,temperature_2m (°C),apparent_temperature (°C),weather_code (wmo code),wind_speed_10m (km/h)','2026-11-24T12:30,6,3,61,14','','time,temperature_2m (°C),weather_code (wmo code)']
    start=datetime(2026,11,24,12)
    temps=[6,6,6,7,7,6,5,5,4,4,3,3,3,3,3,3]
    for i,n in enumerate(temps):lines.append(f'{start+timedelta(hours=i):%Y-%m-%dT%H:%M},{n},{61 if i<6 else 3 if i<12 else 0}')
    lines+=['','time,weather_code (wmo code),temperature_2m_max (°C),temperature_2m_min (°C)']
    for i,code in enumerate([61,63,3,0,45]):lines.append(f'{start+timedelta(days=i):%Y-%m-%d},{code},{7+i%3},{2+i%2}')
    return '\n'.join(lines)+'\n'
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=DEFAULT);parser.add_argument('--runner',type=Path,default=DEFAULT/'real-tooling/capture-runner');parser.add_argument('--skip-native',action='store_true');args=parser.parse_args()
    runner=args.runner.resolve()
    assert runner.is_file(),'Supply --runner with real renderer/fonts and Weather network libraries'
    out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    raw=fixture();(out/'synthetic.csv').write_text(raw)
    inputs={p.name:sha(p) for p in sorted((ROOT/'apps/weather').iterdir()) if p.is_file()}
    records=[]
    for cap in (225280,2097152):
      for w,h in ((480,800),(800,480)):
        work=out/f'vm-{cap}-{w}x{h}'
        if work.exists():shutil.rmtree(work)
        shutil.copytree(ROOT/'apps/weather',work)
        shutil.copyfile(HERE/'runtime.lua',work/'runtime-test.lua');(work/'synthetic.csv').write_text(raw)
        r=subprocess.run([str(runner),'runtime-test.lua',str(cap),str(w),str(h)],cwd=work,capture_output=True,text=True,timeout=120)
        (work/'result.log').write_text(r.stdout+r.stderr)
        records.append(dict(kind='production GfxRenderer/fonts and int32/float32 VM; peripheral fixture adapters',cap=cap,w=w,h=h,returncode=r.returncode,stdout=r.stdout,stderr=r.stderr))
        print(cap,w,h,r.returncode,r.stdout,r.stderr,flush=True)
    if not args.skip_native:
      for ori in ('portrait','landscape'):
        work=out/f'sdl-{ori}';target=work/'.crosssmudge/applications/weather'
        if work.exists():shutil.rmtree(work)
        shutil.copytree(ROOT/'apps/weather',target)
        (target/'synthetic.csv').write_text(raw)
        extra="\nlocal actual_init=on_init\nfunction on_init()\nsmudge.set_orientation('"+ori+"')\nlocal M=dofile('model.lua');local S=dofile('storage.lua');local raw=assert(smudge.read_file('synthetic.csv',3801));assert(S.save(M.encodeLocation({lat=47.37,lon=8.54,name='Zurich · TEST'})..'\\n'..raw));smudge.log('LOCAL SYNTHETIC TEST DATA; no provider response')\nactual_init()\nend\n"
        with (target/'main.lua').open('a')as f:f.write(extra)
        captures=[(1800,'overview'),(3300,'details-focus'),(4400,'details')]
        env=os.environ.copy();env.update(CROSSPOINT_SIM_SD=str(work),CROSSCUB_GALLERY_APP='weather',CROSSPOINT_SIM_SCREENSHOTS=';'.join(f'{ms}:{out}/{ori}-{state}.bmp' for ms,state in captures),CROSSPOINT_SIM_INPUT_SCRIPT='2200:DOWN;2800:DOWN;3700:ENTER;5000:QUIT',SDL_AUDIODRIVER='dummy',LIBGL_ALWAYS_SOFTWARE='1')
        cmd=['unshare','-n','xvfb-run','-a','-s','-screen 0 1024x1024x24',str(SIM)]
        r=subprocess.run(cmd,cwd=out,env=env,capture_output=True,text=True,timeout=45)
        (out/f'{ori}-sdl.log').write_text(r.stdout+r.stderr)
        record=dict(kind='genuine SDL firmware',orientation=ori,returncode=r.returncode,simulator=str(SIM),simulator_sha256=sha(SIM),main_instrumentation=extra,captures=[])
        for ms,state in captures:
          bmp=out/f'{ori}-{state}.bmp';png=bmp.with_suffix('.png')
          if bmp.exists():
            # Use the system Python's preinstalled Pillow, not any package install.
            subprocess.run(['/usr/bin/python3','-c','from PIL import Image;import sys;Image.open(sys.argv[1]).save(sys.argv[2])',str(bmp),str(png)],check=True)
            bmp.unlink();record['captures'].append(dict(path=str(png),sha256=sha(png)))
        if 'Lua error' in r.stdout+r.stderr or len(record['captures'])!=3:record['returncode']=1
        records.append(record);print(ori,'native',record['returncode'],flush=True)
    (out/'results.json').write_text(json.dumps(dict(fixture='LOCAL SYNTHETIC TEST DATA through actual parser/cache; not a provider response',app_inputs=inputs,runner_sha256=sha(runner),results=records),indent=2))
    assert all(x['returncode']==0 for x in records),'Weather verification failed; inspect results.json'
if __name__=='__main__':main()
