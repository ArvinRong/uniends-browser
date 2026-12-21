#!/usr/bin/env python3
"""Clang18 compile / real QNX GCC-driver link bridge for Autoconf projects."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

cpp = sys.argv[1] == 'c++'
# ICU's QNX makefile uses GCC's preprocessor-driver spelling. Clang's cc1
# doesn't accept -MM forwarded through -Wp; it is a Clang driver option.
args = ['-MM' if arg == '-Wp,-MM' else arg for arg in sys.argv[2:]]
prefix = Path(os.environ['BB10_TOOLCHAIN'])
root = Path(os.environ['BB10_DEPS'])
clang = '/usr/bin/clang++-18' if cpp else '/usr/bin/clang-18'
base = [f'-ffile-prefix-map={root}=/build/deps', f'-ffile-prefix-map={prefix}=/build/qnx',
        '--target=armv7-none-eabi', '-D__QNX__', '-D__QNXNTO__', '-D__ARM__',
        '-D__LITTLEENDIAN__', '-D_QNX_SOURCE', '-D_NO_CPP_INLINES', '-D_Const_return=',
        '-femulated-tls', '-march=armv7-a', '-mfloat-abi=softfp', '-mfpu=neon-vfpv3',
        '-mthumb', '-fPIC', '-nostdinc', '-DBB10_USE_LIBCPP']
if cpp:
    base += ['-nostdinc++', '-isystem', str(root/'sysroot/include/c++/v1')]
base += ['-isystem', str(Path(__file__).resolve().parents[1]/'compat'), '-isystem', str(prefix/'include'),
         '-isystem', '/usr/lib/llvm-18/lib/clang/18/include']
if any(arg in args for arg in ('-c', '-E', '-S', '-fsyntax-only', '--version', '-v', '-dumpmachine')):
    raise SystemExit(subprocess.call([clang, *base, *args]))

sources = [arg for arg in args if Path(arg).suffix in ('.c', '.cc', '.cpp', '.cxx', '.C', '.s', '.S')]
link = []
compile_flags = []
output = 'a.out'
i = 0
while i < len(args):
    arg = args[i]
    if arg == '-o':
        output = args[i+1]; i += 2; continue
    if arg in sources:
        i += 1; continue
    if arg in ('-I', '-isystem', '-include', '-D', '-U'):
        compile_flags += args[i:i+2]; i += 2; continue
    if arg.startswith(('-I', '-D', '-U', '-std=', '-O', '-g', '-f', '-Wno-', '-Werror', '-Wextra', '-Wall')):
        compile_flags.append(arg)
    else:
        link.append(arg)
    i += 1
env = os.environ.copy()
env.update(QNX_TARGET=str(prefix), QNX_HOST=str(prefix/'x86_64-linux'),
    QNX_PREBUILT=str(prefix/'arm-blackberry-qnx8eabi'),
    QNX_PREBUILT_BIN=str(prefix/'x86_64-linux/arm-blackberry-qnx8eabi/bin'),
    QNX_PREBUILT_LIBEXEC=str(prefix/'x86_64-linux/arm-blackberry-qnx8eabi/lib'),
    QNX_PREBUILT_GCCLIB=str(prefix/'x86_64-linux/arm-blackberry-qnx8eabi/lib/gcc/arm-blackberry-qnx8eabi/9.3.0'))
with tempfile.TemporaryDirectory(prefix='bb10-clang-link-') as temp:
    objects = []
    for number, source in enumerate(sources):
        obj = str(Path(temp)/f'source-{number}.o')
        subprocess.run([clang, *base, *compile_flags, '-c', source, '-o', obj], check=True)
        objects.append(obj)
    # Clang may emit ARM EABI memory routines in both C and C++ code.
    runtime = [str(root/'build/runtime-probe/libbb10-aeabi.a')]
    if cpp:
        runtime = [str(root/'sysroot/lib/libc++.a'),
                   str(root/'build/runtime-probe/libbb10-aeabi.a'),
                   str(prefix/'x86_64-linux/arm-blackberry-qnx8eabi/lib/gcc/arm-blackberry-qnx8eabi/4.8.3/libatomic.a')]
    command = [str(prefix/'bin/arm-blackberry-qnx8eabi-gcc'), '-march=armv7-a',
               '-mfloat-abi=softfp', '-mfpu=neon-vfpv3', '-mthumb', '-pthread',
               '-static-libgcc', *objects, *link, *runtime, '-lm', '-o', output]
    raise SystemExit(subprocess.call(command, env=env))
