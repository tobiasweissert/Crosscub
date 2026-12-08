local native=dofile
local files={['note1.md']='Keep original.'}
local started,stopped,cancelled=0,0,0
local status,transcript='recording',''
smudge={get_bounds=function()return 480,800 end,request_update=function()end,
 read_file=function(p)return files[p]end,get_orientation=function()return 0 end,
 set_orientation=function()end,dictation_start=function(lang)assert(lang=='en' or lang=='de');started=started+1;return true end,
 dictation_poll=function()return status,transcript,''end,
 dictation_stop=function()stopped=stopped+1 end,dictation_cancel=function()cancelled=cancelled+1 end}
local saved
function dofile(path)
 if path=='storage.lua' then return {scope=function()end,load=function()end,save=function(s)saved=s;return true end}end
 if path=='graphics.lua' then return {init=function()end}end
 return native(path)
end
local a=dofile('sticky_enhanced.lua');on_init();on_button('confirm',true)
assert(select(1,a.state())=='Keep original.')
on_button('back',true)
for i=1,9 do on_button('down',true)end
on_button('confirm',true);on_button('confirm',true)
assert(started==1,'menu must reach real speech start')
on_update();on_button('confirm',true);assert(stopped==1)
status='ready';transcript='Buy apples.';on_update()
assert(select(1,a.state())=='Keep original.','review cannot autoappend')
on_button('confirm',true)
assert(select(1,a.state())=='Keep original.','queued STOP/Confirm cannot append before review paint')
-- The real-font touch fixture covers painted acceptance separately.
on_exit();assert(saved=='Keep original.');assert(cancelled>0)
print('Notes actual menu -> record -> stop -> unpainted review consent fence: PASS')
