#!/usr/bin/env python3
"""Stage original plugin callback metadata and Lua dispatch branches."""
from pathlib import Path
import re
import sys

root=Path(__file__).resolve().parents[2]
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
header=(root/'plugins.h').read_text()
start=header.index('class CScriptDispatchID\n')
end=header.index('class CScriptEngine;',start)
text=(root/'plugins.cpp').read_text()
names=text[text.index('const string ON_PLUGIN_INSTALL'):text.index('CPlugin::CPlugin (')]
declarations='\n'.join('extern const string '+name+';' for name in re.findall(r'^const string (\w+)\s*\(',names,re.M))
sequence=re.search(r'^#define DEFAULT_PLUGIN_SEQUENCE[^\n]*',header,re.M).group(0)
(out/'plugin_dispatch.h').write_text('// Original plugins.h dispatch metadata.\n'+sequence+'\n'+header[start:end]+'\n'+declarations+'\nextern string PluginCallbacksNames[];\n')
(out/'plugin_names.inc').write_text('// Keep original names/table together: cross-unit initialization order is unspecified.\n'+names)
start=text.index('DISPID CPlugin::GetPluginDispid (')
end=text.index('void RemoveTrailingBackslash (',start)
region=text[start:end]
matches=list(re.finditer(r'^(?:DISPID|void|bool) CPlugin::(?:GetPluginDispid|ExecutePluginScript(?:Rtn)?)\s*\(',region,re.M))
assert len(matches)==7
pieces=[]
for index,match in enumerate(matches):
    function=region[match.start():matches[index+1].start() if index+1<len(matches) else len(region)]
    if 'GetPluginDispid' in match[0]:
        pieces.append(function);continue
    call=function.index('->IsLua ()')
    branch=function.rfind('    if (',0,call)
    opening=function.index('{',call)
    level=1;closing=opening+1
    while level:
        if function[closing]=='{':level+=1
        elif function[closing]=='}':level-=1
        closing+=1
    # Native creation rejects unavailable languages; retain the original Lua
    # marshaling, timing/counts, return conversion and missing-handler fallback.
    prefix=function[:branch]
    prefix+='    if (!m_ScriptEngine->IsLua()) ThrowErrorException("This native plugin engine cannot execute the selected language");\n'
    tail='\n    }\n'+('  return true;\n' if function.startswith('bool') else '')+'}\n'
    pieces.append(prefix+function[branch:closing]+tail)
start=text.index('void CMUSHclientDoc::SendToAllPluginCallbacks (const string & sName)')
end=text.index('  }  // end of CMUSHclientDoc::SendToAllPluginCallbacks',text.index('// this sends two numbers',start))
end+=len('  }  // end of CMUSHclientDoc::SendToAllPluginCallbacks')
pieces.append(text[start:end])
pieces.append('''
PluginImportContext::~PluginImportContext() {
    CPlugin *saved=m_pDoc?m_pDoc->m_CurrentPlugin:nullptr;
    if(m_pDoc)m_pDoc->m_CurrentPlugin=this;
    if(m_pDoc&&m_pDoc->onPluginClosing)m_pDoc->onPluginClosing(*this);
    m_ScriptEngine=nullptr;m_nativeScriptOwner.reset();
    if(m_pDoc)m_pDoc->m_CurrentPlugin=saved==this?nullptr:saved;
    DELETE_MAP(m_TimerMap,CTimer);DELETE_MAP(m_TriggerMap,CTrigger);
    DELETE_MAP(m_AliasMap,CAlias);DELETE_MAP(m_VariableMap,CVariable);
}
''')
(out/'plugin_callbacks.inc').write_text('// Original plugins.cpp callback dispatch.\n'+'\n'.join(pieces))
