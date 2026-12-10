-- Exercise the actual shipped font metrics and button renderer, not a model.
local G=dofile('graphics.lua');G.init()
local seen={};local original=G.text
G.text=function(text,x,y,size,paper)
 seen[#seen+1]={text=text,x=x,y=y,size=size}
 return original(text,x,y,size,paper)
end
local V=dofile('front.lua');V.init(G)
local w,h=smudge.get_bounds()
local function check(label,b)
 local s=seen[#seen]
 assert(s.text==label,'action label truncated: '..label..' -> '..s.text)
 assert(s.x>=b.x+4 and s.x+G.inkWidth(label,s.size)<=b.x+b.w-4,'horizontal button overflow: '..label)
 local cap=s.size==30 and 38 or s.size==20 and 25 or 13
 assert(s.y>=b.y+2 and s.y+cap<=b.y+b.h-2,'vertical button overflow: '..label)
end
for _,saved in ipairs({false,true})do
 for _,three in ipairs({false,true})do
  seen={};local l=V.draw(w,h,saved,74,three,{played=2,wins=0,streak=0,recent={}})
  capture('solitaire-'..(saved and 'resume' or 'fresh')..'-'..(three and 'three' or 'one')..'.pgm')
  local labels=saved and {'PICK IT UP','DEAL FRESH',three and 'TURNING THREE'or'TURNING ONE'}or{'DEAL',three and 'TURNING THREE'or'TURNING ONE'}
  local first=#seen-#labels
  for i,label in ipairs(labels)do local all=seen;seen={all[first+i]};check(label,l.menu[i]);seen=all end
 end
end
local board=dofile('board.lua');board.init()
seen={};local l=V.win(w,h,74,{wins=1,streak=1,pip=board.pip})
capture('solitaire-win.pgm')
local all=seen;seen={all[#all-1]};check('DEAL AGAIN',l.won[1]);seen={all[#all]};check('BACK TO THE TABLE',l.won[2])
print('Full Solitaire action labels and inset bounds passed')
