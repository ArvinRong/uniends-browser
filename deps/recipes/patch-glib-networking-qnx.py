#!/usr/bin/env python3
"""Do not cross-build upstream test executables which require libdl on QNX."""
import os
from pathlib import Path

path = Path(os.environ['BB10_DEPS']) / Path('deps/glib-networking-2.80.0/tls/meson.build')
text = path.read_text()
old = "subdir('tests')"
new = "if host_system != 'qnx'\n  subdir('tests')\nendif"
if new not in text:
    if text.count(old) != 1:
        raise SystemExit('glib-networking test configuration changed unexpectedly')
    path.write_text(text.replace(old, new))
