import os
from pathlib import Path
path = Path(os.environ['BB10_DEPS']) / Path('deps/libpng1.6-1.6.43/scripts/cmake/genout.cmake.in')
text = path.read_text()
old = '  execute_process(COMMAND "${CMAKE_C_COMPILER}" "-E"\n'
new = '''  # This generator invokes clang directly; retain the configured target.
  set(BB10_PREPROCESSOR_TARGET "")
  if("@CMAKE_SYSTEM_NAME@" STREQUAL "QNX")
    set(BB10_PREPROCESSOR_TARGET "--target=@CMAKE_C_COMPILER_TARGET@")
  endif()
  execute_process(COMMAND "${CMAKE_C_COMPILER}" ${BB10_PREPROCESSOR_TARGET} "-E"
'''
if new not in text:
    assert text.count(old) == 1
    path.write_text(text.replace(old, new))
