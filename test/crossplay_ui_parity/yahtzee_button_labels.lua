local Y=dofile('core.lua');local B=dofile('sticky_board.lua');local G=dofile('sticky_graphics.lua');G.init()
local w,h=smudge.get_bounds();local original=G.text;local seen
G.text=function(s,x,y,size,paper)seen={s=s,x=x,y=y,size=size};return original(s,x,y,size,paper)end
for variant=1,3 do
 local g=Y.new(123456);g.rolls=variant==1 and 1 or 3;g.d={3,3,3,3,3};g.cards[1][12]=50
 if variant==3 then g.cards[1][3]=15 end
 smudge.clear();G.header('YAHTZEE');local l=B.draw(Y,g,1,0,nil,G,w,h)
 local expected=variant==1 and 'YAHTZEE! ONE BOX ONLY'or variant==2 and 'YAHTZEE! TAKE THE MARKED BOX'or'TAKE A BOX'
 assert(seen.s==expected,'truncated action: '..expected..' -> '..seen.s)
 local b=l.roll;assert(seen.x>=b.x+4 and seen.x+G.inkWidth(expected,seen.size)<=b.x+b.w-4,'horizontal prompt overflow')
 capture('yahtzee-joker-'..variant..'.pgm')
end
print('Yahtzee complete joker prompts and original board rendering passed')
