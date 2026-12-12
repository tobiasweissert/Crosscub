-- Never reads an existing secret. New input is masked and stays only in this draft.
return function(close)
 local K={hits={},focus=1,status=''}
 local entry,pending,confirm,phone
 local function redraw()smudge.request_update()end
 local function reset()if phone then smudge.notes_phone_cancel();phone=nil end;if entry then entry.cancel()end;entry=nil;pending=nil;confirm=nil;K.hits={};K.focus=1;redraw()end
 local function activate(action)
  if action=='back' then reset();close()
  elseif action=='phone' then phone='openai';K.focus=1;K.status=''
  elseif action=='join' then
   if smudge.notes_phone_start() then phone='wifi';K.focus=1;K.status=''
   else reset();K.status='Could not start setup Wi-Fi. Close other Wi-Fi tools and retry.' end
  elseif action=='next' then phone='page';K.focus=1
  elseif action=='previous' then phone='wifi';K.focus=1
  elseif action=='edit' then
   pending=nil;confirm=nil
   entry=dofile('dictation_editor.lua')('',function(value)
    pending=value;confirm='save';entry=nil;K.hits={};K.focus=1;redraw();return true
   end,function(v)return #v<=512 and not v:find('[^A-Za-z0-9_-]')end,{secret=true,close=reset,clear=function()reset();confirm='clear' end})
   entry.status='New key only; existing key is never shown'
  elseif action=='clear' then reset();confirm='clear'
  elseif action=='cancel' then reset()
  elseif action=='confirm' then
   local ok
   if confirm=='phone' then ok=smudge.notes_phone_save()
   elseif confirm=='save' then ok=smudge.notes_key_save(pending or '')
   elseif confirm=='clear' then ok=smudge.notes_key_clear() end
   if ok then local status=confirm=='clear' and 'Key cleared' or 'Key saved';reset();K.status=status
   else K.status='Storage failed. Retry or Cancel.' end
  end
  redraw()
 end
 function K.draw(_,F)
  if entry then entry.draw('OpenAI key',F);return end
  local w,h=smudge.get_bounds();smudge.clear();K.hits={}
  F.header('OPENAI KEY',w)
  if phone and not confirm then
   local message=phone=='openai' and '1. Scan to create and copy an OpenAI API key, or use a key you already have.' or (phone=='page' and '3. Scan to open the setup page. Paste the key on your phone.' or '2. Scan to join Sticky Wi-Fi. Stay connected even if your phone reports no internet.')
   for i,line in ipairs(F.wrap(message,w-32,10))do F.text(line,16,96+(i-1)*22,10)end
   local side=math.min(280,w-64,h-242)
   smudge.notes_phone_draw(phone,(w-side)//2,150,side)
  else
  local configured=smudge.notes_key_status and smudge.notes_key_status()
  F.text(configured and 'Key configured' or 'No key configured',16,100,20)
  local copy=confirm and (confirm~='clear' and 'Save the new key? It replaces the existing key.' or 'Clear the saved OpenAI key? Manual editing still works.') or 'Stored as plaintext on this device SD card. Never displayed or read back to Lua. Dictation sends audio to OpenAI only after Start. Manual typing needs neither a key nor Wi-Fi.'
  for i,line in ipairs(F.wrap(copy,w-32,10))do F.text(line,16,145+(i-1)*26,10)end
  end
  local labels,actions
  if confirm then labels={'Cancel',confirm=='clear' and 'CLEAR KEY' or 'SAVE KEY'};actions={'cancel','confirm'}
  elseif phone=='openai' then labels={'Key copied','Cancel'};actions={'join','cancel'}
  elseif phone then labels={phone=='wifi' and 'Next QR' or 'Wi-Fi QR','Cancel'};actions={phone=='wifi' and 'next' or 'previous','cancel'}
  elseif smudge.notes_phone_start then labels={'Phone setup','Enter key','Clear key','Back'};actions={'phone','edit','clear','back'}
  else labels={'Enter new key','Clear key','Back'};actions={'edit','clear','back'} end
  for i,label in ipairs(labels)do
   local width=(w-32-8*(#labels-1))//#labels
   local b=F.box(16+(i-1)*(width+8),h-92,width,52)
   F.rect(b,false,false,1);F.center(label,b,10)
   if K.focus==i then F.corners(b,6,2)end
   K.hits[i]={x=b.x,y=b.y,w=b.w,h=b.h,action=actions[i]}
  end
  F.text(K.status,16,h-127,10)
 end
 function K.touch(x,y)
  if entry then entry.touch(x,y);return end
  for _,b in ipairs(K.hits)do if x>=b.x and y>=b.y and x<b.x+b.w and y<b.y+b.h then activate(b.action);return end end
 end
 function K.button(key)
  if key=='back' then if entry or confirm or phone then reset()else activate('back')end
  elseif entry then entry.button(key)
  elseif key=='confirm' then local b=K.hits[K.focus];if b then activate(b.action)end
  elseif key=='up' or key=='left' or key=='page_back' then K.focus=(K.focus-2)%math.max(1,#K.hits)+1
  elseif key=='down' or key=='right' or key=='page_forward' then K.focus=K.focus%math.max(1,#K.hits)+1 end
  redraw()
 end
 function K.cancel()reset()end
 function K.update()
  if not phone or phone=='openai' then return end
  local state=smudge.notes_phone_poll()
  if state=='received' and not confirm then confirm='phone';K.focus=1;K.hits={};redraw()
  elseif state=='expired' then reset();K.status='Phone setup expired. Start again.';redraw() end
 end
 return K
end
