local N=dofile('core.lua')
local state,text,err='recording','',''
local calls={}
smudge={dictation_start=function(lang)calls[#calls+1]=lang;return true end,
 dictation_stop=function()calls[#calls+1]='stop'end,
 dictation_poll=function()return state,text,err end,
 dictation_cancel=function()calls[#calls+1]='cancel'end}
local D=dofile('dictation.lua')
assert(D.start('de'));assert(calls[1]=='de')
assert(D.append('Original')==nil,'cannot append before review')
D.stop();assert(calls[2]=='stop')
state='ready';text='Guten Morgen. Äpfel kaufen.'
D.update();assert(D.state=='review');assert(D.text==text)
assert(D.append('Original')=='Original\n'..text)
D.cancel();assert(D.text=='');assert(D.append('Original')==nil)
assert(D.start('en'));state='ready';text=string.rep('x',3072);D.update()
assert(D.append('a')==nil,'never truncate/overwrite existing note')
assert(D.append('')==text)
assert(D.start('en'));state='ready';text='x\0y';D.update();assert(D.state=='error')
assert(D.start('en'));state='ready';text=string.rep('x\n',96)..'x';D.update()
assert(D.append('a')==nil,'preserve 97-line bound')
smudge.dictation_start=nil
assert(not D.start('en'));assert(D.state=='error')
print('Notes speech review, cancel, append, unavailable and overflow: PASS')
