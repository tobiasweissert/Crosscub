"""Verify shipped glyph bytes against independent Pillow/FreeType rendering."""
import argparse
import hashlib
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageChops
import re
p=argparse.ArgumentParser();p.add_argument('--font',type=Path,required=True);p.add_argument('--app',type=Path,required=True);a=p.parse_args()
source=(a.app/'font_metrics.lua').read_text()
count=0
for name,size,weight in [('title',36,800),('score',28,800),('body',22,400),('small',18,400)]:
    block=source.split(name+'={file=')[1].split('\n')[0]
    data=(a.app/('font-'+name+'.bin')).read_bytes()
    f=ImageFont.truetype(str(a.font),size);f.set_variation_by_axes([32,weight])
    seen=[]
    for match in re.finditer(r'\[(\d+)\]=\{(-?\d+),(-?\d+),(-?\d+),(-?\d+),(\d+),(\d+),(\d+)\}',block):
        code,w,h,x,y,advance,offset,length=map(int,match.groups());seen.append(code)
        assert 0<offset<=len(data) and offset+length-1<=len(data)
        assert length==((w+7)//8)*h
        decoded=Image.frombytes('1',(w,h),data[offset-1:offset-1+length])
        expected=Image.new('1',(w,h),1);ImageDraw.Draw(expected).text((-x,-y),chr(code),font=f,fill=0,anchor='ls')
        assert ImageChops.difference(decoded.convert('L'),expected.convert('L')).getbbox() is None,(name,code)
        assert advance==round(f.getlength(chr(code)))
        count+=1
    assert seen==list(range(32,127)),(name,len(seen))
print('PASS',count,'shipped glyph masks, bearings/advances, file ranges and ink polarity; FreeType oracle; source',hashlib.sha256(a.font.read_bytes()).hexdigest())
