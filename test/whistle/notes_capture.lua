-- Actual app callbacks/bitmap fonts; synthetic files/transcript, no microphone.
local read=smudge.read_file
local files={['note1.md']='Weekend plans\n- [ ] Buy groceries\n- [x] Call family'}
smudge.read_file=function(p,n)if p:match('^art/')then return read(p,n)end;return files[p]and files[p]:sub(1,n)end
smudge.file_exists=function(p)return files[p]~=nil end
smudge.write_file=function(p,s)files[p]=s;return true end
local state='pending'
smudge.text_entry_request=function()return 1 end
smudge.text_entry_poll=function()return state,'Remember to bring the notebook.'end
smudge.text_entry_cancel=function()end
smudge.dictation_start=function()return true end
smudge.dictation_cancel=function()end
smudge.dictation_poll=function()return 'ready','Remember to buy apples and bread. Call Anna after lunch.',''end
local app=dofile('main.lua');on_init()
local function shot(name)on_draw();capture(name..'.pgm')end
local function tap(action,value)
 on_draw();for _,hit in ipairs(app.hits())do if hit.action==action and(value==nil or hit.value==value)then local b=hit.box;on_touch(b.x+b.w//2,b.y+b.h//2,'tap');return end end;error('missing '..action)
end
shot('notes-library');tap('new');shot('notes-new-choice')
tap('create_method',1);state='done';on_update();shot('notes-keyboard-review')
on_button('back',true);tap('new');tap('create_method',2);on_button('confirm',true);on_update();shot('notes-dictation-transcript')
on_button('confirm',true);shot('notes-dictation-new-review')
on_button('confirm',true);shot('notes-new-saved');assert(select(4,app.state())==2)
print('PASS real production Notes frames; native input/transcript HAL fixtures only')
