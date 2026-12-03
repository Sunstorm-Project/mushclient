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

# Export only document methods already connected to their original native
# implementation. Each Lua wrapper and table entry still comes from upstream.
import re
methods = (root / 'scripting/lua_methods.cpp').read_text()
names = ['Execute', 'Send', 'SendImmediate', 'SendNoEcho', 'SetVariable',
         'DeleteVariable', 'GetVariableList', 'GetOption', 'SetOption',
         'GetWorld', 'GetWorldById', 'GetVariable', 'GetAlphaOption', 'SetAlphaOption',
         'Note', 'Tell', 'ColourNote', 'ColourTell', 'NoteColourName', 'NoteColourRGB',
         'NoteStyle', 'GetNoteStyle']
wrappers = []
entries = []
for name in names:
    start = 'static int L_' + name + ' (lua_State *L)'
    end = '} // end of L_' + name
    wrappers.append(span('scripting/lua_methods.cpp', start, end) + end)
    found = re.findall(r'^\s*\{"' + name + r'", L_' + name + r'\},', methods, re.M)
    assert len(found) == 1, name
    entries.append(found[0])
bindings = [
    span('scripting/lua_methods.cpp', 'const char mushclient_typename[]', '/*---'),
    span('scripting/lua_methods.cpp', 'LUALIB_API void *isudata', '// helper function for pushing results'),
    span('scripting/lua_methods.cpp', 'string concatArgs (', '//----- My checking routines'),
    span('scripting/lua_methods.cpp', 'LUALIB_API int my_argerror', '//----------------------------------------\n//  world.Accelerator'),
    # Native owned-text storage replaces COM allocation. Preserve the original
    # Lua conversion arms used by these string-valued document methods.
    'int pushVariant(lua_State *L, NativeStringVariant &v) { switch(v.vt) {\n' +
    span('scripting/lua_methods.cpp', '    case VT_BSTR:', '    case VT_I2:') +
    span('scripting/lua_methods.cpp', '    default:\n      lua_pushnil (L);', '  } // end of pushVariant') +
    '  } // end of pushVariant',
    *wrappers,
    span('scripting/lua_methods.cpp', 'static int l_print (', 'int world2string ('),
    'static const luaL_Reg worldlib[] = {\n' + '\n'.join(entries) + '\n{NULL,NULL}};',
    span('scripting/lua_methods.cpp', 'int world2string (', 'static flags_pair miniwindow_flags []'),
]
register = span('scripting/lua_methods.cpp', 'int RegisterLuaRoutines (lua_State *L)', '  // our print function')
register = register.replace('RegisterLuaRoutines', 'RegisterNativeLuaRoutines')
register += span('scripting/lua_methods.cpp', '  // our print function', '  // see manual, 28.2')
register += span('scripting/lua_methods.cpp', '  luaL_newmetatable (L, mushclient_typename)', '  // colour names')
register += '\n  return 0;\n}\n'
register = register.replace('  MakeFlagsTable (L, "miniwin", miniwindow_flags);', '')
(out / 'lua_bindings_original.cpp').write_text(
    '#include "engine.h"\nnamespace mushworld {\n'
    '#define CMUSHclientDoc WorldOptions\n#define VARIANT NativeStringVariant\n'
    '#define DOCUMENT_STATE "mushclient.document"\n#define WORLD_LIBRARY "world"\n'
    '#define Translate_NoOp(s) s\n'
    'typedef struct { const char *key; int val; } flags_pair;\n'
    'typedef struct { int key; const char *val; } int_flags_pair;\n' +
    '\n'.join(bindings) + '\n' + register + '\n}\n')
