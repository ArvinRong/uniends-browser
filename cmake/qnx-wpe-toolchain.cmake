set(BB10_WPE_SPECS "${CMAKE_CURRENT_LIST_DIR}/qnx-wpe.specs")
include("${CMAKE_CURRENT_LIST_DIR}/qnx-jsc-toolchain.cmake")
# Normalize source names in diagnostics and in __FILE__.
get_filename_component(_port_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
foreach(_lang C CXX)
    string(APPEND CMAKE_${_lang}_FLAGS_INIT
        " -ffile-prefix-map=$ENV{BB10_WORK}=/build/wpe"
        " -ffile-prefix-map=${_port_root}=/build/browser"
        " -ffile-prefix-map=$ENV{BB10_DEPS}=/build/deps"
        " -ffile-prefix-map=$ENV{QNX_TARGET}=/build/qnx")
endforeach()
# The private sysroot and the native toolchain supply the libraries used by
# the WPE configuration. Avoid a full mounted Windows SDK search
# for every missing optional Linux dependency.
set(CMAKE_FIND_ROOT_PATH $ENV{BB10_DEPS}/sysroot "${BB10_C_PREFIX}")
set(BB10_SYSROOT $ENV{BB10_DEPS}/sysroot)
