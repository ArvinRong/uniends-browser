import os
from pathlib import Path
root = Path(os.environ['BB10_DEPS']) / Path('deps/glib2.0-2.80.0')
path = root / 'glib/libcharset/localcharset.c'
text = path.read_text()
anchor = '''_g_locale_charset_unalias (const char *codeset)
{
  const char *aliases;
'''
addition = '''
#if defined(__QNXNTO__) && !HAVE_LANGINFO_CODESET
  /* On BB10 the fallback above receives the locale name, not a codeset.
     C and POSIX are ASCII locales, but target libiconv does not accept
     either locale name as an encoding. Do not reinterpret them as UTF-8. */
  if (codeset && (strcmp (codeset, "C") == 0 || strcmp (codeset, "POSIX") == 0))
    return "ASCII";
#endif
'''
if anchor + addition not in text:
    if text.count(anchor) != 1: raise SystemExit('Unexpected GLib charset unalias function')
    path.write_text(text.replace(anchor, anchor + addition, 1))
for relative in ('gio/gdbusauth.c', 'gio/gdbusauthmechanismsha1.c'):
    path = root / relative
    text = path.read_text()
    marker = '#include "config.h"\n#include <stdint.h> // QNX: explicit standard integer types and limits.\n'
    if marker not in text:
        anchor = '#include "config.h"\n'
        assert text.count(anchor) == 1
        path.write_text(text.replace(anchor, marker))
path = root / 'gio/gdebugcontrollerdbus.c'
text = path.read_text()
old = '''GError *local_error = g_error_new (G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED,
                                         _("Not authorized to change debug settings"));'''
new = '''GError *local_error = g_error_new_literal (G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED,
                                                 _("Not authorized to change debug settings"));'''
if new not in text:
    assert text.count(old) == 1
    path.write_text(text.replace(old, new))
