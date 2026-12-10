-- Exercise actual font glyph bytes through the production bitmap raster loop.
local F=dofile('font.lua')
assert(F.width('100','score')>F.width('0','score'))
local lines=F.wrap('Swipe to start and steer. Tap to pause.','body',312)
assert(#lines==2)
for _,line in ipairs(lines)do assert(F.width(line,'body')<=312)end
smudge.clear();F.draw('0123456789',20,20,'score','left',false);capture('font-solid.pgm')
smudge.clear();F.draw('0123456789',20,20,'score','left',true);capture('font-muted.pgm')
local original=smudge.read_file
smudge.read_file=function()return 'truncated' end
local fresh=dofile('font.lua')
assert(not pcall(fresh.draw,'Snake',100,20,'title','center',false),'Truncated glyph assets must be rejected')
smudge.read_file=original
print('PASS font widths, wrapping and truncated-asset rejection; raster contrast checked by Python')
