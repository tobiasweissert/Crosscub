"""Original upright Snake icon, encoded with the production icon converter."""
from pathlib import Path
import importlib.util
from PIL import Image, ImageDraw, ImageChops
ROOT=Path(__file__).resolve().parents[2]
image=Image.new('1',(32,32),1);draw=ImageDraw.Draw(image)
points=[(3,24),(7,24),(11,24),(15,24),(19,24),(19,20),(19,16),(15,16),(11,16),(7,16),(7,12),(7,8),(11,8),(15,8),(19,8),(23,8)]
for x,y in points:draw.rounded_rectangle((x,y,x+3,y+3),radius=1,fill=0)
draw.ellipse((25,1,30,6),outline=0,width=1)
master=Path(__file__).parent/'icon.png';image.save(master)
spec=importlib.util.spec_from_file_location('convert_icon',ROOT/'scripts/convert_icon.py')
mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
raw=mod.image_to_packed_bytes(mod.load_image_for_display(str(master)))
assert len(raw)==128
assert ImageChops.difference(mod.raw_bytes_to_image(raw).convert('L'),image.convert('L')).getbbox() is None
(ROOT/'apps/snake/icon.raw').write_bytes(raw)
print('PASS original 32x32 icon, production pre-rotation encoder, exact upright pixel roundtrip')
