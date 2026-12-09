#!/usr/bin/env python3
"""Full production Activity render/loop/hit host with real renderer and fonts.
HAL, storage, clock, settings and Activity scheduler are controlled doubles.
No field/header/keyboard layout is reimplemented. Extracted bodies are hash-bound.
"""
from pathlib import Path
import argparse, hashlib, json, re, subprocess, struct, zlib, os
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--sanitize',action='store_true');p.add_argument('--notes-editor',action='store_true');a=p.parse_args()
r=Path(__file__).resolve().parents[2];o=a.output.resolve();o.mkdir(parents=True,exist_ok=True)
def read(s):return (r/s).read_text()
def strip(s):return re.sub(r'^\s*#(?:include|pragma once).*$', '', s, flags=re.M)
def function(s,start):
 i=s.index(start);b=s.index('{',i);n=1;j=b+1
 while n:
  if s[j]=='{':n+=1
  if s[j]=='}':n-=1
  j+=1
 return s[i:j]
recipe=json.loads(read('test/lua_text_entry/renderer_recipe.json'))
commands=[[c['compiler'],*[f.replace('{root}',str(r))for f in c['flags']],'-c',str(r/c['source'])]for c in recipe]
flags=commands[0][:commands[0].index('-c')]+['-DCROSSSMUDGE_APP_CAP_TOUCH=1','-DFREEINK_DEVICE_STICKY=1']
sdk=r/'freeink-sdk/libs/ui/FreeInkUI';flags+=['-I'+str(sdk/'include'),'-I'+str(r/'freeink-sdk/libs/assets/Icons/include')]
if a.sanitize:flags+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
objects=[]
for i,c in enumerate(commands):
 src=next(v for v in c[c.index('-c')+1:]if v.endswith(('.cpp','.c'))).replace('/root/github/Crosscub',str(r));obj=o/f's{i}.o'
 cf=[v.replace('/root/github/Crosscub',str(r))for v in c[:c.index('-c')]]
 if a.sanitize:cf+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
 subprocess.run([*cf,'-c',src,'-o',str(obj)],check=True);objects.append(obj)
adapter=read('test/lua_text_entry/renderer_host.inc');idx=adapter.index('extern "C" void prod_bounds');prefix=adapter[:idx];init=adapter[idx:]
base=read('src/components/themes/BaseTheme.cpp');header=read('src/components/TouchHeaderBackButton.cpp')
code=prefix+'''\n#include <atomic>
#include <cassert>
#include <iostream>
#include <algorithm>
#include <utility>
#include <BidiUtils.h>
#include <FreeInkUIGfxRenderer.h>
#include <FreeInkUIIcon.h>

// BaseTheme declarations are inserted below.
#include "components/icons/touchHeaderIcons.h"
struct CrossPointSettings{enum class UI_THEME{CLASSIC,ROUNDEDRAFF,LYRA,LYRA_3_COVERS,LYRA_CAROUSEL};enum class HIDE_BATTERY_PERCENTAGE{HIDE_ALWAYS,SHOW};static constexpr int UI_SCALE_SMALL=0,UI_SCALE_LARGE=1;};
struct Settings{int uiScale=0;CrossPointSettings::UI_THEME uiTheme=CrossPointSettings::UI_THEME::CLASSIC;CrossPointSettings::HIDE_BATTERY_PERCENTAGE hideBatteryPercentage=CrossPointSettings::HIDE_BATTERY_PERCENTAGE::SHOW;bool shouldShowClockInReader(){return false;}bool shouldShowClockOutsideReader(){return false;}}SETTINGS;
struct GPIO{bool hasTouch()const{return true;}bool isUsbConnected()const{return false;}}gpio;
bool deviceUsesSideButtonHintGutters(const GPIO&){return false;}
struct Clock{bool isAvailable(){return false;}}halClock;
struct Power{int getBatteryPercentage(){return 75;}}powerManager;
struct MappedInputManager{enum class SwipeDir{None,Left,Right,Up,Down};SwipeDir swipe=SwipeDir::None;int sx=40,sy=130;SwipeDir wasSwipe(int*x,int*y=nullptr)const{*x=sx;if(y)*y=sy;return swipe;}enum class Button{Up,Down,Left,Right,Confirm,Back};int pressed=-1,released=-1,tx=-1,ty=-1;unsigned long held=0;
 bool hasTouchHardware()const{return true;}bool wasPressed(Button b)const{return pressed==int(b);}bool wasReleased(Button b)const{return released==int(b);}bool isPressed(Button b)const{return wasPressed(b);}unsigned long getHeldTime()const{return held;}
 bool wasScreenTapped(int&x,int&y)const{x=tx;y=ty;return tx>=0;}bool isScreenTouchTapCandidate(int&,int&,unsigned long&)const{return false;}bool isScreenTouchHeld(int&,int&)const{return false;}bool wasTapInRect(int x,int y,int w,int h)const{return tx>=x&&tx<x+w&&ty>=y&&ty<y+h;}
 void suppressNextBackRelease(){}const char*withBackArrow(const char*s){return s;}struct Labels{const char*btn1,*btn2,*btn3,*btn4;};Labels mapLabels(const char*a,const char*b,const char*c,const char*d){return {a,b,c,d};}};
struct ButtonNavigator{template<class F>void onPressAndContinuous(std::initializer_list<MappedInputManager::Button>,F){}};
struct TouchRegistry{enum{Button};static TouchRegistry&getInstance(){static TouchRegistry t;return t;}template<class...T>void add(T...) {}};
bool deviceHasEdgeSideButtons(const GPIO&){return false;}
struct KeyboardResult{std::string text;};struct ActivityResult{bool isCancelled=false;};
struct Activity{struct RenderLock{};GfxRenderer&renderer;MappedInputManager&mappedInput;Activity(const char*,GfxRenderer&r,MappedInputManager&m):renderer(r),mappedInput(m){}virtual ~Activity()=default;virtual void onEnter(){}virtual void onExit(){}virtual void loop(){}virtual void render(RenderLock&&){}virtual bool preventAutoSleep(){return false;}void requestUpdate(){}template<class T>void setResult(T){}void finish(){}};
class UITheme{public:static UITheme&getInstance(){static UITheme t;return t;}const ThemeMetrics&getMetrics()const{static ThemeMetrics m=[](){auto v=BaseMetrics::values;v.buttonHintsHeight=0;return v;}();return m;}const BaseTheme&getTheme(){static BaseTheme b;return b;}static int getStatusBarHeight(){return 19;}static int getTopStatusBarInset(const GfxRenderer&){return 0;}};
#define GUI UITheme::getInstance().getTheme()
'''
bh=read('src/components/themes/BaseTheme.h')
methods=['drawBatteryOutline','drawBatteryLightningBolt','fillBatteryIcon','drawBatteryLeft','drawBatteryRight','homeHeaderClockTextYOffset','drawHeader','drawTextField','drawTopStatusBarClock','drawButtonHints','drawSideButtonHints']
decls='class BaseTheme{public:static constexpr int batteryPercentSpacing=4,homeHeaderTopInset=2;'
for name in methods:
 match=re.search(r'(?m)^  (?:virtual |static )?(?:void|int) '+name+r'\([^;]+;',bh)
 assert match, name
 decls+=match[0].replace('virtual ','')
decls+='};\n'
code=code.replace('// BaseTheme declarations are inserted below.',strip(bh[:bh.index('class BaseTheme {')])+decls)
code+=strip(read('src/components/UIScale.h'))+'\n'+function(read('src/components/UIThemeTokens.h'),'inline freeink::ui::ThemeTokens uiThemeTokens(')+'\n'
code+='inline freeink::ui::GfxRendererTarget makeUiTarget(const GfxRenderer&r){auto t=freeink::ui::GfxRendererTarget(r);auto s=uiScaleSpec();t.setFont(0,s.smallFontId);t.setFont(1,s.bodyFontId);t.setFont(2,s.titleFontId);return t;}\n'
code+='constexpr int roundedRaffHeaderClockYOffset=5,detachedHeaderBatteryTopInset=5;\n'
for fn in ['drawBatteryOutline','drawBatteryLightningBolt','fillBatteryIcon','drawBatteryLeft','drawBatteryRight','homeHeaderClockTextYOffset','drawHeader','drawTextField']:
 start=('int ' if fn=='homeHeaderClockTextYOffset' else 'void ')+'BaseTheme::'+fn+'('
 code+=function(base,start)+'\n'
code+='void BaseTheme::drawTopStatusBarClock(const GfxRenderer&,int,const char*,bool,int,bool,bool)const{}\n'
# These production functions immediately return on touch hardware.
for fn in ['drawButtonHints','drawSideButtonHints']:code+=function(base,'void BaseTheme::'+fn+'(')+'\n'
code+=strip(read('src/components/CompactHeader.h'))+'\n'
compact=read('src/components/CompactHeader.cpp');code+=compact[compact.index('namespace {'):compact.index('void drawTitle')]+ '}\n'
code+=strip(read('src/components/TouchHeaderBackButton.h'))+'\n'
code+=header[header.index('namespace fui ='):header.index('void drawCompact')]+ '}\n'
code+='namespace keyboard_layouts{struct Info{freeink::ui::KeyboardLayoutId id;};constexpr Info ALL[]={{freeink::ui::KeyboardLayoutId::QwertyEn}};constexpr int COUNT=1;uint16_t enabled(){return 1;}freeink::ui::KeyboardLayoutId startingLayout(){return freeink::ui::KeyboardLayoutId::QwertyEn;}freeink::ui::KeyboardLayoutId next(freeink::ui::KeyboardLayoutId x){return x;}}\n'
source=read('src/activities/util/KeyboardEntryActivity.cpp');ids=sorted(set(re.findall(r'STR_[A-Z_]+',source)))
code+='enum{'+','.join(ids)+'};\nconst char*tr(int id){switch(id){case STR_OK_BUTTON:return "OK";case STR_KEY_SHIFT:return "Shift";case STR_KEY_MODE_ABC:return "abc";case STR_KEY_MODE_SYMBOLS:return "123";default:return "";}}\n'
code+=strip(read('src/activities/util/KeyboardEntryActivity.h')).replace(' private:', ' public:')+'\n'
code+='static int observedCursorX,observedCursorY,observedBottom;static bool observedCursorFound;\n'
# Observation only; all production render/layout/hit/loop statements stay intact.
source=strip(source).replace('  const int fieldWidth =','  observedCursorFound=cursorDrawn; observedCursorX=cursorPixelX; observedCursorY=cursorLineY; observedBottom=inputTopY+inputHeight+lineHeight;\n  const int fieldWidth =')
code+=source+'\n'+init+'\n'
luaObjects=[]
if a.notes_editor:
 code=code.replace('struct MappedInputManager{enum','struct MappedInputManager{MappedInputManager()=default;MappedInputManager(GPIO&,GfxRenderer&){}enum')
 code+='extern "C" {\n#include "lualib.h"\n}\n'
 code+=strip(read('src/activities/apps/lua/LuaKeyboardPaint.h'))
 lua=read('src/activities/apps/lua/LuaRunner.cpp')
 code+='static inline int getInt(lua_State* L,int idx){return static_cast<int>(std::round(luaL_checknumber(L,idx)));}\n'
 for fn in ['rect','roundedRect','getBounds']:
  code+=function(lua,'int LuaRunner::l_'+fn+'(').replace('LuaRunner::','')+'\n'
 f=function(lua,'int LuaRunner::l_drawSprite(')
 loop=f[f.index('  auto& renderer = s_activeRunner->renderer_;'):f.rindex('  return 0;')]
 code+='static int bitmap(lua_State* L){int x=getInt(L,1),y=getInt(L,2),w=getInt(L,3),h=getInt(L,4);size_t n;size_t stride=(size_t(w)+7)/8;const auto*spriteData=reinterpret_cast<const uint8_t*>(luaL_checklstring(L,5,&n));luaL_argcheck(L,w>0&&h>0&&n>=size_t((w+7)/8)*h,5,"raw bitmap required");bool inverted=lua_toboolean(L,6),dither=lua_toboolean(L,7);'+loop+'return 0;}\n'
 code+=read('test/notes_realtime/editor_render.inc')
 for src in sorted((r/'lib/Lua/src').glob('*.c')):
  if src.name in ['lua.c','luac.c']:continue
  obj=o/(src.stem+'.o');subprocess.run(['cc','-O1',*(['-fsanitize=address,undefined','-fno-omit-frame-pointer']if a.sanitize else []),'-I'+str(src.parent),'-c',str(src),'-o',str(obj)],check=True);luaObjects.append(obj)
else:code+=read('test/lua_text_entry/keyboard_activity_cases.cpp')
(o/'activity.cpp').write_text(code)
subprocess.run([*flags,'-c',str(o/'activity.cpp'),'-o',str(o/'activity.o')],check=True)
subprocess.run([*flags,'-c',str(sdk/'src/FreeInkUI.cpp'),'-o',str(o/'ui.o')],check=True)
subprocess.run(['c++',*(['-fsanitize=address,undefined']if a.sanitize else []),'-Wl,--gc-sections',str(o/'activity.o'),str(o/'ui.o'),*map(str,objects+luaObjects),'-lm','-ldl','-o',str(o/'activity')],check=True)
if a.notes_editor:
 rc=0
 for width in [480,800]:
  result=subprocess.run([str(o/'activity'),str(r/'test/notes_realtime/editor_scene.lua'),str(width)],cwd=r/'apps/cp-notes',env={**os.environ,'NOTES_CAPTURE_DIR':str(o)}).returncode
  rc=rc or result
else:rc=subprocess.run([str(o/'activity'),str(o)]).returncode
for pgm in o.glob('activity-*.pgm'):
 _,size,_,pix=pgm.read_bytes().split(b'\n',3);w,h=map(int,size.split())
 def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d))
 pgm.with_suffix('.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+pix[y*w:(y+1)*w]for y in range(h))))+chunk(b'IEND',b''))
inputs={str(f.relative_to(r)):hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(set([r/c['source'] for c in recipe]+[r/'src/activities/util/KeyboardEntryActivity.cpp',r/'src/activities/util/KeyboardEntryActivity.h',r/'src/activities/apps/lua/LuaKeyboardPaint.h',r/'lib/MiniBidi/BidiUtils.h',r/'lib/MiniBidi/minibidi.h',r/'src/components/themes/BaseTheme.cpp',r/'src/components/TouchHeaderBackButton.cpp',Path(__file__),r/'test/lua_text_entry/keyboard_activity_cases.cpp']+([r/'test/notes_realtime/editor_render.inc',r/'test/notes_realtime/editor_scene.lua']+[f for f in (r/'apps/cp-notes').rglob('*') if f.is_file()]if a.notes_editor else [])))}
(o/'receipt.json').write_text(json.dumps({'exit':rc,'inputs':inputs,'amalgamation_sha256':hashlib.sha256(code.encode()).hexdigest(),'boundary':__doc__,'captures':[str(f)for f in o.glob('activity-*.png')]},indent=2)+'\n')
raise SystemExit(rc)
