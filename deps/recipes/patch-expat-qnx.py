#!/usr/bin/env python3
import os
from pathlib import Path

path = Path(os.environ['BB10_DEPS']) / Path('deps/expat-2.6.1/expat/CMakeLists.txt')
text = path.read_text()
old = 'set(CMAKE_C_STANDARD 99)'
new = 'if(CMAKE_SYSTEM_NAME STREQUAL "QNX")\n  set(CMAKE_C_STANDARD 11)\nelse()\n  set(CMAKE_C_STANDARD 99)\nendif()'
if new not in text:
    if text.count(old) != 1: raise SystemExit('Unexpected expat C standard configuration')
    path.write_text(text.replace(old, new))
