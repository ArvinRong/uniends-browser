set(BB10_WPE_SPECS "${CMAKE_CURRENT_LIST_DIR}/qnx-wpe.specs")
include("${CMAKE_CURRENT_LIST_DIR}/qnx-jsc-toolchain.cmake")
# The private sysroot and the native toolchain supply the libraries used by
# the WPE configuration. Avoid a full mounted Windows SDK search
# for every missing optional Linux dependency.
set(CMAKE_FIND_ROOT_PATH $ENV{BB10_DEPS}/sysroot "${BB10_C_PREFIX}")
set(BB10_SYSROOT $ENV{BB10_DEPS}/sysroot)
