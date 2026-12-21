/* Get the functions from sys/types.h even when this header is included first. */
#pragma once
#include <sys/types.h>
#include_next <sys/sysmacros.h>
#if defined(__cplusplus) && __cplusplus >= 201103L
#undef major
#undef minor
#endif
