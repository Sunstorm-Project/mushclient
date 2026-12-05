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

# Map X11 key symbols to the original named-key entries. OEM keys use their
# unshifted symbols, and keypad navigation aliases retain keypad identity.
native_keys = {
    'ADD':'KP_Add', 'APPS':'Menu', 'ATTN':'Break', 'BACK':'BackSpace',
    'CANCEL':'Cancel', 'CAPITAL':'Caps_Lock', 'CLEAR':'Clear', 'CONVERT':'Henkan',
    'DECIMAL':'KP_Decimal', 'DELETE':'Delete', 'DIVIDE':'KP_Divide',
    'DOWN':'Down', 'END':'End', 'ESCAPE':'Escape', 'EXECUTE':'Execute',
    'HANGEUL':'Hangul', 'HANJA':'Hangul_Hanja', 'HELP':'Help', 'HOME':'Home',
    'INSERT':'Insert', 'JUNJA':'Hangul_Jeonja', 'KANA':'Kana_Lock', 'KANJI':'Kanji',
    'LCONTROL':'Control_L', 'LEFT':'Left', 'LMENU':'Alt_L', 'LSHIFT':'Shift_L',
    'LWIN':'Super_L', 'MODECHANGE':'Mode_switch', 'MULTIPLY':'KP_Multiply',
    'NEXT':'Next', 'NONCONVERT':'Muhenkan', 'NUMLOCK':'Num_Lock', 'PAUSE':'Pause',
    'PRINT':'Print', 'PRIOR':'Prior', 'RCONTROL':'Control_R', 'RETURN':'Return',
    'RIGHT':'Right', 'RMENU':'Alt_R', 'RSHIFT':'Shift_R', 'RWIN':'Super_R',
    'SCROLL':'Scroll_Lock', 'SELECT':'Select', 'SEPARATOR':'KP_Separator',
    'SPACE':'space', 'SUBTRACT':'KP_Subtract', 'TAB':'Tab', 'UP':'Up',
    'OEM_1':'semicolon', 'OEM_PLUS':'equal', 'OEM_COMMA':'comma', 'OEM_MINUS':'minus',
    'OEM_PERIOD':'period', 'OEM_2':'slash', 'OEM_3':'grave', 'OEM_4':'bracketleft',
    'OEM_5':'backslash', 'OEM_6':'bracketright', 'OEM_7':'apostrophe',
}
native_keys.update({f'F{i}':f'F{i}' for i in range(1,25)})
native_keys.update({f'NUMPAD{i}':f'KP_{i}' for i in range(10)})
aliases = {
    'KP_Insert':'NUMPAD0', 'KP_End':'NUMPAD1', 'KP_Down':'NUMPAD2',
    'KP_Next':'NUMPAD3', 'KP_Left':'NUMPAD4', 'KP_Begin':'NUMPAD5',
    'KP_Right':'NUMPAD6', 'KP_Home':'NUMPAD7', 'KP_Up':'NUMPAD8',
    'KP_Prior':'NUMPAD9', 'KP_Delete':'DECIMAL', 'KP_Enter':'RETURN',
    'ISO_Left_Tab':'TAB',
}
with Path(sys.argv[1]).open('a') as generated:
    generated.write('#include "accelerator_key_ids.h"\n')
    generated.write('inline unsigned dynamicAcceleratorKey(KeySym key){\n')
    generated.write("    if(key>=XK_a && key<=XK_z)return 'A'+key-XK_a;\n")
    generated.write('    if(key>=XK_0 && key<=XK_9)return key;\n    switch(key){\n')
    symbols = {symbol: name for name, symbol in native_keys.items()}
    symbols.update(aliases)
    for symbol, name in symbols.items():
        generated.write(f'#ifdef XK_{symbol}\n    case XK_{symbol}: return acceleratorKeys::VK_{name};\n#endif\n')
    generated.write('    default:return 0;\n    }\n}\n')
