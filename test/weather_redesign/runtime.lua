-- Production renderer/font calls are retained; spy only validates and records labels.
assert(math.maxinteger==2147483647 and not io and not package and not debug)
assert(utf8 and utf8.char(0xFC)=='ü','Weather network manifest must open native UTF-8')
local W,H=smudge.get_bounds()
local original=dofile;local U
function dofile(name)local v=original(name);if name=='ui.lua'then U=v end;return v end
local labels={};local paints={}
local nativeText=smudge.text
smudge.text=function(x,y,s,f,style,align,...)
 local width=smudge.text_width(s,f,style);local left=align=='center'and x-width//2 or align=='right'and x-width or x
 assert(left>=0 and left+width<=W,'text x bounds: '..s)
 assert(y>=0 and y+smudge.line_height(f)<=H,'text y bounds: '..s)
 labels[#labels+1]=s;paints[#paints+1]={s,y}
 return nativeText(x,y,s,f,style,align,...)
end
local bitmap=smudge.bitmap
smudge.bitmap=function(x,y,w,h,...)assert(x>=0 and y>=0 and x+w<=W and y+h<=H,'bitmap bounds');return bitmap(x,y,w,h,...)end
local function has(s)for _,v in ipairs(labels)do if v:find(s,1,true)then return true end end;return false end
local function paint()labels={};paints={};on_draw()end
local function button(label)for _,b in ipairs(U.buttons)do if b[6]==label then return b end end;error('missing button '..label)end
local function tap(label)local b=button(label);on_tap(b[1]+b[3]//2,b[2]+b[4]//2)end
local request,id,cancelled,exit=nil,0,false,false
smudge.exit=function()exit=true end
smudge.has_feature=function()return false end
smudge.http_request=function(q)id=id+1;request=q;return id end
smudge.http_cancel=function(n)assert(n==id);cancelled=true end
local nativeState,nativeValue='pending',''
smudge.text_entry_request=function()return 71 end
smudge.text_entry_poll=function()return nativeState,nativeValue end
smudge.text_entry_cancel=function()nativeState='cancelled'end
local raw=assert(smudge.read_file('synthetic.csv',3801))
local M=dofile('model.lua');assert(M.forecast(raw),'synthetic parser fixture')
dofile('main.lua');on_init();paint();assert(has('NO FORECAST'));button('Refresh')
tap('Refresh');on_update();paint();assert(has('HTTPS unavailable'))
smudge.has_feature=function(f)return f=='https_async'end
tap('Refresh');on_update();paint();assert(has('Loading'));button('Cancel');tap('Cancel');paint();assert(cancelled and has('Cancelled'))
on_http{id=id,status=200,body=raw};paint();assert(has('NO FORECAST'),'stale response accepted')
tap('Refresh');on_update();on_http{id=id,status=200,body=raw};paint();assert(has('Light rain')and has('Updated 12:30')and has('Next 12 hours'))
capture('overview-shapes.pgm')
tap('Details');assert(#U.buttons==0,'stale hit map after transition');paint();assert(has('Overview'))
for _,s in ipairs({'12:00','15:00','18:00','21:00','00:00','11-25','11-26','11-27','11-28'})do assert(has(s),'forecast item omitted: '..s)end
capture('details-shapes.pgm')
-- Hardware focus remains visible via U.button/actions rings, no touch-only views.
on_button('right',true);paint();assert(U.focus==1);on_button('right',true);paint();assert(U.focus==2)
on_button('right',true);paint();assert(U.focus==3);on_button('confirm',true);paint();assert(has('Next 12 hours'))
on_swipe('left');assert(#U.buttons==0);on_tap(20,H-40);paint();assert(has('Overview'))
-- Error paths retain cached forecast and attribution, and Back cancels work.
tap('Refresh');on_update();on_http{id=id,status=500};paint();assert(has('Fetch failed')and has('Light rain')and has('Open-Meteo'))
tap('Refresh');on_update();on_http{id=id,status=200,body='invalid'};paint();assert(has('Invalid forecast; previous data kept')and has('Light rain'))
tap('Refresh');on_update();on_http{id=id,status=0,error='time_untrusted'};paint();assert(has('Trust verified UTC'))
tap('Refresh');on_update();on_button('back',true);paint();assert(has('Cancelled')and not exit)
-- Native keyboard done/cancel use the unmodified, concurrently-owned UI/editor.
tap('Location');paint();assert(U.editor);on_button('back',true);paint();assert(not U.editor and not exit)
nativeState='pending';tap('Location');paint();nativeState,nativeValue='done','Basel';paint();on_update();assert(request.url:find('name=Basel',1,true));on_http{id=id,status=200,body='{"results":[{"name":"Basel","latitude":47.5,"longitude":7.6,"country_code":"CH"}]}'};paint();button('Basel, CH');on_button('back',true);paint();assert(has('Light rain'))
-- Journal reload and repeated lazy font cut changes, including negative extremes.
on_exit();U=nil;on_init=nil;on_draw=nil;on_update=nil;on_http=nil;on_button=nil;on_tap=nil;on_swipe=nil;on_exit=nil;collectgarbage('collect')
dofile('main.lua');on_init();paint();assert(has('Cached:')and has('Light rain'))
local N=dofile('numeric_sans.lua')
for _,s in ipairs({'-100','70','0'})do N.draw(s,24,90,300,180);N.draw(s,24,300,170,48,true)end
for _,code in ipairs({0,1,2,3,45,48,51,61,65,71,77,80,85,95,99})do dofile('weather_icons.lua').draw(code,20,90,110)end
for i=1,12 do on_swipe('left');paint()end
on_exit();print('PASS Weather controller/parser/cache, five hourly/four daily, focus/touch, search/cancel, error/stale, glyphs/icons and repeated reflow')
