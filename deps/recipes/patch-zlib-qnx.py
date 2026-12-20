import os
from pathlib import Path
path = Path(os.environ['BB10_DEPS']) / Path('deps/zlib-1.3.dfsg/CMakeLists.txt')
text = path.read_text()
old = '''if(NOT MINGW)
    set(ZLIB_DLL_SRCS
        win32/zlib1.rc # If present will override custom build rule below.
    )
endif()'''
new = '''# The Ubuntu dfsg source excludes Windows resources; they are not used by QNX.
if(NOT MINGW AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/win32/zlib1.rc")
    set(ZLIB_DLL_SRCS
        win32/zlib1.rc # If present will override custom build rule below.
    )
endif()'''
if new not in text:
    assert text.count(old) == 1
    path.write_text(text.replace(old, new))
