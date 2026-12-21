/* Expose C99 integer limits and constants to C++ consumers. */
#pragma once
#ifndef __STDC_CONSTANT_MACROS
#define __STDC_CONSTANT_MACROS
#endif
#ifndef __STDC_LIMIT_MACROS
#define __STDC_LIMIT_MACROS
#endif
#include_next <stdint.h>
