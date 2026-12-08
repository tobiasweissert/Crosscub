#!/usr/bin/env python3
"""Run both production workers and the checked PDM HAL against controlled boundaries."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--sanitize', action='store_true')
p.add_argument('--json-include', type=Path, default=os.environ.get('ARDUINOJSON_INCLUDE'))
a = p.parse_args()
if a.json_include is None:
    a.json_include = next((p.parent for p in (ROOT / '.pio/libdeps').glob('*/ArduinoJson/src/ArduinoJson.h')), None)
if a.json_include is None:
    raise SystemExit('Set ARDUINOJSON_INCLUDE to installed ArduinoJson/src')
flags = ['-std=c++17', '-g', '-Wall', '-Wextra', '-Werror', '-DCROSSCUB_WHISTLE=1']
if a.sanitize:
    flags += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie']
includes = [a.json_include, *[ROOT / p for p in ['test/notes_realtime/shared_stubs',
    'test/notes_realtime/stubs', 'src', 'src/activities/apps/lua', 'lib/Whistle/include']]]
sources = [ROOT / p for p in ['test/notes_realtime/shared_microphone.cpp', 'src/hal/NotesMicrophone.cpp',
    'src/network/NotesDictation.cpp', 'src/activities/apps/lua/Dictation.cpp']]
with tempfile.TemporaryDirectory(prefix='shared-mic-', dir=os.environ.get('TMPDIR')) as tmp:
    exe = Path(tmp) / 'shared-microphone'
    subprocess.run(['c++', *flags, *['-I' + str(p) for p in includes], *map(str, sources),
                    '-pthread', '-o', str(exe)], check=True)
    for case in ['live-disable', 'live-delete', 'offline-disable', 'offline-delete',
                 'live-healthy', 'offline-healthy', 'controls']:
        subprocess.run([str(exe), case], check=True, timeout=30,
                       env=dict(os.environ, ASAN_OPTIONS='detect_leaks=1', UBSAN_OPTIONS='halt_on_error=1'))
print('PASS shared microphone production workers/HAL; scripted IDF/provider/model only', flush=True)
