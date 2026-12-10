"""Build a task-owned runner with exact released Lua touch callback bodies.

Reuses immutable production VM/raster objects read-only. Input and storage are
host adapters. This is callback-contract proof, not a physical touch controller.
"""
import argparse,hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--source',type=Path,required=True);p.add_argument('--dispatch',type=Path,required=True);p.add_argument('--tooling',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--sysroot',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
s=a.source.read_text()
def fn(start):
 i=s.index(start);b=s.index('{',i);depth=1;j=b+1
 while depth:depth+=(s[j]=='{')-(s[j]=='}');j+=1
 return s[i:j]
methods='\n'.join(fn('void LuaRunner::'+name+'(')for name in ['onTap','onTouch','onSwipe'])
code='''#include <cstdio>
extern "C" {
#include "lua.h"
#include "lauxlib.h"
}
class LuaRunner;
static LuaRunner*s_activeRunner=nullptr;
class LuaRunner {public:
 lua_State*L=nullptr;bool hasError_=false;
 void setError(const char*s){hasError_=true;std::fprintf(stderr,"firmware callback error: %s\\n",s);}
 bool hasActiveTouchHold(){return false;}bool hasLongPressHandler(){return false;}
 void onTouchRelease(){}void onLongPress(int,int){}
 void onTap(int,int);void onTouch(int,int,const char*);void onSwipe(const char*);
};
'''+methods+'\n'+a.dispatch.read_text().replace('#pragma once','')+'''
struct Input{int x,y;bool isScreenContactActive(){return false;}
 bool wasScreenLongPress(int&,int&){return false;}
 bool wasScreenTapped(int&a,int&b){a=x;b=y;return true;}
 bool wasScreenTapped(int&a,int&b,unsigned long&held){held=80;return wasScreenTapped(a,b);}};
extern "C" int firmware_tap(lua_State*L){LuaRunner r;r.L=L;Input input{(int)luaL_checkinteger(L,1),(int)luaL_checkinteger(L,2)};
 dispatchLuaTouch(input,r);if(r.hasError_)return luaL_error(L,"released firmware tap callback failed");return 0;}
extern "C" int firmware_swipe(lua_State*L){LuaRunner r;r.L=L;r.onSwipe(luaL_checkstring(L,1));
 if(r.hasError_)return luaL_error(L,"released firmware swipe callback failed");return 0;}
'''
(a.output/'callbacks.cpp').write_text(code)
c=(a.tooling/'runner.c').read_text();c=c.replace('typedef struct {','int firmware_tap(lua_State*);\nint firmware_swipe(lua_State*);\ntypedef struct {',1)
needle=' int err=luaL_loadfile';assert needle in c
c=c.replace(needle,' lua_pushcfunction(L,firmware_tap);lua_setglobal(L,"firmware_tap");lua_pushcfunction(L,firmware_swipe);lua_setglobal(L,"firmware_swipe");\n'+needle)
(a.output/'runner.c').write_text(c)
flags=['-I'+str(ROOT/'lib/Lua/src')]
if a.sysroot:
 lib=a.sysroot/'lib/aarch64-linux-gnu'
 flags+=['-idirafter',str(a.sysroot/'include'),'-idirafter',str(a.sysroot/'include/aarch64-linux-gnu'),'-B'+str(lib)+'/', '-L'+str(lib)]
commands=[['cc',*flags,'-O2','-c',str(a.output/'runner.c'),'-o',str(a.output/'runner.o')],['c++',*flags,'-O2','-std=c++17','-c',str(a.output/'callbacks.cpp'),'-o',str(a.output/'callbacks.o')]]
objects=[x for x in a.tooling.glob('*.o')if x.name!='runner.o']
commands.append(['c++','-Wl,--gc-sections',*flags,str(a.output/'runner.o'),str(a.output/'callbacks.o'),*map(str,objects),'-lm','-o',str(a.output/'capture-runner')])
for cmd in commands:subprocess.run(cmd,check=True)
(a.output/'provenance.json').write_text(json.dumps({'source':str(a.source),'source_sha256':hashlib.sha256(a.source.read_bytes()).hexdigest(),'dispatch_sha256':hashlib.sha256(a.dispatch.read_bytes()).hexdigest(),'unchanged_callback_bodies_sha256':hashlib.sha256(methods.encode()).hexdigest(),'binary_sha256':hashlib.sha256((a.output/'capture-runner').read_bytes()).hexdigest(),'commands':commands,'boundary':'Exact released onTap/onTouch/onSwipe and dispatchLuaTouch; controlled input snapshot; reused production int32/float32 VM and shape/bitmap raster objects; not device firmware or physical touchscreen'},indent=2)+'\n')
print('Built released-callback capture-runner')
