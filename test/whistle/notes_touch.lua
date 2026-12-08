-- Real Notes controller + real glyph metrics/hit testing; instrumented draw calls,
-- not a device renderer or pixel screenshot.
local native=dofile
local w,h=480,800
local status,text='recording',''
local starts,stops,cancels=0,0,0
local saved
local glyphs=0
smudge={get_device=function()return 'sticky'end,get_bounds=function()return w,h end,
 get_orientation=function()return 0 end,set_orientation=function()end,
 request_update=function()end,clear=function()end,rect=function()end,rounded_rect=function()end,
 bitmap=function()glyphs=glyphs+1 end,
 read_file=function(path,cap)if path=='note1.md'then return 'Original.'end;return read_asset(path,cap)end,
 dictation_start=function(lang)starts=starts+1;assert(lang=='de');return true end,
 dictation_stop=function()stops=stops+1 end,dictation_cancel=function()cancels=cancels+1 end,
 dictation_poll=function()return status,text,''end}
function dofile(path)
 if path=='storage.lua'then return {scope=function()end,load=function()end,save=function(s)saved=s;return true end}end
 return native(path)
end
local a=dofile('sticky_enhanced.lua');on_init()
local function draw()
 on_draw()
 for _,hit in ipairs(a.hits())do local b=hit.box
  assert(b.x>=0 and b.y>=0 and b.x+b.w<=w and b.y+b.h<=h,'control clipped')
  if hit.action~='line'then assert(b.h>=44,'speech/menu control too short')end
 end
end
local function tap(action,value)
 draw();if action=='option' then
  for attempt=1,10 do
   local found=false;for _,item in ipairs(a.hits())do if item.action==action and item.value==value then found=true end end
   if found then break end
   on_button('down',true);draw()
  end
 end
 for _,item in ipairs(a.hits())do if item.action==action and (value==nil or item.value==value)then
  local b=item.box;on_touch(b.x+b.w//2,b.y+b.h//2,'tap');return
 end end;error('missing touch target '..action)
end
tap('library',1);tap('menu');tap('option',10);draw()
w,h=800,480;draw();tap('voice_language',2);on_update();draw();tap('voice_stop');assert(stops==1)
status='ready';text=string.rep('Long reviewed German text. ',70)..'FINAL SENTINEL';on_update()
on_touch(100,h-40,'tap');assert(select(1,a.state())=='Original.','stale STOP tap cannot approve review')
draw()
assert(select(1,a.state())=='Original.','review must preserve existing document')
for i=1,60 do tap('voice_page',1)end;draw();tap('voice_accept')
assert(select(1,a.state())=='Original.\n'..text);assert(glyphs>0)
tap('menu');tap('option',10);tap('voice_language',2)
on_update();tap('voice_cancel');assert(select(1,a.state())=='Original.\n'..text)
on_exit();assert(saved=='Original.\n'..text);assert(starts==2 and cancels>=2)
print('Notes real-font touch controls/review paging/append/cancel, portrait+landscape: PASS')
