#!/usr/bin/env python3
"""Stage bundled Lua modules, adapting Windows includes and integer spelling."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
output = Path(sys.argv[1])
output.mkdir(parents=True, exist_ok=True)
sources = [root / 'scripting/bits.c', root / 'scripting/lrexlib.c', root / 'lsqlite/lsqlite3.c']
sources += [root / ('scripting/' + name) for name in
            ('lua_compress.c', 'shs.c', 'shs.h', 'md5.c', 'md5.h', 'sha256.c', 'sha256.h')]
sources += sorted((root / 'scripting/lpeg').glob('*.[ch]'))
sources += [root / ('scripting/' + name) for name in ('lbc.c','number.c','number.h','bcconfig.h')]
for source in sources:
    text = source.read_text()
    # Keep the bundled Lua 5.1/5.2 selection; both spellings resolve locally.
    text = re.sub(r'#include "[^"\n]*\\(lua\.h|lauxlib\.h)"',
                  lambda match: '#include "' + match[1] + '"', text)
    text = text.replace('"..\\pcre\\pcre.h"', '"pcre.h"')
    if source.name == 'lbc.c':
        # Original process startup/shutdown initializes/frees shared constants.
        # Native VMs use the same lifetime without a Windows application object.
        assert text.count('// bc_init_numbers();      // done once in MUSHclient.cpp') == 1
        text = text.replace('// bc_init_numbers();      // done once in MUSHclient.cpp',
            'LL=L; if (bc_zero == NULL) { bc_init_numbers(); atexit(bc_free_numbers); }')
        text = 'void bc_free_numbers(void);\n' + text
    if source.name == 'lsqlite3.c':
        text = text.replace('"..\\sqlite3\\sqlite3.h"', '"sqlite3.h"')
    if source.name == 'lua_compress.c':
        text = text.replace('"..\\zlib\\zlib.h"', '<zlib.h>')
        text = text.replace('#include <io.h>', '#include <stdio.h>')
        text = text.replace('d_stream.next_out - buf', '(char *) d_stream.next_out - buf')
        start = text.index('static int getdirectory (lua_State *L)')
        end = text.index('// split routine suggested', start)
        text = text[:start] + (root / 'port/lua/directory.c').read_text() + '\n' + text[end:]
    if source.name in ('shs.c', 'shs.h', 'md5.h', 'sha256.h'):
        # Windows unsigned long is 32 bits even on an LP64 build host.
        text = text.replace('unsigned long int', 'uint32_t').replace('unsigned long', 'uint32_t')
        text = '#include <stdint.h>\n' + text
    if source.name == 'shs.c':
        text = text.replace('#include "..\\forcelib.h"', '// Windows library-forcing directive omitted:')
        text = text.replace('LITTLE_ENDIAN', 'MUSH_SHS_LITTLE_ENDIAN')
    if source.name == 'shs.h':
        text = text.replace('#define LITTLE_ENDIAN', '''#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define MUSH_SHS_LITTLE_ENDIAN
#endif''')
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
