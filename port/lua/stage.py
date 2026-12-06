#!/usr/bin/env python3
"""Stage original Lua lookup, protected-call and script dispatch routines."""
from pathlib import Path
import sys
import subprocess
subprocess.run([sys.executable,str(Path(__file__).with_name('stage-plugin-loader.py')),sys.argv[1]],check=True)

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

def span(filename, start, end, encoding="utf-8"):
    text = (root / filename).read_text(encoding=encoding)
    assert text.count(start) == 1, (filename, start)
    a = text.index(start)
    b = text.index(end, a)
    return text[a:b]

with (out / 'lua_calls.cpp').open('a') as file:
    file.write(span('scripting/lua_scripting.cpp', 'void CallLuaCFunction (', '// end of CallLuaCFunction') + '// end of CallLuaCFunction\n')

# Keep function lookup, parameter/style/wildcard marshaling, error disabling,
# action-source tracking and timing in the original implementation.
pieces = [
    span('Utilities.cpp', 'void MakeTableItem (lua_State *L, const char * name, const CString & str)', '// make date table item'),
    span('Utilities.cpp', 'bool GetNestedFunction (lua_State * L,', '  } // end of FindLuaFunction') + '  } // end of FindLuaFunction',
    span('scripting/lua_scripting.cpp', 'void CScriptEngine::CloseLua ()', '// send some code to Lua'),
    span('scripting/lua_scripting.cpp', 'bool CScriptEngine::ParseLua (', '// For Lua we will simply use'),
    span('scripting/lua_scripting.cpp', 'DISPID CScriptEngine::GetLuaDispid (', 'void LuaError ('),
    span('scripting/lua_scripting.cpp', 'bool CScriptEngine::ExecuteLua (DISPID & dispid,  //', '// bugfix thanks to Twisol'),
]
# Use the original deferred-trigger global in the selected world's or plugin's Lua state.
style_runs = span('ProcessPreviousLine.cpp', '// if Lua, add style info to script space',
                  '      lua_setglobal (L, "TriggerStyleRuns");')
pieces.append('void CScriptEngine::SetTriggerStyleRuns(CPaneLine &StyledLine) {\n'
              '    if(!L)return;\n' + style_runs[style_runs.index('      lua_newtable(L);'):] +
              '      lua_setglobal (L, "TriggerStyleRuns");\n}')
constants = [] # Shared original plugin names live together in the core unit.
(out / 'lua_engine_original.cpp').write_text(
    '#include "engine.h"\nnamespace mushworld {\n'
    '#define UMessageBox PortMessageBox\n' + '\n'.join(constants + pieces) +
    '\n#undef UMessageBox\n}\n')

# Export only document methods already connected to their original native
# implementation. Each Lua wrapper and table entry still comes from upstream.
import re
methods = (root / 'scripting/lua_methods.cpp').read_text()
names = ['GetSelectionStartLine','GetSelectionEndLine','GetSelectionStartColumn','GetSelectionEndColumn',
         'Bookmark','GetLineCount','GetLineInfo','GetStyleInfo','GetRecentLines','GetLinesInBufferCount','AddToMapper','AddMapperComment','GetMappingCount','GetMappingItem','GetMappingString',
         'DeleteLastMapItem','DeleteAllMapItems','EnableMapping','GetMapping','SetMapping',
         'Execute', 'Send', 'SendImmediate', 'SendNoEcho', 'SetVariable',
    'Accelerator', 'AcceleratorTo', 'AcceleratorList', 'EditDistance', 'Metaphone',
    'AddSpellCheckWord', 'SpellCheck', 'SpellCheckCommand', 'SpellCheckDlg',
         'DeleteVariable', 'GetVariableList', 'GetOption', 'SetOption',
         'GetOptionList', 'GetAlphaOptionList', 'GetLoadedValue', 'GetDefaultValue', 'GetCurrentValue',
         'GetDeviceCaps', 'GetSystemMetrics', 'GetSysColor', 'Debug',
         'DoCommand', 'GetInternalCommandsList', 'GetHostAddress', 'GetHostName', 'GetFrame', 'ResetIP', 'SetFrameBackgroundColour', 'Transparency', 'SetToolBarPosition', 'AddFont',
         'Base64Decode', 'Base64Encode', 'FixupEscapeSequences', 'FixupHTML', 'MakeRegularExpression',
         'Replace', 'StripANSI', 'TranslateGerman', 'TranslateDebug', 'Trim',
         'GetUniqueID', 'GetUniqueNumber', 'CreateGUID', 'GetScriptTime', 'Hash', 'ErrorDesc', 'OpenBrowser', 'Help', 'Hyperlink', 'SetInputFont', 'SetOutputFont',
         'GetLogInput', 'SetLogInput', 'GetLogNotes', 'SetLogNotes', 'GetLogOutput', 'SetLogOutput', 'LogSend',
         'GetWorld', 'GetWorldById', 'GetWorldList', 'GetWorldIdList', 'GetVariable', 'GetAlphaOption', 'SetAlphaOption',
         'Menu','SendToNotepad','AppendToNotepad','ReplaceNotepad','GetNotepadText','GetNotepadLength',
         'GetNotepadList','ActivateNotepad','SaveNotepad','CloseNotepad','NotepadReadOnly',
         'GetTrace','SetTrace','TraceOut','SetUnseenLines','GenerateName','ReadNamesFile',
         'ShowInfoBar','InfoClear','InfoBackground','InfoColour','InfoFont','Info',
         'GetNotepadWindowPosition','MoveNotepadWindow',
         'GetMainWindowPosition','GetWorldWindowPosition','MoveMainWindow','MoveWorldWindow','SetWorldWindowStatus','NotepadSaveMethod','NotepadColour','NotepadFont',
         'ChangeDir', 'SetCursor', 'FlashIcon', 'ResetStatusTime', 'Simulate', 'GetInfo', 'GetGlobalOption', 'GetGlobalOptionList', 'Note', 'Tell', 'ColourNote', 'ColourTell', 'NoteColourName', 'NoteColourRGB',
         'NoteStyle', 'GetNoteStyle', 'AnsiNote', 'NoteHr',
         'GetNoteColour', 'SetNoteColour', 'GetNoteColourFore', 'SetNoteColourFore', 'GetNoteColourBack', 'SetNoteColourBack', 'ChatNote', 'GetPluginID', 'GetPluginName',
         'GetPluginVariable', 'GetPluginVariableList', 'LoadPlugin', 'ReloadPlugin',
         'UnloadPlugin', 'EnablePlugin', 'PluginSupports', 'IsPluginInstalled',
         'SaveState', 'BroadcastPlugin', 'CallPlugin', 'GetPluginList', 'GetPluginInfo',
         'UdpListen', 'UdpSend', 'GetUdpPort', 'UdpPortList',
         'ChatAcceptCalls', 'ChatStopAcceptingCalls', 'ChatCall', 'ChatCallzChat',
         'ChatDisconnect', 'ChatDisconnectAll', 'ChatGetID', 'ChatMessage', 'GetChatList',
         'ChatEverybody', 'ChatGroup', 'ChatID', 'ChatNameChange', 'ChatPasteEverybody',
         'ChatPasteText', 'ChatPersonal', 'GetChatInfo',
         'ChatSendFile', 'ChatStopFileTransfer',
         'ChatPing', 'ChatPeekConnections', 'ChatRequestConnections', 'GetChatOption', 'SetChatOption',
         'AddAlias', 'DeleteAlias', 'EnableAlias', 'GetAlias', 'GetAliasList',
         'IsAlias', 'GetAliasInfo', 'DeleteTemporaryAliases', 'EnableAliasGroup',
         'DeleteAliasGroup', 'GetAliasOption', 'SetAliasOption', 'GetAliasWildcard',
         'AddTrigger', 'AddTriggerEx', 'DeleteTrigger', 'EnableTrigger', 'IsTrigger',
         'GetTrigger', 'GetTriggerInfo', 'GetTriggerList', 'GetTriggerOption',
         'SetTriggerOption', 'GetTriggerWildcard', 'DeleteTemporaryTriggers',
         'EnableTriggerGroup', 'DeleteTriggerGroup', 'StopEvaluatingTriggers',
         'AddTimer', 'DeleteTimer', 'EnableTimer', 'IsTimer', 'ResetTimer', 'ResetTimers',
         'GetTimer', 'GetTimerInfo', 'GetTimerList', 'GetTimerOption', 'SetTimerOption',
         'DeleteTemporaryTimers', 'EnableTimerGroup', 'DeleteTimerGroup',
         'DoAfter', 'DoAfterNote', 'DoAfterSpeedWalk', 'DoAfterSpecial',
         'GetPluginAliasList', 'GetPluginAliasInfo', 'GetPluginAliasOption',
         'GetPluginTriggerList', 'GetPluginTriggerInfo', 'GetPluginTriggerOption',
         'GetPluginTimerList', 'GetPluginTimerInfo', 'GetPluginTimerOption',
         'ArrayClear', 'ArrayCount', 'ArrayCreate', 'ArrayDelete', 'ArrayDeleteKey',
         'ArrayExists', 'ArrayExport', 'ArrayExportKeys', 'ArrayGet', 'ArrayGetFirstKey',
         'ArrayGetLastKey', 'ArrayImport', 'ArrayKeyExists', 'ArrayListAll',
         'ArrayListKeys', 'ArrayListValues', 'ArrayList', 'ArraySet', 'ArraySize',
         'DatabaseOpen', 'DatabaseClose', 'DatabasePrepare', 'DatabaseFinalize',
         'DatabaseColumns', 'DatabaseStep', 'DatabaseError', 'DatabaseColumnName',
         'DatabaseColumnText', 'DatabaseColumnValue', 'DatabaseColumnType',
         'DatabaseTotalChanges', 'DatabaseChanges', 'DatabaseLastInsertRowid',
         'DatabaseList', 'DatabaseInfo', 'DatabaseExec', 'DatabaseColumnNames',
         'DatabaseColumnValues', 'DatabaseGetField', 'DatabaseReset',
         'WindowCreate','WindowDelete','WindowShow','WindowPosition','WindowResize','WindowList',
         'WindowSetPixel','WindowGetPixel','WindowSetZOrder','WindowRectOp','WindowLine',
         'WindowAddHotspot','WindowDeleteHotspot','WindowDeleteAllHotspots','WindowHotspotList','WindowHotspotInfo',
         'WindowMoveHotspot','WindowHotspotTooltip','WindowDragHandler','WindowScrollwheelHandler',
         'WindowTransformImage','WindowCreateImage','WindowImageOp','WindowCircleOp','WindowArc','WindowBezier','WindowPolygon','WindowMenu',
         'WindowBlendImage','WindowMergeImageAlpha','WindowFilter','WindowGradient',
         'WindowLoadImage','WindowLoadImageMemory','WindowDrawImageAlpha','WindowGetImageAlpha',
         'WindowDrawImage','WindowImageFromWindow','WindowImageList','WindowImageInfo',
         'WindowWrite','WindowInfo','WindowFontList','WindowFontInfo','WindowFont','WindowText','WindowTextWidth','Repaint',
         'BlendPixel', 'FilterPixel', 'MtSrand', 'MtRand', 'ColourNameToRGB', 'RGBColourToName',
         'ImportXML', 'ExportXML', 'Reset', 'GetEntity', 'SetEntity', 'GetXMLEntity',
         'ANSI', 'AdjustColour', 'PickColour',
         'GetNormalColour', 'SetNormalColour', 'GetBoldColour', 'SetBoldColour',
         'GetCustomColourText', 'SetCustomColourText', 'GetCustomColourBackground', 'SetCustomColourBackground',
         'GetCustomColourName', 'SetCustomColourName', 'MapColour', 'MapColourList', 'GetMapColour', 'SetBackgroundColour', 'SetBackgroundImage', 'SetForegroundImage', 'GetSoundStatus', 'PlaySound', 'PlaySoundMemory', 'StopSound', 'Sound', 'CloseLog', 'FlushLog', 'IsLogOpen', 'OpenLog', 'WriteLog',
         'EvaluateSpeedwalk', 'ReverseSpeedwalk', 'RemoveBacktracks', 'GetRemoveMapReverses', 'SetRemoveMapReverses',
         'Queue', 'GetQueue', 'DiscardQueue', 'GetSpeedWalkDelay', 'SetSpeedWalkDelay',
         'GetNotes', 'SetNotes', 'Open', 'Activate', 'ActivateClient', 'SetTitle', 'SetMainTitle', 'SetStatus', 'Pause', 'Redraw', 'DeleteOutput', 'DeleteLines', 'SetScroll', 'SetSelection', 'TextRectangle', 'EnableGroup', 'DeleteGroup', 'Save', 'SetChanged', 'GetClipboard', 'SetClipboard', 'GetWorldID', 'WorldName', 'WorldAddress', 'WorldPort', 'Version', 'IsConnected',
         'GetReceivedBytes', 'GetSentBytes', 'Connect', 'Disconnect', 'GetConnectDuration', 'GetEchoInput', 'SetEchoInput',
         'GetCommandList', 'GetCommand', 'SetCommand', 'PushCommand', 'PasteCommand',
         'SelectCommand', 'SetCommandSelection', 'SetCommandWindowHeight', 'ShiftTabCompleteItem', 'DeleteCommandHistory', 'SendPush', 'SendSpecial', 'SendPkt']
wrappers = []
entries = []
for name in names:
    start = 'static int L_' + name + ' (lua_State *L)'
    end = '} // end of L_' + name
    if name=='SetUnseenLines': end='\n//----------------------------------------'
    if name in ('GetNormalColour','SetNormalColour','GetBoldColour','SetBoldColour','GetSpeedWalkDelay','SetSpeedWalkDelay'):
        end='} // end of ' + name
    if name in ('GetNoteColour','SetNoteColour','GetNoteColourFore','SetNoteColourFore','GetNoteColourBack','SetNoteColourBack'):
        end='} // end of ' + name
    if name=='WindowTextWidth': end='} // end of WindowTextWidth'
    if name in ('SpellCheckCommand','ResetIP'): end='} // end of '+name
    if name in ('GetNotepadWindowPosition','GetMainWindowPosition','GetWorldWindowPosition'):
        get_position={
            'GetNotepadWindowPosition':'doc(L)->GetNotepadWindowPosition(my_checkstring(L,1),position)',
            'GetMainWindowPosition':'doc(L)->GetWorldWindowPosition(1,optboolean(L,1,0),position)',
            'GetWorldWindowPosition':'doc(L)->GetWorldWindowPosition(my_optnumber(L,1,1),optboolean(L,3,0),position)',
        }[name]
        # Motif supplies geometry without exposing the editor or its shell.
        wrapper = start + """ {
  WorldOptions::ShellGeometry position;
  if (!""" + get_position + """)
    return 0;
  lua_newtable(L);
  MakeTableItem(L, "left", position.left);
  MakeTableItem(L, "top", position.top);
  MakeTableItem(L, "width", position.width);
  MakeTableItem(L, "height", position.height);
  return 1;
}"""
    else:
        wrapper=span('scripting/lua_methods.cpp', start, end) + end
    if name=='Open':
        wrapper=wrapper.replace('  doc (L);','  auto *world=doc(L);')
        wrapper=wrapper.replace('CDocument * pnewDoc = App.OpenDocumentFile (my_checkstring (L, 1));',
                                'const bool opened=world->OpenWorldFile(my_checkstring(L,1));')
        wrapper=wrapper.replace('pnewDoc != NULL','opened')
    if name=='Save':
        start_body=wrapper.index('  CString strOldName')
        end_body=wrapper.index('  return 1;',start_body)
        wrapper=wrapper[:start_body]+(
            '  const bool copy=optboolean(L,2,0);\n'
            '  const char *name=copy?my_checkstring(L,1):my_optstring(L,1,"");\n'
            '  lua_pushboolean(L,!pDoc->SaveWorldFile(name,copy));\n')+wrapper[end_body:]
    if name=='ReverseSpeedwalk':
        wrapper=wrapper.replace('  doc (L);', '  auto *world=doc(L);')
        wrapper=wrapper.replace('CMUSHclientDoc::DoReverseSpeedwalk', 'world->DoReverseSpeedwalk')
    if name=='CallPlugin':
        wrapper=wrapper.replace('pPlugin->m_ScriptEngine->L', 'static_cast<CScriptEngine*>(pPlugin->m_ScriptEngine)->L')
    if name=='Sound':
        wrapper=wrapper.replace('  lua_pushnumber (L, pDoc->Sound (',
            '  if(lua_gettop(L)>1){\n'
            '    const char *filename=my_checkstring(L,1);\n'
            '    const auto volume=my_optnumber(L,2,100), plays=my_optnumber(L,3,1), priority=my_optnumber(L,5,-1);\n'
            '    const auto continuation=my_optnumber(L,6,-1);\n'
            '    const bool valid=volume>=0 && volume<=100 && plays>=-1 && plays<=2147483647.0 && '
            'volume==int(volume) && plays==int(plays) && '
            'priority>=-1 && priority<=100 && priority==int(priority) && '
            '(continuation==-1 || continuation==0 || continuation==1);\n'
            '    std::vector<std::string> alternatives;\n'
            '    if(valid && lua_istable(L,7)){\n'
            '      const size_t count=lua_objlen(L,7);\n'
            '      for(size_t i=1;i<=count;++i){\n'
            '        lua_rawgeti(L,7,i);size_t length=0;\n'
            '        const char *path=lua_tolstring(L,-1,&length);\n'
            '        if(path && length && strlen(path)==length)alternatives.emplace_back(path,length);\n'
            '        lua_pop(L,1);\n'
            '      }\n'
            '    }\n'
            '    lua_pushnumber(L,valid?pDoc->SoundWithSettings(filename,int(volume),int(plays),'
            'lua_toboolean(L,4)?1:0,int(priority),int(continuation),alternatives):eBadParameter);\n'
            '    return 1;\n  }\n  lua_pushnumber (L, pDoc->Sound (')
    if name in ('GetLineInfo','GetStyleInfo'):
        wrapper=wrapper.replace('pDoc->m_LineList.GetCount ()','pDoc->GetLinesInBufferCount ()').replace('pDoc->m_LineList.GetAt (pDoc->GetLinePosition (iLine - 1))','pDoc->GetOutputLine(iLine)')
        wrapper=wrapper.replace('pLine->m_nLineNumber','pDoc->OutputLineNumber(iLine,*pLine)')
        wrapper=wrapper.replace('COleDateTime (pLine->m_theTime.GetTime ())','pLine->m_theTime.Format("%x %X")')
    wrappers.append(wrapper)
    found = re.findall(r'^\s*\{"' + name + r'",\s+L_' + name + r'\},', methods, re.M)
    assert len(found) == 1, name
    entries.append(found[0])
error_description=span('scripting/methods/methods_info.cpp','BSTR CMUSHclientDoc::ErrorDesc(','}  // end of CMUSHclientDoc::ErrorDesc')+'}'
legacy_hash=span('scripting/methods/methods_utilities.cpp','BSTR CMUSHclientDoc::Hash(','}   // end of CMUSHclientDoc::Hash')+'}'
sha_header=(root/'scripting/shs.h').read_text().replace('unsigned long','uint32_t').replace('#define LITTLE_ENDIAN','')

# Keep the original global preference names, types, defaults and list order.
global_options = (root / 'globalregistryoptions.cpp').read_text()
global_rows = re.findall(r'^\{ GLB_(?:ALPHA_)?OPT\s*\([^)]*\),\s*("[^"]+"),\s*(.*?)\s*\},', global_options, re.M)
assert global_rows and len(global_rows) == len(re.findall(r'^\{ GLB_', global_options, re.M))
# Numeric values of the original Win32 font weight and application enums.
global_constants = {'FW_NORMAL': '400', 'ICON_PLACEMENT_TASKBAR': '0',
                    'CMUSHclientApp::eRefreshBoth': '2',
                    'PAREN_NEST_BRACES | PAREN_BACKSLASH_ESCAPES | PAREN_PERCENT_ESCAPES': 'mushworld::defaultParenMatchFlags'}
global_entries = []
for name, value in global_rows:
    value = global_constants.get(value, value)
    if value.startswith('"'):
        global_entries.append(f'    {{{name}, {value}, 0}},')
    else:
        global_entries.append(f'    {{{name}, nullptr, {value}}},')

global_methods = r"""
namespace {
struct GlobalOption {
    const char *name;
    const char *textDefault;
    long numberDefault;
};
constexpr GlobalOption globalOptions[] = {
""" + '\n'.join(global_entries) + r"""
};
}
NativeStringVariant WorldOptions::GetGlobalOption(LPCTSTR name) {
    for(const auto &option : globalOptions) {
        if(strcasecmp(name, option.name) != 0) continue;
        CString stored;
        const bool found = onGlobalOption && onGlobalOption(option.name, stored);
        if(option.textDefault)
            return NativeStringVariant(found ? stored : CString(option.textDefault));
        NativeStringVariant value;
        SetUpVariantLong(value, found ? std::strtol(stored, nullptr, 10) : option.numberDefault);
        return value;
    }
    return {};
}

NativeStringVariant WorldOptions::GetGlobalOptionList() {
    NativeValueArray result;
    result.CreateOneDim(VT_VARIANT, std::size(globalOptions));
    long index = 0;
    for(const auto &option : globalOptions) {
        const NativeStringVariant name{CString(option.name)};
        result.PutElement(&index, &name);
        ++index;
    }
    return result.Detach();
}
"""

def debuggerCommand(method):
    body = (root / 'dialogs/DebugLuaDlg.cpp').read_text().split('void CDebugLuaDlg::'+method+'()', 1)[1]
    command = body.split('DoLua (L,', 1)[1].split(');', 1)[0]
    return command.strip()

bindings = [
    global_methods,
    span('scripting/lua_methods.cpp', 'const char mushclient_typename[]', '/*---'),
    span('scripting/lua_methods.cpp', 'LUALIB_API void *isudata', '// helper function for pushing results'),
    span('scripting/lua_methods.cpp', 'string concatArgs (', '//----- My checking routines'),
    span('scripting/lua_methods.cpp','int pushBstr (','// helper function for things like print'),
    span('scripting/lua_methods.cpp', 'LUALIB_API int my_argerror', '//----------------------------------------\n//  world.Accelerator'),
    # Keep original primitive conversion arms. Native dates are epoch seconds;
    # owned vectors replace SAFEARRAY storage without exposing a COM ABI.
    'int pushVariant(lua_State *L, NativeStringVariant &v) { switch(v.vt) {\n' +
    span('scripting/lua_methods.cpp', '    case VT_BSTR:', '    case VT_DATE:') +
    '    case VT_DATE: lua_pushnumber(L,v.date); break;\n'
    '    case (VT_ARRAY + VT_VARIANT): { lua_newtable(L);\n'
    '      for(size_t i=0;i<v.array->size();++i) {\n'
    '        pushVariant(L,(*v.array)[i]);lua_rawseti(L,-2,i+1); }\n'
    '      VariantClear(&v);break; }\n' +
    span('scripting/lua_methods.cpp', '    default:\n      lua_pushnil (L);', '  } // end of pushVariant') +
    '  } // end of pushVariant',
    span('scripting/lua_methods.cpp', 'static int our_exit_function (', 'int DisableDLLs ('),
    r"""static int debugNotepadNote(lua_State *L){
      const char *text=luaL_checkstring(L,3);
      if(auto *world=doc(L)){
        const string line=string(text)+"\n";
        world->AppendToNotepad("Lua Debugging",line.c_str());
        world->ActivateNotepad("Lua Debugging");
      }
      return 0;
    }

    static int our_lua_debug_function(lua_State *L){
      auto *world=doc(L);
      if(!world || !world->onScriptDebugger)return luaL_error(L,"The native Lua debugger needs a world window");
      lua_getglobal(L,LUA_DBLIBNAME);
      if(!lua_istable(L,-1))return luaL_error(L,"Cannot debug, no debug table");
      lua_pop(L,1);
      lua_getglobal(L,"ColourNote");
      if(!lua_isfunction(L,-1)){
        lua_pushcfunction(L,debugNotepadNote);
        lua_setglobal(L,"ColourNote");
      }
      lua_pop(L,1);

      bool aborted=false;
      {
        ScriptDebugSession session;
        lua_Debug caller{};
        if(lua_getstack(L,1,&caller) && lua_getinfo(L,"nSulf",&caller)){
          session.source=caller.short_src;
          session.kind=caller.what?caller.what:"";
          if(caller.name){
            session.name=caller.name;
            if(caller.namewhat && *caller.namewhat)session.name+=" ("+string(caller.namewhat)+")";
          }
          session.firstLine=caller.linedefined;
          session.lastLine=caller.lastlinedefined;
          session.currentLine=caller.currentline;
          session.upvalues=caller.nups;
          char address[2+2*sizeof(void*)+1];
          snprintf(address,sizeof(address),"%p",lua_topointer(L,-1));
          session.function=address;
          lua_pop(L,1);
        }

        const auto run=[&](const string &command){
          const int top=lua_gettop(L);
          if(luaL_loadbuffer(L,command.data(),command.size(),"Debug command") ||
             CallLuaWithTraceBack(L,0,0)){
            const char *error=lua_tostring(L,-1);
            if(world->onScriptError)world->onScriptError(error?error:"Lua debug command failed");
          }
          lua_settop(L,top);
        };
        session.evaluate=run;""" +
    "session.showLocals=[&]{run("+debuggerCommand("OnShowLocals")+");};\n" +
    "session.showUpvalues=[&]{run("+debuggerCommand("OnShowUps")+");};\n" +
    "session.showTraceback=[&]{run("+debuggerCommand("OnTraceback")+");};\n" +
    r"""        aborted=world->onScriptDebugger(session);
      }
      if(aborted)return luaL_error(L,"Script aborted");
      return 0;
    }""",
    span('scripting/lua_methods.cpp', 'int DisableDLLs (', '  } // end of DisableDLLs') + '  } // end of DisableDLLs',
    span('scripting/lua_methods.cpp', 'static void GetDatabaseColumnValue (', '  }  // end of GetDatabaseColumnValue')+'  }  // end of GetDatabaseColumnValue',
    span('scripting/lua_methods.cpp', 'static flags_pair miniwindow_flags []', 'extern const struct luaL_Reg *ptr_xmllib;'),
    'void MakeTableItem(lua_State *,const char *,const CString &);\n'
    'void MakeTableItem(lua_State *,const char *,double);\n',
    span('Utilities.cpp','void MakeTableItemBool (','/*'),
    span('scripting/lua_methods.cpp','static bool DoStyle (','static int L_GetStyleInfo ('),
    legacy_hash.replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()',''),
    *wrappers,
    r"""static int L_QueueMspDownload(lua_State *L){
      auto *world=doc(L);
      const char *url=my_checkstring(L,1),*root=my_checkstring(L,2),*file=my_checkstring(L,3);
      const int stream=lua_toboolean(L,4)?1:0;
      const double volume=my_optnumber(L,5,100),plays=my_optnumber(L,6,1),priority=my_optnumber(L,7,50);
      const int continuation=lua_toboolean(L,8)?1:0;
      const bool valid=volume>=0 && volume<=100 && (plays==-1 || (plays>=1 && plays<=2147483647.0)) &&
          priority>=0 && priority<=100;
      const bool queued=valid && world->onMspDownload && world->onMspDownload(url,root,file,stream,
          int(volume),int(plays),int(priority),continuation);
      lua_pushboolean(L,queued);
      return 1;
    }""",
    span('scripting/lua_methods.cpp', 'static int l_print (', 'int world2string ('),
    r"""static int msgbox(lua_State *L){
      const char *message=luaL_checkstring(L,1);
      const char *title=luaL_optstring(L,2,"MUSHclient");
      const char *type=luaL_optstring(L,3,"ok");
      const char *icon=luaL_optstring(L,4,"!");
      const int defaultButton=luaL_optint(L,5,1);
      luaL_argcheck(L,strlen(message)<=1000,1,"message too long");
      luaL_argcheck(L,strlen(title)<=100,2,"title too long");
      static const std::map<string,std::vector<string>> buttons={
        {"ok",{"ok"}},{"abortretryignore",{"abort","retry","ignore"}},
        {"okcancel",{"ok","cancel"}},{"retrycancel",{"retry","cancel"}},
        {"yesno",{"yes","no"}},{"yesnocancel",{"yes","no","cancel"}}
      };
      const auto found=buttons.find(type);
      if(found==buttons.end())return luaL_error(L,"msgbox type unknown");
      const char symbol=tolower(static_cast<unsigned char>(icon[0]));
      if(!symbol || !strchr("?!i.",symbol))return luaL_error(L,"msgbox icon unknown");
      if(defaultButton<1 || defaultButton>3)return luaL_error(L,"msgbox default button must be 1, 2 or 3");
      auto *world=doc(L);
      const auto result=world->onScriptMessageBox
          ? world->onScriptMessageBox(message,title,found->second,symbol,defaultButton) : "other";
      lua_pushlstring(L,result.data(),result.size());
      return 1;
    }

    static int scriptInput(lua_State *L,bool multiline){
      const char *message=luaL_checkstring(L,1);
      const char *title=luaL_optstring(L,2,"MUSHclient");
      const char *initial=luaL_optstring(L,3,"");
      const char *font=luaL_optstring(L,4,"");
      const int fontSize=luaL_optint(L,5,9);
      luaL_argcheck(L,strlen(message)<=1000,1,"message too long");
      luaL_argcheck(L,strlen(title)<=100,2,"title too long");
      auto *world=doc(L);
      if(!world->onScriptInputBox){lua_pushnil(L);return 1;}
      const bool options=lua_istable(L,6);
      const auto number=[&](const char *name,int minimum){
        if(!options)return 0;
        lua_getfield(L,6,name);
        const int value=luaL_optint(L,-1,0);
        lua_pop(L,1);
        return value>0?std::max(minimum,std::min(value,32767)):0;
      };
      const auto flag=[&](const char *name){
        if(!options)return false;
        lua_getfield(L,6,name);
        const bool value=optboolean(L,-1,0);
        lua_pop(L,1);
        return value;
      };
      const auto text=[&](const char *name,const char *fallback){
        if(!options)return fallback;
        lua_getfield(L,6,name);
        return luaL_optstring(L,-1,fallback);
      };
      const int width=number("box_width",180),height=number("box_height",125);
      const int promptWidth=number("prompt_width",10),promptHeight=number("prompt_height",12);
      const int replyWidth=number("reply_width",10),replyHeight=number("reply_height",10);
      const int maxLength=number("max_length",1),okWidth=number("ok_button_width",1);
      const int cancelWidth=number("cancel_button_width",1);
      const bool readOnly=flag("read_only"),noDefault=flag("no_default");
      const char *ok=text("ok_button","OK"),*cancel=text("cancel_button","Cancel");
      int validator=LUA_NOREF;
      if(options){
        lua_getfield(L,6,"validate");
        if(!lua_isnil(L,-1))luaL_checktype(L,-1,LUA_TFUNCTION);
        validator=luaL_ref(L,LUA_REGISTRYINDEX);
      }
      ScriptInputBox box{message,title,initial,font,ok,cancel,fontSize,width,height,
        promptWidth,promptHeight,replyWidth,replyHeight,maxLength,okWidth,cancelWidth,
        readOnly,noDefault,multiline,{}};
      if(validator>=0)box.validate=[&](const string &reply){
        lua_rawgeti(L,LUA_REGISTRYINDEX,validator);
        lua_pushlstring(L,reply.data(),reply.size());
        const bool failed=lua_pcall(L,1,1,0)!=0;
        if(failed && world->onScriptError){
          const char *error=lua_tostring(L,-1);
          world->onScriptError(error?error:"Input validation failed");
        }
        const bool accepted=!failed && lua_toboolean(L,-1);
        lua_pop(L,1);
        return accepted;
      };
      const auto result=world->onScriptInputBox(box);
      luaL_unref(L,LUA_REGISTRYINDEX,validator);
      if(result)lua_pushlstring(L,result->data(),result->size());
      else lua_pushnil(L);
      return 1;
    }
    static int inputbox(lua_State *L){return scriptInput(L,false);}
    static int editbox(lua_State *L){return scriptInput(L,true);}""",
    r"""static int selectListItems(lua_State *L,ScriptSelectionMode mode){
      const bool multiple=mode==ScriptSelectionMode::multiple;
      const char *message=luaL_checkstring(L,1);
      const char *title=luaL_optstring(L,2,"MUSHclient");
      luaL_argcheck(L,strlen(message)<=1000,1,"message too long");
      luaL_argcheck(L,strlen(title)<=100,2,"title too long");
      luaL_checktype(L,3,LUA_TTABLE);
      const bool defaults=!lua_isnoneornil(L,4);
      if(defaults){
        if(multiple)luaL_checktype(L,4,LUA_TTABLE);
        else luaL_argcheck(L,lua_isstring(L,4),4,"expected string or number");
      }
      auto *world=doc(L);
      if(!world->onScriptListBox){lua_pushnil(L);return 1;}

      // Retain original keys and labels in Lua until argument processing is
      // complete. Converting a key in place can disrupt lua_next.
      lua_settop(L,4);
      lua_newtable(L);
      const int keys=lua_gettop(L);
      lua_newtable(L);
      const int text=lua_gettop(L);
      lua_newtable(L);
      const int marked=lua_gettop(L);
      lua_pushnil(L);
      int count=0;
      while(lua_next(L,3)!=0){
        if(!lua_isstring(L,-2) || !lua_isstring(L,-1))
          return luaL_error(L,"choices must have string or number keys and values");
        ++count;
        lua_pushvalue(L,-2);
        lua_rawseti(L,keys,count);
        lua_pushvalue(L,-1);
        lua_rawseti(L,text,count);
        bool selected=false;
        if(defaults && multiple){
          lua_pushvalue(L,-2);
          lua_gettable(L,4);
          selected=lua_toboolean(L,-1);
          lua_pop(L,1);
        }else if(defaults)selected=lua_rawequal(L,-2,4);
        lua_pushboolean(L,selected);
        lua_rawseti(L,marked,count);
        lua_pop(L,1);
      }
      std::vector<string> labels;
      std::vector<int> initial;
      labels.reserve(count);
      for(int i=1;i<=count;++i){
        lua_rawgeti(L,text,i);
        size_t length=0;
        const char *value=lua_tolstring(L,-1,&length);
        labels.emplace_back(value,length);
        lua_pop(L,1);
        lua_rawgeti(L,marked,i);
        if(lua_toboolean(L,-1))initial.push_back(i);
        lua_pop(L,1);
      }
      const auto selected=world->onScriptListBox(message,title,labels,initial,mode);
      if(!selected || (!multiple && selected->empty()))lua_pushnil(L);
      else if(!multiple)lua_rawgeti(L,keys,selected->front());
      else{
        lua_newtable(L);
        for(const int position:*selected){
          lua_rawgeti(L,keys,position);
          lua_pushboolean(L,1);
          lua_rawset(L,-3);
        }
      }
      return 1;
    }
    static int choose(lua_State *L){return selectListItems(L,ScriptSelectionMode::dropdown);}
    static int listbox(lua_State *L){return selectListItems(L,ScriptSelectionMode::single);}
    static int multilistbox(lua_State *L){return selectListItems(L,ScriptSelectionMode::multiple);}""",
    r"""static int filepicker(lua_State *L){
      const char *title=luaL_optstring(L,1,"");
      const char *name=luaL_optstring(L,2,"");
      const char *extension=luaL_optstring(L,3,"");
      const bool save=optboolean(L,5,false);
      const bool haveFilters=!lua_isnoneornil(L,4);
      if(haveFilters){
        luaL_checktype(L,4,LUA_TTABLE);
        for(lua_pushnil(L);lua_next(L,4)!=0;lua_pop(L,1)){
          if(lua_type(L,-2)!=LUA_TSTRING || lua_type(L,-1)!=LUA_TSTRING)
            return luaL_error(L,"table of filters must contain string suffix and description pairs");
        }
      }
      auto *world=doc(L);
      if(!world->onScriptFilePicker){lua_pushnil(L);return 1;}
      ScriptFilePicker options{title,name,extension,save,{}};
      if(haveFilters){
        for(lua_pushnil(L);lua_next(L,4)!=0;lua_pop(L,1))
          options.filters.emplace_back(lua_tostring(L,-2),lua_tostring(L,-1));
      }
      const auto path=world->onScriptFilePicker(options);
      if(path)lua_pushlstring(L,path->data(),path->size());
      else lua_pushnil(L);
      return 1;
    }""",
    r"""static int fontpicker(lua_State *L){
      const char *name=luaL_optstring(L,1,"");
      const int size=luaL_optint(L,2,10);
      const long colour=luaL_optlong(L,3,0);
      auto *world=doc(L);
      if(!world->onScriptFontPicker){lua_pushnil(L);return 1;}
      const auto picked=world->onScriptFontPicker(name,size,colour);
      if(!picked){lua_pushnil(L);return 1;}
      lua_newtable(L);
      MakeTableItem(L,"name",CString(picked->name.c_str()));
      MakeTableItem(L,"style",CString(picked->style.c_str()));
      MakeTableItem(L,"size",picked->size);
      MakeTableItem(L,"colour",picked->colour);
      MakeTableItem(L,"bold",picked->bold);
      MakeTableItem(L,"italic",picked->italic);
      MakeTableItem(L,"underline",picked->underline);
      MakeTableItem(L,"strikeout",picked->strikeout);
      MakeTableItem(L,"charset",0.0);
      return 1;
    }""",
    r"""static int timer(lua_State *L){
      mushregexp::LARGE_INTEGER counter;
      mushregexp::QueryPerformanceCounter(&counter);
      lua_pushnumber(L,static_cast<double>(counter.QuadPart)/1000000000.0);
      return 1;
    }""",
    r"""static int getfontfamilies(lua_State *L){
      auto *world=doc(L);
      lua_newtable(L);
      if(world->onFontFamilies){
        for(const auto &family:world->onFontFamilies()){
          lua_pushlstring(L,family.data(),family.size());
          lua_pushboolean(L,1);
          lua_rawset(L,-3);
        }
      }
      return 1;
    }""",
    'static const luaL_Reg worldlib[] = {\n' + '\n'.join(entries) + '\n{"QueueMspDownload",L_QueueMspDownload},\n{NULL,NULL}};',
    span('scripting/lua_methods.cpp', 'int world2string (', 'static flags_pair miniwindow_flags []'),
    error_description.replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()',''),
]
register = span('scripting/lua_methods.cpp', 'int RegisterLuaRoutines (lua_State *L)', '  // our print function')
register = register.replace('RegisterLuaRoutines', 'RegisterNativeLuaRoutines')
register += span('scripting/lua_methods.cpp', '  // our print function', '  // see manual, 28.2')
register += span('scripting/lua_methods.cpp', '  luaL_newmetatable (L, mushclient_typename)', '  // add xml reader to utils lib')
register += r"""
  static const luaL_Reg desktopUtilities[]={
    {"getfontfamilies",getfontfamilies},{"timer",timer},
    {"inputbox",inputbox},{"editbox",editbox},{"msgbox",msgbox},{"choose",choose},{"listbox",listbox},
    {"multilistbox",multilistbox},{"fontpicker",fontpicker},{"filepicker",filepicker},{nullptr,nullptr}
  };
  luaL_register(L,"utils",desktopUtilities);
  lua_pop(L,1);
  return 0;
}
"""
# Reuse the original COLORREF/HSL transform and world palette accessors.
palette=span('Utilities.cpp','long AdjustColour (long Colour, short Method)','void SetDefaultAnsiColours (')
adjustments=span('stdafx.h','  ADJUST_COLOUR_NO_OP = 0,','  ADJUST_COLOUR_MORE_COLOUR // 5')
palette='enum {\n'+adjustments+'  ADJUST_COLOUR_MORE_COLOUR\n};\n'+palette
palette+=span('scripting/methods/methods_colours.cpp','long CMUSHclientDoc::GetNormalColour(', 'void CMUSHclientDoc::MapColour(')
palette+=span('scripting/methods/methods_colours.cpp','BSTR CMUSHclientDoc::GetCustomColourName(', '}   // end of CMUSHclientDoc::SetCustomColourName')+'}\n'
palette=palette.replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('strResult.AllocSysString()', 'strResult')
palette+='long WorldOptions::AdjustColour(long colour,short method){return mushworld::AdjustColour(colour,method); }\n'

# The two pixel operators share the application-wide original Mersenne Twister.
(out / 'pixel_original.cpp').write_text(
    '#include "engine.h"\n#include "Color.h"\n#include "blending.h"\n#include <cmath>\n'
    'namespace mushworld {\nusing std::min; using std::max;\n'
    '#include "scripting/mt19937ar.c"\n#undef M\n#undef N\n'
    '#define CMUSHclientDoc WorldOptions\n' + palette +
    span('scripting/methods/methods_colours.cpp', 'long CMUSHclientDoc::ColourNameToRGB(',
         '/*').replace('BSTR CMUSHclientDoc::', 'CString CMUSHclientDoc::').replace('strResult.AllocSysString()', 'strResult') +
    span('scripting/methods/methods_utilities.cpp', 'void CMUSHclientDoc::MtSrand(',
         '}   // end of CMUSHclientDoc::MtRand') + '}\n' +
    span('scripting/methods/methods_miniwindows.cpp', 'long CMUSHclientDoc::FilterPixel(',
         'long CMUSHclientDoc::WindowMergeImageAlpha(') + '\n#include "miniwindow_pen.inc"\n#include "../display/miniwindow_bitmap.inc"\n#include "miniwindow_original.inc"\n}\n')
# Keep the original command implementations for diagnostics whose underlying
# world state is already provided by the native port.
debug_source=(root / 'world_debug.cpp').read_text()
debug_cases=[
    ('colours','colours256','colours (or colors)'),
    ('colours256','ansi','colours256 (or colors256)'),
    ('ansi','custom_colours','ansi'),
    ('custom_colours','entities','custom_colours (or custom_colors)'),
    ('entities','server_entities','entities'),
    ('server_entities','elements','server_entities'),
    ('elements','server_elements','elements'),
    ('server_elements','actions','server_elements'),
    ('actions','commands','actions'),
    ('commands','aliases','commands'),
    ('aliases','triggers','aliases'),
    ('triggers','options','triggers'),
    ('options','alpha_options','options'),
    ('alpha_options','global_options','alpha_options'),
    ('global_options','option_info','global_options'),
    ('option_info','included_options','option_info'),
    ('included_options','variables','included_options'),
    ('variables','arrays','variables'),
    ('arrays','plugins','arrays'),
    ('plugins','internal_commands','plugins'),
    ('internal_commands','info','internal_commands'),
    ('info','summary','info'),
    ('summary','panes','summary'),
]

def debug_marker(command):
    return 'if (strcmp (Command, "'+command+'") == 0'

def debug_case(command, following):
    start=debug_marker(command)
    end='else '+debug_marker(following)
    assert debug_source.count(start)==1 and debug_source.count(end)==1,(command,following)
    case=debug_source[debug_source.index(start):debug_source.index(end)]
    if command=='summary':
        case=case.split('#ifdef PANE',1)[0]
    return case.rstrip()

debug_cases_source='\n  else '.join(debug_case(command,following)
                                      for command,following,_ in debug_cases)
option_case=debug_case('option_info','included_options')
debug_cases_source=debug_cases_source.replace(option_case,
    debug_marker('option_info')+') ShowOptionInfo();')
debug_cases_source=debug_cases_source.replace(debug_case('included_options','variables'),
    debug_marker('included_options')+') ShowIncludedOptions();')
debug_cases_source=debug_cases_source.replace(debug_case('global_options','option_info'), r'''if (strcmp (Command, "global_options") == 0) {
      const auto names = GetGlobalOptionList();
      if (names.array)
        for (const auto &name : *names.array) {
          CString text;
          if (DebugInfoText(GetGlobalOption(name.bstrVal), text))
            Note(CFormat("%35s = %s", (LPCTSTR)name.bstrVal, (LPCTSTR)text));
        }
    }''')
debug_cases_source=debug_cases_source.replace(debug_case('internal_commands','info'), r'''if (strcmp (Command, "internal_commands") == 0) {
      const auto names = GetInternalCommandsList();
      if (names.array) {
        for (const auto &name : *names.array) Note(name.bstrVal);
        iCount = static_cast<int>(names.array->size());
      }
      Note(TFormat("%i internal command%s.", PLURAL (iCount)));
    }''')
for command,following,server in [('elements','server_elements','false'),('server_elements','actions','true')]:
    replacement=debug_marker(command)+") {\n"
    replacement+="      if(onMxpElementReport)\n"
    replacement+="        for(const auto &line:onMxpElementReport("+server+"))Note(line);\n"
    replacement+="    }"
    debug_cases_source=debug_cases_source.replace(debug_case(command,following),replacement)
debug_cases_source=debug_cases_source.replace(debug_case('actions','commands'), r'''if (strcmp (Command, "actions") == 0) {
      if (onDebugActionReport)
        for (const auto &line : onDebugActionReport()) Note(line);
      else
        Note("0 actions.");
    }''')
debug_cases_source=debug_cases_source.replace(debug_case('commands','aliases'), r'''if (strcmp (Command, "commands") == 0) {
      std::vector<CString> history;
      for (POSITION pos = commandView.m_msgList.GetHeadPosition(); pos;)
        history.push_back(commandView.m_msgList.GetNext(pos));
      for (const auto &command : history) Note(command);
      iCount = static_cast<int>(history.size());
      Note(TFormat("%i command%s.", PLURAL (iCount)));
    }''')
debug_cases_source=debug_cases_source.replace(debug_case('info','summary'), r'''if (strcmp (Command, "info") == 0) {
      for (; InfoTypes[iCount].iInfoType; ++iCount) {
        const auto &item = InfoTypes[iCount];
        const auto value = GetInfo(item.iInfoType);
        CString text;
        if (DebugInfoText(value, text))
          Note(CFormat("%03i: %s = %s", item.iInfoType, item.sDescription, (LPCTSTR)text));
        else
          Note(CFormat("%s = (UNIMPLEMENTED INFO TYPE)", item.sDescription));
      }
      Note(TFormat("%i info item%s.", PLURAL (iCount)));
    }''')
summary=debug_case('summary','panes')
def summary_replace(start,end,code):
    global summary
    a=summary.index(start)
    b=summary.index(end,a)
    summary=summary[:a]+code+summary[b:]

summary_replace('    CTimeSpan ts =','    // show included library versions',r'''    const auto now = CTime::GetCurrentTime().GetTime();
    Note(TFormat("Client running for:  %s", (LPCTSTR)DebugElapsed(now - App.m_whenClientStarted.GetTime())));
    Note(TFormat("World opened for:    %s", (LPCTSTR)DebugElapsed(now - m_whenWorldStarted.GetTime())));
    if (IsConnected())
      Note(TFormat("World connected for: %s", (LPCTSTR)DebugElapsed(GetConnectDuration())));

    struct utsname system;
    if (uname(&system) >= 0)
      Note(TFormat("Operating system: %s %s (%s)", system.sysname, system.release, system.machine));

''')
summary_replace('    // commands typed','    Note (TFormat ("Commands in command history:',r'''    nTotal = commandView.m_msgList.GetCount();
''')
summary_replace('    CRect r (0,','    ColourNote  (SCRIPTERRORCONTEXTFORECOLOUR, "", "-- Miscellaneous --");',r'''    const long width = GetInfo(281).lVal, height = GetInfo(280).lVal;
    const long fontWidth = GetInfo(213).lVal, fontHeight = GetInfo(212).lVal;
    Note(TFormat("Output pixels: width %ld, height %ld, font width: %ld, font height: %ld",
                 width, height, fontWidth, fontHeight));
    if (fontWidth > 0 && fontHeight > 0)
      Note(TFormat("               can show %ld characters, wrapping at column %ld, height %ld lines.",
                   width / fontWidth, static_cast<long>(m_nWrapColumn), height / fontHeight));
    Note(TFormat("Output buffer: %ld of %ld lines.", GetLinesInBufferCount(), m_maxlines));

''')
summary=summary.replace('    int i;','    const DebugProtocol protocol = onDebugProtocol ? onDebugProtocol() : DebugProtocol{};')
summary=summary.replace('XSTRING(PCRE_MAJOR.PCRE_MINOR)','mushregexp::pcre_version ()').replace('SQLITE_VERSION','sqlite3_libversion ()').replace('ZLIB_VERSION','zlibVersion ()')
summary=summary.replace('__int64','long long').replace('%I64d','%lld')
summary=summary.replace('sMxpModes [m_iUseMXP]','debugMxpModes [m_iUseMXP]')
summary=summary.replace('eOnCommandMXP && eOnCommandMXP <= eNoMXP','0 && m_iUseMXP < 4')
summary=summary.replace('TranslateTime (','Translate (')
summary=summary.replace('MUSHCLIENT_VERSION));','(LPCTSTR) MUSHCLIENT_VERSION));')
summary=summary.replace('          m_strScriptPrefix,','          (LPCTSTR) m_strScriptPrefix,')
summary=summary.replace('\n    elapsed_time;\n','\n').replace('    if (!m_bEditScriptWithNotepad)\n      Note (TFormat ("Editor path: %s", (LPCTSTR) m_strScriptEditor));','')
summary=summary.replace('m_bNAWS))','protocol.naws))')
summary=summary.replace('m_total_lines));','GetInfo(201).lVal));')
summary=summary.replace('    Note (TFormat ("This connection: Sent %ld lines, received %ld lines.", m_nTotalLinesSent, m_nTotalLinesReceived));',
                        '    Note (TFormat ("This connection: Sent %ld lines.", m_nTotalLinesSent));')
summary=summary.replace('SHOW_TRUE (m_bMXP )','SHOW_TRUE (GetInfo(104).boolVal)').replace('SHOW_TRUE (m_bPuebloActive)','SHOW_TRUE (GetInfo(105).boolVal)')
for field,number in [('m_iMXPtags',210),('m_iMXPentities',211),('m_iMXPerrors',209)]:
    summary=summary.replace(field,'static_cast<long long>(GetInfo('+str(number)+').lVal)')
for field,member in [('m_nTotalCompressed','compressed'),('m_nTotalUncompressed','uncompressed'),
                     ('m_iCompressionTimeTaken','compressionTime'),('m_bCompress','compressing'),
                     ('m_nCount_IAC_DO','doCount'),('m_nCount_IAC_DONT','dontCount'),
                     ('m_nCount_IAC_WILL','willCount'),('m_nCount_IAC_WONT','wontCount'),
                     ('m_nCount_IAC_SB','subCount')]:
    summary=re.sub(r'\b'+field+r'\b','protocol.'+member,summary)
summary=summary.replace('MiniWindowMapIterator win_it','auto win_it').replace('tDatabaseMapIterator db_it','auto db_it')
summary=summary.replace('HotspotMapIterator hit','auto hit').replace('FontMap::const_iterator fit','auto fit').replace('ImageMap::const_iterator  imit','auto imit')
summary=summary.replace('pWindow->GetFonts ()','pWindow->fonts').replace('pWindow->GetImages ()','pWindow->m_Images')
summary=summary.replace('(LPCSTR) strLanguage','(LPCTSTR) strLanguage')
summary=summary.replace('toupper (strLanguage [0])','toupper ((unsigned char) strLanguage [0])')
summary=summary.replace('int nHotspots','long nHotspots').replace('int nFonts','long nFonts').replace('int nImages','long nImages')
summary=summary.replace('m_AcceleratorToCommandMap.size ()','static_cast<long>(m_AcceleratorToCommandMap.size())')
summary=summary.replace('"** SQLite3 databases: %i", m_Databases.size ()','"** SQLite3 databases: %lu", static_cast<unsigned long>(m_Databases.size())')
summary=summary.replace('for (i = 0; i < MAX_SOUND_BUFFERS; i++)\n      if (m_pDirectSoundSecondaryBuffer [i])',
                        'for (short i = 1; i <= MAX_SOUND_BUFFERS; ++i)\n      if (GetSoundStatus(i) >= 0)')
summary=summary.replace('Hyperlink (','Hyperlink_Helper (')
summary=re.sub(r'("cyan", "", 0)\);',r'\1, 0);',summary)
debug_cases_source=debug_cases_source.replace(debug_case('summary','panes'),summary)

def debug_define(name):
    line=next(line for line in (root/'stdafx.h').read_text().splitlines()
              if line.startswith('#define '+name+' '))
    return line+'\n'

summary_helpers=(
    ''.join(debug_define(name) for name in ('DEBUG_PLUGIN_ID','SCRIPTERRORCONTEXTFORECOLOUR','MIN_TIMER_INTERVAL'))+
    span('world_debug.cpp','#define SHOW_TRUE(x)','static char * sColourNames')+
    span('world_debug.cpp','static char * sMxpModes','// compare-less for colours')
       .replace('static char * sMxpModes','static const char * debugMxpModes')+
    r'''static CString DebugElapsed(long seconds) {
  if (seconds < 0) seconds = 0;
  return TFormat("%ldd %02ldh %02ldm %02lds",
                 seconds / 86400, (seconds / 3600) % 24, (seconds / 60) % 60, seconds % 60);
}
''')

# Preserve the original Telnet option names and negotiation display.
telnet_list=span('world_debug.cpp','  else if (strAction == "telnetlist")',
                '    }   // end of telnetlist')+'    }\n'
for side in ('sent','got'):
    for name in ('DONT','DO','WILL','WONT'):
        telnet_list=telnet_list.replace('m_bClient_'+side+'_IAC_'+name,
                                      'protocol.'+side+name.title())
telnet_list=telnet_list.replace('    map<int,string> telnet_meanings;',
    '    const auto protocol = onDebugProtocol ? onDebugProtocol() : DebugProtocol{};\n'
    '    std::map<int,string> telnet_meanings;')

summary_helpers+=debug_define('SCRIPTERRORFORECOLOUR')
debug_list=span('world_debug.cpp','  if (strAction == "triggerlist")',
                '  else if (strAction == "acceleratorlist")')
# Preserve timers with the same firing time.
debug_list=debug_list.replace('map<double,CTimer *>','std::multimap<double,CTimer *>')
debug_list=debug_list.replace('sortedTimers [pTimer->tFireTime.GetTime ()] = pTimer;',
                              'sortedTimers.emplace(pTimer->tFireTime.GetTime(),pTimer);')
debug_list=debug_list.replace('for (pos = GetTimerMap ()','for (POSITION pos = GetTimerMap ()')
debug_list=debug_list.replace('sortedVariables [(LPCTSTR) strVariableName] = strContents;',
                              'sortedVariables [strVariableName.str()] = strContents.str();')
debug_list=debug_list.replace('else if (strAction == "callbacklist")',
                              'else if (strAction == "callbacklist" && m_CurrentPlugin)')
debug_list=debug_list.replace('PLURAL (sortedVariables.size ())',
                              'static_cast<int>(sortedVariables.size()), sortedVariables.size() == 1 ? "" : "s"')
debug_list=debug_list.replace('%10I64i call%s.', '%10lld call%s.').replace(
    'PLURAL (it->second._count)', 'static_cast<long long>(it->second._count), it->second._count == 1 ? "" : "s"')
debug_list=re.sub(r'PLURAL(?:ES)? \((i\w+)\)',
                  lambda m:m[1]+', '+m[1]+' == 1 ? "" : "'+('es' if m[0].startswith('PLURALES') else 's')+'"',
                  debug_list)
debug_list=debug_list.replace('Hyperlink (','Hyperlink_Helper (').replace('"cyan", "", 0);','"cyan", "", 0, 0);')
debug_list=re.sub(r'\.Left \(m_nWrapColumn - (\d+)\)',r'.Left (std::max(0, m_nWrapColumn - \1))',debug_list)

debug_objects=span('world_debug.cpp','  else if (strAction == "showtrigger")',
                   '  else if (strAction == "editplugin")')
for kind in ('Trigger','Alias','Timer'):
    start=debug_objects.index('    char * p = NULL;')
    end=debug_objects.index('    DebugShow',start) if kind!='Timer' else debug_objects.index('    CmcDateTimeSpan ts',start)
    debug_objects=debug_objects[:start]+(
        '    CArchive archive;\n'
        '    Save_One_'+kind+'_XML(archive, p'+kind+');\n'
        '    ColourNote(SCRIPTERRORCONTEXTFORECOLOUR, "", CFormat("------ '+kind+': %s ------", (LPCTSTR)strArgument));\n'
        '    Note("");\n    Note(archive.str().c_str());\n    Note("");\n\n')+debug_objects[end:]
debug_objects=re.sub(r'(p(?:Alias|Trigger)->regexp->m_iMatchAttempts)\);',r'static_cast<long>(\1));',debug_objects)

summary_drilldown=r'''
void WorldOptions::DebugHelper(const CString &strAction, CString strArgument) {
  CPlugin *saved = m_CurrentPlugin;
  struct RestorePlugin {
    CPlugin *&current;
    CPlugin *previous;
    ~RestorePlugin() { current = previous; }
  } restore{m_CurrentPlugin,saved};
  m_CurrentPlugin = nullptr;

  CString strPluginID;
  if (strArgument.GetLength() >= 26 && strArgument.Left(1) == "_" && strArgument.Mid(25,1) == "_" &&
      IsPluginID(strArgument.Mid(1,24))) {
    strPluginID = strArgument.Left(26);
    const CString id = strArgument.Mid(1,24);
    strArgument = strArgument.Mid(26);
    m_CurrentPlugin = GetPlugin(id);
    if (!m_CurrentPlugin) {
      Note(TFormat("Plugin ID %s does not exist.", (LPCTSTR)id));
      return;
    }
    if (strAction != "editplugin") {
      Note("");
      ColourNote(SCRIPTERRORCONTEXTFORECOLOUR, "", TFormat("(For plugin: %s)", (LPCTSTR)m_CurrentPlugin->m_strName));
      if (!m_CurrentPlugin->m_bEnabled)
        ColourNote(SCRIPTERRORFORECOLOUR, "", TFormat("Warning: Plugin '%s' disabled.", (LPCTSTR)m_CurrentPlugin->m_strName));
    }
  } else
    Note("");

  strArgument.MakeLower();
  CString enabledFore = "#0080FF";
  const CString disabledFore = "gray";
  if (m_iNoteTextColour < MAX_CUSTOM) enabledFore = ColourToName(m_customtext[m_iNoteTextColour]);
'''+debug_list+r'''
  else if (strAction == "acceleratorlist") {
    const auto accelerators = AcceleratorList();
    if (accelerators.array)
      for (const auto &entry : *accelerators.array) Note(entry.bstrVal);
  }
'''+telnet_list+debug_objects+r'''
  else if (strAction == "editscript") {
    if (onDebugEditSource && !m_strScriptFilename.IsEmpty()) onDebugEditSource(m_strScriptFilename);
  } else if (strAction == "editplugin") {
    if (onDebugEditSource && m_CurrentPlugin) onDebugEditSource(m_CurrentPlugin->m_strSource);
  } else
    Note(TFormat("DebugHelper: %s, %s", (LPCTSTR)strAction, (LPCTSTR)strArgument));
}
'''+span('world_debug.cpp','#define DEBUG_LABEL_WIDTH','void CMUSHclientDoc::DebugShowD')+r'''
void WorldOptions::DebugShowD(LPCTSTR label, double value) {
  DebugShow(label, (LPCTSTR)CFormat("%1.6f", value));
}
#undef DEBUG_LABEL_WIDTH
#undef DEBUG_PLUGIN_ID
#undef SCRIPTERRORCONTEXTFORECOLOUR
#undef SCRIPTERRORFORECOLOUR
#undef MIN_TIMER_INTERVAL
#undef SHOW_TRUE
#undef SHOW_TRUE_LC
'''
# The native CTime wrapper formats in local time without Win32 accessors.
summary_drilldown=summary_drilldown.replace(
    'void CMUSHclientDoc::DebugShow (const char * sTitle, const CTime theDate)\n  {\n'
    '  ColourTell  (SCRIPTERRORCONTEXTFORECOLOUR, "", CFormat ("%*s: ", DEBUG_LABEL_WIDTH, sTitle) );\n'
    '  if (theDate.GetTime () == 0)\n    Note (Translate ("Never"));\n'
    '  else\n    Note (CFormat ("%02i:%02i:%02i", theDate.GetHour (), theDate.GetMinute (), theDate.GetSecond ()));',
    'void CMUSHclientDoc::DebugShow (const char * sTitle, const CTime theDate)\n  {\n'
    '  if (theDate.GetTime() == 0) DebugShow(sTitle, "Never");\n'
    '  else DebugShow(sTitle, (LPCTSTR)theDate.Format("%T"));')
debug_cases_source=(debug_cases_source
    .replace('std::basic_string<TCHAR>(strColourName)','strColourName.str()')
    .replace('PLURAL (iCount)','iCount, iCount == 1 ? "" : "s"')
    .replace('PLURALES (iCount)','iCount, iCount == 1 ? "" : "es"')
    .replace('PLURALIE (iCount)','iCount, iCount == 1 ? "y" : "ies"')
    .replace('SHOW_TRUE (p->m_bEnabled)','p->m_bEnabled ? "yes" : "NO"')
    .replace('multimap<COLORREF, string, colour_less>','std::multimap<COLORREF, string, colour_less>')
    .replace('i + 1, m_strCustomColourName [i]','i + 1, (LPCTSTR) m_strCustomColourName [i]'))
# Note hyperlinks use the original local-command and plugin-call grammar.
# Motif identifies note lines independently of links received from the MUD.
note_link_validators=span('Utilities.cpp','bool IsPluginID (','// find the last occurrence of c')
note_link_validators=note_link_validators.replace('bool IsPluginID','static bool IsPluginID')
note_link_validators=note_link_validators.replace('bool IsSubName','static bool IsSubName')
note_link_validators=note_link_validators.replace('isxdigit (*p)','isxdigit ((unsigned char) *p)')
note_link_validators=note_link_validators.replace('isalnum (*p)','isalnum ((unsigned char) *p)')
link_constants='\n'.join(re.findall(r'^#define (?:PLUGIN_UNIQUE_ID_LENGTH|DEBUG_PLUGIN_ID) +(?:[0-9]+|"[a-f0-9]+")',
                                    (root/'stdafx.h').read_text(),re.M))+'\n'
assert link_constants.count('#define') == 2
note_link_action=span('mushview.cpp','          if (strAction.GetLength () >= PLUGIN_UNIQUE_ID_LENGTH + 5',
                      '          } // end of note hyperlink')
note_link_action=note_link_action.replace('pDoc->','')
note_link_action=link_constants+note_link_validators+(
    'void WorldOptions::ExecuteNoteHyperlink(CString strAction) {\n'+note_link_action+'}\n'
    '#undef PLUGIN_UNIQUE_ID_LENGTH\n#undef DEBUG_PLUGIN_ID\n')
debug_helpers=(
    note_link_action+summary_helpers+
    span('world_debug.cpp','static char * sColourNames','static char * sMxpModes')
        .replace('static char *','static const char *')+
    span('world_debug.cpp','// compare-less for colours','VARIANT CMUSHclientDoc::Debug')
        .replace(' : binary_function<COLORREF, COLORREF, bool>','')+
    'static '+span('Utilities.cpp','CString GetSendToString (','}     // end of GetSendToString')+'}\n'+
    'static const struct { int iInfoType; const char *sDescription; } '+
    span('scripting/methods/methods_info.cpp','InfoTypes [] =','static void GetWindowWidth')+
    r'''static bool DebugInfoText(const NativeStringVariant &value, CString &text) {
  switch (value.vt) {
    case VT_BSTR: text = value.bstrVal; return true;
    case VT_I2: text = CFormat("%d", value.iVal); return true;
    case VT_I4: text = CFormat("%ld", value.lVal); return true;
    case VT_R4: text = CFormat("%.7g", value.fltVal); return true;
    case VT_R8: text = CFormat("%.15g", value.dblVal); return true;
    case VT_BOOL: text = value.boolVal ? "True" : "False"; return true;
    case VT_DATE: text = CTime(value.date).Format("%x %X"); return true;
    default: return false;
  }
}
''')
(out / 'world_debug_original.inc').write_text(debug_helpers+
    'NativeStringVariant WorldOptions::Debug(LPCTSTR Command) {\n  int iCount=0;\n  '+
    debug_cases_source+
    '\n  else {\n    Note("----- Debug commands available -----");\n'+
    ''.join('    Note("'+label+'");\n' for label in sorted(label for _,_,label in debug_cases))+
    '  }\n  return {};\n}\n'+summary_drilldown)


(out / 'lua_bindings_original.cpp').write_text(
    '#include "engine.h"\n#include "Color.h"\n#include "sound_limit.h"\n#include "../core/regexp_port.h"\n#include <stdint.h>\n#include <strings.h>\n#include <iterator>\n#include <sys/utsname.h>\n#include <png.h>\n#include <zlib.h>\nextern "C" {\n'+sha_header+'\n}\nnamespace mushworld {\n'
    '#define CMUSHclientDoc WorldOptions\n#define VARIANT NativeStringVariant\n#define BSTR CString\n'
    '#define SysFreeString(value) (value).Empty()\n'
    '#define DOCUMENT_STATE "mushclient.document"\n#define WORLD_LIBRARY "world"\n'
    '#define Translate_NoOp(s) s\n'
    'typedef struct { const char *key; int val; } flags_pair;\n'
    'typedef struct { int key; const char *val; } int_flags_pair;\n' +
    '#include "world_debug_original.inc"\n' + '\n'.join(bindings) + '\n' + register + '\n}\n')

# Keep original entry-point resolution and Lua callback argument preparation.
entry_points = span('scripting/scripting.cpp', 'void CMUSHclientDoc::FindGlobalEntryPoints (', 'void CMUSHclientDoc::OnGameImmediate()')
dialog = span('scripting/scripting.cpp', '  CMissingEntryPoints dlg;', '  return true;')
assert entry_points.count(dialog) == 1
entry_points = entry_points.replace(dialog,
    '  if(onScriptError)onScriptError(strErrorMessage);\n'
    '  else ColourNote("white","red",strErrorMessage);\n\n')
alias = span('evaluate.cpp', '  if (CheckScriptingAvailable ("Alias"', '    // prepare for the arguments, so far,')
trigger = span('doc.cpp', 'void CMUSHclientDoc::ExecuteTriggerScript (', 'long i = 1;')
trigger = trigger.replace('ExecuteTriggerScript', 'InvokeLuaTrigger')
timer = span('timers.cpp', '    if (!timer_item->strProcedure.IsEmpty ())', '      else\n        {\n        // prepare for the arguments')
timer = timer.replace('         continue;', '         return true;')
(out / 'lua_callbacks_original.cpp').write_text(
    '#include "engine.h"\nnamespace mushworld {\n#define CMUSHclientDoc WorldOptions\n' +
    entry_points +
    '\nbool WorldOptions::InvokeLuaAlias(CAlias *alias_item,const CString strCurrentLine) {\n' +
    alias + '\n    }\n  return false;\n}\n' + trigger + '\n}\n' +
    '\nbool WorldOptions::InvokeLuaTimer(CTimer *timer_item,const CString &strTimerName) {\n' +
    timer + '\n    }\n  return false;\n}\n}\n')

create = span('scripting/scripting.cpp', 'bool CMUSHclientDoc::CreateScriptEngine()', 'void CMUSHclientDoc::FindGlobalEntryPoints (')
create = create.replace('::TMessageBox', '::PortMessageBox')
allocation = '  m_ScriptEngine = new CScriptEngine (this, m_strLanguage);'
assert create.count(allocation) == 1
create = create.replace(allocation, allocation + '\n  m_nativeScriptOwner.reset(m_ScriptEngine);')
create, count = re.subn(r'delete m_ScriptEngine;\s+m_ScriptEngine = NULL;', 'DisableScripting ();', create)
assert count == 1
reload = span('scripting/scripting.cpp', 'void CMUSHclientDoc::OnScriptFileChanged(', 'DISPID CMUSHclientDoc::GetProcedureDispid (')
question = '::UMessageBox (strText, MB_YESNO | MB_ICONQUESTION) == IDYES'
assert reload.count(question) == 1
reload = reload.replace(question, 'ConfirmScriptReload (strText)')
sandbox = span('scripting/lua_scripting.cpp', '  // this is so useful I am adding it in (see check.lua)', '  } // end of OpenLuaDelayed')
completion_word=span('scripting/functionlist.cpp','CString GetSelectedFunction (','void ShowFunctionslist (')
completion_word=re.sub(r'(isalnum|isspace) \(strWindowContents \[([^\]]+)\]\)',
                       r'\1 (static_cast<unsigned char>(strWindowContents [\2]))',completion_word)
completion_lua=span('scripting/lua_scripting.cpp','static void BuildOneLuaFunction (','// sigh - luacom_open')
completion_catalogue=(
    '\nset<string> LuaFunctionsSet,LuaTablesSet;\n'+completion_lua+
    '\nvoid InitializeLuaCompletion(lua_State *L) {\n'
    'if(LuaFunctionsSet.empty()){BuildLuaFunctions(L);BuildLuaTables(L);}\n}\n')
progress=(root/'scripting/lua_progressdlg.cpp').read_text()
progress=progress[progress.index('const char progress_dlg_handle[]'):]
progress=progress.replace('CProgressDlg','NativeProgressDialog')
progress_start=progress.index('  NativeProgressDialog *pProgressDlg = new')
progress_new=progress[progress_start:progress.index('  return 1;\n  }  // end of Lprogress_new',progress_start)]
assert progress_new.count('pProgressDlg->Create ();')==1
progress=progress.replace(progress_new,'''  const char *title=luaL_optstring(L,1,"Progress ...");
  auto **ud=static_cast<NativeProgressDialog **>(lua_newuserdata(L,sizeof(NativeProgressDialog *)));
  *ud=nullptr;
  luaL_getmetatable(L,progress_dlg_handle);
  lua_setmetatable(L,-2);
  lua_getfield(L,LUA_REGISTRYINDEX,"mushclient.document");
  auto *doc=static_cast<WorldOptions *>(lua_touserdata(L,-1));
  lua_pop(L,1);
  try {
    if(doc && doc->onProgressDialog)*ud=doc->onProgressDialog(title).release();
    else *ud=new NativeProgressDialog;
  } catch(const std::exception &error) {
    lua_pushstring(L,error.what());
  }
  if(!*ud)return lua_error(L);
''')
# Original dictionary matching algorithms and Lua wrappers. Truncate the
# native owned strings rather than emulating CString's embedded terminators.
phonetic=(root/'Dmetaph.cpp').read_text().replace('#include "stdafx.h"','')
phonetic=phonetic.replace('#include "dmetaph.h"', '#include "Dmetaph.h"')
phonetic=phonetic.replace('char*   test;', 'const char* test;').replace('va_arg(sstrings, char*)', 'va_arg(sstrings, const char*)')
phonetic=phonetic.replace(r"metaph.SetAt(maxlength,'\0');", "metaph = metaph.Left(maxlength);")
phonetic=phonetic.replace(r"metaph2.SetAt(maxlength,'\0');", "metaph2 = metaph2.Left(maxlength);")
distance=span('Utilities.cpp','int EditDistance (const std::string source','}   // end of edit_distance')+'}\n'
distance=distance.replace('minimum<int>', 'std::min<std::size_t>')
distance=re.sub(r'(?<!::)\bmin\(', 'std::min(',distance)
spell_methods=span('scripting/methods/methods_spellchecker.cpp','BSTR CMUSHclientDoc::Metaphone(',
                   '}   // end of CMUSHclientDoc::EditDistance')+'}\n'
spell_methods=spell_methods.replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::')
spell_methods=spell_methods.replace('strResult.AllocSysString()','strResult').replace('::EditDistance (Source, Target)','mushworld::EditDistance (Source, Target)')
spell_utils=span('scripting/lua_utils.cpp','static int metaphone (','  }  // end of metaphone',encoding='latin-1')+'}\n'
spell_utils+=span('scripting/lua_utils.cpp','static int edit_distance (','}   // end of edit_distance',encoding='latin-1')+'}\n'
spell_utils+='''
int RegisterSpellUtilities(lua_State *L){
    static const luaL_Reg methods[]={
        {"edit_distance",edit_distance},{"metaphone",metaphone},
        {"spellcheckdialog",NativeSpellPrompt},{nullptr,nullptr}
    };
    luaL_register(L,"utils",methods);
    return 1;
}
'''
spell_workflow=span('scripting/methods/methods_spellchecker.cpp','VARIANT CMUSHclientDoc::SpellCheck(',
                    'BSTR CMUSHclientDoc::Metaphone(')
find_input=spell_workflow[spell_workflow.index('  CEdit * pEdit'):spell_workflow.index('  int nStartChar,')]
spell_workflow=spell_workflow.replace(find_input,'  auto *pEdit = &commandView.editor;\n\n')
spell_workflow=spell_workflow.replace('    CString strText;\n    bool bAll = GetSelection (pEdit, strText);',
    '    pEdit->Read();\n'
    '    const CString original = pEdit->text;\n'
    '    const bool bAll = pEdit->first == pEdit->last;\n'
    '    const int first = bAll ? 0 : pEdit->first;\n'
    '    const int last = bAll ? original.GetLength() : pEdit->last;\n'
    '    const CString strText = original.Mid(first,last-first);')
spell_workflow=spell_workflow.replace('      if (bAll)\n        pEdit->SetSel (0, -1, TRUE);\n      pEdit->ReplaceSel (p, true);',
    '      // Use the checked range even if the Motif dialog took the X selection.\n'
    '      if (!pEdit->ReplaceRange(first,last,p,original))\n        return 0;')
spell_workflow=spell_workflow.replace('LuaError (App.m_SpellChecker_Lua, "Run-time error", SPELLCHECKFUNCTION, "Command-line spell-check");',
    'LuaError (spellState, "Run-time error", "spellcheck", "Command-line spell-check", "", this);')
reset_spell=re.compile(r'lua_close \(App.m_SpellChecker_Lua\);\s*App.m_SpellChecker_Lua = NULL;\s*App.m_bSpellCheckOK = false;')
spell_workflow,count=reset_spell.subn('spell.Reset();',spell_workflow)
assert count==1
spell_workflow=spell_workflow.replace('App.m_SpellChecker_Lua','spellState').replace('App.m_bSpellCheckOK','spellState')
spell_workflow=spell_workflow.replace('SPELLCHECKFUNCTION','"spellcheck"')
spell_workflow,n=re.subn(r'(CMUSHclientDoc::(?:SpellCheck|SpellCheckDlg|SpellCheckCommand|AddSpellCheckWord)\([^\n]+\)\s*{)',
                         r'\1\n  SpellInvocation spell(*this);\n  lua_State *spellState=spell.state;',spell_workflow)
assert n==4
spell_workflow=spell_workflow.replace('VARIANT','NativeStringVariant').replace('VT_NativeStringVariant','VT_VARIANT')
spell_workflow=spell_workflow.replace('COleSafeArray','NativeValueArray').replace('COleVariant v (it->c_str ());','NativeStringVariant v{CString(it->c_str())};')
(out / 'lua_lifecycle_original.cpp').write_text(
    '#include "engine.h"\nnamespace mushworld {\n#define CMUSHclientDoc WorldOptions\n' + create + reload +
    span('doc.cpp', 'void CMUSHclientDoc::OnGameReloadScriptFile()', 'void CMUSHclientDoc::OnUpdateGameReloadScriptFile(') +
    span('doc.cpp', 'bool CMUSHclientDoc::SeeIfHandlerCanExecute (', 'BOOL CMUSHclientDoc::OpenSession (') +
    '\nvoid InitializeLuaEnvironment(CScriptEngine &engine) {\n'
    'lua_State *L=engine.L;WorldOptions *m_pDoc=engine.m_pDoc;\n'
    'auto ParseLua=[&](const CString &code,const CString &what){return engine.ParseLua(code,what);};\n' +
    sandbox + '\n}\n' + completion_word + completion_catalogue + progress +
    phonetic + '\n' + distance + spell_methods + spell_utils + spell_workflow + '}\n')
