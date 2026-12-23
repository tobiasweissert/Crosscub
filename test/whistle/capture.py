#!/usr/bin/env python3
"""Capture unchanged Notes callbacks using production raster and packaged font masks."""
from pathlib import Path
import argparse,subprocess,shutil,json,hashlib,struct,zlib
r=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();o=a.output.resolve();o.mkdir(parents=True,exist_ok=True)
runner=o/'raster/capture-runner'
subprocess.run(['python3',str(r/'test/crossplay_ui_parity/build_capture.py'),'--output',str(runner.parent)],check=True)
records=[]
def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d))
for w,h in [(480,800),(800,480)]:
 work=o/f'{w}x{h}';shutil.copytree(r/'apps/cp-notes',work,dirs_exist_ok=True)
 cmd=[str(runner),str(r/'test/whistle/notes_capture.lua'),'2097152',str(w),str(h)]
 t=subprocess.run(cmd,cwd=work,text=True,capture_output=True);(work/'capture.log').write_text(t.stdout+t.stderr);assert t.returncode==0,t.stdout+t.stderr
 for image in work.glob('*.pgm'):
  _,wh,_,pix=image.read_bytes().split(b'\n',3);assert wh==f'{w} {h}'.encode()
  png=image.with_suffix('.png');png.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+pix[y*w:(y+1)*w]for y in range(h))))+chunk(b'IEND',b''))
  records.append({'path':str(png),'sha256':hashlib.sha256(png.read_bytes()).hexdigest()})
inputs={str(p.relative_to(r)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [*sorted((r/'apps/cp-notes').rglob('*')),r/'test/whistle/notes_capture.lua',r/'test/crossplay_ui_parity/build_capture.py'] if p.is_file()}
(o/'capture-receipt.json').write_text(json.dumps({'boundary':'Actual production Notes Lua + packaged font masks + extracted production raster and bitmap bindings, exact int32/float32 bounded VM. Host file/input/transcript fixtures. NOT physical microphone/device or full SDL.', 'inputs':inputs,'runner_sha256':hashlib.sha256(runner.read_bytes()).hexdigest(),'captures':records},indent=2)+'\n')
print('PASS Notes portrait/landscape native-raster captures:',len(records))
