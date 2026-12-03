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
(out/'output_types.h').write_text('// Generated from original source; do not edit.\n#pragma once\n'+constants+'\nclass CMUSHclientDoc;\n'+types)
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
(out/'Color.h').write_bytes((root/'Color.h').read_bytes())
(out/'output_color.cpp').write_text('#include "display_boundary.h"\n#include "Color.h"\n#include <cmath>\n'+unit('Color.cpp'))

(out/'output_model.cpp').write_text('#include "display_boundary.h"\n#include "doc.h"\n'+unit('Line.cpp')+between('mxp/mxputils.cpp','void CAction::AddRef (','void CMUSHclientDoc::CheckArgumentsUsed'))
(out/'output_palette.cpp').write_text('#include "display_boundary.h"\nCOLORREF xterm_256_colours[256];\n'+between('Utilities.cpp','void SetDefaultAnsiColours (','// end of SetDefaultCustomColours')+'// end of SetDefaultCustomColours\n'+between('MUSHclient.cpp','void Generate256colours (void)\n','// file names might be:'))
(out/'output_pane.h').write_text(read('paneline.h'))
(out/'output_pane.cpp').write_text('#include "display_boundary.h"\n#include "output_pane.h"\n'+unit('paneline.cpp'))
(out/'note_message_prefix.inc').write_text(between('doc.cpp','  // at the very start we may not have a current line','  for (p = lpszText; size > 0; p++, size--)'))
(out/'note_tab.inc').write_text(between('doc.cpp',"      case '\\t':",'      case ESC:'))

# Original receive decompression loop and the two Telnet compression transitions.
pump=between('doc.cpp','  if (m_bCompress)   // if we are compressing, put data into zlib buffer','void CMUSHclientDoc::StartNewLine_KeepPreviousStyle (')
pump=pump[:pump.rfind('}')]
assert pump.count('App.m_iCounterFrequency')==2
assert pump.count('if (m_logfile && m_bLogRaw)')==2
assert pump.count('WriteToLog (')==2
assert pump.count('DisplayMsg (')==2
pump=pump.replace('App.m_iCounterFrequency','m_iCounterFrequency')
pump=pump.replace('if (m_logfile && m_bLogRaw)', 'if (onRawLog)').replace('WriteToLog (','onRawLog (').replace('TMessageBox (','UMessageBox (')
pump=pump.replace('DisplayMsg (buff, count, 0);','FilterTelnet (buff, count);').replace('DisplayMsg ((LPCTSTR) m_CompressOutput, iLength, 0);','FilterTelnet ((char *) m_CompressOutput, iLength);')
(out/'mccp_receive.inc').write_text(pump)
transition=between('doc.cpp','        case HAVE_COMPRESS_WILL:  ','        // MXP phases')
assert transition.count('return;  // done with this loop')==2
(out/'mccp_transition.inc').write_text(transition.replace('return;  // done with this loop','return written;  // done with this loop'))
