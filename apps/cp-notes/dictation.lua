-- Native offline speech is optional; no network or persistence in this module.
local N=dofile('core.lua')
local D={state='idle',text='',error=''}
function D.start(language)
 D.text='';D.error=''
 if not smudge.dictation_start then D.state='error';D.error='Crosscub 2.0.7 Sticky firmware required.';return false end
 local ok,err=smudge.dictation_start(language)
 D.state=ok and 'loading' or 'error';D.error=err or '';return not not ok
end
function D.stop()if smudge.dictation_stop then smudge.dictation_stop()end end
function D.cancel()
 if smudge.dictation_cancel then smudge.dictation_cancel()end
 D.state='idle';D.text='';D.error=''
end
function D.update()
 if D.state~='loading' and D.state~='recording' and D.state~='transcribing' then return false end
 local state,text,err=smudge.dictation_poll()
 if state=='ready' then
  if text~='' and N.validate(text) then D.state='review';D.text=text
  else D.state='error';D.error='Invalid or oversized transcript.' end
 elseif state=='error' or state=='unavailable' or state=='cancelled' then
  D.state='error';D.error=(err and err~='') and err or 'Speech cancelled or unavailable.'
 else
  if state==D.state then return false end
  D.state=state
 end
 return true
end
function D.append(doc)
 if D.state~='review' then return nil end
 local next=doc..(doc~='' and doc:sub(-1)~='\n' and '\n' or '')..D.text
 return N.validate(next)
end
return D
