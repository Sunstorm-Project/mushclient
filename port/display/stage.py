#!/usr/bin/env python3
"""Stage original ANSI, line/style and palette code; only platform includes change."""
from pathlib import Path
import re,sys
root=Path(__file__).resolve().parents[2]
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
def read(name):return (root/name).read_text(encoding='latin1')
def between(name,start,end):
    s=read(name);assert s.count(start)==1,(name,start)
    a=s.index(start);return s[a:s.index(end,a)]
def unit(name):
    s=read(name)
    return re.sub(r'^#include[^\n]*\n','',s,flags=re.M)
constants=between('stdafx.h','enum { BLACK = 0','\n',)
constants+='\n'+ '\n'.join(re.findall(r'^#define ANSI_\w+[^\n]*',read('stdafx.h'),re.M))
constants+='\n'+re.search(r'^#define MAX_CUSTOM[^\n]*',read('stdafx.h'),re.M).group(0)+'\n#define NEWSTYLE new CStyle\n#define DELETESTYLE(arg) delete arg\n'
constants+='\n'+re.search(r'^#define SAMECOLOUR[^\n]*',read('stdafx.h'),re.M).group(0)+'\n'
constants+='\n#define ENDLINE '+re.search(r'const char ENDLINE \[\] = ("[^"]*")',read('doc.h')).group(1)+'\n'
types=between('OtherTypes.h','class CAction : public CObject','//  CAlias')
# Opening markers can live in retained output after their connection closes.
types=types.replace('  CAction (const CString & strAction,','  friend class CMUSHclientDoc;\n  explicit CAction(const CString &tag):m_strAction(tag),m_iHash(0),m_iRefCount(0),m_pDoc(nullptr){}\n  CAction (const CString & strAction,')
(out/'output_types.h').write_text('// Generated from original source; do not edit.\n#pragma once\n'+constants+'\nclass CMUSHclientDoc;\n'+types)
# Keep the original clipboard HTML markup and style-run serialization.
copy_line=between('mushview.cpp','void OutputOneLine (','void CMUSHView::OnEditCopyashtml()')
copy_line=copy_line.replace('void OutputOneLine','static void OutputOneLine').replace('CArchive &','mushworld::CArchive &')
copy_line=copy_line.replace('CFormat (','mushworld::CFormat (').replace('FixHTMLString (','mushworld::FixHTMLString (')
(out/'copy_html_line.inc').write_text(copy_line)
copy_header=between('mushview.cpp','    ar.WriteString (CFormat ("<!-- Produced by MUSHclient',
    '  // starting and ending on the same line is a special case')
copy_header=copy_header.replace('CFormat (','mushworld::CFormat (').replace('MUSHCLIENT_VERSION','(LPCTSTR) mushworld::MUSHCLIENT_VERSION')
copy_header=copy_header.replace('CString s = pDoc->m_font_name;', 'CString s = mushworld::FixHTMLString(pDoc->m_font_name);')
(out/'copy_html_header.inc').write_text(copy_header)

# Import only the AddStyle overload used by ansi.cpp; preserve its ownership rules.
s=read('doc.cpp');assert s.count('CStyle * CMUSHclientDoc::AddStyle (')==2
start=s.index('CStyle * CMUSHclientDoc::AddStyle (',s.index('CStyle * CMUSHclientDoc::AddStyle (')+1)
end=s.index('// end of CMUSHclientDoc::AddStyle',start)+len('// end of CMUSHclientDoc::AddStyle')
chunks=[unit('ansi.cpp'),
 between('doc.cpp','void CMUSHclientDoc::StartNewLine_KeepPreviousStyle (','// called from DisplayMsg to actually add'),
 between('doc.cpp','void CMUSHclientDoc::AddToLine (','// called when starting a new line to get colours right'),
 between('doc.cpp','void CMUSHclientDoc::GetStyleRGB (','bool CMUSHclientDoc::CheckConnected'),
 between('doc.cpp','void CMUSHclientDoc::RememberStyle (','void CMUSHclientDoc::OnDebugWorldInput'),s[start:end],
 between('doc.cpp','void CMUSHclientDoc::SetNewLineColour (','void CMUSHclientDoc::DisplayMsg('),
 between('scripting/methods/methods_noting.cpp','void CMUSHclientDoc::Note(','short CMUSHclientDoc::GetNoteColour()'),
]
(out/'output_original.cpp').write_text('#include "display_boundary.h"\n#include "doc.h"\n#include "Color.h"\n'+'\n'.join(chunks))
with (out/'output_original.cpp').open('a') as file:
    outstanding=between('doc.cpp','void CMUSHclientDoc::OutputOutstandingLines (','void CMUSHclientDoc::SetUpOutputWindow (')
    file.write(outstanding.replace('list<CPaneStyle>::iterator','std::vector<CPaneStyle>::iterator'))
(out/'pueblo_constants.inc').write_text('\n'.join(re.findall(r'^#define PUEBLO_(?:ID_STRING[123]|REPLY[12]|START) .*',read('doc.h'),re.M))+'\n')
(out/'Color.h').write_bytes((root/'Color.h').read_bytes())
(out/'output_color.cpp').write_text('#include "display_boundary.h"\n#include "Color.h"\n#include <cmath>\n'+unit('Color.cpp'))

# Keep the original document action registry. Compare the complete strings
# directly so this output module does not depend on the Lua SHA implementation.
actions=between('mxp/mxputils.cpp','CAction * CMUSHclientDoc::GetAction (','void CMUSHclientDoc::CheckArgumentsUsed')
actions=actions.replace('unsigned long iHash = MakeActionHash (strAction, strHint, strVariable);','')
actions=actions.replace('pAction->m_iHash == iHash &&\n        ','')
actions=actions.replace('m_iHash = MakeActionHash (strAction, strHint, strVariable);','m_iHash = 0;')
actions=actions.replace('    POSITION pos = m_pDoc->m_ActionList.Find (this);',
    '    if (!m_pDoc) { delete this; return; }\n    POSITION pos = m_pDoc->m_ActionList.Find (this);')
(out/'output_model.cpp').write_text('#include "display_boundary.h"\n#include "doc.h"\n'+unit('Line.cpp')+actions)
(out/'output_palette.cpp').write_text('#include "display_boundary.h"\nCOLORREF xterm_256_colours[256];\n'+between('Utilities.cpp','void SetDefaultAnsiColours (','// end of SetDefaultCustomColours')+'// end of SetDefaultCustomColours\n'+between('MUSHclient.cpp','void Generate256colours (void)\n','// file names might be:'))
(out/'output_pane.h').write_text(read('paneline.h'))
(out/'output_pane.cpp').write_text('#include "display_boundary.h"\n#include "output_pane.h"\n'+unit('paneline.cpp'))
hyperlink=between('scripting/methods/methods_noting.cpp','void CMUSHclientDoc::Hyperlink_Helper (',
                  'void CMUSHclientDoc::Hyperlink(')
hyperlink=hyperlink.replace('  // change to underlined hyperlink',
    '  auto *link = GetAction (Action, Hint [0] == 0 ? Action : Hint, "");\n\n'
    '  // change to underlined hyperlink')
hyperlink=hyperlink.replace('GetAction (Action, \n                        Hint [0] == 0 ? Action : Hint, \n                        ""));',
    'link);\n  link->Release ();')
hyperlink=hyperlink.replace('  SetColour (TextColour, forecolour);\n  SetColour (BackColour, backcolour);',
    '  if(resolveMxpColour){\n    resolveMxpColour(TextColour,forecolour);\n    resolveMxpColour(BackColour,backcolour);\n  }')
assert hyperlink.count('GetAction (') == 1
hyperlink=hyperlink.replace('}   // end of CMUSHclientDoc::Hyperlink_Helper',
    '  DispatchDisplayLines();\n  if(onDisplayChanged)onDisplayChanged();\n}   // end of CMUSHclientDoc::Hyperlink_Helper')
(out/'note_hyperlink.inc').write_text(hyperlink)
(out/'note_message_prefix.inc').write_text(between('doc.cpp','  // at the very start we may not have a current line','  for (p = lpszText; size > 0; p++, size--)'))
(out/'display_tab.inc').write_text(between('doc.cpp','i = ((m_pCurrentLine->len + 8) & 0xFFF8);', '                  break;    // end of tab'))
(out/'clear_returned_line.inc').write_text(between('doc.cpp','              // delete existing styles list',
                                                '              }   // end of letting a \\r delete line contents'))

# Original receive decompression loop and the two Telnet compression transitions.
pump=between('doc.cpp','  if (m_bCompress)   // if we are compressing, put data into zlib buffer','void CMUSHclientDoc::StartNewLine_KeepPreviousStyle (')
pump=pump[:pump.rfind('}')]
assert pump.count('App.m_iCounterFrequency')==2
assert pump.count('if (m_logfile && m_bLogRaw)')==2
assert pump.count('WriteToLog (')==2
assert pump.count('DisplayMsg (')==2
pump=pump.replace('App.m_iCounterFrequency','m_iCounterFrequency')
pump=pump.replace('if (m_logfile && m_bLogRaw)', 'if (onRawLog)').replace('WriteToLog (','onRawLog (').replace('TMessageBox (','UMessageBox (')
pump=pump.replace('DisplayMsg (buff, count, 0);','FilterReceivedPacket (buff, count);').replace('DisplayMsg ((LPCTSTR) m_CompressOutput, iLength, 0);','FilterReceivedPacket ((char *) m_CompressOutput, iLength);')
(out/'mccp_receive.inc').write_text(pump)
transition=between('doc.cpp','        case HAVE_COMPRESS_WILL:  ','        // MXP phases')
assert transition.count('return;  // done with this loop')==2
(out/'mccp_transition.inc').write_text(transition.replace('return;  // done with this loop','return written;  // done with this loop'))

# Incoming MXP uses the original collection phases, word grammar, entity
# definition and lookup. The connection borrows the world's entity maps.
mxp_words=between('mxp/mxputils.cpp','bool GetWord (CString','// builds an argument list')
mxp_words=mxp_words.replace('str = ++p;', 'str = *p ? p + 1 : p;')
mxp_names=between('mxp/mxputils.cpp','bool IsValidName (','  // finds an action')
mxp_entity=read('mxp/mxpEntities.cpp').split('// here when entity collection complete',1)[1]
mxp_entity=mxp_entity.replace('                m_strMXPstring));','                (LPCTSTR) m_strMXPstring));')
mxp_entity=mxp_entity.replace('DisplayMsg (strEntityContents, strEntityContents.GetLength (), 0, true);',
                              'for (unsigned char c : strEntityContents.str()) { DisplayByte(c); DispatchDisplayLines(); }')
mxp_def=read('mxp/mxpDefs.cpp').split('void CMUSHclientDoc::MXP_Entity (',1)[1]
mxp_def='void CMUSHclientDoc::MXP_Entity ('+mxp_def
mxp_def=mxp_def.replace('if (m_bPluginProcessesSetEntity)','if (onPluginText)').replace('ON_PLUGIN_MXP_SETENTITY','"OnPluginMXPsetEntity"').replace('(LPCTSTR) strFixedValue));','(LPCTSTR) strFixedValue), false);').replace('    m_CurrentPlugin = NULL;', '')
mxp_body=(mxp_entity+mxp_def).replace('App.m_EntityMap.Lookup','globalEntities->Lookup').replace('m_CustomEntityMap.', 'customEntities->')
mxp_body=mxp_body.replace('if (globalEntities->Lookup','if (globalEntities && globalEntities->Lookup')
# Check the byte range before another decimal digit could overflow.
mxp_body=mxp_body.replace('        iResult *= 10;', '        if (iResult > 255) break;\n        iResult *= 10;')
mxp_body=mxp_body.replace('CFormat ("%s=%s"', 'TFormat ("%s=%s"')
mxp_codes=read('mxp/mxp.h').split('// MXP error numbers',1)[1]
mxp_interrupt=read('mxp/mxpError.cpp').split('void CMUSHclientDoc::MXP_unterminated_element (',1)[1]
mxp_modes=between('mxp/mxpMode.cpp','  // close open tags','  } // end of CMUSHclientDoc::MXP_mode_change')
(out/'mxp_receive.inc').write_text(mxp_codes+'\nnamespace {\n'+mxp_words+mxp_names+'\n}\n'+
    unit('mxp/mxp_phases.cpp')+'\n'+mxp_body+'\nvoid CMUSHclientDoc::MXP_unterminated_element ('+mxp_interrupt+
    '\nvoid CMUSHclientDoc::MXP_mode_change(int iNewMode){\nif(iNewMode==-1)iNewMode=m_iMXP_defaultMode;\n'+mxp_modes+'}\n')

# Retain the upstream tag table, argument grammar, and formatting operations.
# The Solaris receiver transfers completed lines to the view, so open tags own
# their saved style independently of the lifetime of a delivered line.
types=between('OtherTypes.h','class CArgument :','/////////////////////////////////////////////////////////////////////////////')
types+=between('OtherTypes.h','class CActiveTag :','// for storing map directions')
types=types.replace('  bool    bSecure;', '  unsigned short flags; COLORREF fore,back; long firstLine; CAction *marker=nullptr,*priorAction=nullptr,*link=nullptr;\n  ~CActiveTag(){if(marker)marker->Release();if(priorAction)priorAction->Release();if(link)link->Release();}\n  bool    bSecure;')
(out/'mxp_types.inc').write_text(types)
tags=between('mxp/mxp.h','// MXP actions','// structure for loading colours')
tags+=between('mxp/mxpinit.cpp','tMXP_element MXP_elements []','  };')+'  };\n'
args=between('mxp/mxputils.cpp','bool CMUSHclientDoc::BuildArgumentList','// get an argument by name')
getter=between('mxp/mxputils.cpp','CString GetArgument (','} // end of GetArgument')+'}'
getter=getter.replace('const CArgumentList &','const CMUSHclientDoc::CArgumentList &').replace('CArgument *','CMUSHclientDoc::CArgument *')
keyword=between('mxp/mxputils.cpp','bool GetKeyword (','} // end of GetKeyword')+'}'
keyword=keyword.replace('CArgumentList &','CMUSHclientDoc::CArgumentList &').replace('CArgument *','CMUSHclientDoc::CArgument *')
expand=between('mxp/mxpStart.cpp','// atomic element?  (looked-up earlier)','    MXP_OpenAtomicTag (strName,')
expand=expand[expand.index('    CArgument * pArgument;'):]
expand=expand.replace('for (atompos =','for (POSITION atompos =')
# DisplayByte is called for decoded MUD text. Keep upstream paragraph spacing
# and line breaks, using the bounded CLine length for its trailing-space test.
paragraph_newline=between('doc.cpp','              if (m_cLastChar == c)\n', '              }  // end of <p> mode')
paragraph_space=between('doc.cpp',"      case ' ':     // space", '      case '+r"'\t':  i =")
paragraph_layout=r"case '\n':" + '\n' + paragraph_newline + '\n              break;\n' + paragraph_space
scan=r"const char \* space = strnrchr\(.*?last_space = space - m_pCurrentLine->text;"
paragraph_layout,count=re.subn(scan,
    "bool trailingSpace = !m_pCurrentLine->len || m_pCurrentLine->text[m_pCurrentLine->len-1] == ' ';",
    paragraph_layout,flags=re.S)
assert count==2
paragraph_layout=paragraph_layout.replace('last_space != (m_pCurrentLine->len - 1)','!trailingSpace')
paragraph_layout=paragraph_layout.replace('last_space == (m_pCurrentLine->len - 1)','trailingSpace')
(out/'mxp_paragraph.inc').write_text(paragraph_layout)
effects=between('mxp/mxpOpenAtomic.cpp','    // temporarily make headlines','    case MXP_ACTION_SEND:')
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_SEND:', '    case MXP_ACTION_FONT:')
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_FONT:', '    case MXP_ACTION_VERSION:')
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_PRE:', '      case MXP_ACTION_IMG')
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_XCH_PAGE:', '    case MXP_ACTION_VAR:')
(out/'mxp_layout_close.inc').write_text(between('mxp/mxpCloseAtomic.cpp','    case MXP_ACTION_P:', '     case MXP_ACTION_UL:') +
                                    between('mxp/mxpCloseAtomic.cpp','     case MXP_ACTION_UL:', '      case MXP_ACTION_VAR:'))
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_HR:', '    case MXP_ACTION_PRE:')
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_P:', '    case MXP_ACTION_MXP:')
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_VERSION:', '    case MXP_ACTION_AFK:')
effects+=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_MXP:', '          break;  // end of MXP_ACTION_MXP')+'          break;\n'
support=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_SUPPORT:', '    case MXP_ACTION_OPTION:')
# The receiver uses the static upstream table. Advertise each action only
# once its Solaris handler is connected, retaining the original NOT_IMP filter.
support=support.replace('CAtomicElement * pElement;', 'const tMXP_element *pElement;')
support=re.sub(r'for \(POSITION pos = App.m_ElementMap.*?GetNextAssoc \(pos, strName, pElement\);',
               'for (const auto &entry : MXP_elements) {\n                pElement = &entry;',support,flags=re.S)
support=support.replace('(pElement->iFlags & TAG_NOT_IMP) == 0','handlesMxpAction(pElement->iAction) && !(pElement->iFlags & TAG_NOT_IMP)')
support=support.replace('!App.m_ElementMap.Lookup (strTag, pElement)', '!(pElement = findMxpTag(strTag)) || !handlesMxpAction(pElement->iAction)')
support=support.replace('pElement->strName','pElement->pName').replace('pElement->strArgs','pElement->pArgs')
support=support.replace('questionlist.GetCount () > 2','questionlist.IsEmpty () || questionlist.GetCount () > 2')
var_action=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_VAR:', '          break;  // end of MXP_ACTION_VAR')+'          break;\n'
effects+=var_action.replace('App.m_EntityMap.Lookup','globalEntities && globalEntities->Lookup')
effects+=support
afk=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_AFK:', '    case MXP_ACTION_SUPPORT:')
afk=afk.replace('if (m_bSendMXP_AFK_Response)    // if player wants us to',
    'const long idle = mxpIdleSeconds ? mxpIdleSeconds() : -1;\n          if (idle >= 0)')
afk=afk.replace('CTimeSpan ts = CTime::GetCurrentTime() - m_tLastPlayerInput;', '').replace('ts.GetTotalSeconds  ()','idle')
effects+=afk.replace('case MXP_ACTION_AFK:', 'case MXP_ACTION_AFK: {').rstrip()+'\n    }\n'
option=between('mxp/mxpOpenAtomic.cpp','    case MXP_ACTION_OPTION:', '    case MXP_ACTION_RECOMMEND_OPTION:')
start=option.index('              for (long i')
end=option.index('              } // end of wanting complete list',start)
option=option[:start]+'              if (listMxpOptions) strOptions=listMxpOptions();\n'+option[end:]
option=option.replace('(LPCTSTR) GetOption (pArgument->strValue)',
    '(getMxpOption ? getMxpOption(pArgument->strValue) : -1L)').replace('"%s=%ld"','"%s=%ld "')
effects+=option
effects+=r"""
    case MXP_ACTION_RECOMMEND_OPTION:
        if(onMxpRecommendation){
            for(POSITION pos=ArgumentList.GetHeadPosition();pos;){
                auto *argument=ArgumentList.GetNext(pos);
                const auto result=onMxpRecommendation(argument->strName,argument->strValue);
                const char *option=argument->strName;
                const char *value=argument->strValue;
                switch(result){
                case MxpRecommendation::ignored:break;
                case MxpRecommendation::unknown:
                    MXP_error(DBG_ERROR,errMXP_InvalidOptionArgument,TFormat("Option named '%s' not known.",option));
                    break;
                case MxpRecommendation::protectedOption:
                    MXP_error(DBG_ERROR,errMXP_CannotChangeOption,TFormat("Option named '%s' cannot be changed.",option));
                    break;
                case MxpRecommendation::invalid:
                    MXP_error(DBG_ERROR,errMXP_OptionOutOfRange,TFormat(
                        "Option named '%s' could not be changed to '%s' (out of range).",option,value));
                    break;
                case MxpRecommendation::applied:
                    MXP_error(DBG_INFO,infoMXP_OptionChanged,TFormat("Option named '%s' changed to '%s'.",option,value));
                    break;
                }
            }
        }
        break;
"""
mxp_version=re.search(r'^#define MXP_VERSION .*',read('mxp/mxpOpenAtomic.cpp'),re.M).group()
effects=effects.replace('MUSHCLIENT_VERSION','VERSION_STRING').replace('CFormat (','TFormat (')
effects=effects.replace('StringToList (','MxpStringToList (').replace('&& PUEBLO_ACTIVE','').replace('bIgnoreUnusedArgs = true;', '')
split=between('mxp/mxputils.cpp','void StringToList (','// takes a list of strings').replace('void StringToList (','static void MxpStringToList (')
endtag=read('mxp/mxpEnd.cpp').split('void CMUSHclientDoc::MXP_EndTag',1)[1]
endtag='void CMUSHclientDoc::MXP_EndTag'+endtag
endtag=endtag.replace('                m_strMXPstring));','                (LPCTSTR) m_strMXPstring));')
endtag=endtag.replace('    delete pTag;', '').replace('    MXP_CloseTag (strTag);','    RestoreMxpStyle(*pTag);\n    delete pTag;')
close=read('mxp/mxpClose.cpp').split('void CMUSHclientDoc::MXP_CloseOpenTags',1)[1]
close=('void CMUSHclientDoc::MXP_CloseOpenTags'+close).replace('MXP_CloseTag (strTag);','RestoreMxpStyle(*pTag);').replace('MXP_CloseTag (pTag->strName);','RestoreMxpStyle(*pTag);')
(out/'mxp_format.inc').write_text('namespace {\n'+mxp_version+'\n'+tags+getter+keyword+split+'\n}\n'+args+endtag+close)
(out/'mxp_expand_arguments.inc').write_text(expand)
(out/'mxp_format_effects.inc').write_text(effects)

# Keep upstream's scanner and custom attribute substitution.
definition=between('mxp/mxpDefs.cpp','  CString strAtom;','// end of add atomic items')
definition=definition.replace('CAtomicElement * element_item;', '')
definition=definition.replace('!App.m_ElementMap.Lookup (strAtomName, element_item)','!findMxpTag(strAtomName)')
start=definition.index('    CElementItem * pElementItem')
end=definition.index('    p++; // skip >',start)
definition=definition[:start]+'''    auto atom=std::make_unique<MxpAtom>();
    if(BuildArgumentList(atom->arguments,strAtom))return;
    atom->name=strAtomName;
    element->atoms.push_back(std::move(atom));

'''+definition[end:]
(out/'mxp_custom_definition.inc').write_text(definition)
application=between('mxp/mxpStart.cpp','// must be a user-defined element','    MXP_OpenAtomicTag (pElementItem->pAtomicElement')
start=application.index('    /* we need to build')
application='''    for(const auto &atom:element->atoms){
        if(active && !m_ActiveTagList.Find(active))return;
        const auto code=findMxpTag(atom->name)->iAction;
        if(!secure && (code==MXP_ACTION_USER || code==MXP_ACTION_PASSWORD)){
            MXP_error(DBG_ERROR,errMXP_ElementWhenNotSecure,atom->name);
            continue;
        }
        MxpArguments BuiltArgumentList;
'''+application[start:]
application=application.replace('pElementItem->ArgumentList','atom->arguments').replace('atompos =','POSITION atompos =')
application=application.replace('pElement->AttributeList','element->attributes')
application=application.replace('(LPCTSTR) strName','(LPCTSTR) name')
application+='    ApplyMxpAtom(atom->name,BuiltArgumentList,active);\n    }\n'
(out/'mxp_custom_apply.inc').write_text(application)

callback_args=between('mxp/mxpOpenAtomic.cpp','    CArgument * pArgument;', '    bool bNotWanted')
(out/'mxp_callback_arguments.inc').write_text(callback_args.replace('CFormat (','TFormat ('))

# Keep the original Test Trigger escape grammar and special values.
test_input=between('doc.cpp','  // remember for next time\n  m_strLastDebugWorldInput', '  // simulate MUD input')
test_input=test_input[test_input.index('const char * p;'):]
test_input=test_input.replace('m_strLastDebugWorldInput','source.c_str()').replace('strInput +=','bytes +=')
test_input=test_input.replace('char cResult','unsigned char cResult').replace('toupper (*p)','toupper (static_cast<unsigned char>(*p))')
(out/'test_trigger_input.inc').write_text(test_input)
specials=between('dialogs/DebugWorldInputDlg.cpp','  m_ctlSpecials.AddString ("Backslash', '  m_ctlSpecials.SetCurSel')
specials=specials.replace('  m_ctlSpecials.AddString ("Backslash - ', '  add("Backslash", "')
specials=re.sub(r'm_ctlSpecials\.AddString \(CFormat \("([^"]+) - ([^"]+)"(.*?)\)\);',
    r'add("\1", mushworld::CFormat("\2"\3).str());',specials)
escape=re.search(r'^#define ESC[ 	]+([^\n]+)',read('doc.h'),re.M).group(1)
specials=specials.replace(' ESC);',' '+escape+');')
assert 'm_ctlSpecials' not in specials
(out/'test_trigger_specials.inc').write_text(specials)

capture=between('mxp/mxpClose.cpp','  // establish text of characters', '  // call script if required')
limit=between('mxp/mxpClose.cpp','#define MAX_TEXT','void CMUSHclientDoc::MXP_CloseTag')
(out/'mxp_capture.inc').write_text(limit+capture.replace('MIN (','std::min (')+'\n#undef MAX_TEXT\n')
