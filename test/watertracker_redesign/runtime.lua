assert(math.maxinteger==2147483647 and not io and not debug)
local W,H=smudge.get_bounds()
smudge.line_height=function(f)return f=='ui12'and 32 or f=='lexend16'and 36 or 26 end
smudge.text_width=function(s,f)return #s*(f=='ui12'and 14 or 10)end
local labels={}
smudge.text=function(x,y,s,f,b,a)
 if W>H and x==214 and y>=246 and y<=300 then
  assert(x+smudge.text_width(s,f)<=440,'explanation overlaps landscape controls')
 end
 labels[#labels+1]=s
end
local date={year=2026,month=11,day=24}
smudge.get_date=function()return date end
local function paint()labels={};on_draw()end
local function has(s)for _,v in ipairs(labels)do if v==s then return true end end end
local function intake()return tonumber(assert(smudge.read_file('water_state_v1.dat')):match('^[^;]+;(%d+);'))end
local function tap(x,y)on_touch(x,y,'tap');paint()end
smudge.write_file('water_state_v1.dat','2026-11-24;1250;ml;2000;250;0;Nov 24')
smudge.write_file('water_history_v1.dat','')
dofile('main.lua');on_init();paint()
assert(has('Water'),'reference header absent')
assert(has('63% of goal') and has('750 ml to go'),'rounded dynamic progress')
local x=W>H and 440 or 214
local mainY=H-284
-- Cup / Bottle / Glass use actual amounts, undo reverses the last actual add.
tap(x+30,H-126);assert(intake()==1400,'Cup must add 150')
tap(W-50,H-126);assert(intake()==1900,'Bottle must add 500')
tap(x+60,H-44);assert(intake()==1400,'undo must reverse Bottle, not configured step')
tap(x+60,H-44);assert(intake()==1250,'successive undo must reverse Cup')
tap(x+60,mainY+40);assert(intake()==1500,'Glass must add 250')
-- Reload retains the exact last-add stack.
on_draw=nil;on_touch=nil;on_button=nil;on_update=nil;on_init=nil;save_data=nil
collectgarbage('collect') -- A real app reload destroys the predecessor VM.
dofile('main.lua');on_init();paint();tap(x+60,H-44);assert(intake()==1250,'undo survives reload')
-- Existing physical shortcuts/settings remain operational.
on_button('right',true);paint();assert(intake()==1500)
on_button('left',true);paint();assert(intake()==1250)
on_button('confirm',true);paint();assert(has('Measurement Unit'))
on_button('confirm',true);paint();assert(smudge.read_file('water_state_v1.dat'):find(';cups;',1,true))
on_button('back',true);paint()
-- True undo from a new day may not remove yesterday's intake.
date.day=25;on_update();paint();assert(intake()==0)
tap(x+60,H-44);assert(intake()==0)
assert(smudge.read_file('water_history_v1.dat'):find('1250',1,true))
-- Every unit and goal/step control remains reachable through existing keys.
on_touch(400,30,'tap');on_touch(x+30,H-126,'tap')
assert(intake()==0,'queued old action after settings entry');paint()
for _,unit in ipairs({'oz','gallons','L','ml','cups'})do
 on_button('confirm',true);paint()
 assert(smudge.read_file('water_state_v1.dat'):find(';'..unit..';',1,true),'unit '..unit)
end
on_button('right',true);paint();on_button('confirm',true);paint()
assert(smudge.read_file('water_state_v1.dat'):find(';2500;250;',1,true),'goal setting')
on_button('right',true);paint();on_button('confirm',true);paint()
assert(smudge.read_file('water_state_v1.dat'):find(';2500;500;',1,true),'step setting')
on_button('back',true);paint();on_button('right',true);paint();assert(intake()==500)
on_button('confirm',true);paint();on_button('right',true);paint();on_button('confirm',true);paint()
assert(intake()==0,'Reset Today');tap(x+60,H-44);assert(intake()==0,'reset retires undo')
on_button('confirm',true);paint();on_button('right',true);paint();on_button('confirm',true);paint()
assert(has('Nov 24'),'history still reachable');on_button('back',true);paint();on_button('back',true);paint()
print('PASS Water redesign: reference progress; Cup150 Bottle500 Glass250; repeated/reload undo; physical shortcuts; settings units; rollover/history '..W..'x'..H)
