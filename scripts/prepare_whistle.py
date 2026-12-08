#!/usr/bin/env python3
"""Prepare the one supported Whistle model; never touches a device or flash."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import urllib.request

REVISION = '88cb00eeb8928ddbcd410b491584f938ba030b07'
SOURCE_SHA256 = 'b6e02f048568ac5d01a2042556c658061e699acbc0aa2a1439f52f3d461dffeb'
MODEL_SHA256 = 'e2ccbe2d342a8438ec9a7610809ad095acdbcc359b959202fe18dc4fef66dbb1'
URL = f'https://huggingface.co/Cactus-Compute/whistle/resolve/{REVISION}/whistle.cact'

def digest(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(65536), b''):
            h.update(block)
    return h.hexdigest()

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path, help='staging directory (not the mounted device)')
    p.add_argument('--source', type=Path, help='already downloaded original whistle.cact')
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=True)
    out = a.output / 'whistle_d4.cact'
    if out.exists():
        if digest(out) != MODEL_SHA256:
            raise SystemExit('Refusing to overwrite a different existing model.')
        print(f'Already verified: {out} SHA256 {MODEL_SHA256}')
        return
    with tempfile.TemporaryDirectory(prefix='whistle-prepare-', dir=a.output) as tmp:
        tmp = Path(tmp)
        source = a.source or tmp / 'whistle.cact'
        if not a.source:
            with urllib.request.urlopen(URL, timeout=60) as r, open(source, 'wb') as f:
                total = 0
                while True:
                    block = r.read(65536)
                    if not block:
                        break
                    total += len(block)
                    if total > 18000000:
                        raise SystemExit('Oversized model response.')
                    f.write(block)
        if digest(source) != SOURCE_SHA256:
            raise SystemExit('Original model SHA256 mismatch; nothing installed.')
        stripped = tmp / 'whistle_d4.cact'
        subprocess.run([sys.executable, str(Path(__file__).with_name('whistle_strip.py')),
                        str(source), '4', str(stripped)], check=True)
        if stripped.stat().st_size != 14515887 or digest(stripped) != MODEL_SHA256:
            raise SystemExit('Prepared model SHA256/size mismatch; nothing installed.')
        # Exclusive publication: do not overwrite a concurrent/different model.
        os.link(stripped, out)
    print(f'Prepared: {out} bytes=14515887 SHA256 {MODEL_SHA256}')

if __name__ == '__main__':
    main()
