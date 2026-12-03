#!/usr/bin/env python3
"""Stage bundled Lua modules, adapting Windows includes and integer spelling."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
output = Path(sys.argv[1])
output.mkdir(parents=True, exist_ok=True)
sources = [root / 'scripting/bits.c', root / 'scripting/lrexlib.c']
sources += sorted((root / 'scripting/lpeg').glob('*.[ch]'))
for source in sources:
    text = source.read_text()
    # Keep the bundled Lua 5.1/5.2 selection; both spellings resolve locally.
    text = re.sub(r'#include "[^"\n]*\\(lua\.h|lauxlib\.h)"',
                  lambda match: '#include "' + match[1] + '"', text)
    text = text.replace('"..\\pcre\\pcre.h"', '"pcre.h"')
    if source.name == 'bits.c':
        text = text.replace('__int64', 'long long')
        # The original conversion routine uses Microsoft's CRT spelling.
        # Preserve unsigned conversion, zero and every supported radix.
        text = '''static char *_ui64toa(unsigned long long value, char *out, int base) {
    char digits[65]; unsigned count=0;
    do { unsigned digit=value%base; digits[count++]=digit<10?'0'+digit:'a'+digit-10; value/=base; } while(value);
    for(unsigned i=0;i<count;++i)out[i]=digits[count-i-1];
    out[count]=0; return out;
}
''' + text
    (output / source.name).write_text('// Staged from ' + str(source.relative_to(root)) + '\n' + text)
