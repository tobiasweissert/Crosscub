local sea=smudge.read_file('art/toybox_14.bin',65536)~=nil
local G=dofile(sea and 'graphics.lua'or'sticky_graphics.lua');G.init()
local seen;local text=G.text
G.text=function(s,x,y,size,paper)seen={s=s,x=x,y=y,size=size};return text(s,x,y,size,paper)end
local w,h=smudge.get_bounds()
local labels=sea and {'12 - CALL IT','TAKE A CARD','PLAY THE PAIR','END TURN','KEEP ONE','PLACE IT','TAKE ONE','THEIR TURN'}or{'YAHTZEE! TAKE THE MARKED BOX','YAHTZEE! ONE BOX ONLY','ROLL AGAIN (2 LEFT)','THEIR TURN','PLAY AGAIN','DONE'}
for i,s in ipairs(labels)do
 local b={x=16,y=20+(i-1)*55,w=sea and(w>h and 140 or 150)or w-32,h=52}
 for _,disabled in ipairs({false,true})do
  if sea then G.button(s,b,true,true,disabled)else G.status(s,b,disabled)end
  assert(seen.s==s,'truncated action: '..s..' -> '..seen.s)
  local width=sea and G.nativeWidth(s,seen.size)or G.inkWidth(s,seen.size)
  local cap=seen.size==20 and 25 or seen.size==14 and 18 or 13
  assert(seen.x>=b.x+4 and seen.x+width<=b.x+b.w-4,'horizontal action overflow: '..s)
  assert(seen.y>=b.y+2 and seen.y+cap<=b.y+b.h-2,'vertical action overflow: '..s)
 end
end
print('Full action labels and inset bounds passed')
if sea then
 -- Reuse the instrumented graphics helper in actual production board rendering.
 local load=dofile;dofile=function(path)if path=='graphics.lua'then return G end;return load(path)end
 local M=dofile('core.lua');local V=dofile('board.lua');V.init(false);V.menu=false
 local g=M.new(12345);local captured={}
 for i=1,500 do
  if not captured[g.step] and g.phase<2 then
   smudge.clear();V.draw(M,g,1,'');capture('seasalt-step-'..g.step..'.pgm');captured[g.step]=true
  end
  if g.phase>=2 then break end
  assert(M.apply(g,M.ai(g)))
 end
 assert(captured[0] and captured[1] and captured[2] and captured[3],'missing action state')
end
