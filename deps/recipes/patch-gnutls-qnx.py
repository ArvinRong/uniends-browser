#!/usr/bin/env python3
"""Disable a compile-only NetBSD sysctl detection on QNX.

QNX headers declare KERN_ARND, but a real Q10 returns ENOENT for that MIB.
Select GnuTLS's normal /dev/urandom backend instead.
"""
import os
from pathlib import Path

root = Path(os.environ['BB10_DEPS']) / Path('deps/gnutls28-3.8.3')
old = '''\t   #include <sys/sysctl.h>
           #ifdef __linux__
           #error 1
           #endif
           static int name = {CTL_KERN, KERN_ARND};'''
# The distribution patches can cause make to regenerate configure. Patch its
# source too. Autoconf removes the m4 quoting brackets from name[].
for file, needle in [('configure.ac', old.replace('name =', 'name[] =')), ('configure', old)]:
    path = root / file
    text = path.read_text()
    new = needle.replace('#ifdef __linux__', '#if defined(__linux__) || defined(__QNXNTO__)')
    if new not in text:
        if text.count(needle) != 1:
            raise SystemExit(f'GnuTLS KERN_ARND test changed in {file}')
        path.write_text(text.replace(needle, new))
