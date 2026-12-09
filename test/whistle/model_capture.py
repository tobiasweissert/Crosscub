#!/usr/bin/env python3
"""Replay a hash-qualified existing production raster host against this Notes payload."""
import pathlib,hashlib,json,shutil,subprocess,argparse
R=pathlib.Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args()
O=a.output
H=R.parent/'host-data/crosscub-whistle/notes-creation/raster'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def function(s,start):
 i=s.index(start);b=s.index('{',i);level=1;j=b+1
 while level:
  level+=(s[j]=='{')-(s[j]=='}');j+=1
 return s[i:j]
receipt=json.loads((H/'production-methods.json').read_text())
renderer=(R/'lib/GfxRenderer/GfxRenderer.cpp').read_text()
qualified=(H/'production_adapter.cpp').read_text()
assert renderer[renderer.index('void GfxRenderer::drawLine(int x1'):renderer.index('void GfxRenderer::drawImage(const')] in qualified
for start in ['static inline void rotateCoordinates(', 'void GfxRenderer::drawPixel(const']:
 assert function(renderer,start) in qualified
s=(R/'src/activities/apps/lua/LuaRunner.cpp').read_text();adapter=(H/'production_adapter.cpp').read_text();identity=json.loads((H/'identity-proof.json').read_text())
for fn in ['line','thickLine','pixel','rect','rectDither','roundedRect','circle','getBounds','getOrientation','setOrientation']:
 body=function(s,'int LuaRunner::l_'+fn+'(').split('{',1)[1]
 assert body in adapter,fn
for fn,key in [('getDevice','function_sha256'),('hasFeature','has_feature_sha256')]:
 assert hashlib.sha256(function(s,'int LuaRunner::l_'+fn+'(').encode()).hexdigest()==identity[key]
assert sha(R/'src/activities/apps/lua/LuaRuntime.h')==identity['libraries_sha256']
assert sha(H/'capture-runner')=='0190785a2f3684490130b06c7c271d7992d837142cc01488d27495498d045bf1'
O.mkdir(parents=True,exist_ok=True)
for w,h in [(480,800),(800,480)]:
 out=O/f'{w}x{h}';out.mkdir(exist_ok=True)
 app=out/'app'
 if app.exists():shutil.rmtree(app)
 shutil.copytree(R/'apps/cp-notes',app)
 p=subprocess.run([str(H/'capture-runner'),str(R/'test/whistle/model_capture.lua'),'2097152',str(w),str(h)],cwd=app,text=True,capture_output=True)
 (out/'capture.log').write_text(p.stdout+p.stderr);p.check_returncode()
 import zlib,struct
 for pgm in app.glob('*.pgm'):
  magic,dimensions,depth,pixels=pgm.read_bytes().split(b'\n',3);width,height=map(int,dimensions.split());assert magic==b'P5' and depth==b'255' and len(pixels)==width*height
  def chunk(kind,data):return struct.pack('!I',len(data))+kind+data+struct.pack('!I',zlib.crc32(kind+data))
  raw=b''.join(b'\0'+pixels[i*width:(i+1)*width] for i in range(height))
  png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('!2I5B',width,height,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b'')
  (out/(pgm.stem+'.png')).write_bytes(png)
(O/'receipt.json').write_text(json.dumps({'boundary':'Production Notes Lua/font masks and hash-qualified production raster bodies; controlled native worker snapshots; NOT physical device/provider/actual download screenshots','runner_sha256':sha(H/'capture-runner'),'inputs':{str(p.relative_to(R)):sha(p) for p in [*sorted((R/'apps/cp-notes').rglob('*')),R/'test/whistle/model_capture.lua'] if p.is_file()},'captures':{str(p.relative_to(O)):sha(p) for p in sorted(O.rglob('*.png'))}},indent=2)+'\n')
print('PASS previews',O)
