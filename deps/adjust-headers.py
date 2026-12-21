"""Adjust the pinned GLib gettext header in the local dependency tree."""
from hashlib import sha256
from pathlib import Path
import sys


def adjust(folder, name, before, after, edits):
    path = folder / name
    data = path.read_bytes()
    actual = sha256(data).hexdigest()
    if actual == after:
        return
    if actual != before:
        raise ValueError(f'Unsupported input for {name}: {actual}')
    lines = data.splitlines(keepends=True)
    for start, stop, text in reversed(edits):
        lines[start:stop] = [text.encode('ascii')]
    result = b''.join(lines)
    if sha256(result).hexdigest() != after:
        raise ValueError(f'Unexpected adjusted header: {name}')
    path.write_bytes(result)


def patch_glib(folder):
    # Keep libintl printf remapping inside the include in C++.
    adjust(folder, 'glib-2.0/glib/gi18n-lib.h',
           'fe39a999b3476fd3410d3aa5a4e700077afd1f64ffa2ddda7a94343145f7d418',
           '2951a604b778551500e672983b16ca8c19f3a1a403fa0f95dd84b4a335145950', [
        (24, 24, '#ifdef __cplusplus\n'
         '#pragma push_macro("fprintf")\n'
         '#pragma push_macro("vfprintf")\n'
         '#pragma push_macro("printf")\n'
         '#pragma push_macro("vprintf")\n'
         '#pragma push_macro("sprintf")\n'
         '#pragma push_macro("vsprintf")\n'
         '#pragma push_macro("snprintf")\n'
         '#pragma push_macro("vsnprintf")\n'
         '#endif\n'),
        (25, 25, '#ifdef __cplusplus\n'
         '#pragma pop_macro("vsnprintf")\n'
         '#pragma pop_macro("snprintf")\n'
         '#pragma pop_macro("vsprintf")\n'
         '#pragma pop_macro("sprintf")\n'
         '#pragma pop_macro("vprintf")\n'
         '#pragma pop_macro("printf")\n'
         '#pragma pop_macro("vfprintf")\n'
         '#pragma pop_macro("fprintf")\n'
         '#endif\n'),
    ])


if __name__ == '__main__':
    kind, directory = sys.argv[1:]
    if kind != 'glib':
        raise SystemExit('Only the GLib gettext header may be adjusted')
    patch_glib(Path(directory))
