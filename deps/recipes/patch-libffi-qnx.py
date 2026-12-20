import os
from pathlib import Path
path = Path(os.environ['BB10_DEPS']) / Path('deps/libffi-3.4.6/configure.ac')
text = path.read_text()
old = 'LT_SYS_SYMBOL_USCORE\n'
new = '''# This private source copy is configured for the verified QNX EABI target.
# QNX ARM EABI exports C symbols without an underscore prefix.
case "$host" in
  *-qnx*) sys_symbol_underscore=no ;;
  *) AC_MSG_ERROR([This QNX source overlay requires a QNX target]) ;;
esac
'''
if new not in text:
    assert text.count(old) == 1
    text = text.replace(old, new)
old = '     *-apple-* | *-*-freebsd* | *-*-kfreebsd* | *-*-openbsd* | *-pc-solaris* | *-linux-android*)'
new = '     *-*-qnx* | *-apple-* | *-*-freebsd* | *-*-kfreebsd* | *-*-openbsd* | *-pc-solaris* | *-linux-android*)'
if new not in text:
    assert text.count(old) == 1
    text = text.replace(old, new)
if path.read_text() != text:
    path.write_text(text)
