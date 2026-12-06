#!/usr/bin/env python3
"""Stage the original menu, script function table, and tips for the native shell."""
import hashlib
import json
import struct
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
commands=[];entries=[];stack=[-1];pending=None
for popup,label,item,value,block in tokens:
    if popup:pending=label;continue
    if block=='BEGIN':
        if pending is None:
            if stack!=[-1] or entries:raise RuntimeError('Unexpected BEGIN')
            continue
        index=len(entries);entries.append((stack[-1],'Popup',pending,'0'));stack.append(index);pending=None
    elif block=='END':
        if not stack:raise RuntimeError('Unbalanced menu resource')
        stack.pop()
    elif item:
        if len(stack)<2:raise RuntimeError('Menu item outside popup')
        if value=='SEPARATOR':entries.append((stack[-1],'Separator','""','0'));continue
        m=re.fullmatch(r'("(?:[^"\\]|\\.)*")\s*,\s*(\w+)(?:\s*,\s*GRAYED)?',value)
        caption,command=m.groups()
        if command=='ID_FILE_WINSOCK':
            caption='"Network Socket Information..."'
        if command not in commands:commands.append(command)
        kind='Toggle' if command in {'ID_CONNECTION_AUTOCONNECT','ID_CONNECTION_RECONNECTONDISCONNECT','ID_GAME_MAPPER','ID_GAME_AUTOSAY','ID_GAME_TRACE','ID_EDIT_DEBUGINCOMINGPACKETS','ID_GAME_WRAPLINES','ID_DISPLAY_FREEZEOUTPUT','ID_FILE_LOGSESSION','ID_VIEW_STATUS_BAR','ID_VIEW_TOOLBAR','ID_VIEW_GAME_TOOLBAR','ID_VIEW_ACTIVITYTOOLBAR','ID_VIEW_INFOBAR','ID_VIEW_FULLSCREENMODE','ID_VIEW_ALWAYSONTOP','ID_DISPLAY_NOCOMMANDECHO'} else 'Command'
        entries.append((stack[-1],kind,caption,command))
if stack or pending:raise RuntimeError('Unbalanced menu resource')
out=Path(sys.argv[1]);out.parent.mkdir(parents=True,exist_ok=True)
out.write_text('// Generated from original world-menu.rc; toolkit-independent data.\n#pragma once\nnamespace mushmenu {\nenum CommandId {\n    '+',\n    '.join(c+' = '+str(1000+i) for i,c in enumerate(commands))+',\n    First = '+commands[0]+', Last = '+commands[-1]+'\n};\nenum Kind {Popup,Separator,Command,Toggle};\nstruct Entry {int parent;Kind kind;const char *caption;int command;};\ninline const Entry entries[]={\n'+',\n'.join('    {'+str(parent)+','+kind+','+caption+','+command+'}' for parent,kind,caption,command in entries)+'\n};\n}\n')
print('Staged original world menu:',sum(e[1]=='Popup' for e in entries),'menus,',len(commands),'commands')

root=Path(__file__).resolve().parents[2]
command_table=(root/'accelerators.cpp').read_text(encoding='latin1')
command_table=command_table.split('CommandIDs [] = {',1)[1].split('{ 0, 0 }',1)[0]
command_rows=[]
for line in command_table.splitlines():
    if not line.strip() or line.lstrip().startswith('//'):
        continue
    match=re.fullmatch(r'\s*\{\s*(\w+)\s*,\s*("[^"]+")\s*\},\s*',line)
    if not match:
        raise ValueError(f'Unrecognized internal command: {line}')
    symbol,name=match.groups()
    command_rows.append('    {'+name+','+('mushmenu::'+symbol if symbol in commands else '0')+'},')
(out.parent/'internal_commands.inc').write_text(
    'static constexpr struct {const char *name; int id;} internalCommands[] = {\n'
    +'\n'.join(command_rows)+'\n};\n')

upstream=root/'scripting/functionlist.cpp'
source=upstream.read_text(encoding='latin1')
table=source.split('InternalFunctionsTable [] = {',1)[1].split('{  "", "" }',1)[0]
(out.parent/'script_functions.inc').write_text(table)

# Keep the original tip text in the executable so CDE launches are independent
# of the working directory.
tips_file = upstream.parents[1] / 'tips.txt'
tips_source = tips_file.read_bytes()
tips = [line for line in tips_source.decode('cp1252').splitlines()
        if line and line[0] not in ' \t;']
tips_output = [
    'static constexpr char tipsRevision[] = "' + hashlib.sha256(tips_source).hexdigest() + '";',
    'static constexpr const char *tips[] = {',
    *(f'    {json.dumps(tip)},' for tip in tips),
    '};',
]
(out.parent / 'tips.inc').write_text('\n'.join(tips_output) + '\n')

# The resource strips are bottom-up, 16x15 tiles with a 16-entry BMP palette.
icons = []
for name, count, background in [('toolbar1', 10, 7), ('game_too', 19, 7), ('activity_toolbar', 30, 4)]:
    bitmap = Path(__file__).with_name(name + '.bmp').read_bytes()
    offset, = struct.unpack_from('<I', bitmap, 10)
    header, width, height, planes, bits, compression = struct.unpack_from('<IiiHHI', bitmap, 14)
    if (bitmap[:2], header, width, height, planes, bits, compression, offset, len(bitmap)) != (
            b'BM', 40, count * 16, 15, 1, 4, 0, 118, 118 + count * 120):
        raise ValueError('Unexpected toolbar bitmap format: ' + name)
    palette = [int.from_bytes(bitmap[i:i+3][::-1], 'little') for i in range(54, offset, 4)]
    tiles = [
        b''.join(bitmap[offset + (row * count + tile) * 8:offset + (row * count + tile + 1) * 8]
                 for row in reversed(range(15)))
        for tile in range(count)
    ]
    icons.extend([
        f'static constexpr unsigned {name}Background = {background};',
        f'static constexpr COLORREF {name}Colours[] = {{' + ', '.join(hex(c) for c in palette) + '};',
        f'static constexpr unsigned char {name}Tiles[][120] = {{',
        *('    {' + ','.join(hex(b) for b in tile) + '},' for tile in tiles),
        '};',
    ])
(out.parent / 'toolbar_icons.inc').write_text('\n'.join(icons) + '\n')
