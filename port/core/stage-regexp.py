#!/usr/bin/env python3
"""Stage upstream regex/wildcard routines, excluding only their Windows dialog."""
from pathlib import Path
import sys
import re
root=Path(__file__).resolve().parents[2]
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
def source(name):return (root/name).read_text()
def span(name,start,end):
    text=source(name);assert text.count(start)==1,(name,start)
    a=text.index(start);b=text.index(end,a);return text[a:b]
header=source('regexp.h').replace('#include "pcre\\pcre.h"','#include "pcre/pcre.h"')
(out/'upstream_regexp.h').write_text(header)
parts=[span('regexp.cpp','t_regexp * regcomp(','// checks a regular expression'),
       source('regexp.cpp')[source('regexp.cpp').index('string t_regexp::GetWildcard ('):],
       span('Utilities.cpp','CString ConvertToRegularExpression (','// end of ConvertToRegularExpression')+'// end of ConvertToRegularExpression',
       span('Utilities.cpp','bool IsStringNumber (','#define DELIMS'),
       span('Utilities.cpp','const CString Convert_PCRE_Runtime_Error (','// i18n (Internationalization) stuff')]
(out/'upstream_regexp.cpp').write_text('#include "regexp_port.h"\nnamespace mushregexp {\n'+'\n'.join(parts)+'\n}\n')

# Preserve the upstream application preference default, rather than inventing one.
match=re.findall(r'm_bRegexpMatchEmpty\s*\)\s*,\s*"RegexpMatchEmpty"\s*,\s*(\d+)',source('globalregistryoptions.cpp'))
if len(match)!=1:raise RuntimeError("Cannot identify upstream RegexpMatchEmpty default")
(out/'regexp_preferences.h').write_text('constexpr bool kRegexpMatchEmpty = '+match[0]+';\n')
