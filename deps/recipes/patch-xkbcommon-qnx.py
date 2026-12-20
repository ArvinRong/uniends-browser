#!/usr/bin/env python3
"""Keep xkbcommon's missing libc formatting fallbacks private to xkbcommon."""
import os
from pathlib import Path

path = Path(os.environ['BB10_DEPS']) / Path('deps/libxkbcommon-1.6.0/src/utils.h')
text = path.read_text()
anchor = '#if !(defined(HAVE_ASPRINTF) && HAVE_ASPRINTF)\nint asprintf(char **strp, const char *fmt, ...) ATTR_PRINTF(2, 3);\n'
addition = '''/* QNX lacks these libc functions. Other static libraries can have their
 * own fallbacks, so do not export xkbcommon's under libc-global names. */
#if defined(__QNXNTO__) && !(defined(HAVE_ASPRINTF) && HAVE_ASPRINTF)
# define asprintf xkb_qnx_asprintf
# if !(defined(HAVE_VASPRINTF) && HAVE_VASPRINTF)
#  define vasprintf xkb_qnx_vasprintf
# endif
#endif

'''
if addition + anchor not in text:
    if text.count(anchor) != 1:
        raise SystemExit('Unexpected xkbcommon fallback declaration')
    path.write_text(text.replace(anchor, addition + anchor, 1))
