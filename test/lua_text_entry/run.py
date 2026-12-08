#!/usr/bin/env python3
"""Production mailbox/binding/modal acceptance, no GUI or device."""
from pathlib import Path
import argparse,os,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');a=p.parse_args()
r=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='notes-native-',dir=os.environ['TMPDIR']) as td:
 out=Path(td); flags=['-O1','-g','-DLUA_USE_POSIX','-I'+str(r),'-I'+str(r/'lib/Lua/src'),'-pthread']
 if a.sanitize:flags+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
 def run(cmd,**kw):subprocess.run(list(map(str,cmd)),check=True,timeout=180,**kw)
 for name in ['session','modal']:
  extra=['-I'+str(r/'test/lua_text_entry/stubs'),r/'src/activities/apps/lua/LuaTextEntryModal.cpp']if name=='modal'else[]
  run(['g++','-std=c++20',*flags,*extra,r/f'test/lua_text_entry/{name}.cpp','-o',out/name]);run([out/name])
 objs=[]
 for src in sorted((r/'lib/Lua/src').glob('l*.c')):
  obj=out/(src.stem+'.o');run(['gcc',*flags,'-c',src,'-o',obj]);objs.append(obj)
 for name in ['binding','notes_flow']:
  run(['g++','-std=c++20',*flags,r/f'test/lua_text_entry/{name}.cpp',*objs,'-lm','-ldl','-o',out/name]);run([out/name],cwd=r/'apps/cp-notes')
print('PASS native text-entry mailbox/binding/modal + Notes production flow')
