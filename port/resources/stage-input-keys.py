#!/usr/bin/env python3
"""Translate original macro/keypad accelerators to X11 key symbols."""
from pathlib import Path
import re,sys
source=Path(__file__).with_name('world-accelerators.rc').read_text()
ids=set(re.findall(r'constexpr unsigned (ID_\w+)',Path(sys.argv[2]).read_text()))
entries=[]
for key,command,flags in re.findall(r'("[A-Z0-9]"|VK_\w+)\s*,\s*(ID_\w+)\s*,\s*([^\n]*(?:\n\s+NOINVERT)?)',source):
    if command not in ids:continue
    if key.startswith('"'):symbol='XK_'+key[1].lower()
    elif re.fullmatch(r'VK_F\d+',key):symbol='XK_'+key[3:]
    elif re.fullmatch(r'VK_NUMPAD\d',key):symbol='XK_KP_'+key[-1]
    else:symbol='XK_KP_'+{'VK_ADD':'Add','VK_SUBTRACT':'Subtract','VK_MULTIPLY':'Multiply','VK_DIVIDE':'Divide','VK_DECIMAL':'Decimal'}[key]
    mods='|'.join(value for flag,value in [('CONTROL','ControlMask'),('SHIFT','ShiftMask'),('ALT','Mod1Mask')] if flag in flags) or '0'
    kind='true' if 'KEYPAD' in command else 'false'
    entries.append('{'+symbol+','+mods+',mushworld::inputids::'+command+','+kind+'}')
assert len(entries)==82,len(entries)
Path(sys.argv[1]).write_text('// Generated from original world-accelerators.rc.\n#pragma once\nstruct InputKey {KeySym key;unsigned modifiers,command;bool keypad;};\ninline const InputKey inputKeys[]={\n'+',\n'.join(entries)+'\n};\n')
