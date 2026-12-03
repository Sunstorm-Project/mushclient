-- Run beside the diagnostic executable, with a writable sounds directory.
local function little(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local function wav(left,right)
 local samples=string.rep(little(left,2)..little(right,2)..little(-left,2)..little(-right,2),1102)
 return 'RIFF'..little(#samples+36,4)..'WAVEfmt '..little(16,4)..little(1,2)..little(2,2)..
     little(22050,4)..little(88200,4)..little(4,2)..little(16,2)..'data'..little(#samples,4)..samples
end
local function write(path,data)
 local file=assert(io.open(path,'wb'));file:write(data);file:close()
end
local function checked(fn)
 return function()
  local ok,err=pcall(fn)
  if not ok then write('error',tostring(err));error(err) end
 end
end
local function after(name,callback)
 assert(AddTimer(name,0,0,2,'',timer_flag.Enabled+timer_flag.OneShot+timer_flag.ActiveWhenClosed,callback)==0)
end
local tone=wav(4000,2000)
on_open=checked(function()
 write('sounds/buffer.wav',tone)
 assert(GetSoundStatus(0)==-1 and GetSoundStatus(11)==-1)
 assert(StopSound(11)==error_code.eBadParameter and StopSound(-1)==error_code.eBadParameter)
 assert(PlaySound(1,'')==error_code.eBadParameter and PlaySound(0,'x')==error_code.eBadParameter)
 for i=1,5 do
  assert(PlaySoundMemory(0,tone,true)==0 and GetSoundStatus(i)==2)
 end
 assert(PlaySoundMemory(0,string.rep('bad',8))==error_code.eCannotPlaySound)
 assert(GetSoundStatus(1)==-2 and GetSoundStatus(2)==2 and GetSoundStatus(6)==-2)
 assert(StopSound()==0)
 for i=1,10 do assert(GetSoundStatus(i)==-2) end
 assert(PlaySound(9,'buffer.wav',true)==0)
 assert(PlaySound(9,'missing.wav')==error_code.eFileNotFound and GetSoundStatus(9)==2)
 assert(PlaySoundMemory(9,'RIFFbad')==error_code.eCannotPlaySound and GetSoundStatus(9)==-2)
 assert(PlaySound(10,'buffer.wav',true,0,-100)==0)
 assert(PlaySoundMemory(9,tone,true,-20,100)==0)
 after('change_loop','change_loop')
end)
change_loop=checked(function()
 assert(GetSoundStatus(9)==2 and GetSoundStatus(10)==2)
 assert(StopSound(10)==0 and GetSoundStatus(10)==-2)
 assert(PlaySound(9,'',false,0,0)==0)
 after('check_finished','check_finished')
end)
check_finished=checked(function()
 assert(GetSoundStatus(9)==0)
 assert(PlaySound(9,'')==error_code.eBadParameter and GetSoundStatus(9)==-2)
 write('verified','ok')
end)
