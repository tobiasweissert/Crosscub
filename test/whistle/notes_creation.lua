-- Production controller + graphics + journal; controlled native input/HAL fixtures.
local files={['note1.md']='Keep imported note.', ['note-2-a.dat']='damaged journal'}
local writes=0;local fail=false;local result,value='pending','';local request=0
local width,height=480,800
smudge={get_device=function()return 'sticky'end,get_bounds=function()return width,height end,
 get_memory=function()return {lua_max_kb=2048}end,get_orientation=function()return 0 end,
 set_orientation=function()end,request_update=function()end,clear=function()end,rect=function()end,
 rounded_rect=function()end,bitmap=function()end,log=function()end,exit=function()end,
 file_exists=function(p)return files[p]~=nil end,
 read_file=function(p,n)if p:match('^art/')then return read_asset(p,n)end;return files[p]and files[p]:sub(1,n)end,
 write_file=function(p,s)writes=writes+1;if fail then files[p]=s:sub(1,9);return false end;files[p]=s;return true end,
 text_entry_request=function(title,text,limit,mode)assert(title=='New note' and text=='' and limit==3072 and mode=='text');request=request+1;return request end,
 text_entry_poll=function(id)assert(id==request);return result,value end,text_entry_cancel=function()end,
 dictation_start=function()return true end,dictation_cancel=function()end,dictation_stop=function()end,
 dictation_poll=function()return 'ready','Dictated new note.',''end}
local function open()local a=dofile('main.lua');on_init();on_draw();return a end
local function tap(a,action,value_)
 on_draw();for _,b in ipairs(a.hits())do if b.action==action and (value_==nil or b.value==value_)then on_touch(b.box.x+2,b.box.y+2,'tap');return end end
 error('Unreachable action: '..action)
end
local a=open();tap(a,'new');assert(select(3,a.state())=='create');tap(a,'create_method',1)
assert(request==1 and writes==0,'keyboard request must not allocate a journal')
result='done';value='Keyboard new note.';on_update();assert(select(3,a.state())=='create_review')
on_button('confirm',true);assert(writes==0,'unpainted review cannot save')
on_draw();on_button('confirm',true);assert(select(3,a.state())=='note' and select(4,a.state())==3)
assert(select(1,a.state())==value and writes==1);on_exit();assert(writes==1)
a=open();on_button('down',true);on_button('down',true);on_button('confirm',true)
assert(select(1,a.state())=='Keyboard new note.','journal must reload');on_exit()
a=open();tap(a,'new');tap(a,'create_method',1);result='cancelled';on_update();assert(select(3,a.state())=='library' and writes==1)
a=open();tap(a,'new');tap(a,'create_method',1);result='done';value='';on_update();assert(select(3,a.state())=='create' and writes==1);on_button('back',true)
for _,invalid in ipairs({string.rep('x',3073),string.rep('x\n',98),'a\0b'})do
 tap(a,'new');tap(a,'create_method',1);value=invalid;on_update();assert(writes==1);on_button('back',true)
end
tap(a,'new');tap(a,'create_method',2);on_button('confirm',true);on_update();on_draw()
on_button('confirm',true);assert(select(3,a.state())=='create_review' and writes==1)
on_draw();fail=true;on_button('confirm',true);assert(select(3,a.state())=='create_review')
fail=false;on_button('confirm',true);assert(select(4,a.state())==4 and select(1,a.state())=='Dictated new note.');on_exit()
assert(files['note1.md']=='Keep imported note.' and files['note-2-a.dat']=='damaged journal')
a=open();tap(a,'new');tap(a,'create_method',2);on_button('confirm',true);on_update();on_draw();on_button('back',true);assert(not files['note-5-a.dat'])
smudge.dictation_start=nil;tap(a,'new');tap(a,'create_method',2);on_button('confirm',true);assert(select(3,a.state())=='create');on_button('back',true)
-- A new import appearing during review must not be replaced.
tap(a,'new');tap(a,'create_method',1);value='Unsaved draft';on_update();on_draw()
files['note5.md']='Arrived during review';on_button('confirm',true)
assert(select(3,a.state())=='create_review' and not files['note-5-a.dat'])
on_button('back',true);assert(files['note5.md']=='Arrived during review')
for i=6,8 do files['note'..i..'.md']=''end
tap(a,'new');assert(select(3,a.state())=='library','full library must not open creation');assert(not files['note-5-a.dat'])
for _,dims in ipairs({{480,800},{800,480}})do width,height=dims[1],dims[2];on_draw();for _,hit in ipairs(a.hits())do local b=hit.box;assert(b.x>=0 and b.y>=0 and b.x+b.w<=width and b.y+b.h<=height)end end
print('PASS Notes NEW keyboard/dictation review/save/reload/cancel/invalid/full/failure/import preservation')
