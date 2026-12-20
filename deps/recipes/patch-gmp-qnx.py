import os
from pathlib import Path
root = Path(os.environ['BB10_DEPS']) / Path('deps/gmp-6.3.0+dfsg')
assert not (root / 'doc').exists(), 'Do not suppress documentation when source is present'
path = root / 'configure'
text = path.read_text()
old = ' tests/cxx/Makefile doc/Makefile tune/Makefile '
new = ' tests/cxx/Makefile tune/Makefile '
if old in text:
    assert text.count(old) == 1
    path.write_text(text.replace(old, new))
else:
    assert new in text
path = root / 'Makefile.in'
text = path.read_text()
old = 'SUBDIRS = tests mpn mpz mpq mpf printf scanf rand cxx demos tune doc'
new = 'SUBDIRS = tests mpn mpz mpq mpf printf scanf rand cxx demos tune'
if old in text:
    assert text.count(old) == 1
    path.write_text(text.replace(old, new))
else:
    assert new in text
