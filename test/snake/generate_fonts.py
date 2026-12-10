"""Generate Snake UI glyph assets, not screenshots, from licensed Inter."""
import argparse
import hashlib
import json
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

parser=argparse.ArgumentParser()
parser.add_argument('--font',type=Path,required=True)
parser.add_argument('--license',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
a=parser.parse_args();a.output.mkdir(parents=True,exist_ok=True)
rows=['-- Snake Paper glyph metrics; Inter-derived masks, SIL OFL 1.1.','return {']
for name,size,weight in [('title',36,800),('score',28,800),('body',22,400),('small',18,400)]:
    f=ImageFont.truetype(str(a.font),size);f.set_variation_by_axes([32,weight])
    data=bytearray();glyphs=[]
    for code in range(32,127):
        char=chr(code);x0,y0,x1,y1=map(int,f.getbbox(char,anchor='ls'));w=max(1,x1-x0);h=max(1,y1-y0)
        image=Image.new('1',(w,h),1)
        ImageDraw.Draw(image).text((-x0,-y0),char,font=f,fill=0,anchor='ls')
        raw=image.tobytes()
        glyphs.append('[%d]={%d,%d,%d,%d,%d,%d,%d}'%(code,w,h,x0,y0,round(f.getlength(char)),len(data)+1,len(raw)))
        data.extend(raw)
    filename='font-'+name+'.bin';(a.output/filename).write_bytes(data)
    rows.append('%s={file="%s",bytes=%d,ascent=%d,glyphs={%s}},'%(name,filename,len(data),f.getmetrics()[0],','.join(glyphs)))
rows.append('}');(a.output/'font_metrics.lua').write_text('\n'.join(rows)+'\n')
(a.output/'OFL-Inter.txt').write_bytes(a.license.read_bytes())
(a.output/'FONT-SOURCE.json').write_text(json.dumps({'name':'Snake Paper','source':'https://github.com/rsms/inter','source_sha256':hashlib.sha256(a.font.read_bytes()).hexdigest(),'license':'OFL-Inter.txt','generator':'test/snake/generate_fonts.py','format':'MSB-first, row-major, 0=ink 1=paper; generated glyph masks, not screenshot assets','cuts':{'title':[36,800],'score':[28,800],'body':[22,400],'small':[18,400]}},indent=2)+'\n')
print('Generated',[(p.name,p.stat().st_size)for p in a.output.glob('font*')])
