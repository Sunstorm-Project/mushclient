#!/usr/bin/env python3
"""Stage upstream XML and world option logic for the native boundary.
For xmlparse.cpp only the three Windows include directives change.
Helpers are verbatim ranges from the original mixed UI/core translation units.
Fail if an anchor changes, rather than quietly compiling a different range.
"""
from pathlib import Path
import sys
import subprocess
subprocess.run([sys.executable,str(Path(__file__).resolve().parents[1]/"core/stage-regexp.py"),sys.argv[1]],check=True)
subprocess.run([sys.executable,str(Path(__file__).resolve().parent/"stage-plugins.py"),sys.argv[1]],check=True)
root=Path(__file__).resolve().parents[2]
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
subprocess.run([sys.executable,str(root/'port/core/stage-chat.py'),str(out)],check=True)
def read(name):return (root/name).read_text()
def between(name,start,end):
    s=read(name)
    assert s.count(start)==1,(name,start)
    a=s.index(start);b=s.index(end,a)
    return s[a:b]
subprocess.run([sys.executable,str(root/'port/display/stage-miniwindows.py'),str(out)],check=True)
s=read('xml/xmlparse.cpp')
for include in ['#include "stdafx.h"','#include "..\\MUSHclient.h"','#include "..\\doc.h"']:
    assert s.count(include)==1,include
    s=s.replace(include,'')
(out/'xmlparse.cpp').write_text('#include "platform.h"\n'+s)
helpers=[
 between('xml/xml_serialize.cpp','void SeeIfBase64 (CString & strText)','// returns true if clipboard'),
 between('Utilities.cpp','int getBase64Value(char code)','// to wrap at column 76'),
 between('Utilities.cpp','#define LONGDOUBLE_TYPE long double','#include <direct.h>'),
 between('mxp/mxputils.cpp','bool SetColour (const CString & strName','// takes a list of strings'),
 between('mxp/mxpinit.cpp','tMXP_colour MXP_colours []','void CMUSHclientApp::MXP_LoadElements'),
 between('Utilities.cpp','CString FixupEscapeSequences (','// end of FixupEscapeSequences')+'// end of FixupEscapeSequences',
]
# Guard the upstream end-of-input pointer arithmetic before exposing these helpers to Lua.
helpers[1]=helpers[1].replace('int i = strlen(p);','int i = strlen(p);\n  if (!i) return strResult;')
helpers[-1]=helpers[-1].replace('c = *(++p);','c = *(++p);\n      if (!c) break;')
(out/'helpers.cpp').write_text('#include "platform.h"\n'+'\n'.join(helpers))

# Reuse the original line-type filter, text matching and timestamp decoration.
(out/'recall_match.inc').write_text(between('doc.cpp',
    '      // check it was the right sort of line',
    '      } while (pos);  // end of looping through each line').replace(
        'regexec (regexp, strSearchLine)', 'mushregexp::regexec (regexp.get(), strSearchLine)'))

# Retain the trigger initialization from the original Display command.
multiline_trigger=between('mushview.cpp','void CMUSHView::OnDisplayMultilinetrigger()',
    '} // end of CMUSHView::OnDisplayMultilinetrigger')
multiline_trigger=multiline_trigger[multiline_trigger.index('CString strTriggerName;'):]
multiline_trigger=multiline_trigger.replace('pDoc->','').replace('!dlg.m_bMatchCase','!matchCase')
multiline_trigger=multiline_trigger.replace('trigger_item->regexp           = regexp;',
    'trigger_item->regexp           = regexp.release();')
(out/'multiline_trigger.inc').write_text(multiline_trigger)

highlight_trigger=between('mushview.cpp','void CMUSHView::OnDisplayHighlightphrase()',
                          '// end of CMUSHView::OnDisplayHighlightphrase')
highlight_trigger=highlight_trigger[highlight_trigger.index('CString strTriggerName;'):highlight_trigger.rfind('}')]
for before,after in {
    'pDoc->':'',
    'dlg.m_iColour - 1':'colour',
    '!dlg.m_bMatchCase':'!matchCase',
    'dlg.m_iOtherForeground':'foreground',
    'dlg.m_iOtherBackground':'background',
    '= regexp;':'= regexp.release();',
}.items():
    highlight_trigger=highlight_trigger.replace(before,after)
(out/'highlight_trigger.inc').write_text(highlight_trigger)

# Use upstream brace matching and its original global preference bits.
import re
paren_flags=re.findall(r'^#define\s+(PAREN_\w+)\s+(0x[0-9A-Fa-f]+)',read('MUSHclient.h'),re.M)
assert len(paren_flags)==7
paren_default=re.search(r'"ParenMatchFlags",\s*([^}]+)',read('globalregistryoptions.cpp')).group(1).strip()
(out/'paren_flags.h').write_text('enum : unsigned {\n'+
    ''.join(f'    {name}={value},\n' for name,value in paren_flags)+'};\n'+
    f'constexpr unsigned defaultParenMatchFlags={paren_default};\n')
brace=between('Utilities.cpp','#define DELIMS "{[()]}"','}  // end of FindMatchingBrace')+'}\n'
brace=brace.replace('void FindMatchingBrace (CEdit & ctlEdit, const bool bSelect)',
    'bool FindMatchingBrace (const CString &strBuf, int &first, int &last, bool bSelect, unsigned iFlags)')
brace=brace.replace('CString strBuf; // text of window\n','').replace('unsigned int iFlags = App.m_nParenMatchFlags;\n','')
start=brace.index('  // find the selection range')
end=brace.index('  pStartBuf =',start)
brace=brace[:start]+'  nEndChar=last;\n  nLength=strBuf.GetLength();\n\n'+brace[end:]
brace=re.sub(r'::MessageBeep \(MB_ICONEXCLAMATION\);\s*return;', 'return false;', brace)
# At either end of the string, keep the original scan within valid addresses.
brace=brace.replace('''           }    // end of skipping quotes
         }  // end of having a quote''','''           }    // end of skipping quotes
         if (!*p) break;
         }  // end of having a quote''',1)
brace=brace.replace('for (p--; p >= pStartBuf; p--)','for (; p > pStartBuf;)')
brace=brace.replace('    bBackwards = true;','    bBackwards = true;\n    bool found=false;')
brace=brace.replace('       int iEscapeCount = 0;\n       c = *p;', '       --p;\n       int iEscapeCount = 0;\n       c = *p;')
brace=brace.replace('           p += iEscapeCount;\n           break;', '           p += iEscapeCount;\n           found=true;\n           break;')
brace=brace.replace('           {  // quote skipper\n           // if escaped',
    '           {  // quote skipper\n           --p;\n           // if escaped')
brace=brace.replace('if (p < pStartBuf)','if (!found)')
brace=brace.replace('ctlEdit.SetSel(nStartChar, nEndChar);','first=nStartChar;\n  last=nEndChar;\n  return true;')
(out/'find_matching_brace.inc').write_text(brace)

# The option schema, field declarations, defaults and value rules come from upstream.
options=between('scriptingoptions.cpp','#define O(arg)','long CMUSHclientDoc::GetOptionIndex')
def uncomment(s): return re.sub(r'/\*.*?\*/|//[^\n]*','',s,flags=re.S)
field_names=list(dict.fromkeys(re.findall(r'\b[OA]\((m_\w+)\)',uncomment(options))))
doc=uncomment(read('doc.h'))
fields=[]
for name in field_names:
    matches=re.findall(r'^\s*((?:(?:unsigned|signed)\s+)?(?:short|long|int|bool|BOOL|COLORREF|CString|LONG|UINT|DWORD|BOOLEAN|BYTE))\s+'+name+r'\s*;',doc,re.M)
    assert len(matches)==1,(name,matches)
    fields.append(f'    {matches[0]} {name}{{}};\n')
(out/'world_fields.h').write_text('// Generated from original doc.h; do not edit.\n'+''.join(fields))
(out/'script_entry_fields.h').write_text('// Original global script entry-point storage.\n'+''.join(
    'DISPID '+name+'=DISPID_UNKNOWN;\n' for name in re.findall(r'\bDISPID\s+(m_dispid\w+)\s*;',doc)))
constants=between('doc.h','#define OPT_CUSTOM_COLOUR','// for Lua tables mainly')
needed={'eConnectNotConnected','eUnknownActionSource','eKeepEvaluatingTriggers','eNotepadXMLcomments','eSendToWorld','eNoAutoConnect','eProxyServerNone','eOnCommandMXP','eReloadConfirm','DBG_NONE','MAC_QUIT','eKeypad_0','SEND_NOW'}
for source in ['OtherTypes.h','doc.h','stdafx.h']:
    for enum in re.findall(r'enum\s*\{[^}]*\}\s*;',read(source)):
        if any(re.search(r'\b'+name+r'\b',enum) for name in needed):constants+='\n'+enum
    for name in ['DEFAULT_ALIAS_SEQUENCE','DEFAULT_TRIGGER_SEQUENCE','DEFAULT_CHAT_PORT','MAX_CUSTOM','MAX_LINE_WIDTH','NOSOUNDLIT','PLUGIN_UNIQUE_ID_LENGTH','LOAD_INCLUDE','ENDLINE','MAX_RECENT_LINES','SAMECOLOUR','HILITE','UNDERLINE','BLINK','INVERSE','MAX_EXECUTION_DEPTH','ALIASES_USE_UTF8','COMMAND_QUEUE_TIMER_ID','QUEUE_WITH_ECHO','QUEUE_WITHOUT_ECHO','IMMEDIATE_WITH_ECHO','IMMEDIATE_WITHOUT_ECHO','NO_COLOUR','OTHER_CUSTOM','MIN_TIMER_INTERVAL']:
        for define in re.findall(r'^#define\s+'+name+r'\b[^\n]*',read(source),re.M):constants+='\n'+define
constants+='\n'+re.search(r'const int VERSION\s*=\s*\d+;',read('doc.h')).group(0)+'\n#define DEFAULT_CHARSET 1\n#define FW_DONTCARE 0\n#define ENDLINE "\\r\\n"\n'
constants+='\n'+''.join('using ::'+name+';\n' for name in re.findall(r'const int (\w+)\s*=',between('OtherTypes.h','const int COMMENT =','class CLine')))
constants+='\n'+''.join('using ::'+name+';\n' for name in ['BLACK','RED','GREEN','YELLOW','BLUE','MAGENTA','CYAN','WHITE'])
for define in re.findall(r'^#define\s+XML_\w+[^\n]*',read('doc.h'),re.M):constants+='\n'+define
for define in re.findall(r'^#define\s+TRIGGER_MATCH_\w+[^\n]*',read('OtherTypes.h'),re.M):constants+='\n'+define
(out/'world_constants.h').write_text('#pragma once\n'+constants+'\n#include "scripting/errors.h"\n')
with (out/'world_constants.h').open('a') as file:
    file.write('\n'.join(re.findall(r'^#define FONT_\w+[^\n]*',read('genprint.h'),re.M))+'\n')
automation_types=between('OtherTypes.h','class CAlias : public CObject','//  CTimer')
(out/'timer_types.h').write_text(between('OtherTypes.h','class CTimer : public CObject','//  CVariable'))
(out/'automation_types.h').write_text('// Original alias, trigger and variable data model.\n'+automation_types+between('OtherTypes.h','class CVariable : public CObject','//  CMud')+between('OtherTypes.h','// for storing map directions, and inverses of them','/*'))
(out/'script_context.h').write_text(between('doc.h','class ScriptItem \n','class OneShotItem \n'))
(out/'alias_context.h').write_text(between('doc.h','class OneShotItem \n','// option get/set stuff'))
(out/'alias_maps.h').write_text(between('doc.h','  CAliasMap & GetAliasMap (void)','  CTimerMap & GetTimerMap (void)')+between('doc.h','  CVariableMap & GetVariableMap (void)','  CScriptEngine * GetScriptEngine (void)'))
# Preserve the original ANSI note state machine for coloured chat output.
ansi_note=between('scripting/methods/methods_noting.cpp',
                  'void CMUSHclientDoc::AnsiNote(', 'void CMUSHclientDoc::ColourNote(')
phases=list(dict.fromkeys(re.findall(r'\b(?:NONE|HAVE_ESC|DOING_CODE|HAVE_(?:FORE|BACK)GROUND_\w+)\b',
                                    re.sub(r'//[^\n]*', '', ansi_note))))
ansi_note=ansi_note.replace('int ansiState = NONE;',
    'enum { '+', '.join(phases)+' };\nint ansiState = NONE;')
ansi_note=ansi_note.replace('int iCode = 0;', 'unsigned iCode = 0;')
ansi_note=ansi_note.replace('case ESC:', "case '\\x1b':").replace('Tell (CString (start, p - start));',
    'Tell (CString (start, p - start - 1));').replace('if ((p - start) > 0)', 'if ((p - start) > 1)')

strip_ansi=between('scripting/methods/methods_utilities.cpp','CString StripAnsi (',
                   '// strip ANSI codes from a message')
strip_ansi=strip_ansi.replace('while (c = *p)', 'while ((c = *p))')
strip_ansi=strip_ansi.replace('c == ESC', "c == '\\x1b'")
strip_ansi=strip_ansi.replace('       else\n         p++; // skip it',
                              '       else if (*p)\n         p++; // skip it')

chat_note=between('scripting/methods/methods_chat.cpp','void CMUSHclientDoc::ChatNote(',
                  'long CMUSHclientDoc::ChatAcceptCalls(')
start=chat_note.index('    int iLines = 0;')
end=chat_note.index('    }   // end of line count',start)
# The Windows code reads its saved buffer pointer after ReleaseBuffer.
chat_note=chat_note[:start]+r"""    unsigned lines = 0;
    const auto &text = strMessage.str();
    for (std::size_t i=0;i<text.size();++i)
      if (text[i]=='\n' && ++lines==m_iMaxChatLinesPerMessage)
        {
          if (i+1<text.size())
            strMessage=strMessage.Left(i)+TFormat("\n[Chat message truncated, exceeds %i lines]",
                                                   m_iMaxChatLinesPerMessage);
          break;
        }
"""+chat_note[end:]
chat_note=chat_note.replace('::StripAnsi (','StripAnsi (')
chat_note=chat_note.replace('    m_bNotesInRGB = false;\n\n}', '    m_bNotesInRGB = false;\n  SetNewLineColour(0);\n\n}')

send_to=between('doc.cpp','void CMUSHclientDoc::SendTo (','bool CMUSHclientDoc::LookupHostName (')
# The native trigger bridge owns paragraph lifetime. Keep the inline-script
# guard scoped so a later, unrelated script can still call DeleteLines.
send_to=send_to.replace('        m_bInSendToScript = true;  // principally to stop DeleteLines being used',
    '        struct InlineScript {bool &flag;bool prior;~InlineScript(){flag=prior;}} guard{m_bInSendToScript,m_bInSendToScript};\n'
    '        m_bInSendToScript = true;')
send_to=send_to.replace("        // leave  m_bInSendToScript true, don't want it done in plugin callbacks either\n",'')
chunks=[options,
 between('scriptingoptions.cpp','long FindBaseOption (','long CMUSHclientDoc::SetOption('),
 between('scriptingoptions.cpp','long CMUSHclientDoc::GetOptionIndex (','VARIANT CMUSHclientDoc::GetOptionList()'),
 between('scriptingoptions.cpp','long CMUSHclientDoc::SetOption(','long SetBaseAlphaOptionItem ('),
 between('xml/xml_load_world.cpp','#define DEFAULTS_LIT','#ifdef _DEBUG'),
 between('xml/xml_load_world.cpp','long GetDateAndVersion (','#define TIMER_TEST'),
 between('xml/xml_load_world.cpp','void CMUSHclientDoc::CheckUsed (','void CMUSHclientDoc::Load_Includes_XML'),
 between('xml/xml_load_world.cpp','void CMUSHclientDoc::Load_General_XML','void CMUSHclientDoc::Load_World_Numeric_Options_XML'),
 between('xml/xml_load_world.cpp','void CMUSHclientDoc::Load_Comments_XML','// end of CMUSHclientDoc::Load_Comments_XML')+'// end of CMUSHclientDoc::Load_Comments_XML',
 between('scriptingoptions.cpp','long SetBaseOptionItem (','// basic OptionItem retriever'),
 between('scriptingoptions.cpp','double GetBaseOptionItem (','long FindBaseOption ('),
 between('scriptingoptions.cpp','long SetBaseAlphaOptionItem (','CString GetBaseAlphaOptionItem ('),
 between('scriptingoptions.cpp','CString GetBaseAlphaOptionItem (','long CMUSHclientDoc::SetAlphaOption('),
 '',
 between('xml/xml_load_world.cpp','void CMUSHclientDoc::Load_World_Numeric_Options_XML','UINT CMUSHclientDoc::Load_Triggers_XML'),
 between('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_Version_And_Date_XML','void CMUSHclientDoc::Save_World_XML'),
 between('xml/xml_save_world.cpp','void Save_XML_number (','void CMUSHclientDoc::Save_Header_XML'),
]
# SetAlphaDefaults is the last function needed; isolate through its own closing marker.
a=read('scriptingoptions.cpp');start=a.index('void CMUSHclientDoc::SetAlphaDefaults (');end=a.index('// end of CMUSHclientDoc::SetAlphaDefaults',start)
chunks[13]=a[start:end+len('// end of CMUSHclientDoc::SetAlphaDefaults')]
chunks += [ansi_note,strip_ansi,chat_note,
 between('doc.cpp','void CMUSHclientDoc::OutputOutstandingLines (','void CMUSHclientDoc::SetUpOutputWindow ('),
 '#include "plugin_callbacks.inc"',
 between('xml/xml_serialize.cpp','#define COMPARE_MEMORY(arg)','void SeeIfBase64 ('),
 between('doc.cpp','void CMUSHclientDoc::setupstrings (','// end of CMUSHclientDoc::setupstrings')+'// end of CMUSHclientDoc::setupstrings',
 between('evaluate.cpp','BOOL CMUSHclientDoc::EvaluateCommand (','// wildcard fixer'),
 between('evaluate.cpp','bool CMUSHclientDoc::ProcessOneAliasSequence (','// ==============================================================================='),
 send_to,
 between('scripting/methods/methods_variables.cpp','long CMUSHclientDoc::SetVariable(','// world.GetVariable ('),
 between('scripting/methods/methods_variables.cpp','VARIANT CMUSHclientDoc::GetVariable(','// world.GetVariableList'),
 between('scriptingoptions.cpp','long CMUSHclientDoc::SetAlphaOption(', '// end of CMUSHclientDoc::SetAlphaOption')+'// end of CMUSHclientDoc::SetAlphaOption',
 between('scripting/methods/methods_variables.cpp','long CMUSHclientDoc::DeleteVariable(', '} // end of DeleteVariable')+'} // end of DeleteVariable',
 between('scripting/methods/methods_sending.cpp','long CMUSHclientDoc::Send(', 'void CMUSHclientDoc::AddToCommandHistory'),
 between('scripting/methods/methods_noting.cpp','void CMUSHclientDoc::Note(', '// world.tell'),
 between('scripting/methods/methods_noting.cpp','short CMUSHclientDoc::GetNoteColour()', '// rewritten: 20th November 2016'),
 between('scripting/methods/methods_noting.cpp','void CMUSHclientDoc::ColourNote(', '/*'),
 between('scripting/methods/methods_noting.cpp','void CMUSHclientDoc::NoteStyle(', '// horizontal rule (HR)'),
 between('doc.cpp','const bool CMUSHclientDoc::CheckScriptingAvailable (','void CMUSHclientDoc::ExecuteTriggerScript ('),
 between('scripting/methods/methods_commands.cpp','long CMUSHclientDoc::Execute(','long CMUSHclientDoc::DoCommand('),
 between('Mapping.cpp','CMapDirectionsMap MapDirectionsMap;','void CMUSHclientDoc::OnGameMapper'),
 between('scripting/methods/methods_speedwalks.cpp','CString MakeSpeedWalkErrorString','BSTR CMUSHclientDoc::EvaluateSpeedwalk'),
 between('scripting/methods/methods_speedwalks.cpp','CString CMUSHclientDoc::DoReverseSpeedwalk','BSTR CMUSHclientDoc::ReverseSpeedwalk'),
 between('scripting/methods/methods_speedwalks.cpp','long CMUSHclientDoc::Queue(', 'void CMUSHclientDoc::OnInputDiscardqueuedcommands')
    .replace('if (m_pTimerWnd)\n    m_pTimerWnd->ChangeTimerRate (nNewValue);','queueTimer.ChangeTimerRate(nNewValue);'),
 between('scripting/methods/methods_speedwalks.cpp','BSTR CMUSHclientDoc::RemoveBacktracks(', '}  // end of CMUSHclientDoc::RemoveBacktracks')
    .replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()', '')
    .replace('StringToVector ((LPCTSTR) strWalk, w, ENDLINE);','StringToVector ((LPCTSTR) strWalk, w, ENDLINE, true);')
    .replace('deque<string>', 'std::deque<string>')
    .replace('sDirection = trim (*di);','CString direction=di->c_str(); direction.TrimLeft(); direction.TrimRight(); sDirection=direction.str();')+'}\n',
 between('scripting/methods/methods_info.cpp','BOOL CMUSHclientDoc::IsConnected()', 'tInfoTypeMapping InfoTypes')
    .replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()', ''),
 between('scripting/methods/methods_info.cpp','BSTR CMUSHclientDoc::WorldAddress()', '}   // end of CMUSHclientDoc::WorldPort')
    .replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()', '')+'}\n',
 between('scripting/methods/methods_info.cpp','BSTR CMUSHclientDoc::GetWorldID()', '}  // end of CMUSHclientDoc::GetWorldID')
    .replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()', '')+'}\n',
 between('scripting/methods/methods_info.cpp','BSTR CMUSHclientDoc::GetNotes()', '}  // end of CMUSHclientDoc::GetNotes')
    .replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()', '')+'}\n',
 between('scripting/methods/methods_utilities.cpp','long CMUSHclientDoc::EnableGroup(', 'void CMUSHclientDoc::SetChanged('),
 between('scripting/methods/methods_utilities.cpp','void CMUSHclientDoc::SetNotes(', '}  // end of CMUSHclientDoc::SetNotes')+'}\n',
 between('doc.cpp','void CMUSHclientDoc::SendMsg(','void CMUSHclientDoc::ReceiveMsg'),
 between('Utilities.cpp','CString FixUpGerman (','CString GetConnectionStatus ('),
 between('Utilities.cpp','CString GetConnectionStatus (','void GetHostNameAndAddresses (')
    .replace('Translate (','('),
 between('TimerWnd.cpp','void CTimerWnd::OnTimer(','void CTimerWnd::OnDestroy'),
 between('TimerWnd.cpp','void CTimerWnd::ChangeTimerRate (','// end of ChangeTimerRate')+'// end of ChangeTimerRate',
 '#include "plugin_names.inc"',
 r'''CString WorldOptions::MxpNumericOptions(){
    CString result;
    for(int i=0;OptionsTable[i].pName;++i)
        result+=CFormat("%s=%ld ",OptionsTable[i].pName,GetOptionItem(i));
    return result;
}
MxpRecommendation WorldOptions::ApplyMxpRecommendation(const CString &name,const CString &value){
    using Result=MxpRecommendation;
    if(!m_bMudCanChangeOptions)return Result::ignored;
    int index;
    if(FindBaseOption(name,OptionsTable,index)!=eOK)return Result::unknown;
    if(!(OptionsTable[index].iFlags&OPT_SERVER_CAN_WRITE))return Result::protectedOption;
    const char *text=value;
    char *end=nullptr;
    errno=0;
    const long number=std::strtol(text,&end,10);
    if(errno==ERANGE || end==text || *end)return Result::invalid;
    return SetOptionItem(index,number,true,false)==eOK?Result::applied:Result::invalid;
}''',
 between('doc.cpp','void CMUSHclientDoc::Debug_Packets (','void CMUSHclientDoc::SendWindowSizes')
    .replace('const __int64 iNumber','long long iNumber')
    .replace('COleDateTime tNow = COleDateTime::GetCurrentTime();','CTime tNow = CTime::GetCurrentTime();')
    .replace('%#I','%I').replace('%I64d','%lld')
    .replace('  // one for each ascii byte,','  if (packetDebugActive) return;\n'
             '  struct Restore { bool &active; ~Restore(){active=false;} } restore{packetDebugActive};\n'
             '  packetDebugActive=true;'),
 between('scripting/methods/methods_tracing.cpp','void CMUSHclientDoc::Trace (','BOOL CMUSHclientDoc::GetTrace()')
    .replace('ASSERT(AfxIsValidString(lpszFormat, FALSE));','')
    .replace('Trace (Message);','Trace ("%s", Message);'),
 between('doc.cpp','void CMUSHclientDoc::OnGameTrace()','void CMUSHclientDoc::OnUpdateGameTrace')
    .replace('if (m_pCurrentLine && m_pCurrentLine->len > 0)\n       StartNewLine (true, m_pCurrentLine->flags);',
             'if (onTraceStart) onTraceStart();'),
 between('xml/xml_load_world.cpp','UINT CMUSHclientDoc::Load_Variables_XML','// colour groups'),
 between('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_Variables_XML','void CMUSHclientDoc::Save_Timers_XML'),
 between('xml/xml_serialize.cpp','static int CompareVariable (','// end of SortVariables')+'// end of SortVariables',
 between('Utilities.cpp','string tolower (','// split a line into the first word'),
 between('stdafx.h','inline string FindAndReplace','// end of FindAndReplace')+'// end of FindAndReplace',
 between('evaluate.cpp','string FixWildcard (','BOOL Set_Up_Set_Strings'),
 between('evaluate.cpp','CString CMUSHclientDoc::FixSendText (','// end of  CMUSHclientDoc::FixSendText')+'// end of  CMUSHclientDoc::FixSendText',
 between('xml/xml_load_world.cpp','bool CAlias::operator==','bool CTimer::operator=='),
 between('xml/xml_load_world.cpp','UINT CMUSHclientDoc::Load_Triggers_XML','UINT CMUSHclientDoc::Load_Timers_XML'),
 between('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_Header_XML','void CMUSHclientDoc::Save_Variables_XML'),
 between('doc.cpp','BOOL CheckLabel (','void CMUSHclientDoc::OnEditPastetomush'),
 between('doc.cpp','long CMUSHclientDoc::CheckObjectName (','void CMUSHclientDoc::OnConnectDisconnect'),
 between('doc.cpp','int CompareTrigger (','// CTime:Format only allows'),
]
timer_check=between('timers.cpp','void CMUSHclientDoc::CheckTimerList (','void CMUSHclientDoc::CheckTimers')
chat=between('timers.cpp','// check for deleted chat sessions','  set <string> firedTimersList;')
timer_check=timer_check.replace(chat,'  ReapDeletedChatSessions();\n\n')
script=between('timers.cpp','// invoke script subroutine, if any','    // If they passed the wrong arguments')
timer_check=timer_check.replace(script,'    if (PortTimerScript(timer_item,strTimerName))continue;\n\n')
timer_tick=between('timers.cpp','void CMUSHclientDoc::CheckTimers ()','void CMUSHclientDoc::CheckTickTimers ()')
assert timer_tick.count('Frame.SetStatusMessage (Translate ("Reconnecting ..."));')==1
timer_tick=timer_tick.replace('Frame.SetStatusMessage (Translate ("Reconnecting ..."));','PortStatusMessage ("Reconnecting ...");')
chunks += [
 between('dialogs/world_prefs/prefspropertypages.cpp','CString strMacroDescriptions [MACRO_COUNT] =','CString strKeypadNames [eKeypad_Max_Items] ='),
 between('dialogs/world_prefs/prefspropertypages.cpp','CString strKeypadNames [eKeypad_Max_Items] =','/////////////////////////////////////////////////////////////////////////////'),
 between('xml/xml_load_world.cpp','UINT CMUSHclientDoc::Load_Macros_XML','UINT CMUSHclientDoc::Load_Variables_XML'),
 between('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_Macros_XML','void CMUSHclientDoc::Save_Colours_XML'),
 between('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_One_Keypad_XML','void CMUSHclientDoc::Save_Includes_XML'),
 'unsigned long CTimer::nNextCreateSequence = 0;',
 between('timers.cpp','void CMUSHclientDoc::ResetOneTimer (','void CMUSHclientDoc::CheckTimerList ('),timer_check,timer_tick,
 between('timers.cpp','void CMUSHclientDoc::OnGameResetalltimers()','void CMUSHclientDoc::OnUpdateGameResetalltimers'),
 between('timers.cpp','void  CMUSHclientDoc::SortTimers (','// end of CMUSHclientDoc::SortTimers')+'// end of CMUSHclientDoc::SortTimers',
 between('xml/xml_load_world.cpp','UINT CMUSHclientDoc::Load_Timers_XML','// end of CMUSHclientDoc::Load_One_Timer_XML')+'// end of CMUSHclientDoc::Load_One_Timer_XML',
 between('xml/xml_load_world.cpp','bool CTimer::operator==','UINT CMUSHclientDoc::Load_World_XML'),
 between('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_Timers_XML','// end of CMUSHclientDoc::Save_One_Timer_XML')+'// end of CMUSHclientDoc::Save_One_Timer_XML',
 between('ProcessPreviousLine.cpp','static inline unsigned short get_foreground','// shared stuff for logging'),
 between('ProcessPreviousLine.cpp','void CMUSHclientDoc::ProcessOneTriggerSequence (','// end of CMUSHclientDoc::ProcessOneTriggerSequence')+'// end of CMUSHclientDoc::ProcessOneTriggerSequence',
 between('doc.cpp','bool CMUSHclientDoc::FindStyle (','bool CMUSHclientDoc::CheckConnected'),
 between('xml/xml_load_world.cpp','// colour groups','UINT CMUSHclientDoc::Load_Keypad_XML'),
 between('xml/xml_load_world.cpp','UINT CMUSHclientDoc::Load_Keypad_XML','void CMUSHclientDoc::Load_Comments_XML'),
 between('xml/xml_save_world.cpp','void CMUSHclientDoc::Save_Colours_XML','// end of  CMUSHclientDoc::Save_Colours_XML')+'// end of  CMUSHclientDoc::Save_Colours_XML',
 between('Utilities.cpp','void SetDefaultAnsiColours (','// end of SetDefaultCustomColours')+'// end of SetDefaultCustomColours',
]
for method in ('GetLineInfo','GetStyleInfo'):
    end='// end of CMUSHclientDoc::'+method
    info=between('scripting/methods/methods_info.cpp','VARIANT CMUSHclientDoc::'+method+'(',end)
    info=info.replace('m_LineList.GetCount ()','GetLinesInBufferCount ()').replace('m_LineList.GetAt (GetLinePosition (LineNumber - 1))','GetOutputLine(LineNumber)')
    info=info.replace('COleDateTime (pLine->m_theTime.GetTime ())','pLine->m_theTime')
    chunks.append(info.replace('pLine->m_nLineNumber','OutputLineNumber(LineNumber,*pLine)'))
recent_lines=between('scripting/methods/methods_output.cpp','BSTR CMUSHclientDoc::GetRecentLines(', '}  // end of CMUSHclientDoc::GetRecentLines')+'}'
chunks.append(recent_lines.replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('strResult.AllocSysString()','strResult'))
# Original typed result helpers and complete alias management API. The native
# epoch-date boundary avoids roundtripping timestamps through OLE civil dates.
variant_helpers=between('doc.cpp','void CMUSHclientDoc::SetUpVariantShort (','long CMUSHclientDoc::CheckObjectName (')
variant_helpers=variant_helpers.replace('const COleDateTime iContents','const CTime iContents').replace('tVariant.date = iContents;', 'tVariant.date = iContents.GetTime ();')
alias_methods=read('scripting/methods/methods_aliases.cpp').split('#define AO(arg)',1)[1]
alias_methods=('#define AO(arg)'+alias_methods).replace('COleDateTime (alias_item->','CTime (alias_item->')
chunks += [read('flags.h'),variant_helpers,between('scripting/scripting.cpp','DISPID CMUSHclientDoc::GetProcedureDispid (','bool CMUSHclientDoc::ExecuteScript ('),'#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n#define FAR\n'+alias_methods+'\n#undef FAR\n#undef COleVariant\n#undef COleSafeArray\n']
# Original trigger and timer management bodies use the same option and result
# boundaries as aliases. Preserve timer OLE dates; they are calendar values,
# unlike the time_t timestamps used by aliases and triggers.
managed=[]
for file,anchor in [('methods_triggers.cpp','#define TO(arg)'),('methods_timers.cpp','#define TMRO(arg)')]:
    body=read('scripting/methods/'+file)
    body=body[body.index(anchor):]
    if file=='methods_triggers.cpp':
        body=body.replace('COleDateTime (trigger_item->','CTime (trigger_item->')
    managed.append(body)
names=re.findall(r'(?:long|void|VARIANT) CMUSHclientDoc::(\w+)\(', '\n'.join(managed))
declarations=[]
for name in names:
    declaration=re.findall(r'afx_msg ((?:long|void|VARIANT) '+name+r'\([^;]*\);)',read('doc.h'))
    assert len(declaration)==1,name
    declarations.append(declaration[0].replace('VARIANT','NativeStringVariant').replace('FAR',''))
(out/'managed_methods.h').write_text('// Original doc.h declarations.\n'+'\n'.join(declarations)+'\n')
chunks += ['#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n#define FAR\n'+'\n'.join(managed)+'\n#undef FAR\n#undef COleVariant\n#undef COleSafeArray\n']
array_types=between('stdafx.h','struct array_less :','//\n// Note - to compile')
array_types=array_types.replace('IsStringNumber (','mushregexp::IsStringNumber (')
(out/'array_types.h').write_text('// Original array comparator and map types.\nusing std::binary_function;using std::map;using std::pair;using std::make_pair;\n'+array_types)
array_methods=read('scripting/methods/methods_arrays.cpp')
array_methods=array_methods[array_methods.index('long CMUSHclientDoc::ArrayCreate('):]
array_names=re.findall(r'(?:long|BOOL|VARIANT) CMUSHclientDoc::(\w+)\(',array_methods)
array_declarations=[]
for name in array_names:
    declaration=re.findall(r'afx_msg ((?:long|BOOL|VARIANT) '+name+r'\([^;]*\);)',read('doc.h'))
    assert len(declaration)==1,name
    array_declarations.append(declaration[0].replace('VARIANT','NativeStringVariant'))
(out/'array_methods.h').write_text('// Original doc.h declarations.\n'+'\n'.join(array_declarations)+'\n')
chunks += [between('stdafx.h','#define SPACES ','// string find-and-replace'),
           between('Utilities.cpp','string GetWord (','// Takes a vector of strings'),
           '#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n'+array_methods+'\n#undef COleVariant\n#undef COleSafeArray\n']
database_types=between('doc.h','// for SQLite databases','// case-independent (ci) string less_than')
(out/'database_types.h').write_text('// Original database storage types.\n'+database_types)
database_methods=read('scripting/methods/methods_database.cpp')
database_methods=database_methods[database_methods.index('#define DATABASE_ERROR_ID_NOT_FOUND'):]
database_names=re.findall(r'(?:long|BSTR|VARIANT) CMUSHclientDoc::(\w+)\(',database_methods)
database_declarations=[]
for name in database_names:
    declaration=re.findall(r'afx_msg ((?:long|BSTR|VARIANT) '+name+r'\([^;]*\);)',read('doc.h'))
    assert len(declaration)==1,name
    database_declarations.append(declaration[0].replace('VARIANT','NativeStringVariant').replace('BSTR','CString'))
(out/'database_methods.h').write_text('// Original doc.h declarations.\n'+'\n'.join(database_declarations)+'\n')
database_methods=database_methods.replace('strResult.AllocSysString()','strResult').replace('"%I64d"','"%lld"').replace('strResult = p;', 'strResult = reinterpret_cast<const char *>(p);')
database_methods=database_methods.replace('v = strResult;', 'SetUpVariantString(v,strResult);').replace('v.ChangeType (VT_NULL);','VariantClear(&v);v.vt=VT_NULL;').replace('v = iResult;', 'SetUpVariantLong(v,iResult);').replace('v = fResult;', 'SetUpVariantDouble(v,fResult);')
chunks += ['#define BSTR CString\n#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n'+database_methods+'\n#undef COleVariant\n#undef COleSafeArray\n#undef BSTR\n']
# Preserve command/history bodies; replace only MFC view enumeration with the
# native document's input view, and route UI confirmation/unpause to adapters.
status=read('sendvw.h');status=status[status.index('enum  {'):status.index('class CSendView')]
(out/'command_status.h').write_text('// Original sendvw.h history status.\n'+status)
command_methods=between('scripting/methods/methods_commands.cpp','VARIANT CMUSHclientDoc::GetCommandList(', 'long CMUSHclientDoc::Execute(')
command_methods+=between('scripting/methods/methods_commands.cpp','BOOL CMUSHclientDoc::GetEchoInput()', '// world.GetQueue')
command_methods+=between('scripting/methods/methods_commands.cpp','VARIANT CMUSHclientDoc::GetQueue()', '}   // end of CMUSHclientDoc::GetQueue')+'}\n'
command_methods+=between('scripting/methods/methods_commands.cpp','long CMUSHclientDoc::SetCommandSelection(', '}  // end of CMUSHclientDoc::SetCommandSelection')+'}  // end of CMUSHclientDoc::SetCommandSelection\n'
command_methods+=between('scripting/methods/methods_sending.cpp','void CMUSHclientDoc::AddToCommandHistory (','long CMUSHclientDoc::LogSend(')
command_methods+=between('scripting/methods/methods_sending.cpp','long CMUSHclientDoc::LogSend(', '}   // end of CMUSHclientDoc::LogSend')+'}\n'
completion_name=between('mxp/mxputils.cpp','bool IsValidName (','  // finds an action')
completion_name=completion_name.replace('isalpha (*p)', 'isalpha (static_cast<unsigned char>(*p))')
completion_name=completion_name.replace('isalnum (*p)', 'isalnum (static_cast<unsigned char>(*p))')
command_methods+='\nstatic '+completion_name
command_methods+=between('scripting/methods/methods_commands.cpp','long CMUSHclientDoc::ShiftTabCompleteItem(', 'long CMUSHclientDoc::SetCommandSelection(')
view_start=r'for\(POSITION pos = GetFirstViewPosition\(\); pos != NULL; \)\s*\{.*?CSendView\* pmyView = \(CSendView\*\)pView;'
command_methods,count=re.subn(view_start,'for (NativeCommandView *pmyView=&commandView; pmyView; pmyView=nullptr) {',command_methods,flags=re.S)
assert count==9,count
command_methods,count=re.subn(r'\}\s*// end of being a CSendView\s*\}\s*// end of loop through views','}',command_methods)
assert count==9,count
command_methods=command_methods.replace('MIN (Count, pmyView->m_msgList.GetCount ())','std::min<long>(Count,pmyView->m_msgList.GetCount())')
command_methods=command_methods.replace('strCommand.AllocSysString()','strCommand').replace('strResult.AllocSysString()','strResult')
view_methods=between('sendvw.cpp','void CSendView::OnKeysNextcommand()', 'void CSendView::OnTestEnd()')
view_methods+=between('sendvw.cpp','void CSendView::SetCommand (','void CSendView::SendMacro (')
unpause=between('sendvw.cpp','  if (pDoc->m_bUnpauseOnSend && m_topview->m_freeze)','  }  // end of CSendView::SendCommand')
assert view_methods.count(unpause)==1
view_methods=view_methods.replace(unpause,'  if (pDoc->m_bUnpauseOnSend && onUnpause)onUnpause();\n\n')
view_methods+=between('sendvw.cpp','bool CSendView::CheckTyping (','void CSendView::DoFind (')
confirm='if (::UMessageBox (strMsg, MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2)\n        == IDCANCEL)'
assert view_methods.count(confirm)==1
view_methods=view_methods.replace(confirm,'if (!ConfirmReplace(strMsg))')
view_methods+=between('sendvw.cpp','void CSendView::OnRepeatLastCommand()', 'void CSendView::OnUpdateRepeatLastCommand')
view_methods+=between('sendvw.cpp','void CSendView::OnAltDownarrow()', 'void CSendView::OnEditSelectAll()')
view_methods+=between('sendvw.cpp','void CSendView::AddToCommandHistory (','void CSendView::OnRepeatLastWord()')
view_methods+=between('sendvw.cpp','void CSendView::NotifyPluginCommandChanged ()','  }  // end of CSendView::NotifyPluginCommandChanged')+'  }  // end of CSendView::NotifyPluginCommandChanged'
# Keep the original named keys, string conversions, command registry and
# execution. Motif supplies a live key table in place of Windows HACCELs.
virtual_keys=between('accelerators.cpp','tVirtualKeyMapping VirtualKeys [] = {','};  // end of VirtualKeys table')+'};'
key_ids=list(dict.fromkeys(re.findall(r'\bVK_\w+',virtual_keys)))
key_header=(
    '#pragma once\nnamespace acceleratorKeys {\n'
    'enum Modifier {virtualKey=1,noInvert=2,shift=4,control=8,alt=16};\n'
    'enum NamedKey {'+', '.join(key_ids[:1])+'=256, '+', '.join(key_ids[1:])+'};\n'
    'inline long chord(unsigned modifiers,unsigned key){return (long(modifiers|virtualKey|noInvert)<<16)|key;}\n}\n')
(out/'accelerator_key_ids.h').write_text(key_header)
key_conversion=between('Utilities.cpp','CString KeyCodeToString (','// does a proper shutdown of a socket')
key_conversion=('\nnamespace {\nusing namespace acceleratorKeys;\n'
                'struct tVirtualKeyMapping {unsigned iVirtualKey; const char *sKeyName;};\n'+virtual_keys+'\n'+
                key_conversion+'\n}\n')
accelerators=between('scripting/methods/methods_accelerators.cpp','long CMUSHclientDoc::AcceleratorTo(', '}   // end of CMUSHclientDoc::AcceleratorList')+'}\n'
windows_table=accelerators[accelerators.index('\tPOSITION pos = NULL;'):accelerators.index('  // new in version 3.75')]
accelerators=accelerators.replace(windows_table,
    '  if (!key)return eBadParameter;\n'
    '  long virt_plus_key = ((long) fVirt) << 16 | key;\n'
    '  if (!Send [0]) m_AcceleratorOverrides [virt_plus_key] = false;\n\n')
accelerators=accelerators.replace('    long virt_plus_key = ((long) fVirt) << 16 | key;\n','')
accelerators=accelerators.replace('ACCELERATOR_FIRST_COMMAND + ACCELERATOR_COUNT','1000')
windows_add=accelerators[accelerators.index('    aWanted.cmd = command;'):accelerators.index('    // remember what the command was')]
accelerators=accelerators.replace(windows_add,'    m_AcceleratorOverrides [virt_plus_key] = true;\n\n')
windows_commit=accelerators[accelerators.index('  // create new handle'):accelerators.index('\treturn eOK;')]
accelerators=accelerators.replace(windows_commit,'')
accelerators += '''
WorldOptions::AcceleratorResult WorldOptions::DispatchAccelerator(unsigned modifiers,unsigned key) {
    const long chord=acceleratorKeys::chord(modifiers,key);
    const auto binding=m_AcceleratorOverrides.find(chord);
    if(binding==m_AcceleratorOverrides.end())return AcceleratorResult::unbound;
    if(!binding->second)return AcceleratorResult::suppressed;
    commandView.OnAcceleratorCommand(m_AcceleratorToCommandMap.at(chord));
    return AcceleratorResult::dispatched;
}
'''
# Solaris sys/param.h also defines FSHIFT. Keep platform macro spellings
# out of the generated C++ while preserving the original modifier bits.
modifier_names={'FVIRTKEY':'virtualKey','FNOINVERT':'noInvert','FSHIFT':'shift','FCONTROL':'control','FALT':'alt'}
accelerator_source=key_conversion+'\nusing namespace acceleratorKeys;\n'+accelerators
command_methods+=re.sub(r'\b(?:'+'|'.join(modifier_names)+r')\b',
                        lambda item: modifier_names[item.group(0)],accelerator_source)
accelerator_action=between('sendvw.cpp','void CSendView::OnAcceleratorCommand (','BOOL CSendView::OnMacroCommand(')
accelerator_action=accelerator_action.replace('value_equals<long, WORD>(nID)', '[nID](const auto &entry){return entry.second==nID;}')
view_methods+='\n'+accelerator_action
macro_methods=between('sendvw.cpp','void CSendView::SendMacro (','void CSendView::OnGameDown()')
macro_methods+=between('sendvw.cpp','BOOL CSendView::OnKeypadCommand(', 'void CSendView::OnWindowMinimize()')
macro_methods+=between('sendvw.cpp','BOOL CSendView::OnMacroCommand(', 'void CSendView::OnEditGotomatchingbrace()')
command_ids=sorted(set(re.findall(r'\bID_\w+',macro_methods)))
resource=read('resource.h')
ids=[]
for name in command_ids:
    value=re.search(r'^#define\s+'+name+r'\s+(\d+)',resource,re.M)
    assert value,name
    ids.append('constexpr unsigned '+name+'='+value.group(1)+';')
(out/'input_command_ids.h').write_text('#pragma once\nnamespace inputids {\n'+'\n'.join(ids)+'\n}\n')
macro_methods=re.sub(r'\bID_\w+',lambda m:'inputids::'+m.group(0),macro_methods)
view_methods+='\n'+macro_methods
completion_methods=between('sendvw.cpp','bool str_prefix (','void CSendView::OnDisplayClearCommandHistory()')
assert completion_methods.count('  for (POSITION pos = pDoc->m_LineList.GetTailPosition (); pos; )')==1
assert completion_methods.count('pDoc->m_LineList.GetPrev (pos)')==1
completion_methods=completion_methods.replace('  for (POSITION pos = pDoc->m_LineList.GetTailPosition (); pos; )','  CLineList &completionLines=CompletionLines();\n  for (POSITION pos = completionLines.GetTailPosition (); pos; )').replace('pDoc->m_LineList.GetPrev (pos)','completionLines.GetPrev (pos)')
completion_methods+=between('sendvw.cpp','void CSendView::OnRepeatLastWord()', 'void CSendView::OnLButtonDown(')
view_methods+='\n'+completion_methods

# The global change dialog is native; keep upstream escape handling and replacement.
global_change=between('sendvw.cpp','void CSendView::OnInputGlobalchange()',
    'void CSendView::OnUpdateInputGlobalchange')
global_change=global_change[global_change.index('  // if they are replacing a selection'):]
i=global_change.index('  if (strNew == strCurrent)')
j=global_change.index('  strNew.Replace',i)
global_change=global_change[:i]+'  if (strNew == strCurrent) return false;\n\n'+global_change[j:]
global_change=global_change.replace('dlg.m_strChangeFrom','from').replace('dlg.m_strChangeTo','to')
view_methods+=(
    '\nbool CSendView::GlobalChange(CString from,CString to){\n'
    '  if (from.IsEmpty()) return false;\n'
    '  GetEditCtrl().Read();\n'
    '  CString strCurrent=GetEditCtrl().text;\n'
    '  const int nStartChar=GetEditCtrl().first,nEndChar=GetEditCtrl().last;\n'+global_change.replace(
        'GetEditCtrl().ReplaceSel (strNew, TRUE);','GetEditCtrl().ReplaceSel (strNew, TRUE);\n  return true;'))
view_methods=view_methods.replace('CSendView::','NativeCommandView::').replace('ASSERT_VALID(pDoc);','assert(pDoc);')
world_lists=between('scripting/methods/methods_worlds.cpp','VARIANT CMUSHclientDoc::GetWorldList()', 'LPDISPATCH CMUSHclientDoc::GetWorldById(')
chunks += ['#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n'+world_lists+'\n#undef COleVariant\n#undef COleSafeArray\n']
chunks += ['#include <cassert>\n#define BSTR CString\n#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n'+command_methods+'\n'+view_methods+'\n#undef COleVariant\n#undef COleSafeArray\n#undef BSTR\n']
utility_source=read('scripting/methods/methods_utilities.cpp')
for name in ('Replace','FixupEscapeSequences','FixupHTML','TranslateGerman','Trim','Base64Decode','Base64Encode'):
    method=re.search(r'^(?:BSTR|VARIANT) CMUSHclientDoc::'+name+r'\([^\n]*\n.*?^\s*}\s*// end of CMUSHclientDoc::'+name+r'\b',
                     utility_source,re.M|re.S)
    assert method,name
    chunks.append(method[0].replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('.AllocSysString()',''))
option_queries=between('scripting/methods/methods_defaults.cpp','VARIANT CMUSHclientDoc::GetLoadedValue(', 'void CMUSHclientDoc::OnFileReloaddefaults()')
option_queries+=between('scriptingoptions.cpp','VARIANT CMUSHclientDoc::GetOptionList()', 'long SetBaseOptionItem (')
chunks += ['#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n'+option_queries+'\n#undef COleVariant\n#undef COleSafeArray\n']
logging=re.sub(r'^#include[^\n]*\n','',read('scripting/methods/methods_logging.cpp'),flags=re.M)
logging+=between('doc.cpp','void CMUSHclientDoc::WriteToLog (const char *','void CMUSHclientDoc::OnGameWraplines()')
logging+=between('doc.cpp','CString CMUSHclientDoc::FormatTime (','void CMUSHclientDoc::OnFilePlugins()')
logging+=between('doc.cpp','void CMUSHclientDoc::LogCommand (','  } // end of LogCommand')+'  } // end of LogCommand\n'
auto_log=between('doc.cpp','// auto log if necessary','// ask for password if necessary, and send connection string')
logging+='\nvoid CMUSHclientDoc::StartAutomaticLog() {\n'+auto_log+'}\n'
login=between('doc.cpp','  switch (m_connect_now)','// get timers going')
login=login.replace('::Replace (m_connect_text, "%name%", m_name)',
    'CString(m_connect_text)')
login=login.replace('    strText.Replace ("%password%", password);',
    '    strText.Replace ("%name%", m_name);\n    strText.Replace ("%password%", password);')
logging+='\nvoid CMUSHclientDoc::SendWorldLogin(const CString &password) {\n'+login+'}\n'
assert logging.count('working_dir')==2
assert logging.count('TCHAR *')==1 and logging.count('_tcsftime')==1
logging=logging.replace('working_dir','App.m_strWorkingDirectory').replace('TCHAR *','char *').replace('_tcsftime','std::strftime')
colour=between('ProcessPreviousLine.cpp','void CMUSHclientDoc::LogLineInHTMLcolour (','} // end of  CMUSHclientDoc::LogLineInHTMLcolour')+'} // end of  CMUSHclientDoc::LogLineInHTMLcolour\n'
assert colour.count('(POSITION startpos)')==1 and colour.count('m_LineList')==1
colour=colour.replace('(POSITION startpos)','(POSITION startpos,CLineList &logLines)').replace('m_LineList','logLines')
# Keep the original line-selection, timestamp, style and wrap decisions.
session=between('doc.cpp','// find the output file name','  CFileDialog filedlg')
session=session.replace('  CString filename;','')
session='CString WorldOptions::SuggestedLogName() {\n'+session+'return suggested_name;\n}\n'
retro=between('doc.cpp','// no preamble or other crap for a raw log file','} // end of CMUSHclientDoc::OnFileLogsession')
session+='void WorldOptions::WriteSessionHeader(CLineList &m_LineList,int iLines,bool bAppendToLogFile,bool bWriteWorldName,CString strPreamble) {\n'+retro+'}\n'
# Preserve the upstream case numbers and value types for native world state.
info=between('scripting/methods/methods_info.cpp','VARIANT CMUSHclientDoc::GetInfo(', '}  // CMUSHclientDoc::GetInfo')
info_cases=set(range(1,52))|{53,54,56,57,58,60,65,66,67,68,72,73,78,79,80,81,83,85,87,88,89,
    102,106,107,108,109,110,111,112,113,118,119,121,122,123,124,202,203,204,205,216,217,218,219,
    220,221,222,223,224,226,227,230,231,232,233,234,239,242,244,245,246,247,248,269,270,271,
    286,287,288,297,298,301,302,303,304,305,306,310}
cases=re.findall(r'^    case +([0-9]+):.*?\bbreak;',info,re.M|re.S)
assert info_cases<=set(map(int,cases))
case_start=list(re.finditer(r'^    case +([0-9]+):',info,re.M))
selected=[]
for index,case in enumerate(case_start):
    if int(case[1]) in info_cases:
        end=case_start[index+1].start() if index+1 < len(case_start) else len(info)
        body=info[case.start():end]
        selected.append(body[:body.index('break;')+len('break;')])
body='\n'.join(selected).replace('working_dir','App.m_strWorkingDirectory').replace('IsModified ()','modified')
body=body.replace('m_LineList.GetCount ()','GetLinesInBufferCount ()')
body=body.replace('fpos_t pos;\n        fgetpos (m_logfile, &pos);','const long pos = std::ftell (m_logfile);')
body=body.replace('COleDateTime (CTime::GetCurrentTime().GetTime ())','CTime::GetCurrentTime()')
for clock in ('m_tConnectTime','m_LastFlushTime','m_timeScriptFileMod','App.m_whenClientStarted','m_whenWorldStarted'):
    body=body.replace('COleDateTime ('+clock+'.GetTime ())',clock)
for directory in ('m_strDefaultWorldFileDirectory','m_strDefaultLogFileDirectory',
                  'm_strPluginsDirectory','m_strDefaultStateFilesDirectory'):
    body=body.replace('App.'+directory, 'Make_Absolute_Path(App.'+directory+')')
body=body.replace('ExtractDirectory (GetPathName ())',
    'GetPathName().IsEmpty()?CString():ExtractDirectory(GetPathName())')
body += '''
    case 59: SetUpVariantString(vaResult,RemoveFinalSlash(ExtractDirectory(App.m_strMUSHclientFileName))); break;
    case 64: SetUpVariantString(vaResult,Make_Absolute_Path("")); break;
    case 74: SetUpVariantString(vaResult,ExtractDirectory(App.m_strMUSHclientFileName)+"sounds/"); break;
    case 228: SetUpVariantLong(vaResult,static_cast<long>(worldAddressIPv4)); break;
    case 229: SetUpVariantLong(vaResult,static_cast<long>(proxyAddressIPv4)); break;
    case 235: SetUpVariantLong(vaResult,onWorldPosition?1:0); break;
    case 236:
    case 237: {
        int first,last;
        commandView.editor.GetSel(first,last);
        SetUpVariantLong(vaResult,InfoType==236?first+1:(last>first?last:0));
        break;
    }
'''
chunks.append('NativeStringVariant WorldOptions::GetInfo(long InfoType){\n'
    '    NativeStringVariant vaResult;\n    switch(InfoType){\n'+body+
    '\n    default:\n        if(onLiveInfo)return onLiveInfo(InfoType);\n'
    '        if(InfoType==101)SetUpVariantBool(vaResult,m_bNoEcho);\n'
    '        else vaResult.vt=VT_NULL;\n        break;\n    }\n    return vaResult;\n}\n')
simulate=between('scripting/methods/methods_utilities.cpp','void CMUSHclientDoc::Simulate(', '}   // end of CMUSHclientDoc::Simulate')
simulate=simulate.replace('  m_bDoingSimulate = true;','''  struct SimulationScope {
    bool &flag;
    const bool previous;
    ~SimulationScope(){flag=previous;}
  } scope{m_bDoingSimulate,m_bDoingSimulate};
  m_bDoingSimulate=true;''')
simulate=simulate.replace('  DisplayMsg(Text, strlen (Text), 0);\n  m_bDoingSimulate = false;',
    '  if(onSimulate)onSimulate(Text);')
chunks.append(simulate+'}\n')
entity_methods=between('scripting/methods/methods_xml.cpp','BSTR CMUSHclientDoc::GetEntity(','long CMUSHclientDoc::ImportXML(')
entity_methods+=between('scripting/methods/methods_xml.cpp','void CMUSHclientDoc::SetEntity(','// reset MXP')
assert entity_methods.count('strResult.AllocSysString()')==2
chunks.append(entity_methods.replace('BSTR CMUSHclientDoc::','CString CMUSHclientDoc::').replace('strResult.AllocSysString()','strResult'))
xml_api=between('scripting/methods/methods_xml.cpp','BSTR CMUSHclientDoc::ExportXML(','void CMUSHclientDoc::SetEntity(')
# Output archives already own a native string. Retain the original selection
# and serializers, and replace the Windows detach/free pair at their boundary.
xml_api=xml_api.replace('BSTR CMUSHclientDoc::ExportXML','CString CMUSHclientDoc::ExportXML')
a=xml_api.index('  char * p = NULL;');b=xml_api.index('    // see if trigger exists',a)
xml_api=xml_api[:a]+'  try {\n    CArchive ar;\n'+xml_api[b:]
a=xml_api.index('    ar.Close();');b=xml_api.index('    }   // end of try block',a)
xml_api=xml_api[:a]+'    strResult = ar.str().c_str();\n'+xml_api[b:]
xml_api=xml_api.replace('    if (p)\n      free (p);','').replace('strResult.AllocSysString()','strResult')
chunks.append(xml_api)
sound=between('scripting/methods/methods_sounds.cpp','long CMUSHclientDoc::Sound(','// start playing sound')
sound+=between('doc.cpp','bool CMUSHclientDoc::PlaySoundFile (','void CMUSHclientDoc::OnDisplayStopsoundplaying()')
assert sound.count('return Frame.PlaySoundFile (strSound);')==1
sound=sound.replace('PlaySoundFile (CString strSound)', 'PlaySoundFile (CString strSound,int volume,int plays,int stream,int priority,int continuation,const std::vector<std::string> &alternatives)')
sound=sound.replace('return Frame.PlaySoundFile (strSound);',
    'if(stream>=0 && onSoundSettings)return onSoundSettings(strSound,volume,plays,stream,priority,continuation,alternatives);\n  return onSound && onSound(strSound);')
sound += """
long WorldOptions::SoundWithSettings(LPCTSTR filename,int volume,int plays,int stream,int priority,int continuation,const std::vector<std::string> &alternatives){
    if(volume<0 || volume>100 || (plays<1 && plays!=-1) || stream<0 || stream>1)return eBadParameter;
    if(!*filename){
        if(!onStopSoundStream)return eCannotPlaySound;
        onStopSoundStream(stream==1);
        return eOK;
    }
    return PlaySoundFile(filename,volume,plays,stream,priority,continuation,alternatives)?eOK:eCannotPlaySound;
}
"""
assert sound.count('Frame.CancelSound ();')==1 and sound.count('StopSound (0);')==1
sound=sound.replace('Frame.CancelSound ();','if(onCancelSound)onCancelSound();')
methods='scripting/methods/methods_sounds.cpp'
limit=re.search(r'^#define MAX_SOUND_BUFFERS\s+(\d+)',read('MUSHclient.h'),re.M).group(1)
(out/'sound_limit.h').write_text('#pragma once\nconstexpr int MAX_SOUND_BUFFERS='+limit+';\n')
sound+='\n#include "sound_limit.h"\n'
sound+=between(methods,'long CMUSHclientDoc::PlaySound(short','// stop the sound in the numbered Buffer')
sound+=between(methods,'long CMUSHclientDoc::PlaySoundHelper(','  // no sound object?')
sound+='\nif(!soundBuffers || !soundBuffers->available())return eCannotPlaySound;\n'
sound+='for(i=0;i<MAX_SOUND_BUFFERS;++i)if(soundBuffers->status(i)==0)soundBuffers->stop(i);\n'
adjust=between(methods,'  // -------------------------- convert volume','      // can\'t if not there')
sound+=adjust.replace('DSBVOLUME_MIN','(-10000)').replace('DSBPAN_RIGHT','10000')
sound+='if(soundBuffers->status(Buffer)==-2)return eBadParameter;\nreturn soundBuffers->adjust(Buffer,Loop,iVolume,iPan)?eOK:eCannotPlaySound;\n}\n'
selection=between(methods,'    // no file name AND no buffer number','  // ---------- open multimedia file')
assert selection.count('m_pDirectSoundSecondaryBuffer [i] == NULL')==1
sound+=selection.replace('m_pDirectSoundSecondaryBuffer [i] == NULL','soundBuffers->status(i)==-2')
sound+=r"""
  strName.Replace("\\","/");
  auto result=soundBuffers->load(Buffer,strName,MemoryBuffer,MemLen,Loop,iVolume,iPan,m_bPlaySoundsInBackground);
  if(result==SoundBuffers::missing)return eFileNotFound;
  return result==SoundBuffers::played?eOK:eCannotPlaySound;
}
long WorldOptions::StopSound(short buffer){
  if(buffer<0||buffer>MAX_SOUND_BUFFERS)return eBadParameter;
  if(soundBuffers){
    if(buffer)soundBuffers->stop(buffer-1);
    else for(int i=0;i<MAX_SOUND_BUFFERS;++i)soundBuffers->stop(i);
  }
  return eOK;
}
long WorldOptions::GetSoundStatus(short buffer){
  if(!soundBuffers||!soundBuffers->available())return -3;
  if(buffer<1||buffer>MAX_SOUND_BUFFERS)return -1;
  return soundBuffers->status(buffer-1);
}
"""
mapper=between('Mapping.cpp','void CMUSHclientDoc::AddToMap (','void CMUSHclientDoc::OnGameDomapperspecial')
mapper=mapper.replace('  str.MakeLower ();','  if(onMap)onMap(str.str());\n  str.MakeLower ();')
mapper+='#define OUTPUT_PREVIOUS_ONE'+read('Mapping.cpp').split('#define OUTPUT_PREVIOUS_ONE',1)[1]
mapper=mapper.replace('Frame.SetStatusMessageNow','PortStatusMessage')
mapper+=read('scripting/methods/methods_mapping.cpp').split('//    GetMappingString',1)[1].replace('_tcspbrk','strpbrk')
store_var=between('mxp/mxpClose.cpp','    CVariable * variable_item;', '    // call script if required')
chunks += [between('doc.cpp','void CMUSHclientDoc::OnGameWraplines()', 'void CMUSHclientDoc::OnUpdateGameWraplines'),
           between('doc.cpp','void CMUSHclientDoc::OnGameAutosay()', 'void CMUSHclientDoc::OnUpdateGameAutosay')]
chunks += [mapper,'void CMUSHclientDoc::StoreMxpVariable(const CString &strVariable,const CString &strText){\n'+store_var+'}\n',logging,colour,session,sound]
constructor='''
WorldOptions::WorldOptions() {
 QueryPerformanceCounter(&m_whenWorldStartedHighPrecision);
 for(unsigned i=0;OptionsTable[i].pName;++i) m_NumericConfiguration.emplace_back(new NumericConfiguration);
 for(unsigned i=0;AlphaOptionsTable[i].pName;++i) m_AlphaConfiguration.emplace_back(new AlphaConfiguration);
 ::Generate256colours();SetDefaultAnsiColours(m_normalcolour,m_boldcolour);SetDefaultCustomColours(m_customtext,m_customback);
 for(unsigned i=0;i<8;++i){m_nNormalPrintStyle[i]=0;m_nBoldPrintStyle[i]=FONT_BOLD;}
 for(unsigned i=0;i<MACRO_COUNT;++i)m_macro_type[i]=SEND_NOW;
 setupstrings();LoadMapDirections();SetDefaults(false);SetAlphaDefaults(false);modified=false;App.m_pWorldDocTemplate->Add(this);
}
'''
# Option diagnostics use the original option tables, including password and
# plugin-read flags. Keep those reports beside the native option accessors.
option_info=between('world_debug.cpp','else if (strcmp (Command, "option_info") == 0)',
                    '} // end of option_info')
option_info=option_info[option_info.index('{'):]
included_options=between('world_debug.cpp','else if (strcmp (Command, "included_options") == 0)',
                         '} // end of option_info\n//-----------------------------------------------------------------------\n//          variables')
included_options=included_options[included_options.index('{'):]
included_options=included_options.replace(
    'if (m_NumericConfiguration [i]->bInclude)',
    'if (m_NumericConfiguration [i]->bInclude &&\n'
    '          (!m_CurrentPlugin || !(OptionsTable [i].iFlags & OPT_PLUGIN_CANNOT_READ)))')
included_options=included_options.replace(
    'if (m_AlphaConfiguration [i]->bInclude)',
    'if (m_AlphaConfiguration [i]->bInclude &&\n'
    '          !(AlphaOptionsTable [i].iFlags & OPT_PASSWORD) &&\n'
    '          (!m_CurrentPlugin || !(AlphaOptionsTable [i].iFlags & OPT_PLUGIN_CANNOT_READ)))')
included_options=included_options.replace('"%s = %i"', '"%s = %ld"')
chunks.append(
    between('world_debug.cpp','void CMUSHclientDoc::ShowOptions (void)',
            '//   This is called in response to hyperlinks')+
    'void WorldOptions::ShowOptionInfo() '+option_info+'}\n'+
    'void WorldOptions::ShowIncludedOptions() '+included_options+'}\n')

(out/'world_options.cpp').write_text('#include "world.h"\n#include "accelerator_key_ids.h"\n#include <cerrno>\n#include <png.h>\nextern UINT iLineLastItemFound;\nnamespace mushworld {\nCString strFileName;UINT iErrorCount=0;\n#define CMUSHclientDoc WorldOptions\n#define VARIANT NativeStringVariant\n#define CTimerWnd CommandQueueTimer\n#define _T(text) text\n#define UMessageBox PortMessageBox\n#define NL "\\r\\n"\n'+'\n'.join(chunks)+constructor+'\n}\n')
name_parser=between('NameGeneration.cpp','    // look for [start]','    bNamesRead = true;')
name_parser=name_parser.replace('bOK = f.ReadString (sBuf)','(bOK = readNameLine())')
for part in ('FirstNames','MiddleNames','LastNames'):
    name_parser=name_parser.replace(part+'.Add (sBuf);',part+'.push_back(sBuf);')
(out/'name_parser.inc').write_text(name_parser)

quote=between('Utilities.cpp','CString QuoteForumCodes(const CString & strText)',
    '  if (::UMessageBox (TFormat ("Clipboard converted for use with the Forum')
quote=quote.replace('const CString & strText)','const CString & strText, int & iChanges)').replace('int iChanges = 0;','iChanges = 0;')
extra=['',quote+'  return strNewText;\n}\n',
       between('Utilities.cpp','static char base64code[64]','// takes a base64 character'),
       between('Utilities.cpp','// to wrap at column 76','CString ColourToName ('),
       between('Utilities.cpp','CString ColourToName (','CString GetGUID ('),
]
# The HTML helper range ends before the next standalone function.
a=read('Utilities.cpp');start=a.index('CString FixHTMLString (');end=a.index('// end of FixHTMLMultilineString',start)
extra[0]=a[start:end+len('// end of FixHTMLMultilineString')]
# Plugin ID lookup is also used by the native command accelerator path.
plugin_lookup=between('scripting/methods/methods_plugins.cpp',
    'CPlugin * CMUSHclientDoc::GetPlugin (LPCTSTR PluginID)',
    '// Helper routine for getting stuff for other plugins.')
plugin_lookup=plugin_lookup.replace('CMUSHclientDoc::','WorldOptions::')
plugin_compare=between('plugins.h','struct compare_plugin_id :','// plugin callback routines')
extra.append('namespace {\nusing std::binary_function;\n'+plugin_compare+'\n}\n'
             +'using std::find_if;using std::bind2nd;\n'+plugin_lookup)
(out/'world_helpers.cpp').write_text('#include "world.h"\nnamespace mushworld {\n'+'\n'.join(extra)+'\n}\n'+read('Replace.cpp').replace('#include "stdafx.h"',''))

# Original trigger sequence, paragraph assembly and plugin ordering. Native code
# owns storage/notifications; it does not substitute a second trigger matcher.
assembly=between('ProcessPreviousLine.cpp','\n  // prevpos now points to the first line from the previous batch of lines','// *this* line ends with a hard break')
dispatch=between('ProcessPreviousLine.cpp','  m_sRecentLines.push_back','// if we have changed the colour of this trigger')
named=between('ProcessPreviousLine.cpp','  m_CurrentPlugin = NULL;\n    \n  bool bFoundIt;','  m_bInSendToScript = true;')
cleanup=between('ProcessPreviousLine.cpp','  int iDeletedCount = 0;','// go back to current plugin')
(out/'trigger_assemble.inc').write_text(assembly)
(out/'trigger_dispatch.inc').write_text(dispatch)
(out/'trigger_named_scripts.inc').write_text(named)
(out/'trigger_one_shots.inc').write_text(cleanup)
output_log=between('ProcessPreviousLine.cpp','  // logging wanted?','// if omitting from output do that now')
output_log=output_log.replace('LogLineInHTMLcolour (prevpos)','LogLineInHTMLcolour (prevpos,m_LineList)')
(out/'output_logging.inc').write_text(output_log)
note_log=between('ProcessPreviousLine.cpp','// if this is a world.note, and we want to log it, do so','  // do chat snooping now')
note_log=note_log.replace('m_LineList','logLines').replace('LogLineInHTMLcolour (prevpos)','LogLineInHTMLcolour (prevpos,logLines)')
(out/'note_logging.inc').write_text(note_log)
