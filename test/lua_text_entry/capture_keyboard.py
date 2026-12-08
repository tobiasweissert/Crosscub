#!/usr/bin/env python3
"""Headless production FreeInk keyboard-widget preview (not full Activity/SDL)."""
from pathlib import Path
import argparse,json,subprocess,hashlib,struct,zlib
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--renderer-tooling',type=Path,required=True);a=p.parse_args()
r=Path(__file__).resolve().parents[2];o=a.output.resolve();o.mkdir(parents=True,exist_ok=True);t=a.renderer_tooling.resolve()
# Reuse the known complete-renderer host compilation recipe, not its old objects.
commands=json.loads((t/'commands.json').read_text());commands=[c for c in commands if '-c' in c and any('/lib/' in v and v.endswith(('.cpp','.c'))for v in c)]
commands=[c for c in commands if not any('/lib/Lua/src/'in v for v in c)]
flags=commands[0][:commands[0].index('-c')]
flags=[v.replace('/root/github/Crosscub',str(r))for v in flags]
sdk=r/'freeink-sdk/libs/ui/FreeInkUI'
flags+=['-I'+str(sdk/'include'),'-I'+str(r/'freeink-sdk/libs/assets/Icons/include')]
objects=[];inputs={}
for i,c in enumerate(commands):
 src=next(v for v in c[c.index('-c')+1:]if v.endswith(('.cpp','.c')));src=Path(src.replace('/root/github/Crosscub',str(r)));obj=o/f's{i}.o'
 compile_flags=[v.replace('/root/github/Crosscub',str(r))for v in c[:c.index('-c')]]
 subprocess.run([*compile_flags,'-c',str(src),'-o',str(obj)],check=True);objects.append(obj);inputs[str(src)]=hashlib.sha256(src.read_bytes()).hexdigest()
# Actual GfxRenderer, font/decompressor objects; only HAL/budget/storage are fixtures.
adapter=(t/'adapter.cpp').read_text();prefix=adapter[:adapter.index('static inline int getInt')]
init=adapter[adapter.index('extern "C" void prod_bounds'):adapter.index('extern "C" int prod_clear')]
source=(r/'src/activities/util/KeyboardEntryActivity.cpp').read_text()
block=source[source.index('  fui::GfxRendererTarget target(renderer);',source.index('void KeyboardEntryActivity::render')):source.index('  const auto labels =',source.index('void KeyboardEntryActivity::render'))]
# Native keyboardRect uses BaseMetrics; Sticky touch removes only button hints.
code=prefix+'''\n#include <FreeInkUIGfxRenderer.h>\n#include "components/KeyboardAppearance.h"\nnamespace fui=freeink::ui;\n'''+init+'''
int main(int argc,char**argv){if(argc!=4)return 2;int w=atoi(argv[1]),h=atoi(argv[2]);prod_bounds(w,h);auto&renderer=runner.renderer_;
 renderer.drawText(12,24,26,"New note",true,EpdFontFamily::BOLD);
 renderer.drawText(12,36,150,"Remember to bring the notebook.");
 renderer.drawLine(36,185,w-36,185,2,true);
 const auto& nativeLayout=fui::builtinKeyboardLayout(fui::KeyboardLayoutId::QwertyEn,false,false,true,false);
 const int gap=0,rows=nativeLayout.rowCount,height=rows*56+(rows-1)*gap,width=w*94/100;
 const fui::Rect kbRect{int16_t((w-width)/2),int16_t(h-10-height-13),int16_t(width),int16_t(height)};
 struct {int keyboardKeySpacing=0,buttonHintsHeight=0;}metrics;
 fui::InteractionBuffer<56>interactions;std::atomic<bool>interactionsReady{false};
 const bool symbols=false,urlPanel=false,cursorMode=false;
 enum class InputType{Text,Url};const auto inputType=InputType::Text;
 auto currentLayout=[&]()->const fui::KeyboardLayout&{return nativeLayout;};auto selectedLogicalIndex=[](){return 0;};
 constexpr int ACTION_KEY=1;enum{STR_OK_BUTTON,STR_KEY_SHIFT,STR_KEY_MODE_ABC,STR_KEY_MODE_SYMBOLS};
 auto tr=[](int id){return id==STR_OK_BUTTON?"OK":id==STR_KEY_SHIFT?"Shift":id==STR_KEY_MODE_ABC?"abc":"123";};
'''+block+'''
 FILE*f=fopen(argv[3],"wb");if(!f)return 3;fprintf(f,"P5\\n%d %d\\n255\\n",w,h);for(int y=0;y<h;y++)for(int x=0;x<w;x++)fputc(renderer.isPixelBlack(x,y)?0:255,f);fclose(f);return 0;}
'''
code=code.replace('#include <cstdio>','#include <cstdio>\n#include <atomic>')
(o/'keyboard.cpp').write_text(code)
subprocess.run([*flags,'-c',str(o/'keyboard.cpp'),'-o',str(o/'keyboard.o')],check=True)
subprocess.run([*flags,'-c',str(sdk/'src/FreeInkUI.cpp'),'-o',str(o/'ui.o')],check=True)
subprocess.run(['c++','-Wl,--gc-sections',str(o/'keyboard.o'),str(o/'ui.o'),*map(str,objects),'-lm','-o',str(o/'keyboard')],check=True)
def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d))
shots=[]
for w,h in [(480,800),(800,480)]:
 pgm=o/f'native-keyboard-widget-{w}x{h}.pgm';subprocess.run([str(o/'keyboard'),str(w),str(h),str(pgm)],check=True)
 _,_,_,pix=pgm.read_bytes().split(b'\n',3);png=pgm.with_suffix('.png');png.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+pix[y*w:(y+1)*w]for y in range(h))))+chunk(b'IEND',b''));shots.append(str(png))
for path in [r/'src/activities/util/KeyboardEntryActivity.cpp',r/'src/components/KeyboardAppearance.h',sdk/'src/FreeInkUI.cpp',o/'keyboard.cpp']:
 inputs[str(path)]=hashlib.sha256(path.read_bytes()).hexdigest()
(o/'receipt.json').write_text(json.dumps({'boundary':'Actual complete production GfxRenderer/font TUs and actual native FreeInkUI keyboard widget + verbatim KeyboardEntryActivity render-widget block. Header/text-field envelope and English labels/metrics are explicit host fixture (BaseMetrics default); NOT complete Activity/SDL/device screenshot. Synthetic entered text, no microphone.','inputs':inputs,'widget_block_sha256':hashlib.sha256(block.encode()).hexdigest(),'captures':shots},indent=2)+'\n')
print('PASS headless production keyboard-widget captures',shots)
