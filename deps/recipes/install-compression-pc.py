#!/usr/bin/env python3
import os
from pathlib import Path

root = Path(os.environ['BB10_DEPS'])
for name, build in [('zlib', 'zlib-qnx'), ('libbrotlidec', 'brotli-qnx'), ('libbrotlicommon', 'brotli-qnx')]:
    source = root / 'build' / build / (name + '.pc')
    text = source.read_text()
    if '/usr/local' not in text: raise SystemExit(f'Unexpected prefix in {source}')
    for library in {'zlib': ['libz.a'], 'libbrotlidec': ['libbrotlidec.a'], 'libbrotlicommon': ['libbrotlicommon.a']}[name]:
        if not (root / 'sysroot/lib' / library).is_file(): raise SystemExit(f'Missing installed {library}')
    (root / 'sysroot/lib/pkgconfig' / (name + '.pc')).write_text(text.replace('/usr/local', str(root / 'sysroot')))
