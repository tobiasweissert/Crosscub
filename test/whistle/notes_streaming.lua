local polls={}
local stopped,cancelled=false,false
smudge={
 get_bounds=function() return 480,800 end,
 request_update=function() end,
 dictation_start=function(language,stream) assert(language=='de' and stream);return true end,
 dictation_poll=function() return table.unpack(table.remove(polls,1)) end,
 dictation_stop=function() stopped=true end,
 dictation_cancel=function() cancelled=true end
}
local saved
local e=dofile('dictation_editor.lua')('Note',function(s) saved=s;return true end,
 dofile('core.lua').validate,{offlineLanguage='de'})
local function poll(state,text)
 polls[1]={state,'','',text,false}
 e.update()
end
e.start()
assert(e.active and e.status=='Loading model')
poll('recording','Hallo')
assert(e.value=='Note Hallo')
poll('recording','')
poll('recording','Welt')
assert(e.active and e.value=='Note Hallo Welt')
e.stop()
assert(stopped and e.active)
poll('ready','!')
assert(not e.active and e.value=='Note Hallo Welt!')
assert(e.save() and saved==e.value and cancelled)
