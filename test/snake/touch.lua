-- Touch delivery regression: input can arrive after a tick requests repaint,
-- before the render task obtains the Lua mutex. Do not call game moves directly.
local now=0
smudge.millis=function()return now end
smudge.load=function(_,fallback)return fallback end
smudge.save=function()end
local load=smudge.dofile
local g
smudge.dofile=function(name)
 local m=load(name)
 if name=='core.lua' then local new=m.new;m.new=function(...)g=new(...);return g end end
 return m
end
assert(type(firmware_tap)=='function' and type(firmware_swipe)=='function','Use the released-callback runner')
dofile('main.lua');on_init();on_draw()
firmware_swipe('up');on_draw()
now=350;on_update() -- movement invalidates painted flag; render deliberately held.
local x,y=g.snake[1].x,g.snake[1].y
now=400;firmware_swipe('right')
on_draw();now=700;on_update()
assert(g.snake[1].x==x+1 and g.snake[1].y==y,'Swipe arriving while redraw is pending was dropped')
on_draw();capture('touch-steered.pgm')
now=1050;on_update() -- next movement is waiting for paint.
now=1200;firmware_tap(240,400)
assert(g.status=='paused','Tap arriving while movement redraw is pending was dropped')
on_draw();capture('touch-paused.pgm')
-- A drag release can be classified as tap then swipe in the same input batch.
-- Swipe intent must win without pausing the game or starting in the wrong direction.
now=2000;on_init();on_draw()
firmware_tap(240,400);firmware_swipe('left')
assert(g.status=='running' and g.direction=='left','Paired tap+left swipe must start LEFT, not right')
on_draw();now=2350;on_update();on_draw()
now=2400;firmware_tap(240,400);firmware_swipe('up')
assert(g.status=='running','Paired tap+swipe must steer, not pause')
on_draw();now=2700;on_update()
assert(g.direction=='up','Paired tap+swipe lost its turn')
on_draw();capture('touch-paired-swipe.pgm')
-- A fresh perpendicular swipe must not wait for the next straight-ahead tick.
now=3000;on_init();on_draw();firmware_swipe('right');on_draw()
now=3350;on_update();on_draw()
x,y=g.snake[1].x,g.snake[1].y
now=3400;firmware_swipe('up');on_update()
assert(g.snake[1].x==x and g.snake[1].y==y-1,'Accepted swipe waited for the movement timer')
-- No second unseen move, even if another valid turn arrives before paint.
now=3410;firmware_swipe('left');on_update()
assert(g.snake[1].x==x and g.snake[1].y==y-1,'Turn advanced without painting the preceding move')
on_draw();on_update()
assert(g.snake[1].x==x-1 and g.snake[1].y==y-1,'Buffered turn waited an extra tick after paint')
on_draw()
x,y=g.snake[1].x,g.snake[1].y
now=3420;firmware_swipe('left');on_update()
firmware_swipe('right');on_update()
assert(g.snake[1].x==x and g.snake[1].y==y,'Same/reverse swipe must not accelerate movement')
now=3760;on_update()
assert(g.snake[1].x==x-1 and g.snake[1].y==y,'Straight movement lost its normal interval')
on_draw()
-- Paired release still prioritizes the turn and does not leave a pause behind.
now=3770;firmware_tap(240,400);firmware_swipe('up');on_update()
assert(g.status=='running' and g.snake[1].y==y-1,'Paired release delayed the immediate turn')
on_draw();capture('touch-immediate-turn.pgm')
print('PASS released callbacks: pending-redraw input, paired releases, immediate turns and frame/timer safeguards')
