#!/usr/bin/env python3
"""Replay narrowly scoped simulator maintenance against pinned upstream bytes."""
import hashlib
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
SIM = ROOT / '.pio/libdeps/sticky-simulator/simulator'
PIN = '20f52660a99a8a17481360f46d3677fb2d55dacb'
assert subprocess.check_output(['git', '-C', str(SIM), 'rev-parse', 'HEAD'], text=True).strip() == PIN
PATCH = Path(__file__).with_name('simulator.patch')
# git apply checks hunk preimages; reverse-check makes replay idempotent.
if subprocess.run(['git', '-C', str(SIM), 'apply', '--reverse', '--check', str(PATCH)], capture_output=True).returncode == 0:
    print('Simulator maintenance overlay already applied')
else:
    subprocess.run(['git', '-C', str(SIM), 'apply', '--check', str(PATCH)], check=True)
    subprocess.run(['git', '-C', str(SIM), 'apply', str(PATCH)], check=True)
    print('Applied simulator maintenance overlay')
for name in ('src/HalDisplay.h', 'src/HalDisplay.cpp'):
    print(hashlib.sha256((SIM / name).read_bytes()).hexdigest(), name)
