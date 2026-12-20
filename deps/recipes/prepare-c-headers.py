"""Private C-header overlay for libc++; never modify SDK or GCC9 consumers."""
import os
from pathlib import Path
import hashlib
import json

root = Path(os.environ['BB10_DEPS'])
source = Path(os.environ['BB10_TOOLCHAIN']) / Path('include/sys/cdefs.h')
text = source.read_text()
needle = '#define _STD_USING      1   /* exports C names in global */'
assert text.count(needle) == 1
# QNX's Dinkum C headers put declarations in ::std and re-export a subset.
# libc++ requires the C ABI declarations in global scope and provides its own
# std wrappers. Leave the Dinkum C++ namespace machinery and C linkage intact.
text = text.replace(needle, '#if !defined(BB10_USE_LIBCPP)\n' + needle + '\n#else\n#define _GLOBAL_USING 1\n#endif')
anchor = '#endif /* __cplusplus */'
assert text.count(anchor) == 1
text = text.replace(anchor, anchor + '''

#if defined(BB10_USE_LIBCPP) && defined(__cplusplus)
/* Only the target C headers use these Dinkum namespace macros. libc++ has
 * its own _LIBCPP_BEGIN_NAMESPACE_STD. Keep every target C typedef in the
 * same global scope, including stddef.h and sys/siginfo.h's _STD_BEGIN. */
# undef _STD
# undef _STD_BEGIN
# undef _STD_END
# define _STD ::
# define _STD_BEGIN
# define _STD_END
/* libc++ supplies the C++ math overloads; retain QNX's C math declarations. */
# define _HAS_GENERIC_TEMPLATES 0
#endif
''')
destination = root / 'c-overlay/sys/cdefs.h'
destination.parent.mkdir(parents=True, exist_ok=True)
destination.write_text(text)
destination.with_suffix('.json').write_text(json.dumps({
    'source': str(source), 'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
    'overlay_sha256': hashlib.sha256(destination.read_bytes()).hexdigest(),
    'change': 'For BB10_USE_LIBCPP, leave C declarations in global namespace; no C ABI/layout changes.'
}, indent=2))

# This GCC9 sysroot's stddef.h is a Dinkum-specific variant which places the
# C typedefs in _STD_BEGIN even when the other C headers use _C_STD_BEGIN.
# Put those same target typedefs in the same C scope as the remaining headers.
source = source.parent.parent / 'stddef.h'
text = source.read_text()
assert text.count('_STD_BEGIN') == 1 and text.count('_STD_END') == 1
text = text.replace('_STD_BEGIN', '_C_STD_BEGIN').replace('_STD_END', '_C_STD_END')
destination = root / 'c-overlay/stddef.h'
destination.write_text(text)

# string.h includes strings.h before declaring memcmp/memmove/etc. The
# Dinkum C++ inline wrappers therefore cannot be used with libc++'s include
# order. Use this same target header's real C function declarations instead.
source = source.with_name('strings.h')
text = source.read_text()
assert text.count('#ifdef __cplusplus') == 1
text = text.replace('#ifdef __cplusplus', '#if defined(__cplusplus) && !defined(BB10_USE_LIBCPP)')
start = text.index('#define bcmp(s1,s2,n)')
end = text.index('__END_DECLS', start)
text = text[:start] + '#if !defined(BB10_USE_LIBCPP)\n' + text[start:end] + '#endif\n\n' + text[end:]
(root / 'c-overlay/strings.h').write_text(text)

# The target libc exports both functions (SDK nm -D confirmed), but this
# legacy header only declares them in its C branch, not its C++ branch.
source = source.with_name('wchar.h')
text = source.read_text()
anchor = 'inline double wcstod(const wchar_t *_S, wchar_t **_Endptr);'
assert text.count(anchor) == 1
text = text.replace(anchor, anchor + '''
#if defined(BB10_USE_LIBCPP)
float wcstof(const wchar_t *_Restrict, wchar_t **_Restrict);
long double wcstold(const wchar_t *_Restrict, wchar_t **_Restrict);
#endif
''')
(root / 'c-overlay/wchar.h').write_text(text)
