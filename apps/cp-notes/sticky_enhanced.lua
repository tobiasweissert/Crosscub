local N=dofile('core.lua');local S=dofile('storage.lua');local F=dofile('graphics.lua')
local D=dofile('dictation.lua');local voicePage=1;local reviewPainted=false
local doc,lines,index,selected,screen,choice='',{},1,1,'library',1
-- Only a card loaded through load() owns the document and journal sequence.
local loaded=false
local editor,keySettings
local hits={}
local modelState,modelBytes,modelTotal,modelError,modelBusy='missing',0,14515887,'',false
local modelRefusal=''
local modelWifiPending=false
local function cancelModelWifi()
 modelWifiPending=false
 if smudge.wifi_cancel then smudge.wifi_cancel()end
end
local function startModelDownload()
 if smudge.whistle_model_download() then modelRefusal='';modelBusy=true
 else modelBusy=false;modelRefusal='Download unavailable: enable networking in Settings or wait for speech to finish.' end
end
local function modelSupported()return smudge.whistle_model_check and smudge.whistle_model_download and smudge.whistle_model_poll and smudge.whistle_model_cancel end
local function setupModel()
 D.cancel();screen='model';modelState='checking';modelError='';modelRefusal=''
 if modelSupported() then smudge.whistle_model_check() else modelState='unavailable' end
 hits={};smudge.request_update()
end
local creating=false;local draft='';local entry;local createSlot;local attempted=false;local draftPainted=false
-- shortcut: eight journal cards; creation uses only truly absent slots, never empty/corrupt imports.
local function vacant(i)
 if not smudge.file_exists then return false end
 return not smudge.file_exists('note'..i..'.md') and not smudge.file_exists('note-'..i..'-a.dat') and not smudge.file_exists('note-'..i..'-b.dat')
end
local summaries={};local pages={};local viewPage=1;local pageAnchor=0;local closed=false;local original;local offset=0;local notice='';local w,h=480,800;local margin=25;local pageRows=8;local pending=''
local function save()
 if not loaded then return true end
 collectgarbage('collect')
 if not S.save(doc) then notice='Save failed. Keep app open and retry.';return false end
 return true
end
local function load(index_)
 index=index_;selected=1;offset=0;pageAnchor=0;viewPage=1;doc='';lines={};collectgarbage('collect');S.scope(index)
 local restored=S.load(N.validate)
 if restored then doc=restored else
  local raw=smudge.read_file('note'..index..'.md',3073)
  doc=raw and N.validate(raw) or ''
  if raw and not N.validate(raw) then notice='Import rejected: over 3072 bytes/97 lines or NUL.' end
 end
 lines=N.parse(doc,true);loaded=true;screen='note'
end
local function redraw()hits={};smudge.request_update()end
local function abandon()
 if entry then smudge.text_entry_cancel(entry);smudge.text_entry_poll(entry);entry=nil end
 D.cancel();creating=false;draft='';createSlot=nil;attempted=false;screen='library';choice=1;notice='';redraw()
end
local function newnote()
 for i=1,8 do if vacant(i) then
  creating=true;createSlot=i;attempted=false;draft='';screen='create';choice=1;notice='';redraw();return
 end end
 notice='Library full: all 8 cards are reserved.';redraw()
end
local createSave
local function method(offlineLanguage)
 if choice==3 then abandon();return end
 if choice==2 then screen='voice_language';choice=1
 elseif smudge.keyboard_snapshot then
  editor=dofile('dictation_editor.lua')('',function(value)
   if not value:find('%S') then return false end
   draft=value;draftPainted=true;createSave()
   if creating then return false end
   editor=nil;return true
  end,N.validate,{offlineLanguage=offlineLanguage,new=true,close=function()editor=nil;abandon()end});screen='edit'
 elseif smudge.text_entry_request then
  entry=smudge.text_entry_request('New note','',3072,'text')
  if entry then screen='keyboard' else notice='Keyboard busy. Try again.' end
 else notice='Native keyboard firmware required.' end
 redraw()
end
local function review(text)
 draftPainted=false
 if type(text)=='string' and text:find('%S') and N.validate(text) then draft=text;voicePage=1;screen='create_review';notice=''
 else draft='';screen='create';choice=1;notice='Empty or invalid note: 3072 bytes / 97 lines.' end
 redraw()
end
createSave=function()
 if not draftPainted then return end
 if not attempted then
  if not vacant(createSlot) then notice='Card changed. Cancel and try New note again.';redraw();return end
  S.scope(createSlot);attempted=true
 end
 if not S.save(draft) then notice='Save failed. Keep app open and retry.';redraw();return end
 local target=createSlot;creating=false;createSlot=nil;draft='';notice='';summaries[target]=nil;load(target);redraw()
end
local options={'Resume','Clear checked lines','Convert to checklist','Convert to page','Import from note file','Help','Save and close','Edit / dictate','OpenAI key','Offline dictation'}
local function change(new)
 summaries[index]=nil;pageAnchor=0;viewPage=1;S.last=nil;offset=0;doc=new;lines=nil;collectgarbage('collect');lines=N.parse(doc,true);selected=math.min(selected,#lines);redraw()
end
local function operate(offlineLanguage)
 if not loaded then screen='library';redraw();return end
 if choice==1 then screen='note'
 elseif choice==2 or choice==5 then pending=choice==2 and 'clear' or 'import';screen='confirm';choice=1
 elseif choice==3 then change(N.tolist(doc,lines));screen='note'
 elseif choice==4 then change(N.strip(doc,lines));screen='note'
 elseif choice==6 then screen='help'
 elseif choice==9 then
  if smudge.notes_key_status then
   keySettings=dofile('key_settings.lua')(function()keySettings=nil;screen='menu';redraw()end)
  else notice='Key settings require updated firmware' end
 elseif choice==8 then
  if smudge.keyboard_snapshot then
   editor=dofile('dictation_editor.lua')(doc,function(value)
    if not S.save(value) then return false end
    change(value);S.last=value;editor=nil;screen='note';return true
   end,N.validate,{offlineLanguage=offlineLanguage,new=S.last~=doc,close=function()editor=nil;screen='note';redraw()end});screen='edit'
  else notice='Editing requires updated Sticky firmware' end
 elseif choice==10 then D.cancel();screen='voice_language';choice=1
 elseif save() then loaded=false;screen='library';choice=index end
 redraw()
end
function on_init()
 closed=false;F.init();local ok,o=pcall(smudge.get_orientation);if ok then original=o end;w,h=smudge.get_bounds();redraw()
end
local function hit(b,kind,value)F.hit(hits,b,kind,value);return b end
local function button(label,b,kind,value,outline)
 F.rect(b,not outline,false,1);F.center(label,F.box(b.x,b.y+1,b.w,b.h),F.fit(label,b.w-20,20),not outline);hit(b,kind,value)
end
local function summary(i)
 if summaries[i] then return summaries[i] end
 S.scope(i);local text=S.load(N.validate);if not text then local raw=smudge.read_file('note'..i..'.md',3073);text=N.validate(raw) and raw or '' end
 local parsed=N.parse(text,true);local item={total=0,done=0,preview=''}
 for _,v in ipairs(parsed) do local row=N.row(v);if row.mark then item.total=item.total+1;if row.checked then item.done=item.done+1 end elseif item.preview=='' then item.preview=text:sub(row.text,row.last) end end
 summaries[i]=item;S.scope(index);return item
end
local function progress(b,done,total)
 F.rect(b,false,false,1);if done>0 and total>0 then F.rect(F.box(b.x,b.y,math.max(3,b.w*done//total),b.h),true) end
end
local function wrap(text,width,size)
 local result,current={},''
 for word in text:gmatch('%S+') do
  if current~='' and F.width(current..' '..word,size)>width then result[#result+1]=current;current='' end
  if F.width(word,size)>width then
   for char in word:gmatch('[%z\1-\127\194-\244][\128-\191]*') do
    if current~='' and F.width(current..char,size)>width then result[#result+1]=current;current='' end
    current=current..char
   end
  else current=current=='' and word or current..' '..word end
 end
 if current~='' then result[#result+1]=current end
 if #result==0 then result[1]='' end;return result
end
local function plan(top,bottom,reserved)
 pages={{}};local y=top;local total,done=0,0;local maxLines=math.max(1,(bottom-top-32)//42)
 for i,v in ipairs(lines) do
  local row=N.row(v);if row.mark then total=total+1;if row.checked then done=done+1 end end
  local text=N.slice(doc:sub(row.text,row.last),i==selected and offset+1 or 1,3072)
  local broken=wrap(text,w-32-(row.mark and 52 or 0),20)
  for start=1,#broken,maxLines do
   local chunk={};for n=start,math.min(#broken,start+maxLines-1) do chunk[#chunk+1]=broken[n] end
   local height=math.max(row.mark and 72 or 42,#chunk*42+(row.mark and 32 or 12))
   if y+height>bottom and #pages[#pages]>0 then pages[#pages+1]={};y=top end
   local block={index=i,lines=chunk,row=row,y=y,h=height};pages[#pages][#pages[#pages]+1]=block;y=y+height
  end
 end
 if #pages>1 and not reserved then return plan(top,bottom-33,true)end
 if #pages==1 and #pages[1]>0 then
  local list=pages[1];local last=list[#list];local tasks=0;for _,block in ipairs(list) do if block.row.mark then tasks=tasks+1 end end
  local grow=tasks>0 and math.min(36,math.max(0,(bottom-last.y-last.h)//tasks)) or 0;local shift=0
  for _,block in ipairs(list) do block.y=block.y+shift;if block.row.mark then block.h=block.h+grow;shift=shift+grow end end
 end
 if pageAnchor~=selected then
  -- Find the first continuation page of a selected long paragraph.
  for page,list in ipairs(pages) do local found=false;for _,block in ipairs(list) do if block.index==selected then found=true;break end end;if found then viewPage=page;break end end
  pageAnchor=selected
 end
 viewPage=math.max(1,math.min(viewPage,#pages));return total,done
end
function on_draw()
 w,h=smudge.get_bounds();
 if keySettings then keySettings.draw('OpenAI key',F);return end
 if editor then editor.draw('Note '..(creating and createSlot or index),F);return end
 hits={};smudge.clear();local title=screen=='library' and 'NOTES' or creating and 'NEW NOTE' or 'NOTE '..index
 if screen=='library' then F.header(title,w) else F.header('',w);F.text(title,16,26,20,true) end
 if not creating and screen~='library' and screen~='voice' and screen~='voice_language' and screen~='model' then
  smudge.rect(w-79,5,66,66,true,false);smudge.bitmap(w-62,22,32,32,F.settings,false)
  hit(F.box(w-79,5,66,66),'menu')
 end
 local footer=F.box(16,h-68,w-32,52)
 if screen=='library' then
  local capacity=math.max(1,(h-68-12-119+12)//116);local start=(math.min(choice,8)-1)//capacity*capacity+1
  for i=start,math.min(8,start+capacity-1) do
   local item=summary(i);local y=119+(i-start)*116;local badge=F.box(16,y+14,76,76)
   if item.total>0 then F.rect(badge,true);F.center(item.done..'/'..item.total,badge,F.fit(item.done..'/'..item.total,68,10),true)
   else F.rect(badge,false,false,3);for n=0,2 do smudge.rect(34,y+34+n*16,n==2 and 24 or 40,3,true,true) end end
   F.text('Note '..i,104,y+(item.total>0 and 27 or item.preview~='' and 23 or 40),20)
   if item.total>0 then progress(F.box(104,y+72,w-120,14),item.done,item.total)
   elseif item.preview~='' then
    local text=item.preview;while #text>0 and F.width(text..'...',10)>w-120 do text=N.slice(text,1,math.max(0,#text-1)) end
    F.text(text..(text~=item.preview and '...' or ''),104,y+72,10)
   end
   if i==choice then F.corners(F.box(12,y,w-24,104),10,2) end
   hit(F.box(16,y,w-32,104),'library',i)
  end
  F.center(((start-1)//capacity+1)..' / '..((7)//capacity+1),F.box(16,h-101,w-32,21),10)
  local newButton=F.box(16,footer.y,(w-44)//2,52)
  button('NEW NOTE',newButton,'new')
  if choice==9 then F.corners(F.box(newButton.x-4,newButton.y-4,newButton.w+8,newButton.h+8),10,2)end
  button('IMPORT HELP',F.box(28+(w-44)//2,footer.y,(w-44)//2,52),'help',nil,true)
 elseif screen=='note' then
  local total,done=0,0;for _,v in ipairs(lines) do local row=N.row(v);if row.mark then total=total+1;if row.checked then done=done+1 end end end
  local top=119
  if total>0 then
   local label=done==total and 'ALL DONE' or (total-done)..' LEFT OF '..total;local width=F.width(label,10)+24
   F.text(label,16,112,10);progress(F.box(16+width,111,w-32-width,14),done,total);smudge.rect(16,139,w-32,1,true,true);top=140
  end
  plan(top,h-92)
  for _,block in ipairs(pages[viewPage]) do
   local row=block.row;local x=row.mark and 68 or 16;local textY=block.y+(block.h-#block.lines*42)//2
   if row.mark then
    F.round(F.box(16,textY+1,40,40),4,false,false,3)
    if row.checked then F.round(F.box(25,textY+10,22,22),2,true) end
   end
   for n,line in ipairs(block.lines) do
    F.text(line,x,textY+9+(n-1)*42,20)
    if row.checked and line~='' then smudge.rect(x,textY+(n-1)*42+21,math.min(w-16-x,F.width(line,20)),2,true,true) end
   end
   if selected==block.index then smudge.rect(w-8,block.y,3,math.min(block.h,h-118-block.y),true,true) end
   hit(F.box(16,block.y,w-32,block.h),'line',block.index)
  end
  if #pages>1 then F.center(viewPage..' / '..#pages,F.box(16,h-113,w-32,21),10)end
  if done>0 then
   button('OPTIONS',F.box(16,footer.y,(w-44)//2,52),'menu')
   button('CLEAR DONE',F.box(28+(w-44)//2,footer.y,(w-44)//2,52),'clear',nil,true)
  else button('OPTIONS',footer,'menu') end
 elseif screen=='menu' then
  local columns=h<600 and 2 or 1
  local rows=(#options+columns-1)//columns
  local pitch=math.min(76,(h-119-100)//rows)
  for i,label in ipairs(options) do local width=(w-32)//columns;local x=16+(i-1)%columns*width
   local b=F.box(x,119+(i-1)//columns*pitch,width,pitch)
   F.text(label:upper(),x+4,b.y+(b.h-25)//2,F.fit(label,width-12,20));smudge.rect(x,b.y+b.h-1,width-4,1,true,true)
   if choice==i then F.corners(b,10,2) end;hit(b,'option',i)
  end
  button('BACK',footer,'resume')
 elseif screen=='create' then
  for i,label in ipairs({'KEYBOARD','OFFLINE DICTATION','CANCEL'}) do
   button(label,F.box(16,119+(i-1)*76,w-32,64),'create_method',i,i~=choice)
  end
  F.center('Uses a free card. Existing notes stay unchanged.',F.box(16,h-150,w-32,32),10)
 elseif screen=='keyboard' then
  F.sheet('Opening native keyboard...',F.box(16,119,w-32,h-260))
 elseif screen=='create_review' then
  local rows=wrap(draft,w-32,10);local count=math.max(1,(h-260)//30)
  local total=math.max(1,(#rows+count-1)//count);voicePage=math.max(1,math.min(total,voicePage))
  for i=(voicePage-1)*count+1,math.min(#rows,voicePage*count) do F.text(rows[i],16,119+(i-(voicePage-1)*count-1)*30,10)end
  button('<',F.box(16,h-150,66,52),'draft_page',-1,true)
  F.center('REVIEW '..voicePage..' / '..total,F.box(90,h-150,w-180,52),10)
  button('>',F.box(w-82,h-150,66,52),'draft_page',1,true)
  button('SAVE NEW NOTE',F.box(16,footer.y,(w-44)//2,52),'create_save')
  button('DISCARD',F.box(28+(w-44)//2,footer.y,(w-44)//2,52),'create_cancel',nil,true)
  draftPainted=true
 elseif screen=='model' then
  local message=modelRefusal~='' and modelRefusal or modelState=='unavailable' and 'In-app model download needs Crosscub 2.0.8 Sticky firmware. Updating Notes alone is not enough. Manual SD installation still works.'
   or modelState=='ready' and 'Whistle model verified and ready. Return and choose English or Deutsch to record. Nothing records automatically.'
   or modelState=='checking' and 'Checking SD model. Microphone is off.'
   or modelState=='connecting' and 'Connecting Wi-Fi. Trying saved networks; use the native Wi-Fi screen if needed. Cancel stops this download. Microphone is off.'
   or modelState=='verifying' and 'Verifying SHA-256 on SD. Microphone is off.'
   or modelState=='downloading' and 'Downloading Whistle to SD. Keep Wi-Fi connected and the card inserted. Microphone is off.'
   or modelState=='cancelled' and 'Download cancelled. Existing model is unchanged. You can retry.'
   or modelError~='' and modelError or 'Whistle model is optional for offline speech. Download once (14.5 MB). Wi-Fi and a writable SD card are required.'
  local rows=wrap(message,w-32,14)
  for i,line in ipairs(rows)do F.text(line,16,119+(i-1)*26,14)end
  if modelState=='downloading' or modelState=='verifying' then
   F.center(string.format('%.1f / %.1f MB',modelBytes/1000000,modelTotal/1000000),F.box(16,h-208,w-32,26),14)
   progress(F.box(16,h-174,w-32,16),math.floor(math.min(modelBytes,modelTotal)/modelTotal*1000),1000)
  end
  if modelBusy then button('CANCEL DOWNLOAD',footer,'model_cancel',nil,true)
  else
   if modelSupported() and modelState~='ready' then button('Download Whistle model',F.box(16,h-144,w-32,56),'model_download')end
   button('BACK',footer,'model_back',nil,true)
  end
 elseif screen=='voice_language' then
  button('Download Whistle model',footer,'model_setup',nil,choice~=4)
  for i,label in ipairs({'ENGLISH','DEUTSCH','BACK'}) do
   local b=F.box(16,119+(i-1)*76,w-32,64);button(label,b,'voice_language',i,i~=choice)
  end
 elseif screen=='voice' then
  if D.state=='review' then
   local rows=wrap(D.text,w-32,10);local count=math.max(1,(h-260)//30)
   local total=math.max(1,(#rows+count-1)//count);voicePage=math.max(1,math.min(total,voicePage))
   for i=(voicePage-1)*count+1,math.min(#rows,voicePage*count) do F.text(rows[i],16,119+(i-(voicePage-1)*count-1)*30,10)end
   button('<',F.box(16,h-150,66,52),'voice_page',-1,true)
   F.center(voicePage..' / '..total,F.box(90,h-150,w-180,52),10)
   button('>',F.box(w-82,h-150,66,52),'voice_page',1,true)
   button(creating and 'REVIEW NOTE' or 'APPEND',F.box(16,footer.y,(w-44)//2,52),'voice_accept')
   button('DISCARD',F.box(28+(w-44)//2,footer.y,(w-44)//2,52),'voice_cancel',nil,true)
   reviewPainted=true
  else
   local message=D.state=='recording' and 'Listening (up to 4 seconds). STOP when finished.' or D.state=='loading' and 'Checking local SD model. Microphone is off.' or D.state=='transcribing' and 'Transcribing offline. Please wait.' or D.error
   F.sheet(message,F.box(16,119,w-32,h-260))
   if D.state=='recording' then button('STOP',F.box(16,footer.y,(w-44)//2,52),'voice_stop')
   elseif D.state=='error' then button('MODEL SETUP',F.box(16,footer.y,(w-44)//2,52),'model_setup',nil,true)end
   button('CANCEL',F.box(28+(w-44)//2,footer.y,(w-44)//2,52),'voice_cancel',nil,true)
  end
 elseif screen=='confirm' then
  F.sheet(pending=='clear' and 'Remove all checked lines? The original import file stays unchanged.' or 'Replace this card with its note file? Your saved edits will be replaced.',F.box(16,119,w-32,h-211))
  button('KEEP IT',F.box(16,footer.y,(w-44)//2,52),'confirm',1)
  button(pending=='clear' and 'CLEAR DONE' or 'IMPORT',F.box(28+(w-44)//2,footer.y,(w-44)//2,52),'confirm',2,true)
 elseif screen=='help' then
  local prose='NEW NOTE creates a card with the keyboard or optional Whistle offline dictation. Keyboard drafts use Save; Back warns before discarding edits. On streaming firmware, select a language to dictate into the editor. Stop finishes pending speech. Save keeps the edited note. Only absent cards among 1-8 are reused. Copy note1.md through note8.md into this app folder. Each card accepts 3072 bytes and 97 lines. Use - [ ] task or - [x] task for checkboxes. Touch a row to toggle it. Up and Down choose a line; Left and Right scroll long text. Swipe to turn pages. OPTIONS imports a file, converts a card, or clears checked lines with confirmation. Imports stay unchanged; journals hold your edits. Phone editing and sleep notes require host support.'
  local text=wrap(prose,w-32,10);for i,line in ipairs(text) do if 119+(i-1)*26<h-110 then F.text(line,16,119+(i-1)*26,10) end end
  button('BACK',footer,'back')
 end
 if notice~='' then F.center(notice,F.box(16,87,w-32,25),10) end
end
function on_button(btn,pressed)
 if not pressed or closed then return end
 if keySettings then keySettings.button(btn);return end
 if editor then
  editor.button(btn)
  return
 end
 if screen=='model' then
  if btn=='back' then
   if modelBusy and smudge.whistle_model_cancel then cancelModelWifi();smudge.whistle_model_cancel();modelBusy=false else screen='voice_language';choice=1 end
  elseif btn=='confirm' and not modelBusy and modelState~='ready' and modelSupported() then
   if smudge.wifi_connect and smudge.wifi_poll then
    if smudge.wifi_connect() then modelWifiPending=true;modelState='connecting';modelBusy=true;modelRefusal=''
    else modelRefusal='Wi-Fi unavailable: enable networking in Settings and retry.' end
   else startModelDownload()end
  end
  redraw();return
 end
 if screen=='create' then
  if btn=='back' then abandon()
  elseif btn=='up' then choice=(choice-2)%3+1;redraw()
  elseif btn=='down' then choice=choice%3+1;redraw()
  elseif btn=='confirm' then method()end
  return
 elseif screen=='keyboard' then return
 elseif screen=='create_review' then
  if btn=='back' then abandon()
  elseif btn=='confirm' then createSave()
  elseif btn=='right' or btn=='down' or btn=='page_forward' then voicePage=voicePage+1;draftPainted=false;redraw()
  elseif btn=='left' or btn=='up' or btn=='page_back' then voicePage=math.max(1,voicePage-1);draftPainted=false;redraw()end
  return
 end
 if screen=='voice' then
  hits={}
  if btn=='back' then D.cancel();if creating then abandon()else screen='note'end
  elseif D.state=='review' then
   if btn=='confirm' and reviewPainted then
    if creating then local text=D.text;D.cancel();review(text);return end
    local next=D.append(doc)
    if next then change(next);D.cancel();screen='note';notice='Transcript appended. Save with OPTIONS.'
    else notice='Append rejected: 3072 bytes / 97 lines maximum.' end
   elseif btn=='down' or btn=='right' or btn=='page_forward' then voicePage=voicePage+1;reviewPainted=false
   elseif btn=='up' or btn=='left' or btn=='page_back' then voicePage=math.max(1,voicePage-1);reviewPainted=false end
  elseif btn=='confirm' and D.state=='recording' then D.stop()end
  redraw();return
 elseif screen=='voice_language' then
  hits={};reviewPainted=false
  if btn=='back' then screen=creating and 'create' or 'note'
  elseif btn=='up' then choice=(choice-2)%4+1
  elseif btn=='down' then choice=choice%4+1
  elseif btn=='confirm' then
   if choice==4 then setupModel();return
   elseif choice==3 then screen=creating and 'create' or 'note'
   elseif smudge.dictation_streaming and smudge.keyboard_snapshot then
    local language=choice==1 and 'en' or 'de'
    if creating then choice=1;method(language) else choice=8;operate(language) end
    editor.start()
   elseif D.start(choice==1 and 'en' or 'de') then screen='voice';voicePage=1;notice=''
   else notice=D.error;screen=creating and 'create' or 'note';choice=1 end
  end
  redraw();return
 end
 if screen=='note' and (btn=='page_back' or btn=='page_forward') then viewPage=math.max(1,math.min(#pages,viewPage+(btn=='page_forward' and 1 or -1)));redraw();return end
 if btn=='page_back' then btn='up' elseif btn=='page_forward' then btn='down' end
 if btn=='back' then
  if screen=='library' then closed=true;smudge.exit()
  elseif screen=='note' then screen='menu';choice=1
  elseif screen=='menu' then if save() then loaded=false;screen='library';choice=index end
  elseif screen=='help' and not loaded then screen='library'
  else screen='menu';choice=1 end
 elseif screen=='library' then
  if btn=='up' then choice=(choice-2)%9+1 elseif btn=='down' then choice=choice%9+1
  elseif btn=='confirm' then if choice==9 then newnote()else notice='';load(choice)end end
 elseif screen=='note' then
  if btn=='up' then selected=(selected-2)%#lines+1;offset=0 elseif btn=='down' then selected=selected%#lines+1;offset=0
  elseif btn=='confirm' then
   local line=N.row(lines[selected])
   if line.mark then summaries[index]=nil;S.last=nil;collectgarbage('collect');doc=N.toggle(doc,selected,lines);line.checked=not line.checked;lines[selected]=N.pack(line) end
  elseif btn=='right' or btn=='left' then
   local l=N.row(lines[selected]);offset=math.max(0,math.min(math.max(0,l.last-l.text), offset+(btn=='right' and 20 or -20)))
  end
 elseif screen=='menu' then
  if btn=='up' then choice=(choice-2)%#options+1 elseif btn=='down' then choice=choice%#options+1
  elseif btn=='confirm' then operate() end
 elseif screen=='confirm' then
  if btn=='up' or btn=='down' then choice=3-choice
  elseif btn=='confirm' then
   if choice==2 then
    if pending=='clear' then change(N.clear(doc,lines)) else
     local raw=smudge.read_file('note'..index..'.md',3073)
     if N.validate(raw) then change(raw);notice='' else notice='Import failed: missing, invalid, or too large.' end
    end
   end
   screen='note'
  end
 end
 redraw()
end
function on_touch(x,y,event)
 if event~='tap' or closed or x<0 or y<0 or x>=w or y>=h then return end
 if keySettings then keySettings.touch(x,y);return end
 if editor then editor.touch(x,y);return end
 local item=F.at(hits,x,y);if not item then return end
 local action=item.action;local value=item.value
 if action=='model_setup' then setupModel();return
 elseif action=='model_download' then on_button('confirm',true);return
 elseif action=='model_cancel' then cancelModelWifi();if smudge.whistle_model_cancel then smudge.whistle_model_cancel()end;modelBusy=false;return
 elseif action=='model_back' then on_button('back',true);return
 elseif action=='new' then newnote()
 elseif action=='create_method' then choice=value;method()
 elseif action=='create_save' then on_button('confirm',true)
 elseif action=='create_cancel' then abandon()
 elseif action=='draft_page' then on_button(value<0 and 'left' or 'right',true)
 elseif action=='library' then choice=value;on_button('confirm',true)
 elseif action=='voice_language' then choice=value;on_button('confirm',true)
 elseif action=='voice_accept' and D.state=='review' then on_button('confirm',true)
 elseif action=='voice_stop' and D.state=='recording' then on_button('confirm',true)
 elseif action=='voice_cancel' then on_button('back',true)
 elseif action=='voice_page' then on_button(value<0 and 'left' or 'right',true)
 elseif action=='line' then selected=value;offset=0;on_button('confirm',true)
 elseif action=='option' then choice=value;operate()
 elseif action=='confirm' then choice=value;on_button('confirm',true)
 elseif action=='menu' then on_button('back',true)
 elseif action=='clear' then choice=2;operate()
 elseif action=='resume' then screen=loaded and 'note' or 'library';redraw()
 elseif action=='help' then screen='help';redraw()
 elseif action=='back' then on_button('back',true) end
end
function on_swipe(dir)
 if closed then return end
 if keySettings then return end
 if editor then return end
 if screen=='note' then if dir=='up' or dir=='left' then on_button('page_forward',true) elseif dir=='down' or dir=='right' then on_button('page_back',true) end
 elseif screen=='library' then
  local capacity=math.max(1,(h-68-12-119+12)//116)
  choice=math.max(1,math.min(8,choice+((dir=='up' or dir=='left') and capacity or -capacity)));redraw()
 else on_button(dir,true) end
end
function on_update()
 if closed then return end
 if keySettings then keySettings.update();return end
 if editor then editor.update()end
 if entry then
  local state,text=smudge.text_entry_poll(entry)
  if state=='done' then entry=nil;review(text)
  elseif state=='cancelled' or state=='missing' then entry=nil;abandon()end
 end
 if screen=='model' and modelSupported() then
  if modelWifiPending then
   local state,busy,err=smudge.wifi_poll()
   if state=='connected' then modelWifiPending=false;startModelDownload()
   elseif not busy then cancelModelWifi();modelBusy=false;modelState='error';modelRefusal=err~='' and err or 'Wi-Fi cancelled. Retry Download or check saved networks in Settings.' end
   redraw();return
  end
  local state,bytes,total,err,busy=smudge.whistle_model_poll()
  if state~=modelState or bytes~=modelBytes or err~=modelError or busy~=modelBusy then
   modelState,modelBytes,modelTotal,modelError,modelBusy=state,bytes,total,err,busy;redraw()
  end
 end
 if screen=='voice' and D.update() then reviewPainted=false;redraw()end
end
function on_exit()cancelModelWifi();if smudge.whistle_model_cancel then smudge.whistle_model_cancel()end;if keySettings then keySettings.cancel();keySettings=nil end;if editor then editor.cancel();editor=nil end;if entry then smudge.text_entry_cancel(entry);entry=nil end;D.cancel();if loaded then save() end;closed=true;if original then pcall(smudge.set_orientation,original) end end
return {state=function()return doc,lines,screen,index end,hits=function()return hits end,pages=function()return pages,viewPage end}
