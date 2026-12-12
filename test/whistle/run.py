#!/usr/bin/env python3
"""Compile and exercise the production offline engine, no device or network."""
import argparse
import pathlib
import subprocess
import tempfile
import sys
import hashlib
import json
import os

ROOT = pathlib.Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--model')
p.add_argument('--clip')
p.add_argument('--sanitize', action='store_true')
a = p.parse_args()
def source_snapshot():
    paths = list((ROOT/'lib/Whistle').rglob('*')) + list((ROOT/'apps/cp-notes').glob('*.lua'))
    paths += list((ROOT/'test/whistle').glob('*')) + list((ROOT/'test/whistle/stubs').rglob('*'))
    paths += list((ROOT/'test/lua_text_entry').rglob('*'))
    paths += list((ROOT/'test/notes_realtime').rglob('*')) + list((ROOT/'lib/MiniBidi').glob('*'))
    paths += list((ROOT/'test/whistle/model_stubs').rglob('*'))
    paths += list((ROOT/'src/activities/apps/lua').glob('*WhistleModel*'))
    paths += [ROOT/'src/network/HttpDownloader.cpp', ROOT/'src/network/HttpDownloader.h']
    paths += list((ROOT/'src/activities/apps/lua').glob('LuaTextEntry*'))
    paths += [ROOT/p for p in ['src/activities/util/KeyboardEntryActivity.cpp','src/activities/util/KeyboardEntryActivity.h',
        'src/components/KeyboardAppearance.h','src/components/KeyboardAppearance.cpp','platformio.ini','apps/catalog.json','apps/cp-notes/manifest.json',
        'scripts/git_branch.py','scripts/rename_firmware.py','scripts/prepare_whistle.py',
        'scripts/whistle_strip.py','scripts/whistle_cact.py','src/activities/apps/lua/LuaRunner.cpp',
        'src/activities/apps/lua/LuaRunner.h','src/activities/apps/lua/LuaAppActivity.h',
        'src/activities/apps/lua/Dictation.cpp','src/activities/apps/lua/Dictation.h',
        'src/hal/NotesMicrophone.h','src/hal/NotesMicrophone.cpp','src/hal/NotesMicrophoneLease.h','src/network/NotesDictation.cpp']]
    return {str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(paths) if p.is_file()}
snapshot = source_snapshot()
subprocess.run([sys.executable,str(ROOT/'test/whistle/model_download.py'),*(['--sanitize'] if a.sanitize else [])],check=True,env={**os.environ,**({'WHISTLE_TEST_MODEL':a.model} if a.model else {})})
subprocess.run([sys.executable,str(ROOT/'test/lua_text_entry/run.py'),*(['--sanitize'] if a.sanitize else [])],check=True)
subprocess.run([sys.executable,str(ROOT/'test/whistle/prepare.py')],check=True)
subprocess.run([sys.executable,str(ROOT/'test/whistle/version.py')],check=True)
with tempfile.TemporaryDirectory(prefix='whistle-', dir=str(ROOT / 'test/whistle')) as d:
    exe = pathlib.Path(d) / 'test'
    flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if a.sanitize else []
    sources = list((ROOT / 'lib/Whistle/src').glob('*.c'))
    command = ['gcc', '-std=gnu99', '-O2', '-D_DEFAULT_SOURCE', '-I'+str(ROOT/'lib/Whistle/include'), *flags,
               str(ROOT/'test/whistle/host.c'), *map(str,sources), '-lm', '-o', str(exe)]
    subprocess.run(command, check=True)
    args = [a.model, a.clip] if a.model and a.clip else []
    service = pathlib.Path(d) / 'service'
    subprocess.run(['g++', '-std=c++17', '-O2', '-DCROSSCUB_WHISTLE=1', *flags,
                    '-I'+str(ROOT/'test/whistle/stubs'), '-I'+str(ROOT/'lib/Whistle/include'),
                    '-I'+str(ROOT/'src/activities/apps/lua'), '-I'+str(ROOT/'src'),
                    '-I'+str(ROOT/'test/notes_realtime/stubs'), str(ROOT/'src/hal/NotesMicrophone.cpp'), str(ROOT/'test/whistle/service.cpp'),
                    str(ROOT/'src/activities/apps/lua/Dictation.cpp'), '-o', str(service)], check=True)
    subprocess.run([str(service)], check=True)
    standard = pathlib.Path(d) / 'standard'
    subprocess.run(['g++', '-std=c++17', '-O2', *flags,
                    '-I'+str(ROOT/'src/activities/apps/lua'), str(ROOT/'test/whistle/standard.cpp'),
                    str(ROOT/'src/activities/apps/lua/Dictation.cpp'), '-o', str(standard)], check=True)
    subprocess.run([str(standard)], check=True)
    subprocess.run([str(exe), *args], check=True)
    lua = pathlib.Path(d) / 'lua'
    # Same int32/float32 VM and essential libraries as the production Notes host.
    subprocess.run(['gcc', '-O2', '-DLUA_USE_POSIX', '-I'+str(ROOT/'lib/Lua/src'), *flags, '-c',
                    *map(str,(ROOT/'lib/Lua/src').glob('*.c'))], cwd=d, check=True)
    objects = list(map(str,pathlib.Path(d).glob('*.o')))
    subprocess.run(['gcc', '-O2', '-I'+str(ROOT/'lib/Lua/src'), *flags,
                    str(ROOT/'test/whistle/lua_host.c'), *objects, '-lm', '-o', str(lua)], check=True)
    # Compile the actual four bridge bodies and their registration statements;
    # unrelated renderer/network members are outside this isolated adapter host.
    source = (ROOT/'src/activities/apps/lua/LuaRunner.cpp').read_text()
    bodies = source.split('int LuaRunner::l_dictationStart(',1)[1].split('void LuaRunner::registerSmudgeApi()',1)[0]
    registration = source.split('void LuaRunner::registerSmudgeApi() {',1)[1].split('  http_.backendEnabled',1)[0]
    live = source.split('registerNotesDictation(L, liveDictation_);',1)[1].split('lua_setfield(L, -2, "notes_dictation_start");',1)[0] + 'lua_setfield(L, -2, "notes_dictation_start");'
    (pathlib.Path(d)/'binding-exact.inc').write_text('int LuaRunner::l_dictationStart('+bodies+
        'void LuaRunner::registerSmudgeApi() {'+registration+live+'}\n')
    binding = pathlib.Path(d)/'binding'
    subprocess.run(['g++','-std=c++17','-O2',*flags,'-I'+d,
                    '-I'+str(ROOT/'test/whistle/stubs'),'-I'+str(ROOT/'lib/Whistle/include'),
                    '-I'+str(ROOT/'src/activities/apps/lua'),'-I'+str(ROOT/'lib/Lua/src'),
                    '-I'+str(ROOT/'src'),'-I'+str(ROOT/'test/notes_realtime/stubs'),
                    str(ROOT/'src/hal/NotesMicrophone.cpp'),'-DCROSSCUB_WHISTLE=1',str(ROOT/'test/whistle/binding.cpp'),
                    str(ROOT/'src/activities/apps/lua/Dictation.cpp'),*objects,'-lm','-o',str(binding)],check=True)
    subprocess.run([str(binding)],check=True)
    for script in ['notes.lua', 'notes_streaming.lua', 'notes_ui.lua', 'notes_touch.lua', 'notes_storage.lua', 'notes_creation.lua', 'notes_model.lua', '../crossplay_ports/notes.lua']:
        subprocess.run([str(lua), str(ROOT/'test/whistle'/script)], cwd=ROOT/'apps/cp-notes', check=True)
assert source_snapshot()==snapshot, 'Production source changed during qualification; repeat the complete gate'
print('Production snapshot SHA256='+hashlib.sha256(json.dumps(snapshot,sort_keys=True).encode()).hexdigest())
