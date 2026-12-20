#!/usr/bin/env python3
"""Select the real Q10 GLES SONAME and EGL dependency visibility."""
import os
from pathlib import Path

path = Path(os.environ['BB10_DEPS']) / Path('deps/libepoxy-1.5.10/src/dispatch_common.c')
text = path.read_text()
original = text
changes = [
    ('#define GLES2_LIB "libGLESv2.so.2"', '#if defined(__QNXNTO__)\n#define GLES2_LIB "libGLESv2.so.1"\n#else\n#define GLES2_LIB "libGLESv2.so.2"\n#endif'),
    ('        int flags = RTLD_LAZY | RTLD_LOCAL;', '        int flags = RTLD_LAZY | RTLD_LOCAL;\n#if defined(__QNXNTO__)\n        if (strcmp(lib_name, EGL_LIB) == 0)\n            flags = RTLD_LAZY | RTLD_GLOBAL;\n#endif'),
    ('        get_dlopen_handle(&api.gles1_handle, GLES1_LIB, true, true);', '#if defined(__QNXNTO__)\n        epoxy_load_egl(true, true);\n#endif\n        get_dlopen_handle(&api.gles1_handle, GLES1_LIB, true, true);'),
    ('        get_dlopen_handle(&api.gles2_handle, GLES2_LIB, true, true);', '#if defined(__QNXNTO__)\n        epoxy_load_egl(true, true);\n#endif\n        get_dlopen_handle(&api.gles2_handle, GLES2_LIB, true, true);'),
]
for old, new in changes:
    if new in text:
        continue
    if text.count(old) != 1:
        raise SystemExit(f'Unexpected libepoxy source: {old!r}')
    text = text.replace(old, new)
if text != original:
    path.write_text(text)
