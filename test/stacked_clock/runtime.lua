-- Production int32/float32 Lua VM; clock and lifecycle adapters are controlled.
assert(math.maxinteger == 2147483647 and not io and not package and not debug)
local stamp={year=2026,month=11,day=24,hour=14,min=49,wday=3}
local updates,fulls,awake,exited=0,0,false,false
local nativeDofile=dofile
local painted={}
function dofile(name)
    local value=nativeDofile(name)
    if name=='font.lua' then
        local draw=value.draw
        value.draw=function(kind,text,...)
            painted[#painted+1]=text
            return draw(kind,text,...)
        end
    end
    return value
end
local bitmap=smudge.bitmap
smudge.bitmap=function(x,y,w,h,data,...)
    local W,H=smudge.get_bounds()
    assert(x>=0 and y>=0 and x+w<=W and y+h<=H,'Glyph must stay in logical viewport')
    assert(#data==((w+7)//8)*h,'Packed bitmap length/stride mismatch')
    return bitmap(x,y,w,h,data,...)
end
smudge.get_date=function() return stamp end
smudge.request_update=function() updates=updates+1 end
smudge.full_refresh=function() fulls=fulls+1 end
smudge.prevent_sleep=function(value) awake=value end
smudge.exit=function() exited=true end
local ok,err=pcall(dofile,'main.lua')
assert(ok,'Clock app must load: '..tostring(err))
assert(type(on_init)=='function' and type(on_update)=='function','Clock lifecycle missing')
on_init()
assert(awake,'Live clock must prevent automatic sleep')
assert(fulls==1,'Initial paint must request a clean full refresh')
local initial=updates
for i=1,100 do on_update() end
assert(updates==initial and fulls==1,'Unchanged minute must not repaint')
stamp.min=50;on_update()
assert(updates==initial+1,'Minute transition must request exactly one repaint')
on_update();assert(updates==initial+1,'Repeated minute must not repaint')
stamp.hour,stamp.min=15,0;on_update()
assert(fulls==2,'Quarter-hour transition must clear e-ink ghosting')
-- Backward wall-clock corrections are changes, not stalled elapsed timers.
stamp.hour,stamp.min=14,59;on_update();assert(updates==initial+2)
stamp.year,stamp.month,stamp.day,stamp.hour,stamp.min=2027,1,1,0,0
on_update();assert(fulls==3,'Midnight/year-boundary must repaint')
on_button('back',false);assert(not exited,'Key release must not exit')
on_button('confirm',true);assert(not exited,'Unrelated key must not exit')
on_button('back',true);assert(exited,'Back must exit')
on_exit();assert(not awake,'Exit must release automatic-sleep override')
print('PASS Clock lifecycle: minute-only refresh, correction, midnight, full refresh, Back and sleep cleanup')
assert(type(on_draw)=='function','Clock must render the stacked face')
local function paint(hour,minute,date)
    painted={};on_draw()
    assert(#painted==3 and painted[1]==hour and painted[2]==minute and painted[3]==date,'Displayed clock/date mismatch')
end
stamp={year=2026,month=11,day=24,hour=14,min=49,wday=3}
paint('14','49','Tue 24 November');capture('clock-reference.pgm')
for hour=0,23 do stamp.hour=hour;paint(string.format('%02d',hour),'49','Tue 24 November') end
stamp.hour=0
for minute=0,59 do stamp.min=minute;paint('00',string.format('%02d',minute),'Tue 24 November') end
stamp.hour,stamp.min=0,0
local months={'January','February','March','April','May','June','July','August','September','October','November','December'}
local weekdays={'Sun','Mon','Tue','Wed','Thu','Fri','Sat'}
for month=1,12 do
    stamp.month=month
    for day=1,31 do
        stamp.day=day;stamp.wday=day%7+1
        -- Rendering repertoire/geometry fixture; not a calendar validity fixture.
        paint('00','00',weekdays[stamp.wday]..' '..day..' '..months[month])
    end
end
capture('clock-all-zeroes.pgm')
-- Observe the first paint at midnight, not just the update callback.
stamp={year=2027,month=1,day=1,hour=0,min=0,wday=6}
paint('00','00','Fri 1 January');capture('clock-midnight.pgm')
local count=updates;local clean=fulls;on_update()
assert(updates==count and fulls==clean,'Drawn minute must not be repainted by next update')
-- Reject missing/truncated font files instead of using partial bitmap data.
local read=smudge.read_file
for _,bad in ipairs({false,'short'}) do
    collectgarbage('collect')
    local f=nativeDofile('font.lua')
    smudge.read_file=function()return bad end
    assert(not pcall(f.draw,'date','Tue',0,0,400,50),'Invalid asset accepted')
    smudge.read_file=read
    assert(not pcall(f.measure,'date','@'),'Unknown glyph accepted')
end
on_exit();assert(not awake)
print('PASS Clock rendering: all 24 hours, 60 minutes, 12 months, 31 date numbers, 7 weekday glyphs, bounds and corrupt assets')
