-- Production Notes/fonts/raster with controlled worker snapshots; NOT device/network capture.
local read=smudge.read_file
smudge.read_file=function(p,n)if p:match('^art/')then return read(p,n)end;if p=='note1.md'then return 'Weekend plans' end end
local state,bytes,error,busy='error',0,'Whistle model missing or corrupt. Download to repair (14.5 MB).',false
smudge.dictation_cancel=function()end
smudge.whistle_model_check=function()return true end
smudge.whistle_model_download=function()state='downloading';busy=true;error='';return true end
smudge.whistle_model_cancel=function()state='cancelled';busy=false;return true end
local wifi='connecting'
smudge.wifi_connect=function()return true end
smudge.wifi_poll=function()return wifi,wifi=='connecting','' end
smudge.wifi_cancel=function()end
smudge.whistle_model_poll=function()return state,bytes,14515887,error,busy end
local app=dofile('main.lua');on_init()
local function shot(name)on_update();on_draw();capture(name..'.pgm')end
local function tap(action,value)
 on_draw();for _,hit in ipairs(app.hits())do if hit.action==action and(value==nil or hit.value==value)then local b=hit.box;on_touch(b.x+b.w//2,b.y+b.h//2,'tap');return end end;error('missing '..action)
end
tap('library',1);tap('menu');tap('option',10);shot('offline-flow');tap('model_setup');shot('model-missing')
tap('model_download');shot('wifi-connecting');wifi='connected';on_update();bytes=7100000;shot('model-progress');tap('model_cancel');shot('model-cancelled')
state='error';error='SD full. Free at least 15 MB, then retry.';shot('model-error')
tap('model_download');on_update();state='verifying';bytes=14515887;shot('model-verifying')
state='ready';busy=false;shot('model-ready');tap('model_back')
smudge.whistle_model_check=nil;smudge.whistle_model_download=nil;smudge.whistle_model_poll=nil
 tap('model_setup');shot('model-old-firmware');on_exit()
print('PASS Notes model setup production rendered frames; controlled progress/error inputs, no microphone/network')
