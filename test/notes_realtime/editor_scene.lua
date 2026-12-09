local F=dofile('graphics.lua');F.init()
local N=dofile('core.lua');local Editor=dofile('dictation_editor.lua')
local w,h=smudge.get_bounds()
geometry()
local sample='Weekend plans\nTake a walk by the lake.\nWrite down a few ideas.\nPick up bread on the way home.'
local saves,closed=0,0
local e=Editor(sample,function()saves=saves+1;return false end,N.validate,{close=function()closed=closed+1 end})
local function draw()e.draw('Note 1',F)end
local function key(action)
 for _,k in ipairs(e.hits)do if k.action==action then return k end end
 error('missing visible control '..action)
end
local function tap(action)
 local k=key(action);e.touch(k.x+k.w//2,k.y+k.h//2);draw()
end
draw()
for _,k in ipairs(e.hits)do assert(k.h>=44,'keyboard touch target below 44px: '..k.h)end
for _,a in ipairs({'left','up','down','right','select','cursor','undo','redo','save','back','start'})do
 local k=key(a);assert(k.x>=0 and k.y>=0 and k.x+k.w<=w and k.y+k.h<=h,'control outside viewport '..a)
 assert(k.h>=44 and k.w>=44,'accessible target '..a)
end
assert(key('up').y>h//3,'navigation belongs below text viewport')
assert(key('undo').disabled and key('redo').disabled,'empty history must be disabled')
e.touch(16,60);assert(closed==0,'invisible native header Back must not remain active')
-- Real production render observation -> real Lua/native touch -> real native key hit.
e.cursor=15;draw();local x,y,lh=caret();e.cursor=16;draw()
e.touch(x,y+lh//2);assert(e.cursor==15,'tap must place global LF cursor')
draw();local insert
for _,k in ipairs(e.hits)do if k.output=='x' and k.action=='insert' then insert=k end end
assert(insert);e.touch(insert.x+insert.w//2,insert.y+insert.h//2)
assert(e.value==sample:sub(1,14)..'x'..sample:sub(15),'typed key inserts at tapped location, not end')
draw();assert(e.positionLabel=='Line 2, col 2',e.positionLabel) -- x starts the second logical line
capture(os.getenv('NOTES_CAPTURE_DIR')..'/activity-editor-'..w..'.pgm')
tap('undo');assert(e.value==sample and saves==0)
if w==480 then e.selection=15;e.cursor=37;draw();capture(os.getenv('NOTES_CAPTURE_DIR')..'/activity-selection-480.pgm');e.selection=nil;draw()end
tap('redo');assert(e.value==sample:sub(1,14)..'x'..sample:sub(15))
e.history('undo');e.insert('Q');draw();assert(key('redo').disabled,'new edit invalidates redo')
e.cursor=2;e.toggleSelection();e.move('right');e.insert('é');local replaced=e.value
e.history('undo');assert(e.selection==2 and e.cursor==3,'undo restores selection anchor')
e.history('redo');assert(e.value==replaced)
e.back();assert(closed==0 and e.leaving,'Back must not silently discard unsaved edits')
e.back();assert(closed==0,'queued Back must not approve an unpainted discard warning')
draw();e.back();assert(closed==1 and saves==0)
smudge.notes_dictation_start=function()return true end
smudge.notes_dictation_cancel=function()end
e=Editor('',function()return false end,N.validate);e.start();draw()
assert(e.modeLabel=='Connecting','do not claim Listening before the native worker reports it')
e.cancel()
-- Cursor-follow window and draw/hit geometry on wrapped/scrolled UTF-8 and empty LF rows.
for _,text in ipairs({'AVATAR Wi ü🙂\n\ntrailing\n',string.rep('a',3072),string.rep('kerning AV ü text ',120),'שלום abc עולם\nnext'})do
 e=Editor(text,function()return false end,N.validate)
 for _,p in ipairs({1,#text+1})do
  e.cursor=p;draw();local cx,cy,ch=caret()
  assert(cy>=(h>=600 and 90 or 80) and cy+ch<=e.hits.field_bottom,'caret outside text viewport')
  e.touch(cx,cy+ch//2);assert(e.cursor==p,'render/touch boundary mismatch '..p..' -> '..e.cursor)
 end
end
-- A collapsed Lam-Alef must retain its final logical edge for tap and insertion.
for _,text in ipairs({'لا','ab لا','لآ','ab لأ','بلإ'})do
 e=Editor(text,function()return false end,N.validate)
 draw();local cx,cy,ch=caret()
 e.touch(cx,cy+ch//2);assert(e.cursor==#text+1,'Lam-Alef end tap '..text..': '..e.cursor)
 draw();tap('insert') -- use the actual painted key, not direct draft mutation
 assert(e.value==text..'1','Lam-Alef tap must append through the native key hit')
end
local rows=string.rep('ü\n',96)..'tail'
e=Editor(rows,function()return false end,N.validate)
for _=1,100 do e.move('up')end
e.move('left');assert(e.cursor==1,'97-line Notes arrow navigation must reach the beginning')
for _=1,100 do e.move('down')end
for _=1,#'tail' do e.move('right')end
assert(e.cursor==#rows+1,'97-line Notes arrow navigation must reach the end')
-- Older firmware lacks the opt-in profile metadata; keep its original 144px toolbar geometry.
local currentNative=smudge.keyboard_snapshot
smudge.keyboard_snapshot=function(...)
 local args=table.pack(...);args[14]=false;local result=currentNative(table.unpack(args,1,args.n))
 if type(result)=='table' then result.field_bottom=nil;result.keyboard_top=nil end;return result
end
local older=Editor('Older firmware',function()return false end,N.validate)
older.draw('Note 1',F);assert(#older.hits>0)
smudge.keyboard_snapshot=currentNative
-- Actual installed controller creation and journal/readback through isolated filesystem HAL.
local files={};local assetRead=smudge.read_file;local native=smudge.keyboard_snapshot
local shown,painted='',{}
smudge.keyboard_snapshot=function(title,value,...)
 shown=value;local result=native(title,value,...);if type(result)=='table' then painted=result end;return result
end
smudge.read_file=function(path,n)if path:match('^art/')then return assetRead(path,n)end;return files[path] and files[path]:sub(1,n)end
smudge.file_exists=function(path)return files[path]~=nil end
local writes=0;local fail=false
smudge.write_file=function(path,text)writes=writes+1;files[path]=fail and text:sub(1,9) or text;return not fail end
smudge.clear=function()smudge.rect(0,0,w,h,true,false)end
smudge.get_orientation=function()return 0 end
smudge.set_orientation=function()end
smudge.exit=function()end
smudge.log=function()end
local centers={};local actualDofile=dofile
dofile=function(path)
 local module=actualDofile(path)
 if path=='graphics.lua' then local center=module.center
  module.center=function(text,box,...)centers[#centers+1]={text=text,box=box};return center(text,box,...)end
 end
 return module
end
local app=dofile('sticky_enhanced.lua');on_init();on_draw()
local function apphit(action,value)
 for _,v in ipairs(app.hits())do if v.action==action and v.value==value then local b=v.box;centers={};on_touch(b.x+b.w//2,b.y+b.h//2,'tap');on_draw();return end end
 error('missing app action '..action)
end
local function editorhit(action,output)
 for _,v in ipairs(painted)do if v.action==action and (not output or v.output==output)then on_touch(v.x+v.w//2,v.y+v.h//2,'tap');on_draw();return end end
 error('missing editor action '..action)
end
apphit('new');apphit('create_method',1)
local _,_,screen=app.state();assert(screen=='edit' and shown=='' and writes==0,'New note must use redesigned editor without writing')
editorhit('insert','x');assert(shown=='x' and writes==0)
editorhit('back');local _,_,screen=app.state();assert(screen=='edit' and writes==0,'new draft needs explicit discard')
editorhit('back');local _,_,screen=app.state();assert(screen=='library' and writes==0,'cancel must not create phantom journal')
apphit('new');apphit('create_method',1);editorhit('insert','x')
fail=true;editorhit('save');local _,_,screen=app.state();assert(screen=='edit' and shown=='x','torn save must keep editable draft')
fail=false;editorhit('save');assert(app.state()=='x','retry must save and read back draft')
apphit('menu');apphit('option',8);editorhit('insert','x');editorhit('save');assert(app.state()=='xx','existing card uses same editor')
apphit('menu');apphit('option',8)
local cleanSave=false;for _,v in ipairs(painted)do if v.action=='save' then cleanSave=v.disabled end end
assert(cleanSave,'reopening a verified saved note must show Saved, not an unsaved draft')
editorhit('back');apphit('menu');apphit('option',10)
local refusal='Speech busy, invalid language, or insufficient memory'
smudge.dictation_start=function()return false,refusal end
local function noticeSeparate()
 local banner;for _,v in ipairs(centers)do if v.text==refusal then banner=v.box end end
 assert(banner,'actual refusal notice must remain visible')
 for _,v in ipairs(app.hits())do local b=v.box
  assert(b.x+b.w<=banner.x or b.x>=banner.x+banner.w or b.y+b.h<=banner.y or b.y>=banner.y+banner.h,'speech refusal notice overlaps active '..v.action)
 end
end
apphit('voice_language',1);noticeSeparate();apphit('menu');noticeSeparate()
if w==800 then capture(os.getenv('NOTES_CAPTURE_DIR')..'/activity-refusal-800.pgm')end
apphit('option',10)
smudge.whistle_model_check=function()return true end
smudge.whistle_model_download=function()return false end
smudge.whistle_model_poll=function()return 'missing',0,14515887,'',false end
smudge.whistle_model_cancel=function()end
apphit('model_setup');noticeSeparate()
on_exit()
print('PASS production editor controls, tap+typed insertion, UTF-8/scroll/LF, history, discard guard and new/existing journals '..w)
