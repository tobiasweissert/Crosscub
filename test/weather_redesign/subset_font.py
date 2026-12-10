#!/usr/bin/env python3
"""Subset frozen Numeric Sans to Weather's exact numeric repertoire; no resampling."""
from pathlib import Path
import re,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
SRC=ROOT/'apps/pomodoro'
DST=ROOT/'apps/weather'
def main():
 text=(SRC/'numeric_sans_metrics.lua').read_text()
 cuts=list(re.finditer(r'\[(\d+)\]=\{bytes=(\d+),glyphs=\{',text));out=[];provenance={}
 for i,m in enumerate(cuts):
  height=int(m[1]);end=cuts[i+1].start() if i+1<len(cuts) else len(text)
  raw=(SRC/f'numeric_sans_{height}.bin').read_bytes();data=bytearray();glyphs=[]
  for g in re.finditer(r'\["(.)"\]=\{([^}]+)\}',text[m.end():end]):
   char=g[1]
   if char not in '0123456789-':continue
   fields=list(map(int,g[2].split(',')));offset,length=fields[5:];fields[5]=len(data)+1
   data.extend(raw[offset-1:offset-1+length]);glyphs.append(f'[{json.dumps(char)}]={{'+','.join(map(str,fields))+'}')
  dest=DST/f'numeric_sans_{height}.bin';dest.write_bytes(data)
  provenance[dest.name]={'source_sha256':hashlib.sha256(raw).hexdigest(),'weather_sha256':hashlib.sha256(data).hexdigest(),'bytes':len(data)}
  out.append(f'[{height}]={{bytes={len(data)},glyphs={{'+','.join(glyphs)+'}}')
 (DST/'numeric_sans_metrics.lua').write_text('-- Weather numeric-only subset of Crosscub Numeric Sans v1; SIL OFL 1.1.\nreturn {'+','.join(out)+'}\n')
 (DST/'weather_font_SOURCE.json').write_text(json.dumps({'derivative':'Weather numeric subset; unchanged genuine Liberation Sans Bold glyph masks','repertoire':'0123456789-','generator':'test/weather_redesign/subset_font.py','upstream':'Crosscub Numeric Sans v1; full source and OFL notices in numeric_sans_SOURCE.txt and numeric_sans_OFL.txt','cuts':provenance},indent=2)+'\n')
if __name__=='__main__':main()
