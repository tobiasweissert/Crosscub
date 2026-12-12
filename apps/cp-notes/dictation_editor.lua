-- Lua owns the draft; native keyboard owns the painted text/key geometry.
return function(value,save,validate,settings)
 local E={value=value,cursor=#value+1,focus=1,shift=false,symbols=false,hits={},status='Ready',busy=false,active=false}
 settings=settings or {}
 local undo,redo={},{}
 local liveHistory
 local savedValue=value
 if settings.new or settings.secret then savedValue=nil end
 local function snapshot()return {value=E.value,cursor=E.cursor,selection=E.selection}end
 local function remember(stack)
  stack[#stack+1]=snapshot();if #stack>16 then table.remove(stack,1)end
 end
 function E.dirty()return E.value~=savedValue end
 function E.history(direction)
  if settings.secret then return end
  local from,to=direction=='undo' and undo or redo,direction=='undo' and redo or undo
  if #from==0 then return end
  E.cancel();remember(to);local s=table.remove(from)
  E.value=s.value;E.cursor=s.cursor;E.selection=s.selection;E.leaving=false
  E.status='Ready';smudge.request_update()
 end
 function E.back()
  if E.active then E.cancel();E.status='Stopped; text kept';smudge.request_update();return end
  if not settings.secret and E.dirty() and not E.leavingPainted then
   E.leaving=true;E.status='Unsaved draft. Back again to discard, or Save.';smudge.request_update();return
  end
  E.cancel();if settings.close then settings.close()end
 end
 local _,height=smudge.get_bounds()
 local top=settings.secret and 144 or height>=600 and 90 or 80
 local notesProfile=not settings.secret
 local received,anchor,liveEnd,manual,detached='',E.cursor,E.cursor,false,false
 local function redraw()smudge.request_update()end
 local function boundary(p)
  p=math.max(1,math.min(#E.value+1,p))
  while p>1 and p<=#E.value and E.value:byte(p)>=128 and E.value:byte(p)<192 do p=p-1 end
  return p
 end
 local function previous(p)return boundary(math.max(1,p-1))end
 local function following(p)
  p=math.min(#E.value+1,p+1)
  while p<=#E.value and E.value:byte(p)>=128 and E.value:byte(p)<192 do p=p+1 end
  return p
 end
 local function range()return math.min(E.cursor,E.selection or E.cursor),math.max(E.cursor,E.selection or E.cursor)end
 local function replace(first,last,text,user)
  local next=E.value:sub(1,first-1)..text..E.value:sub(last)
  if not validate(next) then
   if settings.secret then E.status='Use key characters only; max 512 bytes'
   else E.cancel();E.status='Text full; draft kept' end
   return false
  end
  E.leaving=false;E.leavingPainted=false
  if next~=E.value and not settings.secret then
   if user then remember(undo)
   elseif liveHistory then undo[#undo+1]=liveHistory;if #undo>16 then table.remove(undo,1)end end
   liveHistory=nil;redo={}
  end
  local function shift(p)
   if p<first then return p end
   if p<=last then return first+#text end
   return p+#text-(last-first)
  end
  if user then
   manual=true
   if last>first and first<=anchor and last>=liveEnd and liveEnd>anchor then detached=true end
  end
  anchor=shift(anchor);liveEnd=shift(liveEnd)
  E.cursor=shift(E.cursor);if E.selection then E.selection=shift(E.selection)end
  E.value=next
  return true
 end
 function E.insert(text)
  local first,last=range()
  if replace(first,last,text,true) then E.cursor=first+#text;E.selection=nil end
  redraw()
 end
 function E.backspace()
  local first,last=range()
  if first==last then first=previous(first)end
  if first<last and replace(first,last,'',true) then E.cursor=first;E.selection=nil end
  redraw()
 end
 function E.toggleSelection()E.selection=not E.selection and E.cursor or nil;redraw()end
 function E.selectAll()E.selection=1;E.cursor=#E.value+1;redraw()end
 function E.move(direction)
  if (direction=='up' or direction=='down') and smudge.keyboard_snapshot then
   local p=smudge.keyboard_snapshot('',E.value,E.cursor,E.shift,E.symbols,1,nil,nil,E.language or -1,E.selection,settings.secret or false,top,direction,notesProfile)
   if math.type(p)=='integer' and p>=1 and p<=#E.value+1 then E.cursor=boundary(p);redraw();return end
  end
  local p=boundary(E.cursor)
  local start=(E.value:sub(1,p-1):match('.*\n()') or 1)
  local finish=E.value:find('\n',p,true) or #E.value+1
  if direction=='left' then p=previous(p)
  elseif direction=='right' then p=following(p)
  elseif direction=='home' then p=start
  elseif direction=='end' then p=finish
  elseif direction=='up' or direction=='down' then
   local column,q=0,start
   while q<p do column=column+1;q=following(q)end
   local target=direction=='up' and (start>1 and (E.value:sub(1,start-2):match('.*\n()') or 1) or 1) or (finish<=#E.value and finish+1 or start)
   p=target
   for _=1,column do if p>#E.value or E.value:sub(p,p)=='\n' then break end;p=following(p)end
  end
  E.cursor=p;redraw()
 end
 local wifiPending=false
 local function beginDictation()
  -- Dictation inserts at the caret; it never implicitly deletes a selection.
  E.selection=nil
  local ok,err
  if settings.offlineLanguage then ok,err=smudge.dictation_start(settings.offlineLanguage,true)
  else ok=smudge.notes_dictation_start() end
  if ok then
   liveHistory=snapshot()
   E.busy=true;E.active=true;E.status=settings.offlineLanguage and 'Loading model' or 'Connecting';received='';anchor=E.cursor;liveEnd=E.cursor;manual=false;detached=false
  elseif settings.offlineLanguage then E.status=err or "Offline speech unavailable"
  else local _,status=smudge.notes_dictation_poll();E.status=status end
  redraw()
 end
 function E.start()
  if E.busy or settings.secret then return end
  E.leaving=false;E.leavingPainted=false;E.stopping=false
  if not settings.offlineLanguage and not smudge.notes_dictation_start then E.status='Dictation needs updated firmware';redraw();return end
  if not settings.offlineLanguage and smudge.wifi_connect and smudge.wifi_poll then
   if smudge.notes_key_status and not smudge.notes_key_status() then
    E.status='Set an OpenAI key in Notes options';redraw();return
   end
   if not smudge.wifi_connect() then E.status='Wi-Fi unavailable; check network settings';redraw();return end
   wifiPending=true;E.busy=true;E.active=true;E.status='Connecting to Wi-Fi';redraw()
   return
  end
  beginDictation()
 end
 local function cancelWifi()
  wifiPending=false
  if smudge.wifi_cancel then smudge.wifi_cancel()end
  E.busy=false;E.active=false
 end
 function E.stop()
  if wifiPending then cancelWifi();E.status='Stopped; text kept';redraw();return end
  E.stopping=true;if settings.offlineLanguage then smudge.dictation_stop() elseif smudge.notes_dictation_stop then smudge.notes_dictation_stop()end;E.status='Finishing';redraw()end
 function E.cancel()
  if wifiPending then cancelWifi() end
  if settings.offlineLanguage then smudge.dictation_cancel() elseif not settings.secret and smudge.notes_dictation_cancel then smudge.notes_dictation_cancel()end
  E.busy=false;E.active=false;liveHistory=nil;E.leaving=false;E.leavingPainted=false
  if settings.secret then E.value='';E.cursor=1;E.selection=nil end
 end
 function E.update()
  if not E.active then return end
  if wifiPending then
   local state,busy,err=smudge.wifi_poll()
   if busy then return end
   wifiPending=false;E.busy=false;E.active=false
   if state=='connected' then beginDictation()
   else E.status=(err and err~='') and err or 'Wi-Fi cancelled; tap Dictate to retry';redraw() end
   return
  end
  local text,status,busy
  if settings.offlineLanguage then
   local state,_,err,chunk,missed=smudge.dictation_poll()
   busy=state=='loading' or state=='recording' or state=='transcribing'
   status=state=='error' and err or state=='loading' and 'Loading model' or busy and
    (E.stopping and 'Finishing' or 'Listening') or 'Stopped'
   if missed and state~='error' then status=status..'; some audio missed' end
   local changed=status~=E.status or busy~=E.busy
   E.status=status;E.busy=busy;E.active=busy
   if chunk and chunk~='' then
    local prefix=E.value:sub(1,liveEnd-1)
    local space=prefix~='' and not prefix:match('%s$') and not chunk:match('^[%s%p]')
    replace(liveEnd,liveEnd,(space and ' ' or '')..chunk,false)
    changed=true
   end
   if changed then redraw() end
   return
  end
  text,status,busy=smudge.notes_dictation_poll()
  if status=='Cancelled' then E.active=false;E.busy=false;E.status='Stopped; text kept';redraw();return end
  local changed=text~=received or status~=E.status or busy~=E.busy
  E.status=status;E.busy=busy
  if text~=received then
   local first,last,delta
   if not manual and E.value:sub(anchor,anchor+#received-1)==received then first,last,delta=anchor,anchor+#received,text
   elseif not detached and text:sub(1,#received)==received then first,last,delta=liveEnd,liveEnd,text:sub(#received+1)
   else E.status='Final differs; kept your edits' end
   if first then
    local originalAnchor=anchor
    if not replace(first,last,delta,false) then redraw();return end
    anchor=originalAnchor;liveEnd=first+#delta
   end
   received=text
  end
  if not busy then E.active=false end
  if changed then redraw()end
 end
 function E.save()
  E.leaving=false;E.leavingPainted=false
  if E.busy then E.stop();E.status='Finishing; Save when done';return false end
  if save(E.value) then if not settings.secret then savedValue=E.value end;E.cancel();E.saved=true;return true end
  E.status='Save failed; keep open and retry';redraw();return false
 end
 local function activate(key)
  local action=key.action
  if key.disabled then return end
  if action=='undo' or action=='redo' then E.history(action)
  elseif action=='back' then E.back()
  elseif action=='start' then if E.busy then E.stop()else E.start()end
  elseif action=='done' and not settings.secret then E.insert('\n')
  elseif action=='save' or action=='done' then E.save()
  elseif action=='cancel' then if settings.close then E.cancel();settings.close()end
  elseif action=='clear' then if settings.clear then E.cancel();settings.clear()end
  elseif action=='newline' then E.insert('\n')
  elseif action=='insert' then E.insert(key.output or '')
  elseif action=='delete' then E.backspace()
  elseif action=='shift' then E.shift=not E.shift
  elseif action=='mode' then E.symbols=not E.symbols
  elseif action=='language' then E.language=E.nextLanguage
  elseif action=='select' then E.toggleSelection()
  elseif action=='all' then E.selectAll()
  elseif action=='cursor' then E.cursorMode=not E.cursorMode
  else E.move(action)end
  redraw()
 end
 function E.draw(title,F)
  local focus=not E.cursorMode and E.focus<=(E.keyCount or 56) and E.focus or 0
  E.hits=smudge.keyboard_snapshot(title,E.value,E.cursor,E.shift,E.symbols,focus,nil,nil,E.language or -1,E.selection,settings.secret or false,top,nil,notesProfile)
  if notesProfile and not E.hits.field_bottom then
   notesProfile=false;top=144
   E.hits=smudge.keyboard_snapshot(title,E.value,E.cursor,E.shift,E.symbols,focus,nil,nil,E.language or -1,E.selection,false,top,nil,false)
  end
  E.keyCount=#E.hits
  E.language=E.hits.layout_index;E.nextLanguage=E.hits.next_layout_index
  local w=smudge.get_bounds()
  if notesProfile then
   local bottom=E.hits.field_bottom;local keyboard=E.hits.keyboard_top
   smudge.rect(0,0,w,top,true,false)
   smudge.rect(0,bottom,w,keyboard-bottom,true,false)
   local function control(label,action,x,y,width,disabled)
    local b=F.box(x,y,width,44);F.round(b,7,false,false,1);F.center(label,b,10)
    if disabled then smudge.rect(b.x+6,b.y+b.h-7,b.w-12,1,true,true)end
    E.hits[#E.hits+1]={x=b.x,y=b.y,w=b.w,h=b.h,action=action,disabled=disabled}
    if E.focus==#E.hits then F.corners(b,5,2)end
   end
   control('< Notes','back',8,4,80)
   F.center(title,F.box(92,4,w-300,44),14)
   control('Undo','undo',w-200,4,56,#undo==0)
   control('Redo','redo',w-138,4,56,#redo==0)
   control(E.dirty() and 'Save' or 'Saved','save',w-76,4,68,not E.dirty())
   smudge.rect(0,53,w,1,true,true)
   local message=E.status=='Ready' and '' or E.status
   while #message>0 and F.width(message,10)>w-32 do message=message:sub(1,-2)end
   F.text(message,16,top-22,10)
   if E.leaving then E.leavingPainted=true end
   local before=E.value:sub(1,E.cursor-1)
   local _,line=before:gsub('\n','');local tail=before:match('[^\n]*$') or ''
   local col=1;for i=1,#tail do if tail:byte(i)<128 or tail:byte(i)>=192 then col=col+1 end end
   E.positionLabel='Line '..(line+1)..', col '..col
   E.modeLabel=E.busy and settings.offlineLanguage and (E.stopping and 'Finishing' or E.status=='Loading model' and 'Loading' or 'Listening') or E.busy and (E.status=='Listening' and 'Listening' or (wifiPending or E.status=='Connecting') and 'Connecting' or 'Finishing') or E.selection and 'Selecting' or E.cursorMode and 'Moving' or 'Typing'
   smudge.rect(0,bottom,w,1,true,true)
   F.text(E.positionLabel,16,bottom+16,10)
   F.center(E.modeLabel,F.box(w//2-30,bottom,w//2-90,44),10)
   control(E.busy and 'Stop' or 'Dictate','start',w-100,bottom+2,92)
   local nav={{'<','left'},{'^','up'},{'v','down'},{'>','right'},{'Select','select'},{'Move','cursor'}}
   local unit=(w-44)//8;local x=12
   for i,item in ipairs(nav)do
    local width=i<=4 and unit or unit*2
    control(item[1],item[2],x,bottom+54,width);x=x+width+4
   end
   return
  end
  smudge.rect(0,0,w,144,true,false)
  F.text(title,16,8,10)
  local labels=settings.secret and {'Cancel','Save','Clear'} or {'+ line','Save',E.busy and 'Stop' or 'Start'}
  local actions=settings.secret and {'cancel','save','clear'} or {'newline','save','start'}
  local function control(label,action,x,y,width)
   local b=F.box(x,y,width,44);F.rect(b,false,false,1);F.center(label,b,10)
   E.hits[#E.hits+1]={x=b.x,y=b.y,w=b.w,h=b.h,action=action}
   if E.focus==#E.hits then F.corners(b,5,2)end
  end
  for i,label in ipairs(labels)do control(label,actions[i],w-300+(i-1)*100,26,92)end
  local nav=E.navPage and {{'Up','up'},{'Down','down'},{'Home','home'},{'End','end'},{'All','all'},{'More','more'}} or {{'<','left'},{'>','right'},{E.selection and 'Selecting' or 'Select','select'},{'All','all'},{E.cursorMode and 'Keys' or 'Cursor','cursor'},{'More','more'}}
  for i,item in ipairs(nav)do control(item[1],item[2],8+(i-1)*(w-16)//6,76,(w-16)//6-4)end
  F.text(E.status,16,123,10)
  if E.leaving then E.leavingPainted=true end
 end
 function E.touch(x,y)
  for i,key in ipairs(E.hits)do if x>=key.x and y>=key.y and x<key.x+key.w and y<key.y+key.h then
   E.focus=i;if key.action=='more' then E.navPage=not E.navPage;redraw()else activate(key)end;return
  end end
  local cursor=smudge.keyboard_snapshot('',E.value,E.cursor,E.shift,E.symbols,1,x,y,E.language or -1,E.selection,settings.secret or false,top,nil,notesProfile)
  if cursor==-1 then E.back()
  elseif math.type(cursor)=='integer' and cursor>=1 and cursor<=#E.value+1 then E.cursor=boundary(cursor)end
  redraw()
 end
 function E.button(key)
  if key=='back' then E.back();return end
  if E.cursorMode and (key=='left' or key=='right' or key=='up' or key=='down') then E.move(key)
  elseif key=='confirm' then
   if E.cursorMode then E.cursorMode=false
   else local hit=E.hits[E.focus];if hit then if hit.action=='more' then E.navPage=not E.navPage else activate(hit)end end end
  elseif key=='up' or key=='left' or key=='page_back' then E.focus=(E.focus-2)%math.max(1,#E.hits)+1
  elseif key=='down' or key=='right' or key=='page_forward' then E.focus=E.focus%math.max(1,#E.hits)+1 end
  redraw()
 end
 return E
end
