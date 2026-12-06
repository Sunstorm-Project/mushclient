#!/usr/bin/env python3
"""Stage original XML orchestration, plugin lifecycle and state serialization."""
from pathlib import Path
import sys
import subprocess
subprocess.run([sys.executable,str(Path(__file__).with_name('stage-plugin-methods.py')),sys.argv[1]],check=True)

root=Path(__file__).resolve().parents[2];out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
def span(file,start,end):
    text=(root/file).read_text();assert text.count(start)==1,(file,start)
    a=text.index(start);return text[a:text.index(end,a)]
plugins=(root/'plugins.cpp').read_text()
constants='' # Original names/table are co-located in the core plugin_names.inc.
load=span('xml/xml_load_world.cpp','UINT CMUSHclientDoc::Load_World_XML (','void CMUSHclientDoc::LoadError (')
allocation='        m_CurrentPlugin->m_ScriptEngine = new CScriptEngine (this, m_CurrentPlugin->m_strLanguage);'
assert load.count(allocation)==1
load=load.replace(allocation,allocation+'\n        m_CurrentPlugin->m_nativeScriptOwner.reset(m_CurrentPlugin->m_ScriptEngine);')
insertion='      m_PluginList.insert (pit, m_CurrentPlugin);'
assert load.count(insertion)==1
load=load.replace(insertion,insertion+'\n      m_ownedPlugins.emplace_back(m_CurrentPlugin);')
includes=span('xml/xml_load_world.cpp','void CMUSHclientDoc::Load_Includes_XML (','void CMUSHclientDoc::Load_General_XML (')
start=includes.index('  CProgressDlg * pDlg = NULL;');end=includes.index('  // see if we have "include"',start)
includes=includes[:start]+includes[end:]
start=includes.index('    // move progress dialog along');end=includes.index('    try',start)
includes=includes[:start]+includes[end:]
includes=includes.replace('  delete pDlg;','')
# Original XML may use Windows separators. Keep its spelling for Save_Includes_XML.
remember='    strOriginalName = strFileName;'
assert includes.count(remember)==1
includes=includes.replace(remember, remember+'\n'+r'    strFileName.Replace("\\", "/");')
metadata=span('xml/xml_load_world.cpp','void CMUSHclientDoc::Load_Plugin_XML (','void CMUSHclientDoc::InternalLoadPlugin (')
# Plugin load progress is transient. The original frame call never changes the Lua status text.
metadata=metadata.replace('Frame.SetStatusMessageNow','if (onStatus) onStatus')
metadata=metadata.replace('p->m_strName);','(LPCTSTR) p->m_strName);')
state=span('plugins.cpp','bool CPlugin::SaveState (','  } // end of CPlugin::SaveState')+'  } // end of CPlugin::SaveState'
start=state.index('  // if some error, alert the media');end=state.index('  CPlugin * oldPlugin',start)
state=state[:start]+'''  if(!strError.IsEmpty()) {
    m_pDoc->ColourNote("white","red",TFormat("Plugin state folder %s %s",(LPCTSTR)strFilename,(LPCTSTR)strError));
    return true;
  }
'''+state[end:]
folder_check='  if (!CFile::GetStatus(strFolder, status))'
assert state.count(folder_check)==1
state=state.replace(folder_check,'''  bool folderExists = CFile::GetStatus(strFolder, status);
  // Create the native working-directory default on the first actual save.
  if (!folderExists && App.m_strDefaultStateFilesDirectory == "./state/" &&
      (mkdir(strFolder, 0700) == 0 || errno == EEXIST))
    folderExists = CFile::GetStatus(strFolder, status);
  if (!folderExists)''')
state=state.replace('    bError = false;','    ar->Flush();\n    f->Close();\n    bError = false;')
state=state.replace('catch (CMemoryException * e)','catch (const std::bad_alloc &)')
start=state.index('catch (const std::bad_alloc &)');end=state.index('catch (CArchiveException',start)
part=state[start:end].replace('    e->Delete ();','')
state=state[:start]+part+state[end:]
state=state.replace('::UMessageBox','::PortMessageBox')
destructor=span('plugins.cpp','CPlugin::~CPlugin ()','DISPID CPlugin::GetPluginDispid (')
close=destructor[destructor.index('  // change to this plugin'):destructor.index('  DELETE_MAP (m_TriggerMap, CTrigger);')]
close=close.replace('m_pDoc','plugin.m_pDoc').replace('m_PluginCallbacks','plugin.m_PluginCallbacks')
close=close.replace('= this;','= &plugin;').replace('  ExecutePluginScript (','  plugin.ExecutePluginScript (').replace('  SaveState ();','  plugin.SaveState ();')
pieces=[constants,span('xml/xml_load_world.cpp','#define DEFAULTS_LIT','#ifdef _DEBUG'),load,includes,metadata,
        span('xml/xml_load_world.cpp','void CMUSHclientDoc::InternalLoadPlugin (','  } // end of CMUSHclientDoc::InternalLoadPlugin')+'  } // end of CMUSHclientDoc::InternalLoadPlugin',
        span('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_World_XML (','void Save_XML_number ('),
        (root/'xml/xml_save_world.cpp').read_text().split('void CMUSHclientDoc::Save_Includes_XML (',1)[1],
        span('plugins.cpp','void  CMUSHclientDoc::PluginListChanged (','void CMUSHclientDoc::SendToAllPluginCallbacks ('),state,
        'void CloseNativePlugin(CPlugin &plugin) {\n'+close+'\n}\n',
        '#include "plugin_methods_original.inc"']
pieces[7]='void CMUSHclientDoc::Save_Includes_XML ('+pieces[7]
pieces[7]=pieces[7].replace('if ((strSource.Left (strPluginsPath.GetLength ()).CompareNoCase (strPluginsPath)) == 0)',
                          'if (strSource.Left (strPluginsPath.GetLength ()) == strPluginsPath)')
# MFC's CString varargs representation is not the native std::string ABI.
pieces[6]=pieces[6].replace('          FixHTMLString (CTime::GetCurrentTime()', '          (LPCTSTR) FixHTMLString (CTime::GetCurrentTime()')
pieces[6]=pieces[6].replace('NL, MUSHCLIENT_VERSION));','NL, (LPCTSTR) MUSHCLIENT_VERSION));')
import_xml=span('scripting/methods/methods_xml.cpp','long CMUSHclientDoc::ImportXML(','}  // end of CMUSHclientDoc::ImportXML')+'}'
import_xml=import_xml.replace('(unsigned char *)  XML','XML')
import_xml=import_xml.replace('catch (CArchiveException* )','catch (CArchiveException* error)').replace('iCount = -1;    // error parsing XML','error->Delete();\n    iCount = -1;    // error parsing XML')
pieces.append(import_xml)
pieces.append(span('xml/xml_serialize.cpp','void CMUSHclientDoc::Serialize_World_XML','/*'))
(out/'plugin_loader_original.cpp').write_text('''#include "engine.h"
#include <cerrno>
#include <sys/stat.h>
extern UINT iLineLastItemFound;
namespace mushworld {
extern CString strFileName;
extern UINT iErrorCount;
#define CMUSHclientDoc WorldOptions
#define UMessageBox PortMessageBox
#define NL "\\r\\n"
'''+ '\n'.join(pieces)+'\n}\n')
