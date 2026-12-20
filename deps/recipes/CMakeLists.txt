cmake_minimum_required(VERSION 3.20)
project(BB10Runtime LANGUAGES C CXX ASM)
set(BUILTINS $ENV{BB10_DEPS}/deps/llvm-toolchain-18_18.1.3/compiler-rt/lib/builtins)
add_library(bb10-aeabi STATIC ${BUILTINS}/arm/aeabi_memcpy.S ${BUILTINS}/arm/aeabi_memmove.S ${BUILTINS}/arm/aeabi_memset.S)
