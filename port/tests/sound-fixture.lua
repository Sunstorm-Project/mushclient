-- Known stereo PCM for verification at the emulated audio output.
local function little(value,bytes)
 local out={}
 for i=1,bytes do out[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(out)
end
function on_open()
 local ok,err=pcall(function()
  local samples=string.rep(little(1024,2)..little(2048,2)..little(64512,2)..little(63488,2),5512)
  local fmt=little(1,2)..little(2,2)..little(22050,4)..little(88200,4)..little(4,2)..little(16,2)
  local wave=assert(io.open('frame.wav','wb'))
  wave:write('RIFF',little(#samples+36,4),'WAVEfmt ',little(16,4),fmt,'data',little(#samples,4),samples)
  wave:close()
  assert(Sound('')==error_code.eNoNameSpecified)
  assert(Sound('missing.wav')==error_code.eCannotPlaySound)
  assert(Sound('frame.wav')==error_code.eOK,'could not play fixture WAV')
 end)
 local marker=assert(io.open(ok and 'played' or 'error','w'));marker:write(err or 'ok');marker:close()
end
