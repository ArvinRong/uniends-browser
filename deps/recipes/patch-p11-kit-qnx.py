#!/usr/bin/env python3
"""Use p11-kit's existing bounded duplication fallback on QNX only."""
import os
from pathlib import Path
root=Path(os.environ['BB10_DEPS']) / Path('deps/p11-kit-0.25.3/common')
path=root/'compat.h';text=path.read_text()
anchor='#ifndef HAVE_STRNDUP\n\nchar *     strndup'
new='''#if defined(__QNXNTO__)
/* Meson sees Clang's builtin even when QNX libc lacks strndup. Keep the
 * project's existing fallback private to p11-kit and declare it explicitly. */
#define strndup p11_strndup
char *p11_strndup(const char *data, size_t length);
#endif

#ifndef HAVE_STRNDUP

char *     strndup'''
if new not in text:
    if text.count(anchor)!=1:raise SystemExit('Unexpected compat.h strndup declaration')
    path.write_text(text.replace(anchor,new,1))
path=root/'compat.c';text=path.read_text()
anchor='#ifdef strndup\n#undef strndup\n#endif'
new='#if defined(strndup) && !defined(__QNXNTO__)\n#undef strndup\n#endif'
if new not in text:
    if text.count(anchor)!=1:raise SystemExit('Unexpected compat.c strndup guard')
    path.write_text(text.replace(anchor,new,1))
