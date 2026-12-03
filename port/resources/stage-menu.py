#!/usr/bin/env python3
"""Translate the pinned original world menu resource into native wx menus."""
from pathlib import Path
import re,sys
source=Path(__file__).with_name('world-menu.rc').read_text()
body=source[source.index('\nBEGIN')+1:]
pattern=re.compile(r'\s*(?:(POPUP)\s+("(?:[^"\\]|\\.)*")|(MENUITEM)\s+(SEPARATOR|"(?:[^"\\]|\\.)*"\s*,\s*\w+(?:\s*,\s*GRAYED)?)|(BEGIN|END))')
tokens=[];pos=0
while pos<len(body.rstrip()):
    m=pattern.match(body,pos)
    if not m:raise RuntimeError('Unrecognized menu resource at '+repr(body[pos:pos+100]))
    tokens.append(m.groups());pos=m.end()
commands=[];lines=['inline wxMenuBar *Build() {','    auto *bar=new wxMenuBar;'];stack=['bar'];pending=None;serial=0
for popup,label,item,value,block in tokens:
    if popup:pending=label;continue
    if block=='BEGIN':
        if pending is None:
            if len(stack)!=1 or len(lines)!=2:raise RuntimeError('Unexpected BEGIN')
            continue
        serial+=1;name='menu'+str(serial);lines.append('    auto *'+name+'=new wxMenu;')
        if stack[-1]=='bar':lines.append('    bar->Append('+name+',wxT('+pending+'));')
        else:lines.append('    '+stack[-1]+'->AppendSubMenu('+name+',wxT('+pending+'));')
        stack.append(name);pending=None
    elif block=='END':
        if stack:stack.pop()
        else:raise RuntimeError('Unbalanced menu resource')
    elif item:
        if len(stack)<2:raise RuntimeError('Menu item outside popup')
        if value=='SEPARATOR':lines.append('    '+stack[-1]+'->AppendSeparator();');continue
        m=re.fullmatch(r'("(?:[^"\\]|\\.)*")\s*,\s*(\w+)(?:\s*,\s*GRAYED)?',value)
        caption,command=m.groups()
        if command not in commands:commands.append(command)
        append='AppendCheckItem' if command in {'ID_VIEW_STATUS_BAR','ID_VIEW_FULLSCREENMODE','ID_DISPLAY_NOCOMMANDECHO'} else 'Append'
        lines.append('    '+stack[-1]+'->'+append+'('+command+',wxT('+caption+'))->Enable(false);')
if stack or pending:raise RuntimeError('Unbalanced menu resource')
lines+=['    return bar;','}']
out=Path(sys.argv[1]);out.parent.mkdir(parents=True,exist_ok=True)
out.write_text('// Generated from pinned original world-menu.rc; do not edit.\n#pragma once\nnamespace mushmenu {\nenum Command {\n    '+',\n    '.join(c+' = wxID_HIGHEST + '+str(1000+i) for i,c in enumerate(commands))+',\n    First = '+commands[0]+', Last = '+commands[-1]+'\n};\n'+'\n'.join(lines)+'\n}\n')
print('Staged original world menu:',serial,'menus,',len(commands),'commands')
