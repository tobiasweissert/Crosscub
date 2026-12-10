#!/usr/bin/env python3
"""Reproducible Clock candidate packaging + real-renderer callback verification.
No firmware build, remote publication, or physical-device claims.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import zipfile

ROOT=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
APP=ROOT/'apps/stacked-clock'
DEFAULT=Path('/root/.hermes-radxa-bot/cache/scratch/stacked-clock/verified')
RUNNER=Path('/root/.hermes-radxa-bot/cache/scratch/weather-redesign/real-tooling/capture-runner')
sha=lambda data:hashlib.sha256(data).hexdigest()

def main():
    p=argparse.ArgumentParser();p.add_argument('--runner',type=Path,default=RUNNER);p.add_argument('--output',type=Path,default=DEFAULT);a=p.parse_args()
    out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
    manifest=json.loads((APP/'manifest.json').read_text())
    assert manifest['id']=='stacked-clock' and manifest['entry']=='main.lua' and manifest['prevent_sleep'] is True
    icon=(APP/'icon.raw')
    assert icon.is_file() and len(icon.read_bytes())==128, 'New Clock requires a valid 32x32 icon'
    assert len(set(icon.read_bytes()))>2,'Blank or trivial icon'
    catalog=json.loads((ROOT/'apps/catalog.json').read_text())
    records=[x for x in catalog['apps'] if x['id']==manifest['id']]
    assert len(records)==1,'Clock must have exactly one source catalog entry'
    record=records[0]
    assert all(record[k]==manifest[k] for k in ['id','name','version','author','description','min_api'])
    files=sorted(p.name for p in APP.iterdir() if p.is_file())
    assert sorted(record['files'])==files,'Catalog must include every runtime member, font and license'
    inputs={name:sha((APP/name).read_bytes()) for name in files}
    provenance=json.loads((APP/'FONT-SOURCE.json').read_text())
    for filename,cut in provenance['cuts'].items():
        assert cut['sha256']==inputs[filename]
        assert cut['bytes']==(APP/filename).stat().st_size
    archive=out/'Crosscub - Clock.zip'
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        for name in files:z.writestr('.crosssmudge/applications/stacked-clock/'+name,(APP/name).read_bytes())
        z.writestr('Install Clock.txt',(APP/'README.md').read_text())
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        for name in files:assert sha(z.read('.crosssmudge/applications/stacked-clock/'+name))==inputs[name]
    # Always exercise extracted bytes, not just the source tree.
    extracted=out/'extracted'
    if extracted.exists():shutil.rmtree(extracted)
    with zipfile.ZipFile(archive) as z:z.extractall(extracted)
    packaged=extracted/'.crosssmudge/applications/stacked-clock'
    runner=a.runner.resolve();assert runner.is_file(), 'Supply production-profile capture runner'
    results=[]
    for cap in [225280,2097152]:
        for w,h in [(480,800),(800,480)]:
            work=out/f'vm-{cap}-{w}x{h}'
            if work.exists():shutil.rmtree(work)
            shutil.copytree(packaged,work)
            shutil.copyfile(HERE/'runtime.lua',work/'runtime.lua')
            r=subprocess.run([str(runner),'runtime.lua',str(cap),str(w),str(h)],cwd=work,capture_output=True,text=True,timeout=120)
            (work/'result.log').write_text(r.stdout+r.stderr)
            result={'cap':cap,'width':w,'height':h,'returncode':r.returncode,'stdout':r.stdout,'stderr':r.stderr}
            results.append(result)
            (out/'results.json').write_text(json.dumps({'kind':'production renderer bodies and shipped bitmap assets; controlled clock/storage/lifecycle adapters, NOT full SDL or physical-device qualification','inputs':inputs,'runner':str(runner),'runner_sha256':sha(runner.read_bytes()),'runtime_test_sha256':sha((HERE/'runtime.lua').read_bytes()),'archive_sha256':sha(archive.read_bytes()),'results':results},indent=2)+'\n')
            print(cap,f'{w}x{h}',r.returncode,r.stdout,r.stderr,flush=True)
    assert all(r['returncode']==0 for r in results), 'Clock verification failed; inspect results.json'
    assert inputs=={name:sha((APP/name).read_bytes()) for name in files},'Source changed during qualification'
    print('PASS: extracted SD overlay; all runtime/font/license/catalog members and four VM/orientation runs')
    print(archive)
if __name__=='__main__':main()
