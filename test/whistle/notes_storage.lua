-- Actual controller, glyph module and two-slot storage; in-memory HAL files.
local files={['note1.md']='Original import.'};local fail=false;local writes=0
local state,text='ready','First dictated sentence.'
smudge={get_device=function()return 'sticky'end,get_bounds=function()return 480,800 end,
 get_memory=function()return {lua_max_kb=2048}end,
 get_orientation=function()return 0 end,set_orientation=function()end,request_update=function()end,
 clear=function()end,rect=function()end,rounded_rect=function()end,bitmap=function()end,log=function()end,
 read_file=function(p,n)if p:match('^art/')then return read_asset(p,n)end;return files[p]and files[p]:sub(1,n)end,
 write_file=function(p,s)assert(p:match('^note%-%d%-%a.dat$'),'unexpected write');if fail then return false end;files[p]=s;writes=writes+1;return true end,
 dictation_start=function()return true end,dictation_stop=function()end,dictation_cancel=function()end,
 dictation_poll=function()return state,text,''end}
local function open()local a=dofile('main.lua');on_init();on_button('confirm',true);return a end
local function dictate()
 on_button('back',true);for i=1,9 do on_button('down',true)end
 on_button('confirm',true);on_button('confirm',true);on_update();on_draw()
end
local a=open();dictate();assert(select(1,a.state())=='Original import.');on_button('confirm',true)
assert(select(1,a.state())=='Original import.\nFirst dictated sentence.');on_exit()
assert(files['note1.md']=='Original import.');assert(writes==1)
a=open();local preserved=select(1,a.state());assert(preserved=='Original import.\nFirst dictated sentence.')
dictate();on_button('back',true);on_exit();assert(writes==1,'cancel must not append or rewrite')
a=open();text=string.rep('x',3072);dictate();on_button('confirm',true)
assert(select(1,a.state())==preserved);assert(select(3,a.state())=='voice');on_button('back',true);on_exit();assert(writes==1)
a=open();text='Second sentence.';dictate();on_button('confirm',true)
fail=true;on_button('back',true);for i=1,6 do on_button('down',true)end;on_button('confirm',true)
assert(select(3,a.state())=='menu','failed save must remain retryable');assert(writes==1)
fail=false;on_button('confirm',true);assert(select(3,a.state())=='library');on_exit();assert(writes==2)
a=open();assert(select(1,a.state())==preserved..'\nSecond sentence.');on_exit()
assert(files['note1.md']=='Original import.')
for i=2,8 do assert(not files['note-'..i..'-a.dat']and not files['note-'..i..'-b.dat'])end
print('Notes actual journal append/reload/cancel/overflow/save-failure/source preservation: PASS')
