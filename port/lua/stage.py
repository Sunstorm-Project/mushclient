#!/usr/bin/env python3
"""Stage original Lua lookup, protected-call and script dispatch routines."""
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

def span(filename, start, end):
    text = (root / filename).read_text()
    assert text.count(start) == 1, (filename, start)
    a = text.index(start)
    b = text.index(end, a)
    return text[a:b]

# Keep function lookup, parameter/style/wildcard marshaling, error disabling,
# action-source tracking and timing in the original implementation.
pieces = [
    span('stdafx.h', '#define SPACES ', '// string find-and-replace'),
    span('Utilities.cpp', 'string GetWord (', '// Takes a vector of strings'),
    span('Utilities.cpp', 'void MakeTableItem (lua_State *L, const char * name, const CString & str)', '// make date table item'),
    span('Utilities.cpp', 'bool GetNestedFunction (lua_State * L,', '  } // end of FindLuaFunction') + '  } // end of FindLuaFunction',
    span('scripting/lua_scripting.cpp', 'void CScriptEngine::CloseLua ()', '// send some code to Lua'),
    span('scripting/lua_scripting.cpp', 'bool CScriptEngine::ParseLua (', '// For Lua we will simply use'),
    span('scripting/lua_scripting.cpp', 'DISPID CScriptEngine::GetLuaDispid (', 'void LuaError ('),
    span('scripting/lua_scripting.cpp', 'bool CScriptEngine::ExecuteLua (DISPID & dispid,  //', '// bugfix thanks to Twisol'),
]
constants = [
    span('plugins.cpp', 'const string ' + name + ' ', ';') + ';'
    for name in ('ON_PLUGIN_DRAW_OUTPUT_WINDOW', 'ON_PLUGIN_TICK')
]
(out / 'lua_engine_original.cpp').write_text(
    '#include "engine.h"\nnamespace mushworld {\n'
    '#define UMessageBox PortMessageBox\n' + '\n'.join(constants + pieces) +
    '\n#undef UMessageBox\n}\n')
