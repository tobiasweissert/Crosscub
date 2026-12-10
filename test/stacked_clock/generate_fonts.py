#!/usr/bin/env python3
"""Generate licensed Stacked Sans bitmap cuts from pinned Inter variable source.
Usage: PYTHONPATH=<Pillow path> python3 generate_fonts.py --font <Inter[opsz,wght].ttf>
The renamed bitmap subset is OFL-licensed. 0=ink, 1=paper, MSB first.
"""
import argparse
import hashlib
import json
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT=Path(__file__).resolve().parents[2]
SOURCE_SHA='29160a80ff49ddcab2c97711247e08b1fab27a484a329ce8b813d820dc559031'
URL='https://raw.githubusercontent.com/google/fonts/main/ofl/inter/Inter%5Bopsz,wght%5D.ttf'

def main():
    p=argparse.ArgumentParser();p.add_argument('--font',type=Path,required=True);p.add_argument('--output',type=Path,default=ROOT/'apps/stacked-clock');a=p.parse_args()
    digest=hashlib.sha256(a.font.read_bytes()).hexdigest()
    assert digest==SOURCE_SHA, 'Font source hash mismatch'
    a.output.mkdir(parents=True,exist_ok=True)
    cuts={};provenance={}
    for name,points,weight,chars in [
        ('digits',280,900,'0123456789'),('digits_small',168,900,'0123456789'),
        ('date',34,800,'0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz :-'),
        ('date_small',20,800,'0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz :-')]:
        font=ImageFont.truetype(str(a.font),points);font.set_variation_by_axes([32,weight])
        origin=min(font.getbbox(c,anchor='ls')[1] for c in chars)
        bottom=max(font.getbbox(c,anchor='ls')[3] for c in chars)
        raw=bytearray();glyphs={}
        for c in chars:
            box=font.getbbox(c,anchor='ls');w=box[2]-box[0];h=box[3]-box[1]
            im=Image.new('L',(max(1,w),max(1,h)),255)
            ImageDraw.Draw(im).text((-box[0],-box[1]),c,font=font,fill=0,anchor='ls')
            # Keep genuine advance/bearing and baseline; pack without antialiasing.
            packed=bytearray()
            for y in range(h):
                for x in range(0,w,8):
                    byte=255
                    for bit in range(8):
                        if x+bit<w and im.getpixel((x+bit,y))<128:byte &= ~(1<<(7-bit))
                    packed.append(byte)
            glyphs[c]=[w,h,round(font.getlength(c)),box[0],box[1]-origin,len(raw)+1,len(packed)]
            raw.extend(packed)
        filename=f'{name}.bin';(a.output/filename).write_bytes(raw)
        cuts[name]={'file':filename,'bytes':len(raw),'height':bottom-origin,'glyphs':glyphs}
        provenance[filename]={'sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw),'points':points,'weight':weight,'optical_size':32}
    def lua(value):
        if isinstance(value,dict):return '{'+','.join('['+json.dumps(str(k))+']='+lua(v) for k,v in value.items())+'}'
        if isinstance(value,list):return '{'+','.join(map(lua,value))+'}'
        return json.dumps(value)
    (a.output/'font_metrics.lua').write_text('-- Stacked Sans: renamed Inter bitmap subset, SIL OFL 1.1.\nreturn '+lua(cuts)+'\n')
    (a.output/'FONT-SOURCE.json').write_text(json.dumps({'derivative':'Stacked Sans — monochrome subset, renamed from Inter','source_url':URL,'source_sha256':digest,'license':'OFL-Inter.txt','generator':'test/stacked_clock/generate_fonts.py','polarity':'MSB-first row-major, 0=ink, 1=paper','cuts':provenance},indent=2)+'\n')
    # The launcher icon uses the production pre-rotation encoder, not Lua bitmap packing.
    import importlib.util
    spec=importlib.util.spec_from_file_location('crosscub_icon',ROOT/'scripts/convert_icon.py')
    assert spec is not None and spec.loader is not None
    converter=importlib.util.module_from_spec(spec);spec.loader.exec_module(converter)
    icon=Image.new('L',(32,32),255);draw=ImageDraw.Draw(icon)
    tiny=ImageFont.truetype(str(a.font),16);tiny.set_variation_by_axes([32,900])
    draw.text((16,1),'14',font=tiny,fill=0,anchor='mt')
    draw.line((4,16,27,16),fill=0,width=1)
    draw.text((16,18),'49',font=tiny,fill=0,anchor='mt')
    master=a.output/'icon-master.png';icon.save(master)
    raw=converter.image_to_packed_bytes(converter.load_image_for_display(str(master)))
    assert len(raw)==128
    (a.output/'icon.raw').write_bytes(raw)
    assert converter.raw_bytes_to_image(raw).tobytes()==icon.point([0]*128+[255]*128).convert('1').tobytes()
    master.unlink()  # artwork is reproducible; only the encoded icon is installed
    print(json.dumps(provenance,indent=2))
if __name__=='__main__':main()
