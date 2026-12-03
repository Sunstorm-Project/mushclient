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
