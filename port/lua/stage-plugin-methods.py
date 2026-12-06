#!/usr/bin/env python3
"""Stage original plugin management methods behind owned native boundaries."""
from pathlib import Path
import sys

root=Path(__file__).resolve().parents[2];out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
source=(root/'scripting/methods/methods_plugins.cpp').read_text()
def method(start,end):
    assert source.count(start)==1,start
    a=source.index(start);return source[a:source.index(end,a)]
header=(root/'plugins.h').read_text()
predicates=header[header.index('struct compare_plugin_name'):header.index('// plugin callback routines')]
parts=[predicates,
       method('BSTR CMUSHclientDoc::GetPluginID()', 'VARIANT CMUSHclientDoc::GetPluginList()').replace('strResult.AllocSysString()','strResult'),
       method('VARIANT CMUSHclientDoc::GetPluginList()', 'long CMUSHclientDoc::LoadPlugin(').replace('COleDateTime (pPlugin->','CTime (pPlugin->'),
       method('long CMUSHclientDoc::LoadPlugin(', '// helper routine to find a particular plugin'),
       method('#define GET_PLUGIN_STUFF(what_to_do)', 'VARIANT CMUSHclientDoc::GetPluginVariableList('),
       method('long CMUSHclientDoc::PluginSupports(', 'VARIANT CMUSHclientDoc::GetPluginTriggerOption('),
       method('VARIANT CMUSHclientDoc::GetPluginTriggerList(', 'long CMUSHclientDoc::CallPlugin('),
       method('VARIANT CMUSHclientDoc::GetPluginTriggerOption(', 'long CMUSHclientDoc::BroadcastPlugin('),
       source[source.index('long CMUSHclientDoc::BroadcastPlugin('):]]
# Release the unique owner at the original deletion points. Borrowed diagnostic
# contexts keep their existing lifetime; normal loaded plugins are owned.
parts=[part.replace('delete pPlugin;', 'DeleteOwnedPlugin (pPlugin);') for part in parts]
# Native dialog actions notify once after a multi-selection batch. Script
# callers keep the original per-call notification through the default argument.
for signature in ('ReloadPlugin', 'UnloadPlugin'):
    marker=f'long CMUSHclientDoc::{signature}(LPCTSTR PluginID)'
    indices=[i for i,part in enumerate(parts) if marker in part]
    assert len(indices)==1,marker
    index=indices[0]
    part=parts[index]
    start=part.index(marker)
    notification=part.index('PluginListChanged ();',start)
    parts[index]=(part[:notification]+'if (notify) '+part[notification:]).replace(
        marker, f'long CMUSHclientDoc::{signature}(LPCTSTR PluginID, bool notify)', 1)
call=method('long CMUSHclientDoc::CallPlugin(', 'long CMUSHclientDoc::PluginSupports(')
start=call.index('  else\n    {');end=call.index('  m_CurrentPlugin = pSavedPlugin;',start)
call=call[:start]+call[end:]
check='if (!pPlugin->m_ScriptEngine->IsLua ()) return eNoSuchRoutine;\n'
at=call.index('DISPID iDispid =')
call=call[:at]+check+call[at:]
parts.append(call)
(out/'plugin_methods_original.inc').write_text('''// Original scripting/methods/methods_plugins.cpp.
using std::find;using std::find_if;using std::bind2nd;using std::binary_function;
#define BSTR CString
#define VARIANT NativeStringVariant
#define COleSafeArray NativeValueArray
#define COleVariant NativeStringVariant
'''+ '\n'.join(parts)+'\n#undef BSTR\n#undef VARIANT\n')
