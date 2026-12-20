import os
from pathlib import Path
path = Path(os.environ['BB10_DEPS']) / Path('deps/harfbuzz-8.3.0/CMakeLists.txt')
text = path.read_text()
old = '  set (CMAKE_REQUIRED_LIBRARIES ${CMAKE_REQUIRED_LIBRARIES} ${FREETYPE_LIBRARIES})\n'
new = old + '''  # Clang ARM emits AEABI memory calls; include the real LLVM bridges in
  # CMake's target link probes, after the target FreeType archive.
  if (CMAKE_SYSTEM_NAME STREQUAL "QNX")
    list(APPEND CMAKE_REQUIRED_LIBRARIES $ENV{BB10_DEPS}/sysroot/lib/libpng16.a $ENV{BB10_DEPS}/sysroot/lib/libz.a $ENV{BB10_DEPS}/sysroot/lib/libbrotlidec.a $ENV{BB10_DEPS}/sysroot/lib/libbrotlicommon.a $ENV{BB10_DEPS}/build/runtime-probe/libbb10-aeabi.a)
  endif ()
'''
if new not in text:
    marker = '    list(APPEND CMAKE_REQUIRED_LIBRARIES $ENV{BB10_DEPS}/'
    if marker in text:
        start = text.index(marker)
        end = text.index('\n', start)
        new_line = next(line for line in new.splitlines() if line.startswith(marker))
        text = text[:start] + new_line + text[end:]
    else:
        assert text.count(old) == 1
        text = text.replace(old, new)
    path.write_text(text)
