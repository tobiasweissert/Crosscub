"""Create and verify a merge-copy SD app package without publishing."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args()
app=ROOT/'apps/snake';a.output.mkdir(parents=True,exist_ok=True)
files=sorted(x.name for x in app.iterdir() if x.is_file())
manifest=json.loads((app/'manifest.json').read_text())
assert manifest['id']=='snake' and manifest['entry']=='main.lua' and manifest['version']=='0.1.2'
required={'core.lua','main.lua','font.lua','font_metrics.lua','font-title.bin','font-score.bin','font-body.bin','font-small.bin','icon.raw','manifest.json','OFL-Inter.txt','FONT-SOURCE.json','README.md'}
assert set(files)==required,(files,required)
assert (app/'icon.raw').stat().st_size==128
entry={key:manifest[key]for key in ['id','name','version','author','description']};entry['files']=files
(a.output/'Snake – App Store Entry.json').write_text(json.dumps(entry,indent=2)+'\n')
install='Snake for Crosscub 0.1.2 — responsive steering SD app package\n\nMerge-copy the .crosssmudge folder onto the root of the reader SD card.\nThe resulting entry must be /.crosssmudge/applications/snake/main.lua.\nDo not delete or replace saved_data. Reopen Applications and choose Snake.\nSwipe to start and steer. Tap to pause/resume. Back exits.\n\nThis is a Lua app, not an HTML game or firmware image.\nNative VM/raster tests passed; physical reader timing/touch remain unverified.\nThis candidate has not been published to the App Store.\n'
archive=a.output/'Snake – Crosscub SD App.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED)as z:
    for name in files:z.write(app/name,'.crosssmudge/applications/snake/'+name)
    z.writestr('Snake – Installation.txt',install)
extract=a.output/'extracted'
assert not extract.exists(),'Use fresh output to preserve prior package verification'
with zipfile.ZipFile(archive)as z:
    assert z.testzip() is None
    assert len(z.namelist())==len(files)+1
    z.extractall(extract)
copy=extract/'.crosssmudge/applications/snake'
hashes={name:hashlib.sha256((app/name).read_bytes()).hexdigest()for name in files}
assert hashes=={name:hashlib.sha256((copy/name).read_bytes()).hexdigest()for name in files}
receipt={'archive':str(archive),'archive_sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'archive_bytes':archive.stat().st_size,'app_file_count':len(files),'runtime_members_sha256':hashes,'extracted_apps_root':str(copy.parent),'publication':'not authorized/not performed'}
(a.output/'package-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2))
