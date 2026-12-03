function opened(tag, arguments, values)
  if tag == "u" and values["1"] == "plugin veto" then
    Send("unexpected world callback after plugin veto")
  elseif tag == "version" and values["1"] == "world veto" then
    assert(arguments == "'world veto' fore='test'" and values.fore == "test")
    Send("world-veto")
    return true
  end
  return false
end

function diagnostic(number, line, level, message)
  if message == "Unknown MXP element: <galleryhidden>" then
    assert(number > 0 and line > 0 and level == "E")
    Send("world-error")
    return true
  end
  return false
end

function closed(tag,text)
  if tag == "b" and text == "inside" then SendNoEcho("world-inside") end
  if tag == "strong" and text == "outside inside\r\nnext" then SendNoEcho("world-multiline") end
  if tag == "strong" and text == string.rep("x",1000) then SendNoEcho("world-bounded") end
end

function start_mapping()
  EnableMapping(true)
  assert(GetMapping() and GetMappingCount()==0)
end

function assigned(name,text)
  if name~="mxp_roomname" then return end
  assert(GetVariable(name)==text and GetEntity(name)=="")
  assert(GetMappingCount()==1 and GetMappingItem(0)=="{Atrium (north)}")
  assert(GetMappingString()=="{Atrium (north)}\r\n")
  SendNoEcho("world-variable")
end
