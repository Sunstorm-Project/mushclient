#!/usr/bin/env python3
"""Stage original Lua protected-call helpers without Windows dependencies."""
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
source = (root / 'scripting/lua_scripting.cpp').read_text()
start = 'void GetTracebackFunction (lua_State *L)'
end = '// end of CallLuaWithTraceBack'
assert source.count(start) == source.count(end) == 1
body = source[source.index(start):source.index(end) + len(end)]
(out / 'lua_calls.cpp').write_text('''// Generated from scripting/lua_scripting.cpp.
extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
''' + body + '\n')
