-- Actual Notes controller, shipped glyph metrics and hit handlers; controlled worker snapshots.
local native=dofile
local w,h=480,800
local state,n,err,busy='error',0,'Whistle model missing or corrupt.',false
local downloads,cancels,checks,recordings=0,0,0,0
smudge={get_device=function()return 'sticky'end,get_bounds=function()return w,h end,
 get_orientation=function()return 0 end,set_orientation=function()end,
 request_update=function()end,clear=function()end,rect=function()end,rounded_rect=function()end,bitmap=function()end,
 read_file=function(path,cap)if path=='note1.md'then return 'Original.'end;return read_asset(path,cap)end,
 dictation_start=function()recordings=recordings+1;return true end,dictation_cancel=function()end,
 whistle_model_check=function()checks=checks+1;return true end,
 whistle_model_download=function()downloads=downloads+1;state='downloading';busy=true;return true end,
 whistle_model_cancel=function()cancels=cancels+1;state='cancelled';busy=false end,
 whistle_model_poll=function()return state,n,14515887,err,busy end}
function dofile(path)
 if path=='storage.lua'then return {scope=function()end,load=function()end,save=function()return true end}end
 return native(path)
end
local a=dofile('sticky_enhanced.lua');on_init()
local function tap(action,value)
 on_draw()
 for _,item in ipairs(a.hits())do local b=item.box
  assert(b.x>=0 and b.y>=0 and b.x+b.w<=w and b.y+b.h<=h and b.h>=44,'clipped/short control')
  if item.action==action and (value==nil or item.value==value)then on_touch(b.x+b.w//2,b.y+b.h//2,'tap');return end
 end;error('missing touch target '..action)
end
tap('library',1);tap('menu');tap('option',10);tap('model_setup');on_update();tap('model_download');assert(downloads==1 and recordings==0)
n=7000000;on_update();on_draw();w,h=800,480;on_draw();tap('model_cancel');assert(cancels==1 and recordings==0)
state='error';err='SD full. Free at least 15 MB, then retry.';on_update();tap('model_download');assert(downloads==2)
state='ready';busy=false;n=14515887;on_update();on_draw();assert(recordings==0)
tap('model_back');on_draw()
smudge.whistle_model_check=nil;smudge.whistle_model_download=nil;smudge.whistle_model_poll=nil
 tap('model_setup');on_draw();assert(downloads==2);tap('model_back');on_exit()
print('PASS actual Notes model setup/download/cancel/retry/ready/no-auto-mic/old-firmware and portrait+landscape geometry')
