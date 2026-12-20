#!/usr/bin/env python3
"""Opt-in QNX research policy: use an explicitly registered trusted module."""
import os
from pathlib import Path

path=Path(os.environ['BB10_DEPS']) / Path('deps/gnutls28-3.8.3/lib/pkcs11.c')
text=path.read_text()
anchor='''\tcase PROV_INIT_TRUSTED:
\tcase PROV_INIT_MANUAL_TRUSTED:
'''
addition='''#if defined(__QNXNTO__) && defined(BB10_RESEARCH_MANUAL_PKCS11_ONLY)
\t\t/* This isolated build explicitly supplies its trusted provider. Avoid
\t\t * automatic system-module discovery in the app sandbox, but only when
\t\t * a manually registered provider is actually marked trusted. */
\t\tif (providers_initialized == PROV_INIT_MANUAL) {
\t\t\tunsigned int i;
\t\t\tfor (i = 0; i < active_providers; i++) {
\t\t\t\tif (providers[i].active && providers[i].trusted) {
\t\t\t\t\tproviders_initialized = PROV_INIT_MANUAL_TRUSTED;
\t\t\t\t\tbreak;
\t\t\t\t}
\t\t\t}
\t\t\tif (providers_initialized == PROV_INIT_MANUAL_TRUSTED)
\t\t\t\tbreak;
\t\t}
#endif
'''
if anchor+addition not in text:
    if text.count(anchor)!=1:
        raise SystemExit('Unexpected GnuTLS provider initialization branch')
    path.write_text(text.replace(anchor,anchor+addition,1))
