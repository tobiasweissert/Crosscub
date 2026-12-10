#!/usr/bin/env python3
"""Run real int32/float32 Lua VM and production shape/bitmap fixture tests.

A capture-runner is built with test/crossplay_ui_parity/build_capture.py.
Host clock/storage/input adapters are controlled; this is NOT device acceptance.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import zlib

ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).parent

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def png(source,destination):
    magic,dimensions,maximum,pixels=source.read_bytes().split(b'\n',3)
    width,height=map(int,dimensions.split())
    assert magic==b'P5' and maximum==b'255' and len(pixels)==width*height
    def chunk(kind,body):return struct.pack('>I',len(body))+kind+body+struct.pack('>I',zlib.crc32(kind+body))
    destination.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+pixels[y*width:(y+1)*width] for y in range(height))))+chunk(b'IEND',b''))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--runner',type=Path,required=True)
    p.add_argument('--apps-root',type=Path,default=ROOT/'apps')
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    app=a.apps_root/'snake'
    hashes={x.name:digest(x) for x in app.iterdir() if x.is_file()}
    results=[]
    for name in ['core','font','runtime','touch']:
        for width,height in [(480,800),(800,480)]:
            for budget in [225280,2097152]:
                work=a.output/f'{name}-{budget}-{width}x{height}'
                assert not work.exists(),'Use a fresh output directory, preserving previous evidence'
                shutil.copytree(app,work)
                shutil.copy(HERE/f'{name}.lua',work/'fixture.lua')
                r=subprocess.run([str(a.runner.resolve()),'fixture.lua',str(budget),str(width),str(height)],cwd=work,capture_output=True,text=True,timeout=90)
                (work/'result.log').write_text(r.stdout+r.stderr)
                metrics=json.loads(r.stdout.strip().splitlines()[-1]) if r.stdout.strip() else {}
                passed=r.returncode==0 and metrics.get('ok') is True and metrics.get('after_close')==0 and metrics.get('peak_bytes',budget+1)<=budget
                contrast=None
                if name=='font' and r.returncode==0:
                    solid=(work/'font-solid.pgm').read_bytes().split(b'\n',3)[3].count(0)
                    muted=(work/'font-muted.pgm').read_bytes().split(b'\n',3)[3].count(0)
                    contrast=muted/solid if solid else 0
                    passed=passed and .60<=contrast<=.90
                record={'suite':name,'width':width,'height':height,'budget':budget,'exit':r.returncode,'pass':passed,'metrics':metrics,'muted_ink_ratio':contrast,'log':str(work/'result.log')}
                results.append(record)
                for image in work.glob('*.pgm'):png(image,image.with_suffix('.png'))
                print(name,width,height,budget,'PASS' if passed else 'FAIL',r.stdout,r.stderr,flush=True)
                (a.output/'results.json').write_text(json.dumps({'app_hashes':hashes,'runner_sha256':digest(a.runner),'results':results},indent=2)+'\n')
    assert len(results)==16 and all(r['pass']for r in results),'Native Snake qualification failed'
    assert hashes=={x.name:digest(x)for x in app.iterdir()if x.is_file()},'Source changed during qualification'
    print('PASS: 16/16 native VM runs; both orientations, 220 KiB and 2 MiB; all allocations released')

if __name__=='__main__':main()
