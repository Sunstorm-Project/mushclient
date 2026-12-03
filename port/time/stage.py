#!/usr/bin/env python3
"""Stage MUSHclient's original date/time implementation with native service includes."""
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[2];out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
(out/'timer_datetime.h').write_text('#pragma once\n'+(root/'mcdatetime.h').read_text())
s=(root/'mcdatetime.cpp').read_text();assert s.count('#include "stdafx.h"')==1
(out/'timer_datetime.cpp').write_text(s.replace('#include "stdafx.h"','#include "time_boundary.h"'))
