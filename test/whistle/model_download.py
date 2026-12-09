#!/usr/bin/env python3
"""Production model installer + production HTTP, real local SD files; hardware/HTTP fixture."""
import os,pathlib,subprocess,tempfile,sys
R=pathlib.Path(__file__).resolve().parents[2]
model=pathlib.Path(os.environ.get('WHISTLE_TEST_MODEL',str(R.parent/'host-data/crosscub-whistle/models/whistle_d4.cact')))
assert model.is_file(), 'Set WHISTLE_TEST_MODEL to the pinned real model'
flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if '--sanitize' in sys.argv else []
with tempfile.TemporaryDirectory(dir=os.environ['TMPDIR'],prefix='model-install-') as td:
 out=pathlib.Path(td)
 objects=[]
 for src in (R/'lib/Lua/src').glob('*.c'):
  obj=out/(src.stem+'.o');subprocess.run(['gcc','-O1',*flags,'-I'+str(R/'lib/Lua/src'),'-c',str(src),'-o',str(obj)],check=True);objects.append(str(obj))
 cmd=['g++','-std=c++20','-O1','-g','-Wno-deprecated-declarations','-DCROSSCUB_WHISTLE=1',*flags,
      '-I'+str(R/'lib/Lua/src'),'-I'+str(R/'test/whistle/model_stubs'),'-I'+str(R/'lib/Whistle/include'),'-I'+str(R/'src/activities/apps/lua'),'-I'+str(R/'src'),'-I'+str(R/'src/network'),
      str(R/'test/whistle/model_download.cpp'),str(R/'src/activities/apps/lua/WhistleModelDownload.cpp'),str(R/'src/network/HttpDownloader.cpp'),*objects,'-lm','-ldl','-lcrypto','-o',str(out/'model')]
 subprocess.run(['gcc','-O1','-DLUA_USE_POSIX',*flags,'-I'+str(R/'lib/Lua/src'),str(R/'test/whistle/lua_host.c'),*objects,'-lm','-o',str(out/'lua')],check=True)
 subprocess.run([str(out/'lua'),str(R/'test/whistle/notes_model.lua')],cwd=R/'apps/cp-notes',check=True,timeout=120)
 subprocess.run(cmd,check=True)
 subprocess.run([str(out/'model'),str(out/'sd'),str(model)],check=True,timeout=120)
