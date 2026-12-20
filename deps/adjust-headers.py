"""Apply the port's Clang/libc++ adjustments to the local SDK copy.

Never redistribute SDK headers. Each zero-based half-open line range below
targets exactly one pinned input, checked before editing. The end digest
also permits rerunning after an interrupted install.
"""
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


def patch_sdk(folder):
    # Avoid C++ wrappers that collide with libc++.
    adjust(folder, 'locale.h',
           '2eb34fb4c5c4230c196f38f2c90bf19c169a675d6b52233912372af03cbc8773',
           'c63f8514becdf0e0fb1f453725ea65dc930c984cfb56183632db9d83b97addd7', [
        (124, 124, '#if !defined(_NO_CPP_INLINES)\n'),
        (128, 128, '#endif /* !_NO_CPP_INLINES */\n'),
    ])
    # Preserve packing, declare log2 and suppress duplicate C++ overloads.
    adjust(folder, 'math.h',
           '89a02a38171469b900a1d4f63be314844c1ffe070c080d190a862f0a7a26935e',
           '5e66a7aeb9a7d0aec3c28b2e9893c2edbf0bffb7c182934ee5dc5ab29a8438c1', [
        (3, 3, '#if defined(__QNX__) && defined(__clang__)\n'
         '#pragma pack(push)\n'
         '#endif\n'),
        (406, 406, '#if defined(__QNXNTO__) && defined(_NO_CPP_INLINES)\n'
         'double log2(double);\n'
         '#endif\n'),
        (1541, 1542, ' #if _HAS_GENERIC_TEMPLATES && !(defined(__QNXNTO__) && defined(_NO_CPP_INLINES))\n'),
        (1601, 1601, '\n'
         '#if defined(__QNX__) && defined(__clang__)\n'
         '#pragma pack(pop)\n'
         '#endif\n'),
    ])
    # Use the C++ exception specification for __cxa_atexit.
    adjust(folder, 'stdlib.h',
           '3704f44878bf00ae92bd0cc4ec1de6a3bc80f8c4e8bbe52bba62051fce3d6c21',
           '7cc85d70917008d7eed54e69354e538d5ffb0ccf51a1b9a739e16bbfd0ec02fb', [
        (112, 112, '#if defined(__cplusplus)\n'
         'extern int __cxa_atexit(void (*__func)(void *), void *, void *) throw();\n'
         '#else\n'),
        (113, 113, '#endif\n'),
    ])
    # Use the C declarations with libc++ and expose strnlen.
    adjust(folder, 'string.h',
           'f9258b1e7a6cb82462600711229275da092976d5eb6caa31b09ec922cc4bd3a2',
           '1b476ae2489287b31eb36a17f2cc99682a56759976ef9ae879d1db76c0b7a2be', [
        (77, 78, '#if defined(__cplusplus) && !defined(_NO_CPP_INLINES)\n'),
        (89, 90, '#if defined(__cplusplus) && !defined(_NO_CPP_INLINES)\n'),
        (260, 260, 'using _CSTD strnlen;\n'),
    ])
    # Share major/minor definitions regardless of include order.
    adjust(folder, 'sys/sysmacros.h',
           '9b4b72ed335792099ff5f806cf043ab0dcdec96113cb32ad7836ec2fcc6f4968',
           '4d11695149e7dedb055f5763c2477388d0ab81c477140e04065a9720fb1c69af', [
        (27, 27, '#if defined(__cplusplus) && __cplusplus >= 201103L && defined(__QNXNTO__)\n'
         '// Reuse the functions from types.h regardless of header inclusion order.\n'
         '#include <sys/types.h>\n'
         '#else\n'),
        (33, 33, '#endif\n'),
    ])
    # Prevent macro expansion of member functions named major or minor.
    adjust(folder, 'sys/types.h',
           'd7c927f115179b82abdf4ccda2c0261bae7f6736a62ca3c83bb23c5321d9271e',
           '8209e0c8860df3323bc12aeb3b5d3aeaf52ff85a47d2709ceec61d6ed9ce1b90', [
        (253, 253, '#if defined(__cplusplus) && __cplusplus >= 201103L && defined(__QNXNTO__)\n'
         '// Functions preserve dev_t arithmetic without colliding with C++ member names.\n'
         'static constexpr int minor(_CSTD dev_t device) { return (int)(device & 0x3ff); }\n'
         'static constexpr int major(_CSTD dev_t device) { return (int)((device >> 10) & 0x3f); }\n'
         '#else\n'),
        (255, 255, '#endif\n'),
    ])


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
    {'sdk': patch_sdk, 'glib': patch_glib}[kind](Path(directory))
