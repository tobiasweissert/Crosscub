#!/usr/bin/env python3
"""Verify selected package closure and produce copy-only, save-preserving SD overlays."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import zipfile

ROOT = Path(__file__).resolve().parents[2]
IDS = ('browser', 'flashcards', 'habits', 'pomodoro', 'weather', 'watertracker',
       'cp-calculator', 'sudoku', 'wordle', 'solitaire', 'cp-seasalt', 'cp-yahtzee',
       'snake', 'stacked-clock')


def members(record, app):
    names = record['files']
    assert len(names) == len(set(names)), 'duplicate package member'
    for name in names:
        path = PurePosixPath(name)
        assert not path.is_absolute() and all(re.fullmatch(r'[A-Za-z0-9_-][A-Za-z0-9_.-]*', p)
                                              for p in path.parts), 'unsafe package member'
        assert (app / name).is_file(), 'missing package member: ' + name
    manifest = json.loads((app / 'manifest.json').read_text())
    assert manifest['id'] == record['id'] and manifest['version'] == record['version'], 'stale package version'
    assert manifest['entry'] in names and 'manifest.json' in names and 'icon.raw' in names
    assert len((app / 'icon.raw').read_bytes()) == 128
    for name in names:
        if name.endswith('.lua'):
            for dependency in re.findall(r"dofile\(['\"]([^'\"]+)['\"]\)", (app / name).read_text()):
                assert dependency in names, 'unpackaged Lua dependency: ' + dependency
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    catalog = json.loads((ROOT / 'apps/catalog.json').read_text())
    assert len(catalog['apps']) == len({a['id'] for a in catalog['apps']})
    rows = []
    for app_id in IDS:
        record = next(a for a in catalog['apps'] if a['id'] == app_id)
        app = ROOT / 'apps' / app_id
        manifest = members(record, app)
        # Semantic RED controls: missing dependencies and stale versions fail closed.
        for bad in [dict(record, files=[n for n in record['files'] if n != manifest['entry']]),
                    dict(record, version='0.0.0')]:
            try:
                members(bad, app)
            except AssertionError:
                pass
            else:
                raise AssertionError('negative package control was accepted')
        hashes = {name: hashlib.sha256((app / name).read_bytes()).hexdigest() for name in record['files']}
        archive = args.output / (app_id + '-' + record['version'] + '.zip')
        prefix = '.crosssmudge/applications/' + app_id + '/'
        with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as zipped:
            for name in record['files']:
                zipped.write(app / name, prefix + name)
        with zipfile.ZipFile(archive) as zipped:
            assert zipped.testzip() is None
            assert set(zipped.namelist()) == {prefix + n for n in hashes}
            for name, digest in hashes.items():
                assert hashlib.sha256(zipped.read(prefix + name)).hexdigest() == digest
        nonmembers = sorted(str(p.relative_to(app)) for p in app.rglob('*')
                            if p.is_file() and str(p.relative_to(app)) not in hashes)
        assert all(n.endswith('.md') for n in nonmembers), ('unlisted runtime member', app_id, nonmembers)
        rows.append(dict(id=app_id, version=record['version'], members=hashes,
                         source_only_documentation=nonmembers,
                         archive=archive.name, sha256=hashlib.sha256(archive.read_bytes()).hexdigest()))
    (args.output / 'packages.json').write_text(json.dumps(rows, indent=2) + '\n')
    assert len(rows) == len(IDS)
    print('PASS: %d complete packages, imports/icons/version checks, negative controls and ZIP readback' % len(rows))


if __name__ == '__main__':
    main()
