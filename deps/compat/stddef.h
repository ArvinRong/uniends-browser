/* The ARMv7 C library lacks max_align_t. The ABI uses 8-byte alignment. */
#include_next <stddef.h>
#if (__cplusplus >= 201103L || __STDC_VERSION__ >= 201112L) && !defined(__CLANG_MAX_ALIGN_T_DEFINED)
#define __CLANG_MAX_ALIGN_T_DEFINED
typedef unsigned long long max_align_t;
#endif
