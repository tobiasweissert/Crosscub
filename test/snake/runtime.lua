-- Controlled clock/storage adapters; real production VM and shape/bitmap methods.
assert(math.maxinteger==2147483647 and io==nil and package==nil and debug==nil)
assert(smudge.get_device()=='sticky')
local now,updates,fulls,awake,exited=0,0,0,false,false
local saved={best='7',best_backup='bad'}
smudge.millis=function()return now end
smudge.request_update=function()updates=updates+1 end
smudge.full_refresh=function()fulls=fulls+1;updates=updates+1 end
smudge.prevent_sleep=function(v)awake=v end
smudge.exit=function()exited=true end
smudge.load=function(k,default)return saved[k] or default end
smudge.save=function(k,v)saved[k]=v end
local original=smudge.dofile
local g
smudge.dofile=function(name)
 local m=original(name)
 if name=='core.lua' then
  local new=m.new
  m.new=function(...)g=new(...);return g end
 end
 return m
end
local ok,err=pcall(dofile,'main.lua')
assert(ok,'Native Snake app must load: '..tostring(err))
assert(type(on_draw)=='function' and type(on_update)=='function','Native lifecycle missing')
on_init();assert(g.status=='ready' and not awake and fulls==1)
on_draw();capture('ready.pgm')
local initial=updates
for i=1,100 do on_update()end
assert(updates==initial,'Ready must not busy-repaint')
on_swipe('left');assert(g.status=='running' and g.direction=='left' and awake)
on_draw() -- Commit the start transition before timed movement can advance.
local x=g.snake[1].x
now=349;on_update();assert(g.snake[1].x==x,'Tick must respect e-ink interval')
now=350;on_update();assert(g.snake[1].x==x-1)
now=700;on_update();assert(g.snake[1].x==x-1,'Do not move again before drawing requested frame')
on_draw();capture('running.pgm')
on_tap(10,100);assert(g.status=='paused' and not awake)
on_tap(10,100);assert(g.status=='paused','Stale second tap cannot resume unseen pause panel')
on_draw();capture('paused.pgm')
initial=updates;now=20000;for i=1,100 do on_update()end
assert(updates==initial,'Paused game must not repaint')
on_button('confirm',false);assert(g.status=='paused')
on_button('confirm',true);assert(g.status=='running' and awake)
on_draw()
g.food={x=g.snake[1].x-1,y=g.snake[1].y}
now=20350;on_update();assert(g.score==1 and #g.snake==4)
on_draw();capture('growth.pgm')
-- Delayed update produces one step, never fast-forwards into an unseen wall.
x=g.snake[1].x;now=30000;on_update();assert(g.snake[1].x==x-1)
on_draw()
g.snake={{x=0,y=4},{x=1,y=4},{x=2,y=4}};g.direction='left';g.pending='left';g.score=9
now=31000;on_update();assert(g.status=='over' and not awake)
assert(saved.best=='9' and saved.best_backup=='9','Real best must persist')
on_tap(10,100);assert(g.status=='over','Unpainted game-over cannot restart')
on_draw();capture('over.pgm')
on_tap(10,100);assert(g.status=='ready')
on_tap(10,100);assert(g.status=='ready','Unpainted restart cannot start another run')
on_draw();on_swipe('up');assert(g.status=='running')
on_draw();on_button('back',true);assert(exited and not awake)
on_exit();assert(not awake)
-- Millis crosses the signed 32-bit boundary without delaying the next move.
now=2147483600;on_init();on_draw();on_swipe('up');on_draw()
local y=g.snake[1].y
now=-2147483346;on_update();assert(g.snake[1].y==y-1,'Signed millis rollover stalled the game')
on_draw()
-- Largest legal board/score with actual bitmap fonts resident stays in budget.
g.snake={}
for row=0,g.rows-1 do
 local first,last,step=0,g.cols-1,1
 if row%2==1 then first,last,step=g.cols-1,0,-1 end
 for col=first,last,step do if row~=0 or col~=0 then g.snake[#g.snake+1]={x=col,y=row} end end
end
g.status='running';g.direction='left';g.pending='left';g.queued=false;g.food={x=0,y=0};g.score=g.cols*g.rows-4
now=now+350;on_update();assert(g.status=='won' and g.score==381)
on_draw();capture('won-full-board.pgm')
-- A failed SD write is logged and must not crash or claim durable success.
saved.best='9';saved.best_backup='9';local failures=0
smudge.log=function()failures=failures+1 end;smudge.save=function()end
on_exit();assert(saved.best=='9' and saved.best_backup=='9' and failures==2 and not awake)
print('PASS native lifecycle, swipe, fresh-frame tap fence, timer, growth, best, Back, sleep cleanup, millis rollover, full board, failed save')
